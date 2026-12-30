#include "relay_socket.hpp"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <winhttp.h>
#include <array>
#include <chrono>
#include <condition_variable>
#include <thread>

namespace tc::relay_detail {
namespace {
struct Closer {
    void operator()(HINTERNET handle) const { WinHttpCloseHandle(handle); }
};
using Handle=std::unique_ptr<void,Closer>;

struct Stream final:Wire {
    std::condition_variable changed;
    std::array<std::uint8_t,65536> block{};
    WINHTTP_WEB_SOCKET_STATUS fragment{};
    bool sent{},headers{},read{},written{};

    void wake() override { changed.notify_one(); }
    void cancel() override { changed.notify_one(); }
    bool wait(bool& completed) {
        std::unique_lock lock(guard);
        return changed.wait_for(lock,std::chrono::seconds(15),[&]{ return stopped || completed; }) && !stopped;
    }

    // One receive and one send can be outstanding concurrently. The worker
    // owns every WinHTTP call. Callbacks only post completions, avoiding
    // recursive calls when WinHTTP completes a read inline.
    void transfer(HINTERNET socket) {
        Bytes message;
        bool reading=false,writing=false;
        std::unique_lock lock(guard);
        opened=true;
        while(!stopped) {
            if(read) {
                read=reading=false;
                const auto kind=fragment.eBufferType;
                if(kind!=WINHTTP_WEB_SOCKET_BINARY_MESSAGE_BUFFER_TYPE &&
                   kind!=WINHTTP_WEB_SOCKET_BINARY_FRAGMENT_BUFFER_TYPE) break;
                const auto n=fragment.dwBytesTransferred;
                if(n>block.size() || n>maxMessage-message.size()) break;
                message.insert(message.end(),block.begin(),block.begin()+n);
                if(kind==WINHTTP_WEB_SOCKET_BINARY_MESSAGE_BUFFER_TYPE) {
                    if(!rx.push(message)) break;
                    message.clear();
                }
            }
            if(written) {
                if(!writing) break;
                tx.pop();
                written=writing=false;
            }
            if(!reading) {
                reading=true;
                lock.unlock();
                const auto status=WinHttpWebSocketReceive(socket,block.data(),DWORD(block.size()),nullptr,nullptr);
                lock.lock();
                if(status!=NO_ERROR || stopped) break;
            }
            if(!writing && !tx.messages.empty()) {
                auto& next=tx.messages.front();
                writing=true;
                lock.unlock();
                const auto status=WinHttpWebSocketSend(socket,WINHTTP_WEB_SOCKET_BINARY_MESSAGE_BUFFER_TYPE,
                                                       next.data(),DWORD(next.size()));
                lock.lock();
                if(status!=NO_ERROR || stopped) break;
            }
            changed.wait(lock,[&]{return stopped || read || written || (!writing && !tx.messages.empty());});
        }
    }
};

// WinHttpCloseHandle may return while callbacks or writes are in flight.
// The request and upgraded socket each retain their own reference until
// their final HANDLE_CLOSING notification, including on cancellation.
using Pin=std::shared_ptr<Stream>;
void CALLBACK notify(HINTERNET,DWORD_PTR context,DWORD status,LPVOID info,DWORD size) {
    if(!context) return;
    auto* pin=reinterpret_cast<Pin*>(context);
    if(status==WINHTTP_CALLBACK_STATUS_HANDLE_CLOSING) {delete pin;return;}
    const Pin stream=*pin;
    {
        std::lock_guard lock(stream->guard);
        switch(status) {
        case WINHTTP_CALLBACK_STATUS_SENDREQUEST_COMPLETE: stream->sent=true;break;
        case WINHTTP_CALLBACK_STATUS_HEADERS_AVAILABLE: stream->headers=true;break;
        case WINHTTP_CALLBACK_STATUS_READ_COMPLETE:
            if(!info || size<sizeof(WINHTTP_WEB_SOCKET_STATUS)) stream->stopped=true;
            else {
                stream->fragment=*static_cast<WINHTTP_WEB_SOCKET_STATUS*>(info);
                stream->read=true;
            }
            break;
        case WINHTTP_CALLBACK_STATUS_WRITE_COMPLETE: stream->written=true;break;
        case WINHTTP_CALLBACK_STATUS_REQUEST_ERROR: stream->stopped=true;break;
        default: return;
        }
    }
    stream->wake();
}

// WinHTTP keeps internal resources per session. Reuse sessions across
// reconnects, keeping the direct loopback transport separate from WSS.
// Each worker keeps a strong reference even if the game exits mid-connect.
struct Session {
    Handle handle;
    std::mutex guard;

