#include "Charger.h"
#include "Settings.h"
#include "Actors/BaseActor.h"
#include "Weapons/RelicWeapon.h"
#include "util.h"

namespace
{
    [[nodiscard]] float GetTime() noexcept
    {
        return AsyncUtil::GameTime::GetEngineTime();
    }

    [[nodiscard]] float RandomRange(const float a_min, const float a_max) noexcept
    {
        return MathUtil::Algebra::GenerateRandomFloat(a_min, a_max);
    }
}

Charger::Charger()
{
}

void Charger::StartWeaponCharging() {
    if (auto rHandRelic = parent->GetRightHandRelic(); rHandRelic) {
        if (rHandRelic->Charge(Config::ChargeHitCount, Config::ChargeMagnitude, 1u, -1u)) {
            parent->GetActor()->SetGraphVariableBool("IsWeaponCharged", true);
        } else {
            parent->GetActor()->SetGraphVariableBool("IsWeaponCharged", false);
        }
    } else {
        spdlog::info("the weapon is not chargeable");
    }
}
void Charger::StopWeaponCharging() {
    if (auto rHandRelic = parent->GetRightHandRelic(); rHandRelic) {
        if (rHandRelic->Charge(Config::ChargeHitCount, Config::ChargeMagnitude, 0u, -1u)) {
            parent->GetActor()->SetGraphVariableBool("IsWeaponCharged", true);
        } else {
            parent->GetActor()->SetGraphVariableBool("IsWeaponCharged", false);
        }
    } else {
        spdlog::info("the weapon is not chargeable");
    }
}
void Charger::ChargeWeapon(const uint8_t a_stage) {
    if (auto rHandRelic = parent->GetRightHandRelic(); rHandRelic) {
        if (rHandRelic->Charge(Config::ChargeHitCount, Config::ChargeMagnitude, a_stage, -1u)) {
            parent->GetActor()->SetGraphVariableBool("IsWeaponCharged", true);
        } else {
            parent->GetActor()->SetGraphVariableBool("IsWeaponCharged", false);
        }
    } else {
        spdlog::info("the weapon is not chargeable");
    }
}

bool Charger::IsCanCharge(const RelicType a_relic) const
{
    const auto index = static_cast<std::size_t>(a_relic);
    return index < canCharge.size() && canCharge[index];
}

void Charger::OnAttach(BaseActor* a_actor)
{
    ActorCapability::OnAttach(a_actor);
    canCharge[static_cast<std::size_t>(RelicType::kLeviathanAxe)] = true;
    canCharge[static_cast<std::size_t>(RelicType::kMjolnir)] = true;
    nextAIChargeTime = GetTime() + RandomRange(8.f, 16.f);
    if (parent && parent->IsValid()) {
        if (auto callerAVO = parent->GetActor() ? parent->GetActor()->AsActorValueOwner() : nullptr) {
            enchantingLevel = callerAVO->GetActorValue(RE::ActorValue::kEnchanting);
        }
    }
}

void Charger::OnDetach(BaseActor* a_actor)
{
    StopAICharge(true);
    catchChargePending = false;
    catchChargeRelicIdentity = 0u;
    ActorCapability::OnDetach(a_actor);
}

bool Charger::CanStartAICharge() const
{
    if (!parent || !parent->IsValid() || parent->IsInRage())
        return false;

    const auto actor = parent->GetActor();
    const auto relic = parent->GetRightHandRelic();
    const auto actorState = actor ? actor->AsActorState() : nullptr;
    const auto player = Config::NPCMayhemMode ? RE::PlayerCharacter::GetSingleton() : nullptr;
    const bool isCombatActive = actor && (actor->IsInCombat() || (player && player->IsInCombat()));
    if (!actor || actor->IsPlayerRef() || actor->IsDead() || !isCombatActive || !actorState || !actorState->IsWeaponDrawn() ||
        actorState->actorState1.meleeAttackState != RE::ATTACK_STATE_ENUM::kNone || parent->IsWantAim() || !relic ||
        !IsCanCharge(relic->GetType()) || relic->IsCharged())
        return false;

    bool isPressingCallButton = false;
    actor->GetGraphVariableBool("bPressingCallButton", isPressingCallButton);
    if (isPressingCallButton)
        return false;

    return true;
}

