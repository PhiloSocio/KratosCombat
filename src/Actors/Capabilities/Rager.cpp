#include "Rager.h"
#include "Assets.h"
#include "Settings.h"
#include "util.h"
#include "RelicManager.h"
#include "Actors/BaseActor.h"
#include "Weapons/RelicWeapon.h"

Rager::Rager()
{
}

void Rager::OnAttach(BaseActor* a_actor)
{
    ActorCapability::OnAttach(a_actor);

    if (auto assets = Assets::GetSingleton()) {
        SpellSpartanRage   = assets->SpellSpartanRage;
        SpellStrenghtBuff  = assets->SpellStrenghtBuff;
        EffectSpartanRage  = assets->EffectSpartanRage;
        EffectStrenghtBuff = assets->EffectStrenghtBuff;
    }

    if (parent && parent->IsValid() && parent->GetActor()) {
        if (parent->GetActor()->IsPlayerRef() && Config::RageAmount && Config::RageLimit && Config::RageBuffRate && Config::RageDamageRate) {
            rage             = &Config::RageAmount->value;
            rageLimit        = &Config::RageLimit->value;
            rageBuffAmount   = &Config::RageBuffRate->value;
            rageDamageAmount = &Config::RageDamageRate->value;
        } else {
            localRage             = 0.f;
            localRageLimit        = Config::RageLimit      ? Config::RageLimit->value      : localRageLimit;
            localRageBuffAmount   = Config::RageBuffRate    ? Config::RageBuffRate->value    : localRageBuffAmount;
            localRageDamageAmount = Config::RageDamageRate  ? Config::RageDamageRate->value  : localRageDamageAmount;
        }
    }

    rageType = (RageType)Config::RageType;
}

Rager::PersistentState Rager::CapturePersistentState() const noexcept
{
    PersistentState state;
    state.rageAmount = *rage;
    state.rageLimit = *rageLimit;
    state.rageBuffAmount = *rageBuffAmount;
    state.rageDamageAmount = *rageDamageAmount;
    state.rageType = rageType;
    state.lastTriggeredRageType = lastTriggeredRage;
    state.lastEquippedObjectR = _LastEquippedObjectR ? _LastEquippedObjectR->formID : 0u;
    state.lastEquippedObjectL = _LastEquippedObjectL ? _LastEquippedObjectL->formID : 0u;
    state.isInRage = _isInRage;
    state.gettingHittedInValor = _gettingHittedInValor;
    return state;
}

void Rager::RestorePersistentState(const PersistentState& a_state, RE::TESBoundObject* a_lastEquippedObjectR, RE::TESBoundObject* a_lastEquippedObjectL) noexcept
{
    const auto validRageType = [](const RageType a_type) {
        return static_cast<std::uint8_t>(a_type) <= static_cast<std::uint8_t>(RageType::kLegacy) ? a_type : RageType::kFury;
    };
    rageType = validRageType(a_state.rageType);
    lastTriggeredRage = validRageType(a_state.lastTriggeredRageType);
    *rageLimit = std::isfinite(a_state.rageLimit) ? std::max(a_state.rageLimit, 1.f) : 600.f;
    *rage = std::isfinite(a_state.rageAmount) ? std::clamp(a_state.rageAmount, 0.f, *rageLimit) : 0.f;
    *rageBuffAmount = std::isfinite(a_state.rageBuffAmount) ? std::max(a_state.rageBuffAmount, 0.f) : 20.f;
    *rageDamageAmount = std::isfinite(a_state.rageDamageAmount) ? std::max(a_state.rageDamageAmount, 0.f) : 3.f;
    _LastEquippedObjectR = a_lastEquippedObjectR;
    _LastEquippedObjectL = a_lastEquippedObjectL;
    _isInRage = a_state.isInRage;
    _isWantFinishRage = false;
    _gettingHittedInValor = a_state.gettingHittedInValor;

    if (parent && parent->IsValid()) {
        parent->isInRage = _isInRage;
        if (auto actor = parent->GetActor()) {
            actor->SetGraphVariableInt("iRageType", static_cast<std::int32_t>(lastTriggeredRage));
            actor->SetGraphVariableBool("IsInRage", _isInRage);
        }
    }
}

