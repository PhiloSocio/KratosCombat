#pragma once

#include "Types.h"

class BaseActor;
class RelicWeapon;
class ThrowableRelicWeapon;
class ThrownWeapon;

class NPCAI
{
public:
    enum class State : std::uint8_t {
        kIdle,
        kAiming,
        kThrown,
        kRecalling,
        kCooldown
    };

    inline static constexpr float kMinAimDistance = 3000.f;
    inline static constexpr float kMaxAimDistance = 10000.f;
    inline static constexpr float kDistanceTolerance = 369.f;
    inline static constexpr float kAbortAimDistance = kMinAimDistance - kDistanceTolerance;
    inline static constexpr float kMaxHoldDistance = kMaxAimDistance + kDistanceTolerance;

    inline static constexpr float kThinkIntervalIdle = 0.30f;
    inline static constexpr float kThinkIntervalAiming = 0.10f;
    inline static constexpr float kThinkIntervalThrown = 0.10f;
    inline static constexpr float kThinkIntervalRecalling = 0.20f;
    inline static constexpr float kThinkJitter = 0.1f;

    inline static constexpr float kAimDurationMin = 1.0f;
    inline static constexpr float kAimDurationMax = 2.0f;
    inline static constexpr float kCooldownMin = 2.0f;
    inline static constexpr float kCooldownMax = 4.0f;
    inline static constexpr float kReaimDelay = 0.5f;
    inline static constexpr float kThrowTimeout = 5.0f;
    inline static constexpr float kThrowSpeedFloor = 800.f;
    inline static constexpr float kRecallDelayOnHit = 0.3f;
    inline static constexpr float kRecallDelayOnMiss = 0.6f;
    inline static constexpr float kRecallTimeout = 3.0f;
    inline static constexpr std::uint8_t kMaxRecallAttempts = 3u;
    inline static constexpr float kRecoverRetryDelay = 10.f;

    explicit NPCAI(BaseActor& a_parent);
    ~NPCAI();

    void OnThrownRelicHit(ThrownWeapon& a_weapon, RE::Actor* a_victim);

    [[nodiscard]] State GetState() const noexcept { return state; }
    [[nodiscard]] const RE::ActorHandle& GetTargetHandle() const noexcept { return targetHandle; }
    [[nodiscard]] RE::Actor* GetTargetActor() const noexcept;

    void EnterAimState();
    void ExitAimState();

private:
    [[nodiscard]] static constexpr bool IsInsideAimWindow(const float a_distance) noexcept
    {
        return a_distance >= kMinAimDistance && a_distance <= kMaxAimDistance;
    }
    [[nodiscard]] static constexpr bool CanHoldAim(const float a_distance) noexcept
    {
        return a_distance >= kAbortAimDistance && a_distance <= kMaxHoldDistance;
    }

    void Think();
    void ThinkIdle();
    void ThinkAiming();
    void ThinkThrown();
    void ThinkRecalling();
    [[nodiscard]] float GetThinkInterval() const noexcept;

    [[nodiscard]] bool AcquireTarget(float& a_distance);
    [[nodiscard]] bool ValidateCachedTarget(const bool a_useHoldWindow, float& a_distance) const;

    [[nodiscard]] RelicWeapon* GetEquippedThrowableRelic() const;
    [[nodiscard]] ThrowableRelicWeapon* GetTrackedRelic() const;
    [[nodiscard]] bool IsTrackedRelicInHand() const;
    [[nodiscard]] bool IsTrackedRelicInFlight() const;

    void BeginAim();
    void ReleaseAim();
    void AbortAim(const bool a_startCooldown);
    void BeginRecall(const float a_delay);
    void IssueRecall();
    void TryRecoverWeapon();
    void GiveUpOnRelic();
    void StartCooldown();
    void EndCooldown();
    void Reset();

    void ScheduleThink(const float a_delay);
    void CancelTasks();

    BaseActor& parent;
    State state = State::kIdle;
    bool isNPC = false;

    RE::ActorHandle targetHandle;
    std::uint64_t trackedRelicID = 0u;

    float recallCallTime = 0.f;
    float recallDeadline = 0.f;
    float returnDeadline = 0.f;
    float throwDeadline = 0.f;
    float throwDistance = 0.f;
    float nextAimTime = 0.f;
    float nextRecoverTime = 0.f;
    bool recallIssued = false;
    bool returnTimed = false;
    std::uint8_t recallAttempts = 0u;

    std::uint64_t thinkTaskID = 0u;
    std::uint64_t releaseTaskID = 0u;
    std::uint64_t recallTaskID = 0u;
    std::uint64_t cooldownTaskID = 0u;
};
