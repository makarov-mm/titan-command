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
    X(CaravanBay) \
    X(CrewStandBy) \
    X(CrewLocked) \
    X(CrewOpenFire) \
    X(CrewAdvanceNow) \
    X(CrewHold) \
    X(CrewEngine) \
    X(CrewEnRoute) \
    X(CrewCopy) \
    X(CrewStopping) \
    X(CrewPush) \
    X(CrewPenetration) \
    X(CrewTurretFire) \
    X(CrewEvade)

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

// Only command post reports and tactical changes need a caption. Repeated
// selections and routine orders would otherwise push warnings off the screen.
constexpr std::string_view subtitleKey(Line line) {
    using enum Line;
    switch(line) {
    case BuildHQ:return "Headquarters built.";
    case BuildPower:return "Power plant online.";
    case BuildRefinery:return "Refinery ready.";
    case BuildBarracks:return "Barracks ready.";
    case BuildFactory:return "Factory ready.";
    case BuildSilo:return "Silo built.";
    case BuildRadar:return "Radar built.";
    case BuildPad:return "Repair pad ready.";
    case BuildPort:return "Shipyard ready.";
    case BuildAir:return "Helipad ready.";
    case BuildTech:return "Technology center ready.";
    case BuildReactor:return "Reactor online.";
    case BuildJammer:return "Jammer installed.";
    case BuildGun:return "Gun installed.";
    case BuildWall:return "Wall built.";
    case BuildBunker:return "Bunker ready.";
    case BuildMany:return "Construction complete";
    case GridLow:return "Low power";
    case GridUp:return "Power restored.";
    case BaseHit:return "Our base is under attack!";
    case StorageFull:return "Storage full. We need silos.";
    case DrillLost:return "Drill lost";
    case DepotTaken:return "Garage captured";
    case DepotLost:return "Garage lost";
    case FundsLow:return "Insufficient credits";
    case MissionWin:return "Victory";
    case MissionLoss:return "Defeat";
    case InfWin:return "Drill captured";
    case TechTake:return "Building captured";
    case TechDone:return "Crossing open";
    case CrewRefit:return "Refit complete";
    case CrewClear:return "Let's keep moving!";
    case TechRich:return "This ore is valuable!";
    case TechFull:return "Hold full. Returning to base.";
    case InfHit:return "We're under fire!";
    case InfHelp:return "I need a medic!";
    case TechHelp:return "My Harvester is under fire!";
    case TechHit:return "Help! I'm just the mechanic!";
    case CrewPenetration:return "Armor pierced! Still moving!";
    case CrewTurretFire:return "Turret fire! Putting it out!";
    case CrewEvade:return "Get us out of here!";
    case CrewHit:return "We've been hit!";
    case CrewLow:return "The armor won't hold much longer!";
    case BotDamage:return "Armor critical!";
    case MedHit:return "I need cover!";
    case MedLow:return "Now I need help myself!";
    case AirHit:return "We're taking hits!";
    case CrewRing:return "We're surrounded!";
    case CrewFlank:return "They're coming from all sides!";
    case AirSOS:return "Recovery crew here. We're on our way!";
    case AirRescue:return "Recovery flight launched.";
    case AirLift:return "I've got it hooked up.";
    case AirReturn:return "Load secure. Heading for repairs.";
    case AirDown:return "Vehicle delivered.";
    case AirWait:return "Repair pad busy. Holding.";
    case AirEmergency:return "Stand clear!";
    case AirReload:return "Returning to rearm.";
    case UnionPower:return "Generator running. Power is on.";
    case UnionForge:return "Machines on. Back to work.";
    case CaravanBay:return "Field workshop ready.";
    default:return {};
    }
}
} // namespace tc
