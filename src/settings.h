#pragma once
#include "SimpleIni.h"
#include "PrecisionAPI.h"
#include "TrueDirectionalMovementAPI.h"

using TrailOverride = PRECISION_API::TrailOverride;
using TrailTransformOverride = PRECISION_API::TrailTransformOverride;

class Config
{
public:
    //Kratos
    static inline float BarehandedDamageMult        = 5.f;
    static inline float ThrowingDamageMult          = 1.f;
    static inline bool BuffRageWhenDamaged          = false;
    //Axe-Mace throw
    static inline float ThrowSpeed                  = 3700.f;       //  cm/s
    static inline float LeviThrowSpeedMult          = 1.69f;
    static inline float ThrowRotationSpeed          = 1260.f;       //  deg/s
    static inline float ThrowRotationSpeedM         = 1260.f;       //  deg/s
    static inline float RotationBlendDuration       = 0.169f;
    static inline float NoGravityDurationLeviathan  = 0.18f;
    static inline float NoGravityDurationMjolnir    = 0.18f;
    static inline std::string ThrowEvent            = "ThrowWeapon";
    static inline std::string ThrowEventV           = "ThrowWeaponV";
    static inline std::string ThrowEndEvent         = "ThrowAttackEnd";
    //Homing mechanic: The homing projectile will turn around the player and hit all combat targets
    static inline float HProjectileTargetRange      = 1800.f;       //  cm
    static inline float HostileRelicImpactTime      = 1.f;          //  s
    static inline float NearHostileRelicRange       = 200.f;        //  cm
    static inline float NPCIncomingCatchChanceMultiplier = 1.f;
    static inline float HProjectileSpeed            = 2000.f;       //  cm/s
    static inline uint32_t HProjectileLoopCount     = 2u;           //  how many times it will hit each combat target.
    static inline bool ReturnHProjectileAfterLoops  = true;

    //Aim state (ported from my Weapon Throwing project's AimState)
    static inline float AimMovementSpeed            = 50.f;         //  base speed mult while aiming
    static inline bool DrawCrosshair                = true;         //  draw the aim crosshair for the player
    static inline float CrosshairMinDistSize        = 4.0f;         //  crosshair point size at max distance
    static inline float CrosshairMaxDistSize        = 8.0f;         //  crosshair point size at min distance
    //Trails
    static inline bool DrawTrails                   = true;         //  draw trails for thrown weapons
    static inline uint8_t TrailParticleCount        = 6u;           //  how many particles will be used for the trail
    static inline float TrailColorScaleMult         = 1.f;
    static inline float TrailLifetimeMult           = 1.f;
    static inline uint32_t TrailColorIndexLeviathan = 1u;
    static inline uint32_t TrailColorIndexMjolnir   = 2u;
    static inline uint32_t TrailColorIndexDraupnir  = 5u;
    static inline RE::NiColorA TrailColorLeviathan{ 0.6f, 0.9f, 1.f, 1.f };
    static inline RE::NiColorA TrailColorMjolnir{ 0.35f, 0.75f, 1.f, 1.f };
    static inline RE::NiColorA TrailColorDraupnir{ 1.f, 0.843f, 0.f, 1.f };
    static inline std::string TrailModelPathDef     = "effects/WeaponTrails/AttackTrail.nif";
    static inline std::string TrailModelPathMagic   = "effects/WeaponTrails/AttackTrailMagic.nif";
    static inline std::string TrailModelPathFrost   = "effects/WeaponTrails/AttackTrailMagic_Frost.nif";
    static inline std::string TrailModelPathShock   = "effects/WeaponTrails/AttackTrailMagic_Shock.nif";
    static inline std::string TrailModelPathFire    = "effects/WeaponTrails/AttackTrailMagic_Fire.nif";
    
    //Requirements
    static inline bool IsSkipEquipAnimationInstalled = false;
    static inline bool IsAdvancedThrowingInstalled = false;
    static inline bool UsePrecisionTrails = true;
    static inline bool IsPrecisionInstalled = false;
    static inline bool IsTrueDirectionalMovementInstalled = false;

