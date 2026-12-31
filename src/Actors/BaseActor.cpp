#include "BaseActor.h"
#include "settings.h"
#include "util.h"
#include "Weapons/RelicWeapon.h"
#include "Capabilities/Thrower.h"
#include "Capabilities/Charger.h"
#include "Capabilities/Caller.h"
#include "Capabilities/Rager.h"
#include "Capabilities/Aimer.h"

BaseActor::~BaseActor()
{
    if (IsValid() && GetActor())
        GetActor()->SetGraphVariableInt("iRelicWeapon", (uint8_t)RelicType::kNone);
}
BaseActor::BaseActor(RE::ActorHandle a_actorHandle) :
    actorHandle(a_actorHandle)
{
    if (IsValid())
        actorFormID = actor->formID;
    else
        spdlog::warn("constructed base actor is not valid");
}

RE::NiAVObject*& BaseActor::GetUpdateRHandBone()
{
    if      (RHandBone = ObjectUtil::Actor::GetBoneByName(actor, "NPC R Finger20 [RF20]"); RHandBone)  {}
    else if (RHandBone = ObjectUtil::Actor::GetBoneByName(actor, "NPC R MagicNode [RMag]"); RHandBone) {}
    else if (RHandBone = ObjectUtil::Actor::GetBoneByName(actor, "NPC R Hand [RHnd]"); RHandBone)      {}
    else    spdlog::error("can't found right hand bone!");
    return RHandBone;
}
RE::NiAVObject*& BaseActor::GetUpdateLHandBone()
{
    if      (LHandBone = ObjectUtil::Actor::GetBoneByName(actor, "NPC L Finger20 [LF20]"); LHandBone)  {}
    else if (LHandBone = ObjectUtil::Actor::GetBoneByName(actor, "NPC L MagicNode [LMag]"); LHandBone) {}
    else if (LHandBone = ObjectUtil::Actor::GetBoneByName(actor, "NPC L Hand [LHnd]"); LHandBone)      {}
    else    spdlog::error("can't found right hand bone!");
    return LHandBone;
}
RE::NiAVObject*& BaseActor::GetUpdateWeaponBone()
{
    WeaponBone = ObjectUtil::Actor::GetBoneByName(actor, "Weapon");
    return WeaponBone;
}
RE::NiAVObject*& BaseActor::GetUpdateShieldBone()
{
    ShieldBone = ObjectUtil::Actor::GetBoneByName(actor, "Shield");
    return ShieldBone;
}
RE::NiAVObject*& BaseActor::GetUpdateAnimObjectRBone()
{
    AnimObjectRBone = ObjectUtil::Actor::GetBoneByName(actor, "AnimObjectR");
    return AnimObjectRBone;
}

void BaseActor::ForgetRelic(const RelicWeapon* a_relic)
{
    if (!a_relic)
        return;
    if (rightHandRelic == a_relic) {
        OnEquip(nullptr);
        rightHandRelic = nullptr;
    }
    if (leftHandRelic == a_relic)
        leftHandRelic = nullptr;
    if (lastRightHandRelic == a_relic)
        lastRightHandRelic = nullptr;
    if (lastLeftHandRelic == a_relic)
        lastLeftHandRelic = nullptr;
    std::erase(knownRelics, a_relic->relicIdentity);
    for (auto& capability : actorCapabilities)
        if (capability)
            capability->ForgetRelic(a_relic);
}

void BaseActor::OnEquip(RelicWeapon* a_relic)
{
    if (IsValid() && GetActor()) {
        SetRightHandRelic(a_relic);
        SyncRelicGraphState();
        if (a_relic) {
            SetLastRightHandRelic(a_relic);
            SetBarehanded(false);
            TouchKnownRelic(a_relic);
        } else {
            SetBarehanded(true);
        }
    }
}

void BaseActor::SyncRelicGraphState()
{
    if (!IsValid())
        return;

    const auto type = static_cast<std::int32_t>(rightHandRelic ? rightHandRelic->GetType() : RelicType::kNone);
    std::int32_t current = -1;
    if (GetActor()->GetGraphVariableInt("iRelicWeapon", current) && current != type) {
        GetActor()->SetGraphVariableInt("iRelicWeapon", type);
        spdlog::debug("SyncRelicGraphState: {} {} = {}", GetActor()->GetName(), "iRelicWeapon", type);
    }
}

