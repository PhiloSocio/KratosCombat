#pragma once

#include "BaseActor.h"
#include "NPCAI.h"

class ThrownWeapon;

class Kratos : public BaseActor
{
public:
    inline static constexpr std::uint32_t kThrowerAbility = static_cast<std::uint32_t>(ActorType::kThrower);
    inline static constexpr std::uint32_t kCallerAbility = static_cast<std::uint32_t>(ActorType::kCaller);
    inline static constexpr std::uint32_t kChargerAbility = static_cast<std::uint32_t>(ActorType::kCharger);
    inline static constexpr std::uint32_t kRagerAbility = static_cast<std::uint32_t>(ActorType::kRager);
    inline static constexpr std::uint32_t kSelectableAbilityMask = kThrowerAbility | kCallerAbility | kChargerAbility | kRagerAbility;
    inline static constexpr std::uint32_t kPlayerAbilityMask = kSelectableAbilityMask;
    inline static constexpr std::uint32_t kNPCCombatAbilityMask = kThrowerAbility | kCallerAbility;

    explicit Kratos(RE::ActorHandle a_actorHandle, const std::uint32_t a_registeredAbilities = kPlayerAbilityMask);
    ~Kratos() override = default;

    void Update(float a_delta) override;
    void OnThrownRelicHit(ThrownWeapon& a_weapon, RE::Actor* a_victim) override;
    void OverrideThrowAim(ThrowSnapshot& a_snapshot) const override;
    void LateUpdate() override;

    void SetRegisteredAbilities(const std::uint32_t a_abilities);
    void SetMayhemAbilities(const std::uint32_t a_abilities);
    void RefreshAIState();
    [[nodiscard]] std::uint32_t GetRegisteredAbilities() const noexcept { return registeredAbilities; }
    [[nodiscard]] std::uint32_t GetMayhemAbilities() const noexcept { return mayhemAbilities; }

protected:
    void ApplyAbilities();

    std::uint32_t registeredAbilities = 0u;
    std::uint32_t mayhemAbilities = 0u;
    NPCAI ai;
};