    //Axe/Mace call
    static inline float ArrivalTime                 = 0.52f;        //  s
    static inline float ArrivalRotationSpeed        = 1440.f;       //  deg/s
    static inline float ArrivalRotationSpeedM       = 720.f;        //  deg/s
    static inline float ArrivalRotationX            = 90.f;         //  deg/s
    static inline float ArrivalRotationY            = 0.f;          //  deg/s
    static inline float ArrivalRotationZ            = 180.f;        //  deg/s
    static inline float ArrivalRoadCurveMagnitude   = 18.f;         //  deg
    static inline float CatchingTreshold            = 6.f;          //  cm
    static inline float ArrivalAngleSnap            = 0.1f;         //  snap to nearest angle in radians
    static inline std::optional<float> MjolnirArrivingDelay = std::nullopt;
    static inline std::string CallEvent             = "CallWeapon";
    static inline std::string CallAttackEvent       = "LeviCallAttack";
    static inline std::string ChargeLeviEvent       = "LeviCharge";
    static inline bool  DontDamageWhileArrive       = false;

    //BoC
    static inline bool RetroMoveset = false;
    static inline RE::SpellItem* RetroMovesetSpell = nullptr;

    //Limit values
    static inline float MaxArrivalSpeed             = 6900.f;       //  cm/s
    static inline float MinArrivalSpeed             = 1669.f;       //  cm/s
    static inline float MaxAxeStuckAngle            = 350.f;        //  cm/s
    static inline float MinAxeStuckAngle            = 80.f;         //  cm/s
    static inline float HitRotationZ                = 0.69f;        //  rad     0.39 - 0.78
    static inline float HitRotationZcos             = 0.f;

    //Charging system
    static inline uint32_t ChargeHitCount           = 1;            //  charge will be reset when this count of hits is made
    static inline float ChargeMagnitude             = 1.8f;         //  multiplies the magnitude of enchantment if your weapon is already enchanted

    //Draupnir spear
    static inline float DraupnirExplosionsInterval  = 0.24f;
    static inline float DraupnirRainInterval        = 0.1f;         //  seconds between artillery launches
    static inline float DraupnirRainDuration        = 3.f;          //  total duration of the rain
    static inline uint32_t DraupnirSpearCount       = 6;            //  count of spear explodable projectiles (max 9)
    static inline float NoGravityDurationDraupnir   = 0.18f;
    static inline std::string DraupnirsCallEvent    = "DraupnirsCall";
    static inline std::string SpearThrowEvent       = "ThrowSpear";

    //Weapon register values
    static inline RE::BGSKeyword* LeviathanAxeKWD   = nullptr;
    static inline RE::BGSKeyword* BladeOfChaosKWD   = nullptr;
    static inline RE::BGSKeyword* DraupnirSpearKWD  = nullptr;
    static inline RE::BGSKeyword* BladeOfOlympusKWD = nullptr;
    static inline RE::BGSKeyword* MjolnirKWD        = nullptr;
    static inline RE::BGSKeyword* TridentKWD        = nullptr;
    static inline RE::BGSKeyword* GuardianShieldKWD = nullptr;
    static inline std::vector<RE::BGSKeyword *> SpecialKWDs = {};

    static inline RE::TESGlobal* SpecialWeapon      = nullptr;
    static inline RE::TESGlobal* SpecialShield      = nullptr;

    static inline std::unordered_map<std::uint64_t, std::uint8_t> WeaponAssignments;
    static inline std::unordered_map<std::uint64_t, std::uint8_t> ShieldAssignments;
    static inline std::unordered_set<std::uint64_t> PendingUnregistrations;