void BaseActor::TouchKnownRelic(const RelicWeapon* a_relic)
{
    if (!a_relic) return;

    const auto& end = knownRelics.end();
    auto it = std::find(knownRelics.begin(), end, a_relic->relicIdentity);
    if (it == end) {
        knownRelics.push_back(a_relic->relicIdentity);
    } else {
        std::rotate(it, std::next(it), end);    //  recent to old
        //    std::rotate(it, std::prev(end), end);  //  old to recent
    }
}

void BaseActor::BeforeDamage(RE::Actor* a_target, RE::HitData& a_this)
{
    if (a_target == GetActor()) {
        if (IsInRage()) {
            if (auto rager = GetCapabilityAs<Rager>()) {
                if (rager->GetLastTriggeredRageType() == RageType::kFury) {
                    RestoreRage(-std::max(a_this.totalDamage, 0.f), true);
                    a_this.totalDamage = 0.f;
                } else if (rager->GetLastTriggeredRageType() == RageType::kValor) {
                    rager->GrantValorBuff();
                    a_this.totalDamage = 0.f;
                }
            }
        } else if (Config::BuffRageWhenDamaged) {
            RestoreRage(Config::RageBuffRate->value, true);
        }
    } else if (auto agressor = a_this.aggressor.get().get(); agressor && agressor == GetActor() && !a_target->IsDead()) {
        if (IsInRage()) {
            if (!(a_this.flags & RE::HitData::Flag::kBash))
                a_this.totalDamage = a_this.totalDamage + a_this.totalDamage * (Config::BarehandedDamageMult - 1.f);

            if (agressor->AsActorValueOwner())
                agressor->AsActorValueOwner()->RestoreActorValue(RE::ActorValue::kHealth, a_this.totalDamage);
        } else if (IsBarehanded()) {
            if (!(a_this.flags & RE::HitData::Flag::kBash))
                a_this.totalDamage = a_this.totalDamage + a_this.totalDamage * (Config::BarehandedDamageMult - 1.f);

            RestoreRage(2.f * std::min(std::max(a_this.totalDamage, 0.f), Config::RageBuffRate->value), true);
        } else {
            RestoreRage(std::min(std::max(a_this.totalDamage, 0.f), Config::RageBuffRate->value), true);
        }
    }
}
void BaseActor::BeforeDamage(RE::Projectile* a_projectile, const bool a_isVictim)
{
    auto& rtData = a_projectile->GetProjectileRuntimeData();
    if (a_isVictim) {
        if (IsInRage()) {
            if (auto rager = GetCapabilityAs<Rager>()) {
                if (rager->GetLastTriggeredRageType() == RageType::kFury) {
                    RestoreRage(-std::max(rtData.weaponDamage, 0.f), true);
                    rtData.weaponDamage = 0.f;
                } else if (rager->GetLastTriggeredRageType() == RageType::kValor) {
                    rager->GrantValorBuff();
                    rtData.weaponDamage = 0.f;
                }
            }
        } else if (Config::BuffRageWhenDamaged) {
            RestoreRage(Config::RageBuffRate->value, true);
        }
    } else {
        RestoreRage(std::min(std::max(rtData.weaponDamage * 0.5f, 0.f), Config::RageBuffRate->value * 0.5f), true);
    }
}

void BaseActor::Update(float a_delta)
{
    for (auto& cap : actorCapabilities) {
        if (cap && cap->IsActive()) {
            cap->Update(a_delta);
        }
    }
}

void BaseActor::DoAction(const ActionType a_action)
{
    for (auto& cap : actorCapabilities) {
        if (cap && cap->IsActive()) {
            cap->HandleAction(a_action);
        }
    }
}

void BaseActor::AddCapability(ActorCapabilityPtr a_capability)
{
    if (!a_capability) return;
    a_capability->OnAttach(this);
    actorCapabilities.push_back(std::move(a_capability));
}

ActorCapability* BaseActor::GetCapability(ActorType a_type)
{
    for (auto& cap : actorCapabilities) {
        if (cap && cap->GetType() == a_type) {
            return cap.get();
        }
    }
    return nullptr;
}

void BaseActor::CallWeapon()
{
    if (auto cap = GetCapabilityAs<Caller>()) cap->CallWeapon();
}