    HINTERNET get(bool secure) {
        std::lock_guard lock(guard);
        if(handle) return handle.get();
        const auto proxy=secure?WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY:WINHTTP_ACCESS_TYPE_NO_PROXY;
        Handle h(WinHttpOpen(L"TitanCommand",proxy,WINHTTP_NO_PROXY_NAME,WINHTTP_NO_PROXY_BYPASS,WINHTTP_FLAG_ASYNC));
        if(!h || !WinHttpSetTimeouts(h.get(),10000,10000,15000,15000)) return nullptr;
        constexpr DWORD events=WINHTTP_CALLBACK_FLAG_HANDLES|WINHTTP_CALLBACK_FLAG_SENDREQUEST_COMPLETE|
            WINHTTP_CALLBACK_FLAG_HEADERS_AVAILABLE|WINHTTP_CALLBACK_FLAG_REQUEST_ERROR|
            WINHTTP_CALLBACK_FLAG_READ_COMPLETE|WINHTTP_CALLBACK_FLAG_WRITE_COMPLETE;
        if(WinHttpSetStatusCallback(h.get(),notify,events,0)==WINHTTP_INVALID_STATUS_CALLBACK) return nullptr;
        handle=std::move(h);
        return handle.get();
    }
};

void run(const Pin& stream,const Address& target,Session& session) {
    auto root=session.get(target.secure);
    if(!root) return;
    {
        std::lock_guard lock(stream->guard);
        if(stream->stopped) return;
    }
    std::wstring host(target.host.begin(),target.host.end()),path(target.path.begin(),target.path.end());
    Handle server(WinHttpConnect(root,host.c_str(),target.port,0));
    if(!server) return;
    Handle request(WinHttpOpenRequest(server.get(),L"GET",path.c_str(),nullptr,WINHTTP_NO_REFERER,
                                      WINHTTP_DEFAULT_ACCEPT_TYPES,target.secure?WINHTTP_FLAG_SECURE:0));
    DWORD disable=WINHTTP_DISABLE_REDIRECTS|WINHTTP_DISABLE_COOKIES|WINHTTP_DISABLE_AUTHENTICATION;
    if(!request || !WinHttpSetOption(request.get(),WINHTTP_OPTION_DISABLE_FEATURE,&disable,sizeof(disable)) ||
       !WinHttpSetOption(request.get(),WINHTTP_OPTION_UPGRADE_TO_WEB_SOCKET,nullptr,0)) return;

    auto requestPin=std::make_unique<Pin>(stream);
    auto context=reinterpret_cast<DWORD_PTR>(requestPin.get());
    if(!WinHttpSetOption(request.get(),WINHTTP_OPTION_CONTEXT_VALUE,&context,sizeof(context))) return;
    requestPin.release();
    if(!WinHttpSendRequest(request.get(),WINHTTP_NO_ADDITIONAL_HEADERS,0,WINHTTP_NO_REQUEST_DATA,0,0,context) ||
       !stream->wait(stream->sent) || !WinHttpReceiveResponse(request.get(),nullptr) ||
       !stream->wait(stream->headers)) return;
    DWORD status{},size=sizeof(status);
    if(!WinHttpQueryHeaders(request.get(),WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,
                            WINHTTP_HEADER_NAME_BY_INDEX,&status,&size,WINHTTP_NO_HEADER_INDEX) || status!=101)
        return;
    auto socketPin=std::make_unique<Pin>(stream);
    Handle socket(WinHttpWebSocketCompleteUpgrade(request.get(),reinterpret_cast<DWORD_PTR>(socketPin.get())));
    if(!socket) return;
    socketPin.release();
    request.reset();
    stream->transfer(socket.get());
}
} // namespace

std::shared_ptr<Wire> connect(const Address& target) {
    static const auto direct=std::make_shared<Session>();
    static const auto internet=std::make_shared<Session>();
    auto stream=std::make_shared<Stream>();
    try {
        std::thread([stream,target,session=target.secure?internet:direct] {
            try {run(stream,target,*session);} catch(...) {} // Report allocation failures as a dropped connection.
            stream->stop();
        }).detach();
    } catch(const std::system_error&) { return {}; }
    return stream;
}
} // namespace tc::relay_detail