    [[nodiscard]] static std::uint64_t MakeEquipmentKey(const RE::FormID a_actorFormID, const RE::FormID a_itemFormID) noexcept
    {
        return (static_cast<std::uint64_t>(a_actorFormID) << 32) | a_itemFormID;
    }
    [[nodiscard]] static std::optional<std::uint8_t> GetWeaponAssignment(const RE::FormID a_actorFormID, const RE::FormID a_itemFormID)
    {
        const auto it = WeaponAssignments.find(MakeEquipmentKey(a_actorFormID, a_itemFormID));
        return it != WeaponAssignments.end() ? std::optional<std::uint8_t>{ it->second } : std::nullopt;
    }
    [[nodiscard]] static bool TakeUnregistration(const RE::FormID a_actorFormID, const RE::FormID a_itemFormID)
    {
        return PendingUnregistrations.erase(MakeEquipmentKey(a_actorFormID, a_itemFormID)) != 0u;
    }
    [[nodiscard]] static std::optional<std::uint8_t> GetShieldAssignment(const RE::FormID a_actorFormID, const RE::FormID a_itemFormID)
    {
        const auto it = ShieldAssignments.find(MakeEquipmentKey(a_actorFormID, a_itemFormID));
        return it != ShieldAssignments.end() ? std::optional<std::uint8_t>{ it->second } : std::nullopt;
    }
    static void SetWeaponAssignment(const RE::FormID a_actorFormID, const RE::FormID a_itemFormID, const std::uint8_t a_type)
    {
        const auto key = MakeEquipmentKey(a_actorFormID, a_itemFormID);
        WeaponAssignments.insert_or_assign(key, a_type);
        if (a_type == 0u)
            PendingUnregistrations.insert(key);
        else
            PendingUnregistrations.erase(key);
    }
    static void SetShieldAssignment(const RE::FormID a_actorFormID, const RE::FormID a_itemFormID, const std::uint8_t a_type)
    {
        ShieldAssignments.insert_or_assign(MakeEquipmentKey(a_actorFormID, a_itemFormID), a_type);
    }

    static inline RE::TESGlobal* RageLimit          = nullptr;
    static inline RE::TESGlobal* RageAmount         = nullptr;
    static inline RE::TESGlobal* RageBuffRate       = nullptr;
    static inline RE::TESGlobal* RageDamageRate     = nullptr;

    static inline RE::TESGlobal* gRageBarOpen        = nullptr;
    static inline RE::TESGlobal* gRageBarRot         = nullptr;
    static inline RE::TESGlobal* gRageBarPosX        = nullptr;
    static inline RE::TESGlobal* gRageBarPosY        = nullptr;
    static inline RE::TESGlobal* gRageBarScaleX      = nullptr;
    static inline RE::TESGlobal* gRageBarScaleY      = nullptr;
    static inline RE::TESGlobal* gRageBarTransparency= nullptr;
    static inline bool RageBarOpen              = true;
    static inline uint32_t RageBarRot           = 0;
    static inline uint32_t RageBarPosX          = 137;
    static inline uint32_t RageBarPosY          = 645;
    static inline uint32_t RageBarScaleX        = 50;
    static inline uint32_t RageBarScaleY        = 50;
    static inline uint32_t RageBarTransparency  = 69;

    static inline RE::FormID registeredLeviathanID      = 105;
    static inline RE::FormID registeredBladeOfChaosID   = 105;
    static inline RE::FormID registeredLBladeOfChaosID  = 105;
    static inline RE::FormID registeredDraupnirID       = 105;
    static inline RE::FormID registeredBladeOfOlympusID = 105;
    static inline RE::FormID registeredMjolnirID        = 105;
    static inline RE::FormID registeredTridentID        = 105;
    static inline RE::FormID registeredGuardianShieldID = 105;
    static inline std::string registeredLeviathanFileName      = "Not Registered";
    static inline std::string registeredBladeOfChaosFileName   = "Not Registered";
    static inline std::string registeredLBladeOfChaosFileName  = "Not Registered";
    static inline std::string registeredDraupnirFileName       = "Not Registered";
    static inline std::string registeredBladeOfOlympusFileName = "Not Registered";
    static inline std::string registeredMjolnirFileName        = "Not Registered";
    static inline std::string registeredTridentFileName        = "Not Registered";
    static inline std::string registeredGuardianShieldFileName = "Not Registered";
    //Rage
    static inline uint8_t RageType = 0;

    //Keybindings
    static inline uint32_t AxeCallKey         = -1;
    static inline uint32_t AimKey             = -1;
    static inline uint32_t RunicKey           = -1;
    static inline uint32_t FinisherKey        = -1;
    static inline uint32_t MediumDistanceKey  = -1;
    static inline uint32_t LongDistanceKey    = -1;
    static inline uint32_t PowerAttackKey     = -1;