void BaseActor::ThrowWeapon(const RotationType a_rotationType, const ThrowType a_throwType, const std::optional<ThrowSnapshot>& a_snapshot)
{
    if (auto cap = GetCapabilityAs<Thrower>()) {
        cap->ThrowWeapon(a_rotationType, a_throwType, a_snapshot);
    }
}
std::optional<ThrowSnapshot> BaseActor::CaptureThrowSnapshot(RE::Actor* a_actor)
{
    if (!a_actor) return std::nullopt;

    RE::NiAVObject* rHandBone = nullptr;
    if      (rHandBone = ObjectUtil::Actor::GetBoneByName(a_actor, "NPC R Finger20 [RF20]"); rHandBone)  {}
    else if (rHandBone = ObjectUtil::Actor::GetBoneByName(a_actor, "NPC R MagicNode [RMag]"); rHandBone) {}
    else if (rHandBone = ObjectUtil::Actor::GetBoneByName(a_actor, "NPC R Hand [RHnd]"); rHandBone)      {}
    const auto weaponBone = ObjectUtil::Actor::GetBoneByName(a_actor, "Weapon");
    if (!rHandBone || !weaponBone || weaponBone->worldBound.radius <= 0.f) return std::nullopt;

    ThrowSnapshot snapshot;
    snapshot.handPosition = rHandBone->world.translate;
    snapshot.handPreviousPosition = rHandBone->previousWorld.translate;
    snapshot.weaponRotation = weaponBone->world.rotate;
    snapshot.weaponRadius = weaponBone->worldBound.radius;
    a_actor->GetLinearVelocity(snapshot.actorVelocity);
    snapshot.aimAngle = a_actor->GetAimAngle();
    snapshot.aimHeading = a_actor->GetAimHeading();
    return snapshot;
}
void BaseActor::StartChargingThrow()
{
    if (auto cap = GetCapabilityAs<Thrower>()) cap->StartChargingThrow();
}
void BaseActor::StopChargingThrow()
{
    if (auto cap = GetCapabilityAs<Thrower>()) cap->StopChargingThrow();
}

void BaseActor::StartWeaponCharging()
{
    if (auto cap = GetCapabilityAs<Charger>()) cap->StartWeaponCharging();
}
void BaseActor::StopWeaponCharging()
{
    if (auto cap = GetCapabilityAs<Charger>()) cap->StopWeaponCharging();
}
void BaseActor::ChargeWeapon(const uint8_t a_stage)
{
    if (auto cap = GetCapabilityAs<Charger>()) cap->ChargeWeapon(a_stage);
}

void BaseActor::StartRage(bool a_justAnim)
{
    if (auto cap = GetCapabilityAs<Rager>()) cap->StartRage(a_justAnim);
}
void BaseActor::EndRage(const bool a_fromAnnotation, const bool a_playAnim, const bool a_justAnim)
{
    if (auto cap = GetCapabilityAs<Rager>()) cap->EndRage(a_fromAnnotation, a_playAnim, a_justAnim);
}
void BaseActor::RestoreRage(const float a_value, const bool a_justRestore)
{
    if (auto cap = GetCapabilityAs<Rager>()) cap->RestoreRage(cap->CalcRageDamageOrBuffAmount(a_value), a_justRestore);
}
void BaseActor::RestoreRageDirect(const float a_value, const bool a_justRestore)
{
    if (auto cap = GetCapabilityAs<Rager>()) cap->RestoreRage(a_value, a_justRestore);
}
void BaseActor::SetRageType(RageType a_rageType)
{
    if (auto cap = GetCapabilityAs<Rager>()) cap->SetRageType(a_rageType);
}
bool BaseActor::IsCanRage()
{
    if (auto cap = GetCapabilityAs<Rager>()) return cap->IsCanRage();
    return false;
}

void BaseActor::AimStart()
{
    if (auto cap = GetCapabilityAs<Aimer>()) cap->AimStart();
}
void BaseActor::AimStop(const bool a_fromAnimEvent, const bool a_forced)
{
    if (auto cap = GetCapabilityAs<Aimer>()) cap->AimStop(a_fromAnimEvent, a_forced);
}
bool BaseActor::IsAiming() const
{
    if (auto cap = const_cast<BaseActor*>(this)->GetCapabilityAs<Aimer>()) return cap->IsAiming();
    return false;
}
bool BaseActor::IsWantAim() const
{
    if (auto cap = const_cast<BaseActor*>(this)->GetCapabilityAs<Aimer>()) return cap->IsWantAim();
    return false;
}
void BaseActor::SetWantAim(const bool a_wantAim)
{
    if (auto cap = GetCapabilityAs<Aimer>()) cap->SetWantAim(a_wantAim);
}