void Charger::StartAICharge()
{
    if (aiCharging || !CanStartAICharge())
        return;

    const auto actor = parent->GetActor();
    const auto relic = parent->GetRightHandRelic();
    aiCharging = true;
    aiChargeRelicIdentity = relic->relicIdentity;
    aiChargeDeadline = GetTime() + 3.5f;
    aiChargeActionRequested = false;
    dispatchingAICharge = true;
    actor->SetGraphVariableBool("bPressingCallButton", true);
    parent->DoAction(ActionType::kWeaponCharge);
    dispatchingAICharge = false;

    if (!aiChargeActionRequested)
        StopAICharge(false);
}

void Charger::StopAICharge(const bool a_interrupt)
{
    if (!aiCharging)
        return;

    aiCharging = false;
    aiChargeRelicIdentity = 0u;
    aiChargeDeadline = 0.f;
    aiChargeActionRequested = false;
    if (const auto actor = parent && parent->IsValid() ? parent->GetActor() : nullptr) {
        actor->SetGraphVariableBool("bPressingCallButton", false);
        if (a_interrupt && !actor->IsDead())
            actor->NotifyAnimationGraph("IdleStop");
    }
}

void Charger::Update(float)
{
    const auto actor = parent && parent->IsValid() ? parent->GetActor() : nullptr;
    if (!actor || actor->IsPlayerRef())
        return;

    const auto now = GetTime();
    if (aiCharging) {
        const auto relic = parent->GetRightHandRelic();
        if (!relic || relic->relicIdentity != aiChargeRelicIdentity || actor->IsDead() || parent->IsInRage()) {
            StopAICharge(true);
        } else if (relic->IsCharged()) {
            StopAICharge(false);
        } else if (now >= aiChargeDeadline) {
            StopAICharge(true);
        }
        return;
    }

    if (catchChargePending) {
        if (now >= catchChargeDeadline) {
            catchChargePending = false;
            catchChargeRelicIdentity = 0u;
        } else if (now >= catchChargeTime && CanStartAICharge()) {
            const auto relic = parent->GetRightHandRelic();
            if (relic && relic->relicIdentity == catchChargeRelicIdentity) {
                catchChargePending = false;
                catchChargeRelicIdentity = 0u;
                if (RandomRange(0.f, 1.f) < 0.65f) {
                    StartAICharge();
                    return;
                }
            }
        }
    }

    if (now < nextAIChargeTime)
        return;

    nextAIChargeTime = now + RandomRange(9.f, 18.f);
    if (RandomRange(0.f, 1.f) < 0.3f && CanStartAICharge())
        StartAICharge();
}

void Charger::OnWeaponCaught(const std::uint64_t a_relicIdentity)
{
    const auto actor = parent && parent->IsValid() ? parent->GetActor() : nullptr;
    if (!actor || actor->IsPlayerRef() || aiCharging || a_relicIdentity == 0u)
        return;

    catchChargePending = true;
    catchChargeRelicIdentity = a_relicIdentity;
    catchChargeTime = GetTime() + 0.35f;
    catchChargeDeadline = GetTime() + 4.f;
    nextAIChargeTime = GetTime() + RandomRange(12.f, 20.f);
}

void Charger::OnIdleStop()
{
    StopAICharge(false);
}

void Charger::OnChargeProgress()
{
    if (aiCharging) {
        const auto relic = parent->GetRightHandRelic();
        if (relic && relic->relicIdentity == aiChargeRelicIdentity && relic->IsCharged())
            StopAICharge(false);
    }
}

void Charger::HandleAction(const ActionType a_action)
{
    switch (a_action)
    {
    case ActionType::kRage:
        break;
    case ActionType::kWeaponCharge:
        if (!parent->IsInRage() && parent->GetRightHandRelic() && !parent->GetRightHandRelic()->IsCharged()) {
            parent->GetActor()->SetGraphVariableInt("iKratosActionType", (uint8_t)ActionType::kWeaponCharge);
            parent->GetActor()->NotifyAnimationGraph("DoKratosAction");
            if (dispatchingAICharge)
                aiChargeActionRequested = true;
        }
        break;
    case ActionType::kSpecialIdle:
        break;
    case ActionType::kWeaponCall:
        break;

    default:
        break;
    }
}
