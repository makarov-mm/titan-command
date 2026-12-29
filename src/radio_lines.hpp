#pragma once

namespace tc {
// In file order in assets/radio-de.pcm. See docs/radio.md for the script.
enum class Line : unsigned {
    InfHere, InfOrders, InfReady, InfBoots, InfRocket,
    InfMore, InfMove, InfMarch, InfRun, InfOnIt,
    InfStop, InfAdvance, InfFire, InfAttack, InfAim,
    InfLaunch, InfDoor, InfBoard, InfOut, InfHit,
    InfHelp, InfWin,

    TechHere, TechOrder, TechReady, TechRig, TechCrane,
    TechJoke, TechMove, TechGo, TechYes, TechStop,
    TechFix, TechWeld, TechCapture, TechBridge, TechDone,
    TechTake, TechOre, TechDig, TechRich, TechFull,
    TechHelp, TechHit, TechShelter, TechBoard,

    CrewHere, CrewYes, CrewTank, CrewTruck, CrewNav,
    CrewSub, CrewGuns, CrewJoke, CrewMove, CrewForward,
    CrewGo, CrewSail, CrewStop, CrewFire, CrewTarget,
    CrewAttack, CrewAdvance, CrewTorpedo, CrewMine, CrewDeploy,
    CrewPack, CrewBase, CrewBunker, CrewOut, CrewFix,
    CrewRefit, CrewHit, CrewLow,

    BotOnline, BotAwait, BotArmed, BotScan, BotHot,
    BotLaser, BotAmmo, BotJoke, BotMove, BotGo,
    BotYes, BotStep, BotStop, BotAttack, BotFire,
    BotAdvance, BotHouse, BotBoard, BotExit, BotDamage,
    BotFix, BotRefit, BotReady,

    MedHere, MedWhere, MedReady, MedJoke, MedMove,
    MedRun, MedYes, MedStop, MedAid, MedBandage,
    MedCare, MedHouse, MedBoard, MedOut, MedHit,
    MedLow,

    AirHere, AirClear, AirReady, AirPilot, AirJoke,
    AirFly, AirGo, AirAck, AirStop, AirEngage,
    AirAim, AirBomb, AirReload, AirLanding, AirHit,
    AirSOS, AirRescue, AirLift, AirReturn, AirDown,
    AirWait, AirEmergency,

    BuildHQ, BuildPower, BuildRefinery, BuildBarracks, BuildFactory, BuildSilo,
    BuildRadar, BuildPad, BuildPort, BuildAir, BuildTech, BuildReactor,
    BuildJammer, BuildGun, BuildWall, BuildBunker, BuildMany,
    GridLow, GridUp, BaseHit, StorageFull, DrillLost, DepotTaken, DepotLost,
    FundsLow, MissionWin, MissionLoss,
    Count
};

// Many wall segments placed together should sound like one job.
constexpr Line combineBuilds(Line pending,Line next) {
    return pending==Line::Count || pending==next ? next : Line::BuildMany;
}
} // namespace tc
