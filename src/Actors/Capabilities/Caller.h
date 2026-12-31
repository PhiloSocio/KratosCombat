#pragma once

#include "ActorCapability.h"
#include "Types.h"

class BaseActor;
class RelicWeapon;
class SmartRelicWeapon;

class Caller : public ActorCapability
{
public:
    inline static constexpr auto kType = ActorType::kCaller;

    Caller();
    virtual ~Caller() = default;

    void OnAttach(BaseActor* a_actor) override;

    void HandleAction(const ActionType a_action) override;

    [[nodiscard]] ActorType GetType() const override { return ActorType::kCaller; }

    [[nodiscard]] RelicWeapon* FindCallableRelic() const noexcept;
    [[nodiscard]] std::vector<RelicWeapon*> FindCallableRelics(const bool a_stolenOnly, const float a_radius, const bool a_includeSkillBlocked = false, const bool a_inventoryRestricted = false, const bool a_incomingOnly = false, const bool a_excludeIncomingHostile = false) const noexcept;
    [[nodiscard]] RelicWeapon* GetCallableRelic() noexcept;
    void CallWeapon(SmartRelicWeapon* a_weaponToCall = nullptr);
    void RequestRelic(const std::uint64_t a_relicIdentity) noexcept { _requestedRelic = a_relicIdentity; }
    void CancelCall() noexcept { _requestedRelic = 0u; _weaponToCall = nullptr; }
    void ForgetRelic(const RelicWeapon* a_relic) override { if (_weaponToCall == a_relic) _weaponToCall = nullptr; }

protected:
    float alterationLevel = 0.f;

private:
    struct CallableOption {
        enum class State : uint8_t {
            kStealing,
            kSheathed,
            kAbandoned,
            kHoming,
            kIdle,
            kStucked,
            kDropped,
            kStolen,
            kNearHostile,
            kArrivingHostile
        };
        RelicWeapon* weapon = nullptr;
        State state;
        uint16_t recency = 0u;
    };


    [[nodiscard]] bool IsStowedForNPC(RelicWeapon* a_relic) const;

    RelicWeapon* _weaponToCall = nullptr;
    std::uint64_t _requestedRelic = 0u;
    mutable std::vector<std::pair<RE::FormID, float>> attemptedIncomingProjectiles;
};
