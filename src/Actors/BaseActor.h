#pragma once

#include "Types.h"

class RelicWeapon;
class ActorCapability;
class ThrownWeapon;

using ActorCapabilityPtr = std::unique_ptr<ActorCapability>;

class BaseActor
{
public:
    virtual ~BaseActor();

    using RelicIdentity = std::uint64_t;

    void OnEquip(RelicWeapon* a_relic);
    void TouchKnownRelic(const RelicWeapon* a_relic);
    void ForgetRelic(const RelicWeapon* a_relic);
    void BeforeDamage(RE::Actor* a_target, RE::HitData& a_this);
    void BeforeDamage(RE::Projectile* a_projectile, const bool a_isVictim);
    virtual void OnThrownRelicHit(ThrownWeapon& a_weapon, RE::Actor* a_victim) {}
    virtual void OverrideThrowAim(ThrowSnapshot& a_snapshot) const {}
    virtual void LateUpdate() {}
    void SyncRelicGraphState();

    virtual void Update(float a_delta);
    virtual void DoAction(const ActionType a_action);  // Dispatcher: BaseActor owns the action flow

    void AddCapability(ActorCapabilityPtr a_capability);
    [[nodiscard]] ActorCapability* GetCapability(ActorType a_type);
    [[nodiscard]] const std::vector<ActorCapabilityPtr>& GetCapabilities() const { return actorCapabilities; }

    template <typename T>
    [[nodiscard]] T* GetCapabilityAs() noexcept
    {
        for (auto& cap : actorCapabilities) {
            if (auto ret = cap ? cap->As<T>() : nullptr) {
                return ret;
            }
        }
        return nullptr;
    }
    template <typename T>
    [[nodiscard]] const T* GetCapabilityAs() const noexcept
    {
        for (const auto& cap : actorCapabilities) {
            if (auto ret = cap ? cap->As<T>() : nullptr) {
                return ret;
            }
        }
        return nullptr;
    }

    bool IsInRage() const { return isInRage; }

    void SetRightHandRelic(RelicWeapon* a_relic) { rightHandRelic = a_relic; };
    void SetLeftHandRelic(RelicWeapon* a_relic) { leftHandRelic = a_relic; };

    void SetLastRightHandRelic(RelicWeapon* a_relic) { lastRightHandRelic = a_relic; };
    void SetLastLeftHandRelic(RelicWeapon* a_relic) { lastLeftHandRelic = a_relic; };

    void SetDamageMult(const float a_damageMult) { damageMult = a_damageMult; };
    void SetSkipEquipAnim(const bool a_skip) { skipEquipAnim = a_skip; };
    void SetUnequipWhenAnimEnds(const bool a_unequip) { unequipWhenAnimEnds = a_unequip; };
    void SetBarehanded(const bool a_isBarehanded) { isBarehanded = a_isBarehanded; };
    void SetTitles(REX::EnumSet<ActorType, std::uint32_t> a_titles) { titles = a_titles; };
    void SetTitles(std::uint32_t a_titles) { titles = static_cast<ActorType>(a_titles); };

    [[nodiscard]] RE::Actor* GetActor() const { return actor; };
    [[nodiscard]] RE::FormID GetActorFormID() const noexcept { return actorFormID; }
    [[nodiscard]] const RE::ActorHandle& GetActorHandle() const { return actorHandle; };

    [[nodiscard]] bool IsValid() { actor = actorHandle ? actorHandle.get().get() : nullptr; return actor != nullptr; };

    [[nodiscard]] bool HasTitle(const ActorType a_type) const { return titles.all(a_type); }
    [[nodiscard]] REX::EnumSet<ActorType, std::uint32_t> GetTitles() const { return titles; }

//  not safe to use, the bones should be updated every frame, otherwise they could ve dangling pointers
//    [[nodiscard]] RE::NiAVObject* GetRHandBone() const { return RHandBone; };
//    [[nodiscard]] RE::NiAVObject* GetLHandBone() const { return LHandBone; };
//    [[nodiscard]] RE::NiAVObject* GetWeaponBone() const { return WeaponBone; };
//    [[nodiscard]] RE::NiAVObject* GetShieldBone() const { return ShieldBone; };
//    [[nodiscard]] RE::NiAVObject* GetAnimObjectRBone() const { return AnimObjectRBone; };

