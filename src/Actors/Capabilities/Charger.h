#pragma once

#include "ActorCapability.h"
#include "Types.h"

class Charger : public ActorCapability
{
public:
    inline static constexpr auto kType = ActorType::kCharger;

    Charger();
    virtual ~Charger() = default;

    void OnAttach(BaseActor* a_actor) override;
    void OnDetach(BaseActor* a_actor) override;

    void Update(float a_delta) override;
    void HandleAction(const ActionType a_action) override;

    void OnWeaponCaught(const std::uint64_t a_relicIdentity);
    void OnIdleStop();
    void OnChargeProgress();

    [[nodiscard]] ActorType GetType() const override { return ActorType::kCharger; }

    void StartWeaponCharging();
    void StopWeaponCharging();
    void ChargeWeapon(const uint8_t a_stage);

    bool IsCanCharge(const RelicType a_relic) const;

protected:
    void StartAICharge();
    void StopAICharge(const bool a_interrupt);
    [[nodiscard]] bool CanStartAICharge() const;

    float enchantingLevel = 0.f;
    float nextAIChargeTime = 0.f;
    float catchChargeTime = 0.f;
    float catchChargeDeadline = 0.f;
    float aiChargeDeadline = 0.f;
    std::uint64_t aiChargeRelicIdentity = 0u;
    std::uint64_t catchChargeRelicIdentity = 0u;
    std::array<bool, static_cast<std::size_t>(RelicType::kCount)> canCharge{};
    bool catchChargePending = false;
    bool aiCharging = false;
    bool dispatchingAICharge = false;
    bool aiChargeActionRequested = false;
};
