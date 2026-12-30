#pragma once

#include "battle.hpp"
#include <cstdint>
#include <span>

namespace tc {

namespace network_detail {
// Single-line UTF-8 for blueprint names and nonblank match chat.
bool validText(std::string_view text,bool chat=false);
}

// A single local perspective, including when a remote player's seat has been
// swapped into slot zero by the session. No wire command can select its seat.
class NetOrders {
    Battle& battle;
    const Battle* committed;
    std::vector<std::uint8_t>* output;
public:
    static constexpr std::size_t tickBudget=128*1024;
    NetOrders(Battle& b,std::vector<std::uint8_t>* out,const Battle* base=nullptr)
        :battle(b),committed(base),output(out) {}
    static bool apply(Battle& b,std::span<const std::uint8_t> orders);

    bool cancelOrder(Role role,Design d={},std::string_view name={});
    bool produce(Role role,int team=0,Design design={},std::string planName={});
    const char* refit(int unitId,Design d,std::string name,int pad=-1);
    const char* deployVehicle(int id);
    const char* layMines(const std::vector<int>& ids);
    bool toggleSiege(const std::vector<int>& ids);
    bool unload(const std::vector<int>& ids);
    bool clearRally(int id);
    void stop(const std::vector<int>& ids);
    bool evacuate(int id);
    const char* setRally(int buildingId,Vec3 point);
    const char* move(const std::vector<int>& ids,Vec3 dest,bool attackMove=false,
                     Formation shape=Formation::Box,March command=March::Replace);
    bool enter(const std::vector<int>& ids,int id,int team=0);
    bool embark(const std::vector<int>& ids,int transportId);
    const char* queueRepair(const std::vector<int>& ids,int padId);
    const char* approachDepot(const std::vector<int>& ids,int index);
    bool attack(const std::vector<int>& ids,int target,bool append=false);
    bool cityOrder(const std::vector<int>& ids,int index);
    bool repair(const std::vector<int>& ids,int buildingId);
    bool harvest(const std::vector<int>& ids,Vec3 fieldPos);
    const char* sendToRepair(int unitId);
    bool toggleRepair(int id);
    bool sell(int id);
    bool togglePower(int id);
    int extendWall(int anchor,Vec3 until);
    bool build(Structure type,Vec3 pos,int team=0);
    bool setStance(const std::vector<int>& ids,Stance value);
};

} // namespace tc
