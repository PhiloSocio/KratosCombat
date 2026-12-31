#pragma once

#include "ActorCapability.h"
#include "Types.h"

class ThrowableRelicWeapon;

class Thrower : public ActorCapability
{
public:
    inline static constexpr auto kType = ActorType::kThrower;

    Thrower();
    virtual ~Thrower() = default;

    void OnAttach(BaseActor* a_actor) override;

    void HandleAction(const ActionType a_action) override;

    [[nodiscard]] ActorType GetType() const override { return ActorType::kThrower; }

    void ThrowWeapon(const RotationType a_rotationType, const ThrowType a_throwType, const std::optional<ThrowSnapshot>& a_snapshot = std::nullopt);

    void Update(float a_delta) override;
    void ForgetRelic(const RelicWeapon* a_relic) override;
    [[nodiscard]] float GetImpulsePower(const float a_mass) noexcept;     //  [mN.s] (linear impulse)
    [[nodiscard]] float GetChargeMultiplier() const noexcept;
    [[nodiscard]] float GetAccuracyFactor() noexcept;

    bool IsThrowing(const ThrowType a_type = ThrowType::kAny) noexcept;
    void StartChargingThrow() noexcept;
    void StopChargingThrow() noexcept;

    ThrowableRelicWeapon* GetLastThrownRelic() const {return lastThrownRelic;}
    [[nodiscard]] const std::optional<ThrowSnapshot>& GetThrowSnapshot() const noexcept { return _throwSnapshot; }

private:
    bool _isNormalThrowing = false;
    bool _isPowerThrowing = false;
    bool _isCharging = false;
    float _chargeDuration = 0.f;
    float _chargeImpulseDuration = 0.f;
    std::optional<ThrowSnapshot> _throwSnapshot;

protected:
    ThrowableRelicWeapon* cachedRelic = nullptr;
    ThrowableRelicWeapon* lastThrownRelic = nullptr;

    float archeryLevel = 80.f;

    float explosiveStrength = 80.f;     //  [N]
    float peakStrength = 120.f;         //  [N]
};
