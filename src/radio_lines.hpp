#pragma once

#include <array>
#include <string_view>

namespace tc {
// Stable names double as the filenames under assets/radio/de.
// Keep this order in sync with docs/radio.md.
#define TC_RADIO_LINES(X) \
    X(InfHere) \
    X(InfOrders) \
    X(InfReady) \
    X(InfBoots) \
    X(InfRocket) \
    X(InfMore) \
    X(InfMove) \
    X(InfMarch) \
    X(InfRun) \
    X(InfOnIt) \
    X(InfStop) \
    X(InfAdvance) \
    X(InfFire) \
    X(InfAttack) \
    X(InfAim) \
    X(InfLaunch) \
    X(InfDoor) \
    X(InfBoard) \
    X(InfOut) \
    X(InfHit) \
    X(InfHelp) \
    X(InfWin) \
    X(TechHere) \
    X(TechOrder) \
    X(TechReady) \
    X(TechRig) \
    X(TechCrane) \
    X(TechJoke) \
    X(TechMove) \
    X(TechGo) \
    X(TechYes) \
    X(TechStop) \
    X(TechFix) \
    X(TechWeld) \
    X(TechCapture) \
    X(TechBridge) \
    X(TechDone) \
    X(TechTake) \
    X(TechOre) \
    X(TechDig) \
    X(TechRich) \
    X(TechFull) \
    X(TechHelp) \
    X(TechHit) \
    X(TechShelter) \
    X(TechBoard) \
    X(CrewHere) \
    X(CrewYes) \
    X(CrewTank) \
    X(CrewTruck) \
    X(CrewNav) \
    X(CrewSub) \
    X(CrewGuns) \
    X(CrewJoke) \
    X(CrewMove) \
    X(CrewForward) \
    X(CrewGo) \
    X(CrewSail) \
    X(CrewStop) \
    X(CrewFire) \
    X(CrewTarget) \
    X(CrewAttack) \
    X(CrewAdvance) \
    X(CrewTorpedo) \
    X(CrewMine) \
    X(CrewDeploy) \
    X(CrewPack) \
    X(CrewBase) \
    X(CrewBunker) \
    X(CrewOut) \
    X(CrewFix) \
    X(CrewRefit) \
    X(CrewHit) \
    X(CrewLow) \
    X(BotOnline) \
    X(BotAwait) \
    X(BotArmed) \
    X(BotScan) \
    X(BotHot) \
    X(BotLaser) \
    X(BotAmmo) \
    X(BotJoke) \
    X(BotMove) \
    X(BotGo) \
    X(BotYes) \
    X(BotStep) \
    X(BotStop) \
    X(BotAttack) \
    X(BotFire) \
    X(BotAdvance) \
    X(BotHouse) \
    X(BotBoard) \
    X(BotExit) \
    X(BotDamage) \
    X(BotFix) \
    X(BotRefit) \
    X(BotReady) \
    X(MedHere) \
    X(MedWhere) \
    X(MedReady) \
    X(MedJoke) \
    X(MedMove) \
    X(MedRun) \
    X(MedYes) \
    X(MedStop) \
    X(MedAid) \
    X(MedBandage) \
    X(MedCare) \
    X(MedHouse) \
    X(MedBoard) \
    X(MedOut) \
    X(MedHit) \
    X(MedLow) \
    X(AirHere) \
    X(AirClear) \
    X(AirReady) \
    X(AirPilot) \
    X(AirJoke) \
    X(AirFly) \
    X(AirGo) \
    X(AirAck) \
    X(AirStop) \
    X(AirEngage) \
    X(AirAim) \
    X(AirBomb) \
    X(AirReload) \
    X(AirLanding) \
    X(AirHit) \
    X(AirSOS) \
    X(AirRescue) \
    X(AirLift) \
    X(AirReturn) \
    X(AirDown) \
    X(AirWait) \
    X(AirEmergency) \
    X(BuildHQ) \
    X(BuildPower) \
    X(BuildRefinery) \
    X(BuildBarracks) \
    X(BuildFactory) \
    X(BuildSilo) \
    X(BuildRadar) \
    X(BuildPad) \
    X(BuildPort) \
    X(BuildAir) \
    X(BuildTech) \
    X(BuildReactor) \
    X(BuildJammer) \
    X(BuildGun) \
    X(BuildWall) \
    X(BuildBunker) \
    X(BuildMany) \
    X(GridLow) \
    X(GridUp) \
    X(BaseHit) \
    X(StorageFull) \
    X(DrillLost) \
    X(DepotTaken) \
    X(DepotLost) \
    X(FundsLow) \
    X(MissionWin) \
    X(MissionLoss) \
    X(CrewPullBack) \
    X(CrewCover) \
    X(CrewRing) \
    X(CrewFlank) \
    X(CrewKill) \
    X(CrewClear) \
    X(UnionRoll) \
    X(UnionPower) \
    X(UnionForge) \
    X(CaravanRoll) \
    X(CaravanBay)

enum class Line : unsigned {
#define TC_LINE(name) name,
    TC_RADIO_LINES(TC_LINE)
#undef TC_LINE
    Count
};
inline constexpr std::array<std::string_view, unsigned(Line::Count)> lineNames{
#define TC_LINE(name) #name,
    TC_RADIO_LINES(TC_LINE)
#undef TC_LINE
};
#undef TC_RADIO_LINES

// Many wall segments placed together should sound like one job.
constexpr Line combineBuilds(Line pending,Line next) {
    return pending==Line::Count || pending==next ? next : Line::BuildMany;
}
} // namespace tc
