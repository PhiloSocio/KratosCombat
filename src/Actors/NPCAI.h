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

    explicit NPCAI(BaseActor& a_parent);
    ~NPCAI();

    void SetEnabled(const bool a_enabled);
    void OnThrownRelicHit(ThrownWeapon& a_weapon, RE::Actor* a_victim);

    [[nodiscard]] State GetState() const noexcept { return state; }
    [[nodiscard]] const RE::ActorHandle& GetTargetHandle() const noexcept { return targetHandle; }
    [[nodiscard]] RE::Actor* GetTargetActor() const noexcept;

    void EnterAimState();
    void ExitAimState(const bool a_forced = false);
    void FaceTarget();
    void ApplyThrowAim(ThrowSnapshot& a_snapshot) const;

private:
    inline static constexpr float kThinkIntervalInactive = 1.f;
    inline static constexpr float kAimRestoreTimeout = 3.f;
    inline static constexpr float kThrowAnimTimeout = 3.f;
    inline static constexpr float kDistanceTolerance = 69.f;

    [[nodiscard]] bool IsInsideAimWindow(const float a_distance) const noexcept;
    [[nodiscard]] bool CanHoldAim(const float a_distance) const noexcept;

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
    [[nodiscard]] bool HasBackupWeapon() const;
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
    [[nodiscard]] std::uint64_t FindRecallCandidate(const bool a_incomingOnly = false) const;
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
    bool enabled = false;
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
    float nextIncomingSearchTime = 0.f;
    bool aimRestorePending = false;
    bool powerThrow = false;
    bool throwPressed = false;
    bool throwReleased = false;
    bool throwTriggerAccepted = false;
    bool callIssued = false;
    bool weaponIncoming = false;
    std::uint8_t unequipAttempts = 0u;

    std::uint64_t thinkTaskID = 0u;
};
