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
    [[nodiscard]] RelicWeapon* GetCallableRelic() noexcept;
    void CallWeapon(SmartRelicWeapon* a_weaponToCall = nullptr);

protected:
    float alterationLevel = 0.f;

private:
    struct CallableOption {
        enum class State : uint8_t {
            kStealing,
            kSheathed,
            kAbandoned,
            kStolen,
            kHoming,
            kIdle,
            kStucked,
            kDropped
        };
        RelicWeapon* weapon = nullptr;
        State state;
        uint16_t recency = 0u;
    };


    RelicWeapon* _weaponToCall = nullptr;
};
