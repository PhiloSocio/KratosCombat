#include "Kratos.h"
#include "Weapons/RelicWeapon.h"
#include "Capabilities/Thrower.h"
#include "Capabilities/Charger.h"
#include "Capabilities/Caller.h"
#include "Capabilities/Rager.h"
#include "Capabilities/Aimer.h"
#include "settings.h"

Kratos::Kratos(RE::ActorHandle a_actorHandle, const std::uint32_t a_registeredAbilities) :
    BaseActor(a_actorHandle),
    registeredAbilities(a_registeredAbilities & kSelectableAbilityMask),
    ai(*this)
{
    ApplyAbilities();
}

void Kratos::SetRegisteredAbilities(const std::uint32_t a_abilities)
{
    const auto abilities = a_abilities & kSelectableAbilityMask;
    if (registeredAbilities == abilities) {
        RefreshAIState();
        return;
    }

    registeredAbilities = abilities;
    ApplyAbilities();
}

void Kratos::SetMayhemAbilities(const std::uint32_t a_abilities)
{
    const auto abilities = a_abilities & kSelectableAbilityMask;
    if (mayhemAbilities == abilities) {
        RefreshAIState();
        return;
    }

    mayhemAbilities = abilities;
    ApplyAbilities();
}

void Kratos::ApplyAbilities()
{
    const auto abilities = registeredAbilities | mayhemAbilities;
    const auto capabilityMask = abilities | ((abilities & kThrowerAbility) ? static_cast<std::uint32_t>(ActorType::kAimer) : 0u);
    if (!(abilities & kThrowerAbility)) {
        if (auto thrower = GetCapabilityAs<Thrower>())
            thrower->StopChargingThrow();
    }
    if (!(abilities & kCallerAbility)) {
        if (auto caller = GetCapabilityAs<Caller>())
            caller->CancelCall();
    }
    if (!(abilities & kRagerAbility) && GetCapabilityAs<Rager>() && IsInRage())
        EndRage(false, false, false);

    const auto actor = IsValid() ? GetActor() : nullptr;
    const bool aiEnabled = actor && !actor->IsPlayerRef() && Config::NPC_AI_Enabled &&
                          (abilities & kNPCCombatAbilityMask) == kNPCCombatAbilityMask;
    if (!aiEnabled)
        ai.SetEnabled(false);

    for (auto it = actorCapabilities.begin(); it != actorCapabilities.end();) {
        const auto capability = it->get();
        if (!capability || !(capabilityMask & static_cast<std::uint32_t>(capability->GetType()))) {
            if (capability)
                capability->OnDetach(this);
            it = actorCapabilities.erase(it);
        } else {
            ++it;
        }
    }

    if ((abilities & kThrowerAbility) && !GetCapability(ActorType::kThrower))
        AddCapability(std::make_unique<Thrower>());
    if ((abilities & kThrowerAbility) && !GetCapability(ActorType::kAimer))
        AddCapability(std::make_unique<Aimer>());
    if ((abilities & kCallerAbility) && !GetCapability(ActorType::kCaller))
        AddCapability(std::make_unique<Caller>());
    if ((abilities & kChargerAbility) && !GetCapability(ActorType::kCharger))
        AddCapability(std::make_unique<Charger>());
    if ((abilities & kRagerAbility) && !GetCapability(ActorType::kRager))
        AddCapability(std::make_unique<Rager>());

    RefreshAIState();
}

void Kratos::RefreshAIState()
{
    const auto actor = IsValid() ? GetActor() : nullptr;
    const auto abilities = registeredAbilities | mayhemAbilities;
    const bool aiEnabled = actor && !actor->IsPlayerRef() && Config::NPC_AI_Enabled &&
                           (abilities & kNPCCombatAbilityMask) == kNPCCombatAbilityMask;
    ai.SetEnabled(aiEnabled);
}

void Kratos::OnThrownRelicHit(ThrownWeapon& a_weapon, RE::Actor* a_victim)
{
    ai.OnThrownRelicHit(a_weapon, a_victim);
}

void Kratos::OverrideThrowAim(ThrowSnapshot& a_snapshot) const
{
    ai.ApplyThrowAim(a_snapshot);
}

void Kratos::LateUpdate()
{
    ai.FaceTarget();
}

void Kratos::Update(float a_delta)
{
    for (const auto& capabilityPtr : actorCapabilities) {
        auto capability = capabilityPtr.get();
        if (capability && capability->IsActive()) {
            capability->Update(a_delta);
        }
    }
}
