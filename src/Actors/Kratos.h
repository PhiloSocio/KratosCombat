#pragma once

#include "BaseActor.h"
#include "NPCAI.h"

class ThrownWeapon;

class Kratos : public BaseActor
{
public:
    explicit Kratos(RE::ActorHandle a_actorHandle);
    ~Kratos() override = default;

    void Update(float a_delta) override;
    void OnThrownRelicHit(ThrownWeapon& a_weapon, RE::Actor* a_victim) override;
    void OverrideThrowAim(ThrowSnapshot& a_snapshot) const override;
    void LateUpdate() override;

    [[nodiscard]] NPCAI& GetAI() noexcept { return ai; }

protected:
    NPCAI ai;
};
