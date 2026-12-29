#pragma once
#include "battle.hpp"
#include "transport.hpp"

namespace tc::network_detail {
// A turn contains commands for the next six simulation ticks. Clients
// submit one input. Only the host can assign a seat to that input.
constexpr int window=6;
// Discovery and the room handshake use identical map IDs. The two
// compact sectors share a terrain theme with a full-size map.
inline std::uint8_t mapCode(Arena arena,int compact) {
    return std::uint8_t(stockIndex(arena,compact));
}
inline bool readMap(unsigned code,int players,Arena& arena,int& compact) {
    if(code>=titan::arenaCount+2) return false;
    compact=code==6?2:code==7?4:0;
    if(compact && players>compact) return false;
    arena=compact?compactArena(compact):Arena(code>=8?code-2:code);
    return true;
}
using Bytes=std::vector<std::uint8_t>;
inline void push(Bytes& out,unsigned value) {
    for(int i=0;i<4;i++) out.push_back(std::uint8_t(value>>(i*8)));
}
inline unsigned read32(const Bytes& data,int index) {
    unsigned word=0;
    for(int i=0;i<4;++i) word|=unsigned(data[index+i])<<(i*8);
    return word;
}
enum Tag : std::uint8_t {
    Join=0x40,Waiting,Offer,Ack,Input,Bundle,ResumeLink,Accepted,PauseTurn,Leave,StartTurn,Vote,SyncTurn,Takeover,
    RequestPause,PauseState,PauseAck,SendChat,RelayChat
};
inline bool has(int mask,int i) {return (mask&(1<<i))!=0;}
unsigned signature(const Battle& b);
bool sendNow(Transport& t,const Bytes& data);
void handOver(Battle& b,int slot);
} // namespace tc::network_detail