    static inline std::string DraupnirModESP        = "Draupnir Spear Mechanic.esp";
    static inline std::string KratosCombatESP       = "KratosCombat.esp";
    static inline std::string BladesOfChaosModESP   = "KratosCombat-BladesOfChaos.esp";
    static inline std::string TridentModESP         = "KratosCombat-Trident.esp";

    static inline bool NPC_AI_Enabled = true;
    static inline bool NPCMayhemMode = false;
    static inline float NPCRegistrationRadius = 30.f;
    static inline float NPCMinAimDistance = 300.f;
    static inline float NPCMaxAimDistance = 3000.f;
    static inline float NPCMaxTargetDistance = 3000.f;
    static inline float NPCThinkIntervalIdle = 0.30f;
    static inline float NPCThinkIntervalAiming = 0.10f;
    static inline float NPCThinkIntervalThrown = 0.10f;
    static inline float NPCThinkIntervalCalling = 0.10f;
    static inline float NPCThinkJitter = 0.10f;
    static inline float NPCAimDurationMin = 0.75f;
    static inline float NPCAimDurationMax = 1.25f;
    static inline float NPCReaimDelay = 0.5f;
    static inline float NPCThrowTimeout = 5.f;
    static inline float NPCThrowHoldDuration = 0.35f;
    static inline float NPCThrowRetryDelay = 0.5f;
    static inline float NPCThrowFailDelay = 3.f;
    static inline float NPCAttackWaitTimeout = 1.5f;
    static inline float NPCPowerThrowChance = 0.3f;
    static inline float NPCAlternativeDelay = 1.f;
    static inline float NPCUnequipDelay = 0.3f;
    static inline float NPCRecallDelayOnHit = 0.69f;
    static inline float NPCRecallDelayOnMiss = 0.69f;
    static inline float NPCCallResponseTimeout = 2.f;
    static inline float NPCArrivalTimeout = 10.f;
    static inline float NPCCatchGrace = 1.f;
    static inline float NPCCatchSettle = 1.f;
    static inline uint32_t NPCMaxRecallAttempts = 3u;
    static inline uint32_t NPCMaxUnequipAttempts = 3u;
    static inline float NPCRelicBlockDuration = 30.f;
    static inline float NPCSearchDelay = 0.8f;
    static inline float NPCSearchInterval = 5.f;
    static inline float NPCSweepInterval = 12.f;

    static inline bool  DebugModeOpen       = true;

    static void RegisterMenu();
    static void SaveConfig();
    static void CheckConfig(const bool a_writeChanges = false);
    static bool CheckForms();
private:
    static std::filesystem::path GetConfigPath();
    static std::filesystem::path GetLegacyDefaultConfigPath();
    static std::filesystem::path GetLegacyUserConfigPath();
    static void ReadConfig(std::filesystem::path a_path);
    static void ReadStringSetting(CSimpleIniA& a_ini, const char* a_sectionName, const char* a_settingName, std::string& a_setting);
    static void ReadFloatSetting(CSimpleIniA& a_ini, const char* a_sectionName, const char* a_settingName, float& a_setting);
    static void ReadIntSetting(CSimpleIniA& a_ini, const char* a_sectionName, const char* a_settingName, uint32_t& a_setting);
    static void ReadBoolSetting(CSimpleIniA& a_ini, const char* a_sectionName, const char* a_settingName, bool& a_setting);
    static void WriteStringSetting(CSimpleIniA& a_ini, const char* a_sectionName, const char* a_settingName, const std::string& a_setting);
    static void WriteFloatSetting(CSimpleIniA& a_ini, const char* a_sectionName, const char* a_settingName, const float a_setting);
    static void WriteIntSetting(CSimpleIniA& a_ini, const char* a_sectionName, const char* a_settingName, const uint32_t a_setting, const bool a_isHex = false);
    static void WriteBoolSetting(CSimpleIniA& a_ini, const char* a_sectionName, const char* a_settingName, const bool a_setting);
};

class APIs
{
public:
    static inline SKSE::PluginHandle myPluginHandle = SKSE::GetPluginHandle();

    static inline TDM_API::IVTDM2* tdm = nullptr;
    static inline TDM_API::APIResult tdmResult;
    static inline PRECISION_API::IVPrecision5* precision = nullptr;
    static inline PRECISION_API::APIResult precisionResult;

    static std::optional<bool> Request();
};