    [[nodiscard]] RE::NiAVObject*& GetUpdateRHandBone();
    [[nodiscard]] RE::NiAVObject*& GetUpdateLHandBone();
    [[nodiscard]] RE::NiAVObject*& GetUpdateWeaponBone();
    [[nodiscard]] RE::NiAVObject*& GetUpdateShieldBone();
    [[nodiscard]] RE::NiAVObject*& GetUpdateAnimObjectRBone();
    [[nodiscard]] RE::NiAVObject*& GetRHandBone() { return GetUpdateRHandBone(); };
    [[nodiscard]] RE::NiAVObject*& GetLHandBone() { return GetUpdateLHandBone(); };
    [[nodiscard]] RE::NiAVObject*& GetWeaponBone() { return GetUpdateWeaponBone(); };
    [[nodiscard]] RE::NiAVObject*& GetShieldBone() { return GetUpdateShieldBone(); };
    [[nodiscard]] RE::NiAVObject*& GetAnimObjectRBone() { return GetUpdateAnimObjectRBone(); };

    [[nodiscard]] RelicWeapon* GetRightHandRelic() const { return rightHandRelic; };
    [[nodiscard]] RelicWeapon* GetLeftHandRelic() const { return leftHandRelic; };

    [[nodiscard]] RelicWeapon* GetLastRightHandRelic() const { return lastRightHandRelic; };
    [[nodiscard]] RelicWeapon* GetLastLeftHandRelic() const { return lastLeftHandRelic; };

    [[nodiscard]] std::vector<RelicIdentity>& GetKnownRelics() { return knownRelics; };

    [[nodiscard]] bool IsBarehanded() const { return isBarehanded; };
    [[nodiscard]] float GetDamageMult() const { return damageMult; };
    [[nodiscard]] bool GetSkipEquipAnim() const { return skipEquipAnim; };
    [[nodiscard]] bool GetUnequipWhenAnimEnds() const { return unequipWhenAnimEnds; };

    void CallWeapon();
    void ThrowWeapon(const RotationType a_rotationType, const ThrowType a_throwType, const std::optional<ThrowSnapshot>& a_snapshot = std::nullopt);
    [[nodiscard]] static std::optional<ThrowSnapshot> CaptureThrowSnapshot(RE::Actor* a_actor);
    void StartChargingThrow();
    void StopChargingThrow();
    void StartWeaponCharging();
    void StopWeaponCharging();
    void ChargeWeapon(const uint8_t a_stage);
    void StartRage(bool a_justAnim = false);
    void EndRage(const bool a_fromAnnotation = false, const bool a_playAnim = true, const bool a_justAnim = false);
    void RestoreRage(const float a_value, const bool a_justRestore);
    void RestoreRageDirect(const float a_value, const bool a_justRestore);
    void SetRageType(RageType a_rageType);
    bool IsCanRage();

    void AimStart();
    void AimStop(const bool a_fromAnimEvent = false, const bool a_forced = false);
    [[nodiscard]] bool IsAiming() const;
    [[nodiscard]] bool IsWantAim() const;
    void SetWantAim(const bool a_wantAim);

protected:
friend class Rager;

    RE::ActorHandle actorHandle;
    RE::Actor* actor = nullptr;
    RE::FormID actorFormID = 0u;

    RE::NiAVObject* RHandBone = nullptr;
    RE::NiAVObject* LHandBone = nullptr;
    RE::NiAVObject* WeaponBone = nullptr;
    RE::NiAVObject* ShieldBone = nullptr;
    RE::NiAVObject* AnimObjectRBone = nullptr;

    RelicWeapon* rightHandRelic = nullptr;
    RelicWeapon* leftHandRelic = nullptr;

    RelicWeapon* lastRightHandRelic = nullptr;
    RelicWeapon* lastLeftHandRelic = nullptr;

    std::vector<RelicIdentity> knownRelics;

    REX::EnumSet<ActorType, std::uint32_t> titles;
    std::vector<ActorCapabilityPtr> actorCapabilities;

    bool skipEquipAnim = false;
    bool unequipWhenAnimEnds = false;
    bool isBarehanded = false;
    bool isInRage = false;

    explicit BaseActor(RE::ActorHandle a_actorHandle);

public:
    float level = 0.f;
    float meleeSkill = 0.f;
    float damageMult = 1.f;
};
