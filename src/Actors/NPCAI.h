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
        kThrowing,
        kThrown,
        kRecalling,
        kCooldown
    };

#ifdef NPC_AI_TESTS
    inline static constexpr float kMinAimDistance = 300.f;
    inline static constexpr float kMaxAimDistance = 3000.f;
    inline static constexpr float kMaxTargetDistance = 6000.f;
    inline static constexpr float kDistanceTolerance = 69.f;
    inline static constexpr float kAbortAimDistance = kMinAimDistance - kDistanceTolerance;
    inline static constexpr float kMaxHoldDistance = kMaxAimDistance + kDistanceTolerance;

    inline static constexpr float kThinkIntervalIdle = 0.10f;
    inline static constexpr float kThinkIntervalAiming = 0.05f;
    inline static constexpr float kThinkIntervalThrown = 0.05f;
    inline static constexpr float kThinkIntervalRecalling = 0.05f;
    inline static constexpr float kThinkIntervalInactive = 1.0f;
    inline static constexpr float kThinkJitter = 0.05f;

    inline static constexpr float kAimDurationMin = 1.f;
    inline static constexpr float kAimDurationMax = 3.f;
    inline static constexpr float kCooldownMin = 0.10f;
    inline static constexpr float kCooldownMax = 0.20f;
    inline static constexpr float kReaimDelay = 0.05f;
    inline static constexpr float kThrowTimeout = 2.0f;
    inline static constexpr float kThrowHoldDuration = 0.35f;
    inline static constexpr float kThrowRetryDelay = 0.5f;
    inline static constexpr float kThrowFailDelay = 3.0f;
    inline static constexpr float kAttackWaitDelay = 0.1f;
    inline static constexpr float kPowerThrowChance = 0.3f;
    inline static constexpr float kThrowAnimTimeout = 3.0f;
    inline static constexpr float kArrivalTimeout = 6.0f;
    inline static constexpr float kRecallDelayOnHit = 0.69f;
    inline static constexpr float kRecallDelayOnMiss = 0.69f;
    inline static constexpr float kRecallTimeout = 1.5f;
    inline static constexpr std::uint8_t kMaxRecallAttempts = 9u;
    inline static constexpr float kRecoverRetryDelay = 2.f;
#else
    inline static constexpr float kMinAimDistance = 300.f;
    inline static constexpr float kMaxAimDistance = 3000.f;
    inline static constexpr float kMaxTargetDistance = kMaxAimDistance;
    inline static constexpr float kDistanceTolerance = 69.f;
    inline static constexpr float kAbortAimDistance = kMinAimDistance - kDistanceTolerance;
    inline static constexpr float kMaxHoldDistance = kMaxAimDistance + kDistanceTolerance;

    inline static constexpr float kThinkIntervalIdle = 0.30f;
    inline static constexpr float kThinkIntervalAiming = 0.10f;
    inline static constexpr float kThinkIntervalThrown = 0.10f;
    inline static constexpr float kThinkIntervalRecalling = 0.20f;
    inline static constexpr float kThinkIntervalInactive = 1.0f;
    inline static constexpr float kThinkJitter = 0.1f;

    inline static constexpr float kAimDurationMin = 0.75f;
    inline static constexpr float kAimDurationMax = 1.25f;
    inline static constexpr float kCooldownMin = 0.5f;
    inline static constexpr float kCooldownMax = 1.0f;
    inline static constexpr float kReaimDelay = 0.25f;
    inline static constexpr float kThrowTimeout = 5.0f;
    inline static constexpr float kThrowHoldDuration = 0.35f;
    inline static constexpr float kThrowRetryDelay = 0.5f;
    inline static constexpr float kThrowFailDelay = 3.0f;
    inline static constexpr float kAttackWaitDelay = 0.1f;
    inline static constexpr float kPowerThrowChance = 0.3f;
    inline static constexpr float kThrowAnimTimeout = 3.0f;
    inline static constexpr float kArrivalTimeout = 6.0f;
    inline static constexpr float kRecallDelayOnHit = 0.69f;
    inline static constexpr float kRecallDelayOnMiss = 0.69f;
    inline static constexpr float kRecallTimeout = 3.0f;
    inline static constexpr std::uint8_t kMaxRecallAttempts = 9u;
    inline static constexpr float kRecoverRetryDelay = 10.f;
#endif

    explicit NPCAI(BaseActor& a_parent);
    ~NPCAI();

    void OnThrownRelicHit(ThrownWeapon& a_weapon, RE::Actor* a_victim);

    [[nodiscard]] State GetState() const noexcept { return state; }
    [[nodiscard]] const RE::ActorHandle& GetTargetHandle() const noexcept { return targetHandle; }
    [[nodiscard]] RE::Actor* GetTargetActor() const noexcept;

    void EnterAimState();
    void ExitAimState(const bool a_forced = false);
    void FaceTarget();
    void ApplyThrowAim(ThrowSnapshot& a_snapshot) const;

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
    void UpdateCombatMovement();
    void ThinkIdle();
    void ThinkAiming();
    void ThinkThrowing();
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
    void StartThrow();
    void PressThrowButton();
    void ReleaseThrowButton();
    void ClearThrowButtons();
    void OnThrown();
    void RestoreAim();
    [[nodiscard]] bool IsAimingState() const noexcept { return state == State::kAiming || state == State::kThrowing; }
    [[nodiscard]] bool IsCombatActive() const;
    [[nodiscard]] bool ComputeAim(const RE::NiPoint3& a_origin, float& a_pitch, float& a_yaw) const;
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
    bool combatMovementEnabled = false;
    bool combatMovementAttempted = false;
    bool combatMovementEventSent = false;
    bool combatMovementFailureLogged = false;
    float nextCombatMovementRetryTime = 0.f;

    RE::ActorHandle targetHandle;
    std::uint64_t trackedRelicID = 0u;

    float recallCallTime = 0.f;
    float recallDeadline = 0.f;
    float returnDeadline = 0.f;
    float throwDeadline = 0.f;
    float throwDistance = 0.f;
    float releaseTime = 0.f;
    float throwAnimDeadline = 0.f;
    bool aimRestorePending = false;
    bool powerThrow = false;
    bool throwReleased = false;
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
