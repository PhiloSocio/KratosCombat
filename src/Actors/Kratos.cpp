#include "Kratos.h"
#include "Weapons/RelicWeapon.h"
#include "Capabilities/Thrower.h"
#include "Capabilities/Charger.h"
#include "Capabilities/Caller.h"
#include "Capabilities/Rager.h"
#include "Capabilities/Aimer.h"

Kratos::Kratos(RE::ActorHandle a_actorHandle) :
    BaseActor(a_actorHandle),
    ai(*this)
{
    AddCapability(std::make_unique<Thrower>());
    AddCapability(std::make_unique<Charger>());
    AddCapability(std::make_unique<Caller>());
    AddCapability(std::make_unique<Rager>());
    AddCapability(std::make_unique<Aimer>());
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
