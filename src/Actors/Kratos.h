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
    void DoAction(const ActionType a_action) override;
    void OnThrownRelicHit(ThrownWeapon& a_weapon, RE::Actor* a_victim) override;

    [[nodiscard]] NPCAI& GetAI() noexcept { return ai; }

protected:
    NPCAI ai;
};