float Rager::CalcRageDamageOrBuffAmount(const float a_amount, const float a_mult)
{
    if (a_amount == 0.f) return 0.f;
    else if (a_amount > 0.f) {
        if (IsInRage()) return -(*rageDamageAmount * a_mult * (5.f + a_amount / 300.f));
        else return (*rageBuffAmount * a_mult * (1.f + sqrtf(a_amount) / 100.f));
    } return (*rageDamageAmount * a_mult * (a_amount - 1.f) / 5.f);
}

void Rager::RestoreRage(const float a_value, const bool a_justRestore)
{
    *rage += a_value;
    if (*rage < 0.f) {*rage = 0.f; if (!a_justRestore) EndRage(false, true, true);}
    else if (*rage > *rageLimit) *rage = *rageLimit;
}

void Rager::StartRage(const bool a_justAnim)
{
    auto actor = parent && parent->IsValid() ? parent->GetActor() : nullptr;
    if (actor) {
        if ((*rage - *rageDamageAmount * 10.f) < 0.f) return;
        actor->SetGraphVariableInt("iRageType", (int32_t)rageType);
        _LastEquippedObjectR = actor->GetEquippedObject(false) ? actor->GetEquippedObject(false)->As<RE::TESBoundObject>() : nullptr;
        _LastEquippedObjectL = actor->GetEquippedObject(true) ? actor->GetEquippedObject(true)->As<RE::TESBoundObject>()  : nullptr;
        lastTriggeredRage = rageType;
        auto assets = Assets::GetSingleton();
        switch (rageType)
        {
        case RageType::kFury:
            if (a_justAnim) {
                actor->SetGraphVariableInt("iKratosActionType", (uint8_t)ActionType::kRage);
                actor->NotifyAnimationGraph("DoKratosAction");
                return;
            }
            ObjectUtil::Actor::CastSpell(SpellSpartanRage, actor, actor, actor, 3.f);
            if (assets->VFXeffects.fury) actor->ApplyArtObject(assets->VFXeffects.fury, 1.f, nullptr, false, false, parent->GetRHandBone());
            if (_LastEquippedObjectR)
                ObjectUtil::Actor::UnEquipItem(actor, false, false, false, false, true, true);
            if (_LastEquippedObjectL)
                ObjectUtil::Actor::UnEquipItem(actor, true, false, false, false, true, true);

            ObjectUtil::Actor::ResetEquipAnimationAfter(100, actor);
            break;
        case RageType::kValor:
            if (a_justAnim) {
                _gettingHittedInValor = false;
                actor->SetGraphVariableInt("iKratosActionType", (uint8_t)ActionType::kRage);
                actor->NotifyAnimationGraph("DoKratosAction");
                RestoreRage(-(*rageDamageAmount * 5.f), true);
            }
            if (assets->VFXeffects.valor) actor->ApplyArtObject(assets->VFXeffects.valor, 1.f, nullptr, false, false, parent->GetRHandBone());
            break;
        case RageType::kWrath:
            if (assets->VFXeffects.wrath) actor->ApplyArtObject(assets->VFXeffects.wrath, 1.f, nullptr, false, false, parent->GetRHandBone());
            return;
        case RageType::kLegacy:
            if (auto bladeOfOlympus = FindKnownRelic(RelicType::kBladeOfOlympus)) {
                if (assets->VFXeffects.legacy) actor->ApplyArtObject(assets->VFXeffects.legacy, 1.f, nullptr, false, false, parent->GetRHandBone());
                ObjectUtil::Actor::EquipItem(actor, bladeOfOlympus->GetWeapon());
                ObjectUtil::Actor::ResetEquipAnimationAfter(100, actor);
            }
            break;
        default:
            break;
        }
        ObjectUtil::Actor::SendAnimationEvent(actor, "weaponSwing");
        actor->SetGraphVariableBool("IsInRage", true);
        _isInRage = true;
        parent->isInRage = _isInRage;
    }
}
void Rager::EndRage(const bool a_fromAnnotation, const bool a_playAnim, const bool a_justAnim)
{
    auto actor = parent && parent->IsValid() ? parent->GetActor() : nullptr;
    if (actor) {
        _isWantFinishRage = true;
        switch (lastTriggeredRage)
        {
        case RageType::kFury:
            if (a_playAnim) {
                actor->NotifyAnimationGraph("DoKratosAction");
                _isWantFinishRage = false;
                if (a_justAnim) return;
            }
            if (auto mTarget = actor->GetMagicTarget(); mTarget) {
                auto aHandle = actor->GetHandle();
                mTarget->DispelEffect(SpellSpartanRage, aHandle);
                ObjectUtil::Actor::ResetEquipAnimationAfter(0, actor);
                RestoreRage(-(*rageDamageAmount * 3.f), true);
                if (_LastEquippedObjectR)
                    ObjectUtil::Actor::EquipItem(actor, _LastEquippedObjectR, true);
                if (_LastEquippedObjectL)
                    ObjectUtil::Actor::EquipItem(actor, _LastEquippedObjectL, true);
                ObjectUtil::Actor::ResetEquipAnimationAfter(100, actor);
            }
            break;
        case RageType::kValor:
            if (a_fromAnnotation) {
                ObjectUtil::Actor::SendAnimationEvent(actor, "weaponSwing");
                actor->AsActorValueOwner()->RestoreActorValue(RE::ActorValue::kHealth, (*rageBuffAmount * 10.f));
                if (_gettingHittedInValor) ObjectUtil::Actor::CastSpell(SpellStrenghtBuff, actor, actor, actor);
                _gettingHittedInValor = false;
            }
            break;
        case RageType::kWrath:
            break;
        case RageType::kLegacy:
            if (a_playAnim) {
                actor->NotifyAnimationGraph("DoKratosAction");
                _isWantFinishRage = false;
                if (a_justAnim) return;
            }
            ObjectUtil::Actor::ResetEquipAnimationAfter(0, actor);
            if (_LastEquippedObjectR)
                ObjectUtil::Actor::EquipItem(actor, _LastEquippedObjectR, true);
            else if (actor->GetEquippedObject(false))
                ObjectUtil::Actor::UnEquipItem(actor, false, false, false, false, true, true);
            if (_LastEquippedObjectL)
                ObjectUtil::Actor::EquipItem(actor, _LastEquippedObjectL, true);
            ObjectUtil::Actor::ResetEquipAnimationAfter(100, actor);
            break;

        default:
            break;
        }
        actor->SetGraphVariableBool("IsInRage", false);
        _isInRage = false;
        parent->isInRage = _isInRage;
        _isWantFinishRage = false;
        _LastEquippedObjectR = nullptr;
        _LastEquippedObjectL = nullptr;
    }
}

void Rager::Update(const float a_delta)
{
    if (IsInRage()) RestoreRage(-(*rageDamageAmount * (*g_deltaTimeRealTime)), true);
}

void Rager::HandleAction(const ActionType a_action)
{
    switch (a_action)
    {
    case ActionType::kRage:
        if (!IsInRage()) StartRage(true); else EndRage();
        break;
    case ActionType::kWeaponCharge:
        break;
    case ActionType::kSpecialIdle:
        break;
    case ActionType::kWeaponCall:
        break;

    default:
        break;
    }
}

RelicWeapon* Rager::FindKnownRelic(const RelicType a_type) const
{
    for (const auto& relicID : parent->GetKnownRelics()) {
        if (auto relic = RelicManager::GetSingleton()->GetActiveRelic(relicID); relic && relic->GetType() == a_type)
            return relic;
    }
    return nullptr;
}
