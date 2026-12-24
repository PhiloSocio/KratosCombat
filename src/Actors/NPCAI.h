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
        kPositioning,
        kAiming,
        kThrowing,
        kThrown,
        kSearching,
        kCalling,
        kCatching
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
    inline static constexpr float kThinkIntervalCalling = 0.05f;
    inline static constexpr float kThinkIntervalInactive = 1.0f;
    inline static constexpr float kThinkJitter = 0.05f;

    inline static constexpr float kAimDurationMin = 1.f;
    inline static constexpr float kAimDurationMax = 3.f;
    inline static constexpr float kReaimDelay = 0.1f;
    inline static constexpr float kAimRestoreTimeout = 3.0f;
    inline static constexpr float kThrowTimeout = 2.0f;
    inline static constexpr float kThrowHoldDuration = 0.35f;
    inline static constexpr float kThrowRetryDelay = 0.5f;
    inline static constexpr float kThrowFailDelay = 3.0f;
    inline static constexpr float kThrowAnimTimeout = 3.0f;
    inline static constexpr float kAttackWaitTimeout = 1.5f;
    inline static constexpr float kPowerThrowChance = 0.3f;
    inline static constexpr float kAlternativeDelay = 1.0f;
    inline static constexpr float kUnequipDelay = 0.3f;
    inline static constexpr float kRecallDelayOnHit = 0.69f;
    inline static constexpr float kRecallDelayOnMiss = 0.69f;
    inline static constexpr float kCallResponseTimeout = 2.0f;
    inline static constexpr float kArrivalTimeout = 10.0f;
    inline static constexpr float kCatchGrace = 1.0f;
    inline static constexpr float kCatchSettle = 1.0f;
    inline static constexpr std::uint8_t kMaxRecallAttempts = 3u;
    inline static constexpr std::uint8_t kMaxUnequipAttempts = 3u;
    inline static constexpr float kRelicBlockDuration = 20.f;
    inline static constexpr float kSearchDelay = 0.8f;
    inline static constexpr float kSearchInterval = 2.f;
    inline static constexpr float kSweepInterval = 8.f;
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
    inline static constexpr float kThinkIntervalCalling = 0.10f;
    inline static constexpr float kThinkIntervalInactive = 1.0f;
    inline static constexpr float kThinkJitter = 0.1f;

    inline static constexpr float kAimDurationMin = 0.75f;
    inline static constexpr float kAimDurationMax = 1.25f;
    inline static constexpr float kReaimDelay = 0.5f;
    inline static constexpr float kAimRestoreTimeout = 3.0f;
    inline static constexpr float kThrowTimeout = 5.0f;
    inline static constexpr float kThrowHoldDuration = 0.35f;
    inline static constexpr float kThrowRetryDelay = 0.5f;
    inline static constexpr float kThrowFailDelay = 3.0f;
    inline static constexpr float kThrowAnimTimeout = 3.0f;
    inline static constexpr float kAttackWaitTimeout = 1.5f;
    inline static constexpr float kPowerThrowChance = 0.3f;
    inline static constexpr float kAlternativeDelay = 1.0f;
    inline static constexpr float kUnequipDelay = 0.3f;
    inline static constexpr float kRecallDelayOnHit = 0.69f;
    inline static constexpr float kRecallDelayOnMiss = 0.69f;
    inline static constexpr float kCallResponseTimeout = 2.0f;
    inline static constexpr float kArrivalTimeout = 10.0f;
    inline static constexpr float kCatchGrace = 1.0f;
    inline static constexpr float kCatchSettle = 1.0f;
    inline static constexpr std::uint8_t kMaxRecallAttempts = 3u;
    inline static constexpr std::uint8_t kMaxUnequipAttempts = 3u;
    inline static constexpr float kRelicBlockDuration = 30.f;
    inline static constexpr float kSearchDelay = 0.8f;
    inline static constexpr float kSearchInterval = 5.f;
    inline static constexpr float kSweepInterval = 12.f;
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

    struct CallRecord {
        std::uint64_t relicIdentity = 0u;
        float blockedUntil = 0.f;
        std::uint8_t failures = 0u;
    };

    void Think();
    void ChangeState(const State a_state);
    void ExitState(const State a_previous, const State a_next);
    void EnterState(const State a_state);
    void UpdateCombatMovement();
    void ThinkIdle();
    void ThinkPositioning();
    void ThinkAiming();
    void ThinkThrowing();
    void ThinkThrown();
    void ThinkSearching();
    void ThinkCalling();
    void ThinkCatching();
    [[nodiscard]] float GetThinkInterval() const noexcept;

    [[nodiscard]] bool AcquireTarget(float& a_distance);
    [[nodiscard]] bool ValidateCachedTarget(const bool a_useHoldWindow, float& a_distance) const;

    [[nodiscard]] RelicWeapon* GetEquippedThrowableRelic() const;
    [[nodiscard]] ThrowableRelicWeapon* GetTrackedRelic() const;
    [[nodiscard]] bool IsTrackedRelicInHand() const;
    [[nodiscard]] bool IsTrackedRelicInFlight() const;

    void PressThrowButton();
    void ReleaseThrowButton();
    void ClearThrowButtons();
    void ResetGraphResidue();
    void RestoreAim();
    [[nodiscard]] bool IsAimingState() const noexcept { return state == State::kAiming || state == State::kThrowing; }
    [[nodiscard]] bool IsCombatActive() const;
    [[nodiscard]] bool ComputeAim(const RE::NiPoint3& a_origin, float& a_pitch, float& a_yaw) const;
    void SweepRelics();
    [[nodiscard]] std::uint64_t FindRecallCandidate() const;
    void StartCall(const std::uint64_t a_relicIdentity);
    void UnequipHeldRelic();
    void IssueCall();
    void FailCall();
    void ReleaseCallButton();
    void RegisterCallFailure(const std::uint64_t a_relicIdentity);
    void ForgetCallFailures(const std::uint64_t a_relicIdentity);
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
    std::vector<CallRecord> callRecords;

    float stateTime = 0.f;
    float stateDeadline = 0.f;
    float releaseTime = 0.f;
    float recallTime = 0.f;
    float callTime = 0.f;
    float responseDeadline = 0.f;
    float arrivalDeadline = 0.f;
    float catchDeadline = 0.f;
    float aimRestoreDeadline = 0.f;
    float nextAimTime = 0.f;
    float nextSearchTime = 0.f;
    bool aimRestorePending = false;
    bool powerThrow = false;
    bool throwPressed = false;
    bool throwReleased = false;
    bool graphResetSent = false;
    bool callIssued = false;
    bool weaponIncoming = false;
    std::uint8_t unequipAttempts = 0u;

    std::uint64_t thinkTaskID = 0u;
};
