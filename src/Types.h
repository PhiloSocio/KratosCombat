#pragma once

enum class ActorType : std::uint32_t {
    kNone = 0,
    kThrower = 1 << 0,
    kCaller = 1 << 1,
    kCharger = 1 << 2,
    kRager = 1 << 3,
    kAimer = 1 << 4
};

enum class RelicAbility : std::uint8_t {
    kNone = 0,
    kThrowable = 1 << 0,
    kCallable = 1 << 1,
    kSmart = 1 << 3
};

enum class ActionType : std::uint8_t {
    kRage,
    kWeaponCharge,
    kSpecialIdle,
    kWeaponCall,
    kAimStart,
    kAimStop
};

enum class RageType : std::uint8_t {
    kFury,
    kValor,
    kWrath,
    kLegacy
};

enum class RelicType : std::uint8_t {
    kNone,
    kLeviathanAxe,
    kBladesOfChaos,
    kDraupnir,
    kBladeOfOlympus,
    kMjolnir,
    kTrident,
    kCount
};

enum class ShieldType : std::uint8_t {
    kNone,
    kGuardianShield,
    kDauntlessShield,
    kStoneWallShield,
    kShatterStarShield,
    kOnslaughtShield
};

enum class RotationType : std::uint8_t {
    kNone,
    kSpinLateral,
    kSpinVertical
};

enum class ImpactType : std::uint8_t {
    kSharp,
    kBlunt
};

enum class ThrowType : std::uint8_t {
    kAny,
    kNormalThrow,
    kPowerThrow,
    kChargingThrow,
    kPowerChargingThrow,
    kHomingThrow,
    kMelee,
    kArtilleryThrow    //  launched from high above onto the target area, like a mortar barrage
};

struct ThrowSnapshot {
    RE::NiPoint3 handPosition;
    RE::NiPoint3 handPreviousPosition;
    RE::NiMatrix3 weaponRotation;
    RE::NiPoint3 actorVelocity;
    float weaponRadius = 0.f;
    float aimAngle = 0.f;
    float aimHeading = 0.f;
};
