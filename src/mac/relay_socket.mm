#import <Foundation/Foundation.h>
#include "relay_socket.hpp"

namespace tc::relay_detail {
// NSURLSession dispatches delegate events and completions asynchronously.
// The session retains its delegate. No block or delegate retains the stream.
struct AppleStream final:Wire, std::enable_shared_from_this<AppleStream> {
    NSURLSession* session=nil;
    NSURLSessionWebSocketTask* task=nil;
    bool sending{};

    void cancel() override {
        [task cancelWithCloseCode:NSURLSessionWebSocketCloseCodeGoingAway reason:nil];
        [session invalidateAndCancel];
    }

    void ready() {
        {
            std::lock_guard lock(guard);
            if(stopped) return;
            opened=true;
        }
        next();
    }

    void next() {
        auto weak=weak_from_this();
        [task receiveMessageWithCompletionHandler:^(NSURLSessionWebSocketMessage* message,NSError* error) {
            auto stream=weak.lock();
            if(!stream) return;
            if(error || !message || message.type!=NSURLSessionWebSocketMessageTypeData) {
                stream->stop();
                return;
            }
            NSData* data=message.data;
            bool accepted=false;
            try {
                std::lock_guard lock(stream->guard);
                if(stream->stopped) return;
                accepted=stream->rx.push({static_cast<const std::uint8_t*>(data.bytes),data.length});
            } catch(...) { accepted=false; }
            if(accepted) stream->next();
            else stream->stop();
        }];
    }

    void wake() override {
        @autoreleasepool {
            NSData* bytes;
            {
                std::lock_guard lock(guard);
                if(stopped || sending || tx.messages.empty()) return;
                sending=true;
                const auto& data=tx.messages.front();
                bytes=[NSData dataWithBytes:data.data() length:data.size()];
            }
            auto weak=weak_from_this();
            auto message=[[NSURLSessionWebSocketMessage alloc] initWithData:bytes];
            [task sendMessage:message completionHandler:^(NSError* error) {
                auto stream=weak.lock();
                if(!stream) return;
                if(error) {stream->stop();return;}
                {
                    std::lock_guard lock(stream->guard);
                    stream->sending=false;
                    stream->tx.pop();
                }
                stream->wake();
            }];
        }
    }
};
} // namespace tc::relay_detail

@interface TCRelayDelegate : NSObject <NSURLSessionWebSocketDelegate> {
@public
    std::weak_ptr<tc::relay_detail::AppleStream> owner;
}
@end

@implementation TCRelayDelegate
- (void)URLSession:(NSURLSession*)session webSocketTask:(NSURLSessionWebSocketTask*)task
        didOpenWithProtocol:(NSString*)protocol {
    if(auto stream=owner.lock()) stream->ready();
}
- (void)URLSession:(NSURLSession*)session webSocketTask:(NSURLSessionWebSocketTask*)task
        didCloseWithCode:(NSURLSessionWebSocketCloseCode)code reason:(NSData*)reason {
    if(auto stream=owner.lock()) stream->stop();
}
- (void)URLSession:(NSURLSession*)session task:(NSURLSessionTask*)task didCompleteWithError:(NSError*)error {
    if(auto stream=owner.lock()) stream->stop();
}
- (void)URLSession:(NSURLSession*)session task:(NSURLSessionTask*)task
        willPerformHTTPRedirection:(NSHTTPURLResponse*)response newRequest:(NSURLRequest*)request
        completionHandler:(void (^)(NSURLRequest*))completion {
    completion(nil);
    if(auto stream=owner.lock()) stream->stop();
}
@end

namespace tc::relay_detail {
std::shared_ptr<Wire> connect(const Address& target) {
    @autoreleasepool {
        const auto text=std::string(target.secure?"wss://":"ws://")+target.host+":"+
                        std::to_string(target.port)+target.path;
        NSURL* url=[NSURL URLWithString:[NSString stringWithUTF8String:text.c_str()]];
        if(!url) return {};
        auto stream=std::make_shared<AppleStream>();
        TCRelayDelegate* delegate=[[TCRelayDelegate alloc] init];
        delegate->owner=stream;
        NSURLSessionConfiguration* settings=[NSURLSessionConfiguration ephemeralSessionConfiguration];
        settings.URLCredentialStorage=nil;
        settings.HTTPCookieStorage=nil;
        settings.URLCache=nil;
        settings.timeoutIntervalForRequest=15;
        if(!target.secure) {
            settings.connectionProxyDictionary=@{@"HTTPEnable":@NO,@"HTTPSEnable":@NO,@"SOCKSEnable":@NO,
                                                 @"ProxyAutoConfigEnable":@NO,@"ProxyAutoDiscoveryEnable":@NO};
        }
        stream->session=[NSURLSession sessionWithConfiguration:settings delegate:delegate delegateQueue:nil];
        stream->task=[stream->session webSocketTaskWithURL:url];
        if(!stream->task) {stream->stop();return {};}
        stream->task.maximumMessageSize=maxMessage;
        [stream->task resume];
        return stream;
    }
}
} // namespace tc::relay_detail
