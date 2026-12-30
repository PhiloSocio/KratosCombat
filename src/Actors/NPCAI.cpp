#include "NPCAI.h"
#include "BaseActor.h"
#include "Capabilities/Aimer.h"
#include "Capabilities/Caller.h"
#include "Capabilities/Thrower.h"
#include "NPCAIManager.h"
#include "RelicManager.h"
#include "Weapons/SmartRelicWeapon.h"
#include "Weapons/ThrowableRelicWeapon.h"
#include "Weapons/ThrownSmartWeapon.h"
#include "util.h"
#include "settings.h"

#define NPCAI_LOG(...) do { if (Config::NPCMayhemMode) spdlog::debug(__VA_ARGS__); } while (false)

namespace
{
    [[nodiscard]] float GetTime() noexcept
    {
        return AsyncUtil::GameTime::GetEngineTime();
    }

    [[nodiscard]] bool HasLineOfSight(RE::Actor* a_actor, RE::Actor* a_target) noexcept
    {
        if (!a_actor || !a_target || a_target->IsDead())
            return false;
        bool losState = false;
        return a_actor->HasLineOfSight(a_target, losState);
    }

    [[nodiscard]] float RandomRange(const float a_min, const float a_max) noexcept
    {
        return MathUtil::Algebra::GenerateRandomFloat(a_min, a_max);
    }

    [[nodiscard]] constexpr const char* GetStateName(const NPCAI::State a_state) noexcept
    {
        switch (a_state) {
        case NPCAI::State::kIdle:           return "idle";
        case NPCAI::State::kPositioning:    return "positioning";
        case NPCAI::State::kAiming:         return "aiming";
        case NPCAI::State::kThrowing:       return "throwing";
        case NPCAI::State::kThrown:         return "thrown";
        case NPCAI::State::kSearching:      return "searching";
        case NPCAI::State::kCalling:        return "calling";
        case NPCAI::State::kCatching:       return "catching";
        default:                            return "unknown";
        }
    }

    [[nodiscard]] float GetMinAimDistance() noexcept
    {
        return Config::NPCMayhemMode ? 300.f : Config::NPCMinAimDistance;
    }

    [[nodiscard]] float GetMaxAimDistance() noexcept
    {
        return Config::NPCMayhemMode ? 3000.f : Config::NPCMaxAimDistance;
    }

    [[nodiscard]] float GetMaxTargetDistance() noexcept
    {
        return Config::NPCMayhemMode ? 6000.f : Config::NPCMaxTargetDistance;
    }

    [[nodiscard]] float GetIdleThinkInterval() noexcept
    {
        return Config::NPCMayhemMode ? 0.10f : Config::NPCThinkIntervalIdle;
    }

    [[nodiscard]] float GetAimingThinkInterval() noexcept
    {
        return Config::NPCMayhemMode ? 0.05f : Config::NPCThinkIntervalAiming;
    }

    [[nodiscard]] float GetThrownThinkInterval() noexcept
    {
        return Config::NPCMayhemMode ? 0.05f : Config::NPCThinkIntervalThrown;
    }

    [[nodiscard]] float GetCallingThinkInterval() noexcept
    {
        return Config::NPCMayhemMode ? 0.05f : Config::NPCThinkIntervalCalling;
    }

    [[nodiscard]] float GetThinkJitter() noexcept
    {
        return Config::NPCMayhemMode ? 0.05f : Config::NPCThinkJitter;
    }

    [[nodiscard]] float GetAimDurationMin() noexcept
    {
        return Config::NPCMayhemMode ? 1.f : Config::NPCAimDurationMin;
    }

    [[nodiscard]] float GetAimDurationMax() noexcept
    {
        return Config::NPCMayhemMode ? 3.f : Config::NPCAimDurationMax;
    }

    [[nodiscard]] float GetReaimDelay() noexcept
    {
        return Config::NPCMayhemMode ? 0.1f : Config::NPCReaimDelay;
    }

    [[nodiscard]] float GetThrowTimeout() noexcept
    {
        return Config::NPCMayhemMode ? 2.f : Config::NPCThrowTimeout;
    }

    [[nodiscard]] float GetRelicBlockDuration() noexcept
    {
        return Config::NPCMayhemMode ? 20.f : Config::NPCRelicBlockDuration;
    }

    [[nodiscard]] float GetSearchInterval(const bool a_inCombat) noexcept
    {
        return a_inCombat ? Config::NPCSearchInterval : Config::NPCSweepInterval;
    }
}

void NPCAI::EnterAimState()
{
    parent.SetWantAim(true);
    parent.AimStart();
}

void NPCAI::ExitAimState(const bool a_forced)
{
    parent.SetWantAim(false);
    parent.AimStop(false, a_forced);
    aimRestorePending = false;
}

NPCAI::NPCAI(BaseActor& a_parent) :
    parent(a_parent)
{
    if (parent.IsValid() && parent.GetActor() && !parent.GetActor()->IsPlayerRef()) {
        isNPC = true;
        NPCAI_LOG("[NPCAI] {} ({:08X}) controller created", parent.GetActor()->GetName(), parent.GetActor()->formID);
    }
}

NPCAI::~NPCAI()
{
    CancelTasks();
}

void NPCAI::SetEnabled(const bool a_enabled)
{
    if (enabled == a_enabled)
        return;

    enabled = a_enabled;
    if (enabled) {
        ScheduleThink(RandomRange(0.05f, GetIdleThinkInterval()));
        NPCAI_LOG("[NPCAI] {} controller enabled", parent.IsValid() && parent.GetActor() ? parent.GetActor()->GetName() : "NPC");
    } else {
        if (combatMovementAttempted) {
            if (const auto actor = parent.IsValid() ? parent.GetActor() : nullptr) {
                actor->SetGraphVariableBool("CPR_EnableAdvanceRadius", false);
                actor->SetGraphVariableBool("CPR_EnableBackoff", false);
                actor->SetGraphVariableBool("CPR_EnableCircling", false);
                actor->SetGraphVariableBool("CPR_EnableFallback", false);
                if (const auto eventSource = ObjectUtil::Actor::GetAnimationEventSource(actor)) {
                    RE::BSAnimationGraphEvent event("CPR", actor, "DisableAll");
                    eventSource->SendEvent(&event);
                }
            }
            combatMovementEnabled = false;
            combatMovementAttempted = false;
            combatMovementEventSent = false;
            combatMovementFailureLogged = false;
            nextCombatMovementRetryTime = 0.f;
        }
        Reset();
        NPCAI_LOG("[NPCAI] {} controller disabled", parent.IsValid() && parent.GetActor() ? parent.GetActor()->GetName() : "NPC");
    }
}

[[nodiscard]] bool NPCAI::IsInsideAimWindow(const float a_distance) const noexcept
{
    return a_distance >= GetMinAimDistance() && a_distance <= GetMaxAimDistance();
}

[[nodiscard]] bool NPCAI::CanHoldAim(const float a_distance) const noexcept
{
    return a_distance >= GetMinAimDistance() - kDistanceTolerance && a_distance <= GetMaxAimDistance() + kDistanceTolerance;
}

void NPCAI::OnThrownRelicHit(ThrownWeapon& a_weapon, RE::Actor* a_victim)
{
    if (!enabled || trackedRelicID == 0u || a_weapon.weapon.relicIdentity != trackedRelicID)
        return;

    if (state == State::kThrowing && !IsTrackedRelicInHand())
        ChangeState(State::kThrown);
    if (state != State::kThrown || recallTime != 0.f)
        return;

    NPCAI_LOG("[NPCAI] {} hit {}", parent.GetActor()->GetName(), a_victim ? a_victim->GetName() : "the world");
    recallTime = GetTime() + (a_victim ? Config::NPCRecallDelayOnHit : Config::NPCRecallDelayOnMiss);
}

[[nodiscard]] RE::Actor* NPCAI::GetTargetActor() const noexcept
{
    return targetHandle ? targetHandle.get().get() : nullptr;
}

[[nodiscard]] bool NPCAI::IsCombatActive() const
{
    if (Config::NPCMayhemMode) {
        const auto player = RE::PlayerCharacter::GetSingleton();
        return player && player->IsInCombat();
    }
    const auto actor = parent.GetActor();
    return actor && actor->IsInCombat();
}

[[nodiscard]] bool NPCAI::ComputeAim(const RE::NiPoint3& a_origin, float& a_pitch, float& a_yaw) const
{
    const auto target = GetTargetActor();
    if (!target)
        return false;

    auto targetPosition = target->GetPosition();
    targetPosition.z += (target->GetBoundMax().z - target->GetBoundMin().z) * 0.96f;
    const auto rotation = MathUtil::Algebra::VectorToPitchYaw(targetPosition - a_origin);
    a_pitch = rotation.x;
    a_yaw = rotation.z;
    return true;
}

void NPCAI::FaceTarget()
{
    if (!enabled || !isNPC || !IsAimingState() || !parent.IsValid())
        return;

    const auto actor = parent.GetActor();
    if (!actor || actor->IsDead())
        return;

    auto origin = actor->GetPosition();
    if (const auto handBone = parent.GetRHandBone())
        origin = handBone->world.translate;

    float pitch = 0.f;
    float yaw = 0.f;
    if (!ComputeAim(origin, pitch, yaw))
        return;

    if (state == State::kThrowing) {
        actor->data.angle.x = pitch;
        actor->data.angle.z = yaw;
    }

    if (auto aimer = parent.GetCapabilityAs<Aimer>())
        aimer->AimAt(GetTargetActor());
}

void NPCAI::ApplyThrowAim(ThrowSnapshot& a_snapshot) const
{
    if (!enabled || !isNPC || !IsAimingState())
        return;

    float pitch = 0.f;
    float yaw = 0.f;
    if (ComputeAim(a_snapshot.handPosition, pitch, yaw)) {
        a_snapshot.aimAngle = pitch;
        a_snapshot.aimHeading = yaw;
    }
}

void NPCAI::Think()
{
    thinkTaskID = 0u;
    if (!enabled)
        return;

    if (parent.IsValid() && parent.GetActor())
        UpdateCombatMovement();

    if (!parent.IsValid() || !parent.GetActor() || parent.GetActor()->IsDead()) {
        Reset();
        ScheduleThink(kThinkIntervalInactive);
        return;
    }

    parent.SyncRelicGraphState();
    if (aimRestorePending && !IsAimingState())
        RestoreAim();
    SweepRelics();

    switch (state) {
    case State::kIdle:          ThinkIdle();         break;
    case State::kPositioning:   ThinkPositioning();  break;
    case State::kAiming:        ThinkAiming();       break;
    case State::kThrowing:      ThinkThrowing();     break;
    case State::kThrown:        ThinkThrown();       break;
    case State::kSearching:     ThinkSearching();    break;
    case State::kCalling:       ThinkCalling();      break;
    case State::kCatching:      ThinkCatching();     break;
    }

    const auto jitter = GetThinkJitter();
    ScheduleThink(GetThinkInterval() + RandomRange(std::min(0.05f, jitter), jitter));
}

void NPCAI::ChangeState(const State a_state)
{
    if (a_state == state)
        return;

    const auto previous = state;
    if (parent.IsValid() && parent.GetActor())
        NPCAI_LOG("[NPCAI] {} {} -> {}", parent.GetActor()->GetName(), GetStateName(previous), GetStateName(a_state));

    ExitState(previous, a_state);
    state = a_state;
    stateTime = GetTime();
    EnterState(a_state);
}

void NPCAI::ExitState(const State a_previous, const State a_next)
{
    const bool wasAiming = a_previous == State::kAiming || a_previous == State::kThrowing;
    const bool staysAiming = a_next == State::kAiming || a_next == State::kThrowing;
    if (wasAiming && !staysAiming && parent.IsValid()) {
        ClearThrowButtons();
        if (a_next == State::kThrown) {
            parent.SetWantAim(false);
            aimRestorePending = true;
            aimRestoreDeadline = GetTime() + kAimRestoreTimeout;
        } else {
            ExitAimState(a_previous == State::kThrowing);
        }
    }

    if (a_previous == State::kCalling)
        ReleaseCallButton();
}

void NPCAI::EnterState(const State a_state)
{
    const auto now = GetTime();
    switch (a_state) {
    case State::kIdle:
        trackedRelicID = 0u;
        break;

    case State::kAiming:
        stateDeadline = now + RandomRange(GetAimDurationMin(), GetAimDurationMax());
        ResetGraphResidue();
        EnterAimState();
        FaceTarget();
        break;

    case State::kThrowing:
        powerThrow = RandomRange(0.f, 1.f) < Config::NPCPowerThrowChance;
        throwPressed = false;
        throwReleased = false;
        throwTriggerAccepted = false;
        stateDeadline = now + Config::NPCAttackWaitTimeout + kThrowAnimTimeout;
        FaceTarget();
        break;

    case State::kThrown: {
        float distance = 0.f;
        (void)ValidateCachedTarget(true, distance);
        const auto relic = GetTrackedRelic();
        const auto runtime = relic ? relic->GetLastThrownWeapon() : nullptr;
        const auto projectileBase = runtime ? runtime->ThrowableWeaponDummyProjectile : nullptr;
        const float speed = projectileBase ? std::max(projectileBase->data.speed, 1.f) : 1.f;
        stateDeadline = now + GetThrowTimeout() + (projectileBase ? distance / speed : 0.f);
        recallTime = 0.f;
        break;
    }

    case State::kSearching:
        stateDeadline = now + Config::NPCSearchDelay;
        break;

    case State::kCalling:
        callIssued = false;
        weaponIncoming = false;
        unequipAttempts = 0u;
        callTime = now;
        catchDeadline = 0.f;
        break;

    case State::kCatching:
        stateDeadline = now + Config::NPCCatchSettle;
        break;

    default:
        break;
    }
}

[[nodiscard]] float NPCAI::GetThinkInterval() const noexcept
{
    switch (state) {
    case State::kAiming:
    case State::kThrowing:      return GetAimingThinkInterval();
    case State::kThrown:        return GetThrownThinkInterval();
    case State::kCalling:       return GetCallingThinkInterval();
    case State::kIdle:
    case State::kPositioning:
    case State::kSearching:
    case State::kCatching:
    default:                    return GetIdleThinkInterval();
    }
}

void NPCAI::UpdateCombatMovement()
{
    const auto actor = parent.GetActor();
    if (!actor)
        return;

    const auto eventSource = ObjectUtil::Actor::GetAnimationEventSource(actor);
    const auto player = Config::NPCMayhemMode ? RE::PlayerCharacter::GetSingleton() : nullptr;
    const bool canMaintainThrowingDistance = GetEquippedThrowableRelic()
        || (parent.GetCapabilityAs<Thrower>() && trackedRelicID != 0u && (state == State::kThrown || state == State::kCalling || state == State::kCatching));
    const bool shouldEnable = canMaintainThrowingDistance && (actor->IsInCombat() || (player && player->IsInCombat())) && !actor->IsDead();
    if (!shouldEnable) {
        if (combatMovementAttempted) {
            actor->SetGraphVariableBool("CPR_EnableAdvanceRadius", false);
            actor->SetGraphVariableBool("CPR_EnableBackoff", false);
            actor->SetGraphVariableBool("CPR_EnableCircling", false);
            actor->SetGraphVariableBool("CPR_EnableFallback", false);
            if (eventSource) {
                RE::BSAnimationGraphEvent event("CPR", actor, "DisableAll");
                eventSource->SendEvent(&event);
            }
            combatMovementEnabled = false;
            combatMovementAttempted = false;
            combatMovementEventSent = false;
            combatMovementFailureLogged = false;
            nextCombatMovementRetryTime = 0.f;
        }
        return;
    }

    const auto now = GetTime();
    if (now < nextCombatMovementRetryTime)
        return;

    combatMovementAttempted = true;

    const float holdBack = parent.GetRightHandRelic() ? 0.f : 200.f;
    bool advanceValues = true;
    advanceValues &= actor->SetGraphVariableFloat("CPR_InnerRadiusMin", 300.f + holdBack);
    advanceValues &= actor->SetGraphVariableFloat("CPR_InnerRadiusMid", 400.f + holdBack);
    advanceValues &= actor->SetGraphVariableFloat("CPR_InnerRadiusMax", 500.f + holdBack);
    advanceValues &= actor->SetGraphVariableFloat("CPR_OuterRadiusMin", 700.f);
    advanceValues &= actor->SetGraphVariableFloat("CPR_OuterRadiusMid", 800.f);
    advanceValues &= actor->SetGraphVariableFloat("CPR_OuterRadiusMax", 900.f);
    const bool advanceEnabled = actor->SetGraphVariableBool("CPR_EnableAdvanceRadius", advanceValues) && advanceValues;

    bool backoffValues = true;
    backoffValues &= actor->SetGraphVariableFloat("CPR_BackoffMinDistMult", 1.15f);
    backoffValues &= actor->SetGraphVariableFloat("CPR_BackoffChance", 1.f);
    const bool backoffEnabled = actor->SetGraphVariableBool("CPR_EnableBackoff", backoffValues) && backoffValues;

    actor->SetGraphVariableBool("CPR_EnableCircling", false);
    actor->SetGraphVariableBool("CPR_EnableFallback", false);

    const bool wasEnabled = combatMovementEnabled;
    if (eventSource && advanceEnabled && backoffEnabled && !combatMovementEventSent) {
        RE::BSAnimationGraphEvent event1("CPR", actor, "EnableAdvance|300|400|500|700|800|900");
        RE::BSAnimationGraphEvent event2("CPR", actor, "EnableBackoff|1.15|1.0");
        eventSource->SendEvent(&event1);
        eventSource->SendEvent(&event2);
        combatMovementEventSent = true;
    }

    combatMovementEnabled = advanceEnabled && backoffEnabled;
    if (combatMovementEnabled) {
        nextCombatMovementRetryTime = now + 1.f;
        combatMovementFailureLogged = false;
        if (!wasEnabled)
            NPCAI_LOG("[NPCAI] {} CPR ranged profile applied", actor->GetName());
        return;
    }

    nextCombatMovementRetryTime = now + 2.f;
    if (!combatMovementFailureLogged)
        NPCAI_LOG("[NPCAI] {} could not apply CPR profile (advance {}, backoff {}, event source {}); retrying", actor->GetName(), advanceEnabled, backoffEnabled, eventSource != nullptr);
    combatMovementFailureLogged = true;
}

void NPCAI::ThinkIdle()
{
    if (!Config::NPCMayhemMode && parent.IsInRage())
        return;

    if (!GetEquippedThrowableRelic() || !IsCombatActive()) {
        targetHandle.reset();
        return;
    }

    ChangeState(State::kPositioning);
}

void NPCAI::ThinkPositioning()
{
    if (!GetEquippedThrowableRelic() || !IsCombatActive()
        || (!Config::NPCMayhemMode && parent.IsInRage())
        ) {
        targetHandle.reset();
        ChangeState(State::kIdle);
        return;
    }

    if (!parent.GetActor()->AsActorState()->IsWeaponDrawn())
        return;

    float distance = 0.f;
    if (!ValidateCachedTarget(false, distance)) {
        targetHandle.reset();
        if (!AcquireTarget(distance))
            return;
    }

    if (IsInsideAimWindow(distance) && GetTime() >= nextAimTime) {
        trackedRelicID = GetEquippedThrowableRelic()->relicIdentity;
        ChangeState(State::kAiming);
    }
}

void NPCAI::ThinkAiming()
{
    float distance = 0.f;
    const auto relic = GetTrackedRelic();
    if (!IsTrackedRelicInHand() || !relic || (!relic->IsCountless() && !HasBackupWeapon()) || !IsCombatActive()
        || (!Config::NPCMayhemMode && parent.IsInRage())
        || !ValidateCachedTarget(true, distance)) {
        nextAimTime = GetTime() + GetReaimDelay();
        ChangeState(State::kPositioning);
        return;
    }

    if (GetTime() >= stateDeadline)
        ChangeState(State::kThrowing);
}

void NPCAI::ThinkThrowing()
{
    if (!IsTrackedRelicInHand() && IsTrackedRelicInFlight()) {
        ChangeState(State::kThrown);
        return;
    }

    const auto relic = GetTrackedRelic();
    if (!relic || (!relic->IsCountless() && !HasBackupWeapon())) {
        nextAimTime = GetTime() + GetReaimDelay();
        ChangeState(State::kPositioning);
        return;
    }

    const auto actor = parent.GetActor();
    const auto target = GetTargetActor();
    const auto now = GetTime();
    if (!target || target->IsDead()) {
        nextAimTime = now + GetReaimDelay();
        ChangeState(State::kPositioning);
        return;
    }

    const auto thrower = parent.GetCapabilityAs<Thrower>();
    const bool isThrowing = thrower && thrower->IsThrowing();

    if (now >= stateDeadline) {
        if (Config::NPCMayhemMode) {
            bool isAiming = false;
            std::int32_t relicType = -1;
            actor->GetGraphVariableBool("bIsAiming", isAiming);
            actor->GetGraphVariableInt("iRelicWeapon", relicType);
            NPCAI_LOG("[NPCAI] {} never threw (bIsThrowing {}, bIsAiming {}, iRelicWeapon {}, attack state {})", actor->GetName(), isThrowing, isAiming, relicType, static_cast<std::uint32_t>(actor->AsActorState()->actorState1.meleeAttackState));
        }
        nextAimTime = now + Config::NPCThrowFailDelay;
        ChangeState(State::kPositioning);
        actor->NotifyAnimationGraph("IdleStop");
        return;
    }

    if (!throwPressed) {
        if (actor->AsActorState()->actorState1.meleeAttackState != RE::ATTACK_STATE_ENUM::kNone && now < stateTime + Config::NPCAttackWaitTimeout)
            return;
        bool isAiming = false;
        if (!actor->GetGraphVariableBool("bIsAiming", isAiming) || !isAiming)
            return;
        PressThrowButton();
        releaseTime = now + Config::NPCThrowHoldDuration;
        return;
    }

    if (now < releaseTime)
        return;

    if (!throwReleased) {
        ReleaseThrowButton();
        releaseTime = now + Config::NPCThrowRetryDelay;
        return;
    }

    if (!throwTriggerAccepted) {
        bool isAiming = false;
        if (!actor->GetGraphVariableBool("bIsAiming", isAiming) || !isAiming)
            return;
        PressThrowButton();
        releaseTime = now + Config::NPCThrowHoldDuration;
    }
}

void NPCAI::ThinkThrown()
{
    if (IsTrackedRelicInHand()) {
        ChangeState(State::kCatching);
        return;
    }

    const auto relic = GetTrackedRelic();
    const auto runtime = relic ? relic->GetLastThrownWeapon() : nullptr;
    if (!runtime) {
        NPCAI_LOG("[NPCAI] {} lost the thrown runtime of {:016X}", parent.GetActor()->GetName(), trackedRelicID);
        ChangeState(State::kSearching);
        return;
    }

    const auto now = GetTime();
    const auto smartWeapon = runtime->As<ThrownSmartWeapon>();
    if (smartWeapon && smartWeapon->IsIncomingTo(parent)) {
        ChangeState(State::kCalling);
        return;
    }

    const bool flightEnded = runtime->isDestroyed.load(std::memory_order_acquire)
                          || runtime->projState >= ThrownWeapon::ProjectileState::kStucked;
    if (recallTime == 0.f) {
        if (flightEnded) {
            const bool hitActor = smartWeapon && smartWeapon->GetLastHitActors().Size() > 0;
            recallTime = now + (hitActor ? Config::NPCRecallDelayOnHit : Config::NPCRecallDelayOnMiss);
        } else if (now >= stateDeadline) {
            recallTime = now;
        } else if (!parent.GetRightHandRelic() && now >= stateTime + Config::NPCAlternativeDelay) {
            if (const auto alternative = FindRecallCandidate())
                StartCall(alternative);
            return;
        }
    }

    if (recallTime != 0.f && now >= recallTime)
        ChangeState(State::kCalling);
}

void NPCAI::ThinkSearching()
{
    const auto now = GetTime();
    if (now < stateDeadline)
        return;

    const auto relicIdentity = parent.IsInRage() ? 0u : FindRecallCandidate();
    if (relicIdentity == 0u) {
        nextSearchTime = now + GetSearchInterval(IsCombatActive());
        ChangeState(State::kIdle);
        return;
    }

    StartCall(relicIdentity);
}

void NPCAI::ThinkCalling()
{
    const auto relic = GetTrackedRelic();
    if (!relic) {
        ChangeState(State::kSearching);
        return;
    }

    if (IsTrackedRelicInHand()) {
        NPCAI_LOG("[NPCAI] {} caught its relic", parent.GetActor()->GetName());
        ForgetCallFailures(trackedRelicID);
        ChangeState(State::kCatching);
        return;
    }

    const auto now = GetTime();
    const auto runtime = relic->GetLastThrownWeapon();
    const auto smartWeapon = runtime ? runtime->As<ThrownSmartWeapon>() : nullptr;
    if (smartWeapon && smartWeapon->IsIncomingTo(parent)) {
        if (!weaponIncoming) {
            callIssued = true;
            weaponIncoming = true;
            arrivalDeadline = now + Config::NPCArrivalTimeout;
            ReleaseCallButton();
        }
        catchDeadline = 0.f;
        if (parent.GetRightHandRelic() && now >= callTime) {
            UnequipHeldRelic();
            callTime = now + Config::NPCUnequipDelay;
        }
        if (now >= arrivalDeadline)
            FailCall();
        return;
    }

    if (weaponIncoming) {
        if (catchDeadline == 0.f)
            catchDeadline = now + Config::NPCCatchGrace;
        else if (now >= catchDeadline)
            FailCall();
        return;
    }

    if (callIssued) {
        if (now >= responseDeadline)
            FailCall();
        return;
    }

    if (now < callTime)
        return;

    const auto wielder = relic->GetWielder();
    const auto carrier = relic->GetCarrier();
    const bool ownInventoryRelic = IsCombatActive() && relic->GetOwner() == &parent && !wielder;
    const bool heldByAnother = (wielder && wielder != &parent) || (carrier && carrier != &parent);
    if (!relic->IsOutsideInventory() && !ownInventoryRelic && !heldByAnother) {
        ChangeState(State::kIdle);
        return;
    }

    if (parent.GetRightHandRelic()) {
        if (unequipAttempts >= Config::NPCMaxUnequipAttempts) {
            FailCall();
            return;
        }
        unequipAttempts++;
        UnequipHeldRelic();
        callTime = now + Config::NPCUnequipDelay;
        return;
    }

    IssueCall();
}

void NPCAI::ThinkCatching()
{
    if (!IsTrackedRelicInHand()) {
        ChangeState(State::kIdle);
        return;
    }

    const auto now = GetTime();
    if (now < stateDeadline)
        return;

    const bool isAttacking = parent.GetActor()->AsActorState()->actorState1.meleeAttackState != RE::ATTACK_STATE_ENUM::kNone;
    if (isAttacking && now < stateDeadline + Config::NPCAttackWaitTimeout)
        return;

    nextAimTime = now + GetReaimDelay();
    ChangeState(State::kPositioning);
}

[[nodiscard]] bool NPCAI::AcquireTarget(float& a_distance)
{
    a_distance = 0.f;

    const auto actor = parent.GetActor();
    if (Config::NPCMayhemMode) {
        const auto player = RE::PlayerCharacter::GetSingleton();
        if (!player || player->IsDead() || !player->IsInCombat())
            return false;

        const auto distance = actor->GetPosition().GetDistance(player->GetPosition());
        if (distance > GetMaxTargetDistance() || !HasLineOfSight(actor, player))
            return false;

        targetHandle = player->GetHandle();
        a_distance = distance;
        NPCAI_LOG("[NPCAI] {} targets the player at {:.0f} units", actor->GetName(), distance);
        return true;
    }

    if (!actor->IsInCombat())
        return false;
    const auto combatGroup = actor->GetCombatGroup();
    if (!combatGroup)
        return false;

    const auto& selfPosition = actor->GetPosition();
    const auto selfHandle = actor->GetHandle();

    RE::ActorHandle nearest;
    float nearestDistance = FLT_MAX;
    for (const auto& combatTarget : combatGroup->targets) {
        const auto& handle = combatTarget.targetHandle;
        const auto target = handle.get().get();
        if (!target || handle == selfHandle || target->IsDead())
            continue;

        const float distance = selfPosition.GetDistance(target->GetPosition());
        if (distance <= GetMaxTargetDistance() && distance < nearestDistance && HasLineOfSight(actor, target)) {
            nearestDistance = distance;
            nearest = handle;
        }
    }

    if (!nearest)
        return false;

    targetHandle = nearest;
    a_distance = nearestDistance;
    return true;
}

[[nodiscard]] bool NPCAI::ValidateCachedTarget(const bool a_useHoldWindow, float& a_distance) const
{
    a_distance = 0.f;

    const auto actor = parent.GetActor();
    const auto target = GetTargetActor();
    if (!actor || !target || target == actor || target->IsDead() || !HasLineOfSight(actor, target))
        return false;

    a_distance = actor->GetPosition().GetDistance(target->GetPosition());
    return a_useHoldWindow ? CanHoldAim(a_distance) : a_distance <= GetMaxTargetDistance();
}

[[nodiscard]] bool NPCAI::HasBackupWeapon() const
{
    const auto actor = parent.GetActor();
    if (!actor)
        return false;

    const auto equippedObject = actor->GetEquippedObject(false);
    const auto inventory = actor->GetInventory([](RE::TESBoundObject& a_object) {
        return a_object.As<RE::TESObjectWEAP>() || a_object.As<RE::TESAmmo>();
    });

    for (const auto& [object, entry] : inventory) {
        if (entry.first <= 0)
            continue;
        if (object != equippedObject || entry.first > 1)
            return true;
    }
    return false;
}

[[nodiscard]] RelicWeapon* NPCAI::GetEquippedThrowableRelic() const
{
    const auto relic = parent.GetRightHandRelic();
    const auto throwable = relic ? relic->As<ThrowableRelicWeapon>() : nullptr;
    if (!parent.GetCapabilityAs<Thrower>() || !throwable || !relic->HasAbility(RelicAbility::kCallable) || (!throwable->IsCountless() && !HasBackupWeapon()))
        return nullptr;
    return relic;
}

[[nodiscard]] ThrowableRelicWeapon* NPCAI::GetTrackedRelic() const
{
    if (trackedRelicID == 0u)
        return nullptr;
    const auto relic = RelicManager::GetSingleton()->GetActiveRelic(trackedRelicID);
    return relic ? relic->As<ThrowableRelicWeapon>() : nullptr;
}

[[nodiscard]] bool NPCAI::IsTrackedRelicInHand() const
{
    const auto relic = parent.GetRightHandRelic();
    return relic && trackedRelicID != 0u && relic->relicIdentity == trackedRelicID;
}

[[nodiscard]] bool NPCAI::IsTrackedRelicInFlight() const
{
    const auto relic = GetTrackedRelic();
    return relic && relic->HasActiveThrownWeapon();
}

void NPCAI::PressThrowButton()
{
    const auto actor = parent.GetActor();
    if (!actor)
        return;

    throwReleased = false;
    actor->SetGraphVariableBool(powerThrow ? "bIsPressingPowerAttackButton" : "bIsPressingAttackButton", true);
    throwTriggerAccepted = actor->NotifyAnimationGraph(powerThrow ? "throwPowerAttackTrigger" : "throwAttackTrigger");
    NPCAI_LOG("[NPCAI] {} {} throw trigger (accepted {})", actor->GetName(), powerThrow ? "power" : "normal", throwTriggerAccepted);
    throwPressed = true;
}

void NPCAI::ReleaseThrowButton()
{
    const auto actor = parent.GetActor();
    if (!actor)
        return;

    throwReleased = true;
    actor->SetGraphVariableBool(powerThrow ? "bIsPressingPowerAttackButton" : "bIsPressingAttackButton", false);
    actor->NotifyAnimationGraph(powerThrow ? "throwPowerAttackRelease" : "throwAttackRelease");
}

void NPCAI::ClearThrowButtons()
{
    if (const auto actor = parent.GetActor()) {
        actor->SetGraphVariableBool("bIsPressingAttackButton", false);
        actor->SetGraphVariableBool("bIsPressingPowerAttackButton", false);
    }
}

void NPCAI::ResetGraphResidue()
{
    const auto actor = parent.GetActor();
    if (!actor)
        return;

    if (Config::NPCMayhemMode) {
        bool isThrowing = false;
        bool isPowerThrowing = false;
        actor->GetGraphVariableBool("bIsThrowing", isThrowing);
        actor->GetGraphVariableBool("bIsPowerThrowing", isPowerThrowing);
        if (isThrowing || isPowerThrowing)
            NPCAI_LOG("[NPCAI] {} had stale throw flags (bIsThrowing {}, bIsPowerThrowing {})", actor->GetName(), isThrowing, isPowerThrowing);
    }

    ClearThrowButtons();
    ReleaseCallButton();
    actor->SetGraphVariableBool("bIsThrowing", false);
    actor->SetGraphVariableBool("bIsPowerThrowing", false);
    actor->SetGraphVariableBool("bLeviInCatchRange", false);
}

void NPCAI::RestoreAim()
{
    if (!parent.IsValid())
        return;

    const auto thrower = parent.GetCapabilityAs<Thrower>();
    const bool isThrowing = thrower && thrower->IsThrowing();
    const bool timedOut = GetTime() >= aimRestoreDeadline;
    if (isThrowing && !timedOut)
        return;

    parent.AimStop(false, isThrowing);
    aimRestorePending = false;
}

void NPCAI::StartCall(const std::uint64_t a_relicIdentity)
{
    trackedRelicID = a_relicIdentity;
    ChangeState(State::kCalling);
}

void NPCAI::UnequipHeldRelic()
{
    const auto actor = parent.GetActor();
    const auto equipped = parent.GetRightHandRelic();
    if (!actor || !equipped)
        return;

    (void)ExtraDataUtil::StampWornIdentity(actor, equipped->weap, static_cast<std::uint16_t>(equipped->relicIdentity & 0xFFFFu));
    ObjectUtil::Actor::UnEquipItem(actor, false, false, false, true, true, true);
}

void NPCAI::IssueCall()
{
    const auto actor = parent.GetActor();
    const auto caller = parent.GetCapabilityAs<Caller>();
    if (!actor || !caller) {
        ChangeState(State::kIdle);
        return;
    }

    callIssued = true;
    responseDeadline = GetTime() + Config::NPCCallResponseTimeout;
    caller->RequestRelic(trackedRelicID);
    actor->SetGraphVariableBool("bPressingCallButton", true);
    NPCAI_LOG("[NPCAI] {} plays the call action for {:016X}", actor->GetName(), trackedRelicID);
    parent.DoAction(ActionType::kWeaponCall);
}

void NPCAI::FailCall()
{
    const bool wasIssued = callIssued;
    if (const auto caller = parent.GetCapabilityAs<Caller>())
        caller->CancelCall();

    RegisterCallFailure(trackedRelicID);
    if (FindRecallCandidate()) {
        ChangeState(State::kSearching);
    } else {
        nextSearchTime = GetTime() + GetSearchInterval(IsCombatActive());
        ChangeState(State::kIdle);
    }

    if (const auto actor = parent.GetActor(); actor && wasIssued)
        actor->NotifyAnimationGraph("IdleStop");
}

void NPCAI::ReleaseCallButton()
{
    if (const auto actor = parent.IsValid() ? parent.GetActor() : nullptr)
        actor->SetGraphVariableBool("bPressingCallButton", false);
}

void NPCAI::RegisterCallFailure(const std::uint64_t a_relicIdentity)
{
    auto it = std::find_if(callRecords.begin(), callRecords.end(), [a_relicIdentity](const CallRecord& a_record) {
        return a_record.relicIdentity == a_relicIdentity;
    });
    if (it == callRecords.end())
        it = callRecords.insert(callRecords.end(), CallRecord{ a_relicIdentity });

    it->failures++;
    NPCAI_LOG("[NPCAI] {} could not call {:016X} ({}/{})", parent.GetActor()->GetName(), a_relicIdentity, it->failures, Config::NPCMaxRecallAttempts);
    if (it->failures >= Config::NPCMaxRecallAttempts) {
        it->failures = 0u;
        it->blockedUntil = GetTime() + GetRelicBlockDuration();
        NPCAI_LOG("[NPCAI] {} gave up on relic {:016X} for {:.0f}s", parent.GetActor()->GetName(), a_relicIdentity, GetRelicBlockDuration());
    }
}

void NPCAI::ForgetCallFailures(const std::uint64_t a_relicIdentity)
{
    std::erase_if(callRecords, [a_relicIdentity](const CallRecord& a_record) {
        return a_record.relicIdentity == a_relicIdentity;
    });
}

[[nodiscard]] std::uint64_t NPCAI::FindRecallCandidate(const bool a_incomingOnly) const
{
    std::uint64_t candidate = 0u;
    const auto now = GetTime();
    const bool inCombat = IsCombatActive();
    const auto caller = parent.GetCapabilityAs<Caller>();
    const auto actor = parent.GetActor();
    if (!caller || !actor)
        return 0u;

    std::vector<RelicWeapon*> options;
    if (a_incomingOnly) {
        options = caller->FindCallableRelics(false, FLT_MAX, true, false, true);
    } else {
        const auto manager = RelicManager::GetSingleton();
        const auto& knownRelics = parent.GetKnownRelics();
        const bool hasInventoryRelic = std::any_of(knownRelics.begin(), knownRelics.end(), [&](const auto identity) {
            const auto relic = manager->GetActiveRelic(identity);
            if (!relic || (relic->GetWielder() && relic->GetWielder() != &parent))
                return false;
            if (const auto throwable = relic->As<ThrowableRelicWeapon>(); throwable && throwable->IsOutsideInventory())
                return false;
            if (relic->GetWielder() == &parent)
                return true;
            const auto entry = ExtraDataUtil::GetInventoryEntry(actor, relic->weap);
            if (!entry || !entry->extraLists)
                return false;
            const auto uniqueID = static_cast<std::uint16_t>(identity & 0xFFFFu);
            return std::any_of(entry->extraLists->begin(), entry->extraLists->end(), [relic, uniqueID](auto* xList) {
                return ExtraDataUtil::HasRelicIdentity(xList, relic->weap->formID, uniqueID);
            });
        });
        options = caller->FindCallableRelics(!inCombat, inCombat ? Config::HProjectileTargetRange : FLT_MAX, true, hasInventoryRelic, false, true);
    }
    if (!a_incomingOnly || !options.empty())
        spdlog::debug("[NPCAI] {} scans {} {} relics", actor->GetName(), options.size(), a_incomingOnly ? "incoming hostile" : "callable");
    for (auto relic : options) {
        if (!relic || (state == State::kThrown && relic->relicIdentity == trackedRelicID))
            continue;

        const auto wielder = relic ? relic->GetWielder() : nullptr;
        if (!relic || !relic->HasAbility(RelicAbility::kCallable) || wielder == &parent || (!wielder && relic->IsEquipped()))
            continue;
        const auto smartRelic = relic->As<SmartRelicWeapon>();
        if (!smartRelic)
            continue;

        const auto runtime = smartRelic->GetLastThrownSmartWeapon();
        if (runtime && runtime->IsArriving())
            continue;

        const auto record = std::find_if(callRecords.begin(), callRecords.end(), [relic](const CallRecord& a_record) {
            return a_record.relicIdentity == relic->relicIdentity;
        });
        if (!a_incomingOnly && record != callRecords.end() && now < record->blockedUntil)
            continue;
        candidate = relic->relicIdentity;
        break;
    }
    if (candidate) {
        if (const auto relic = RelicManager::GetSingleton()->GetActiveRelic(candidate)) {
            const auto wielder = relic->GetWielder();
            const auto wielderActor = wielder && wielder->IsValid() ? wielder->GetActor() : nullptr;
            spdlog::debug("[NPCAI] {} selected {} ({:016X}) for recall from {}", actor->GetName(), relic->weap->GetFullName(), candidate,
                wielderActor ? wielderActor->GetName() : "world/inventory");
        }
    } else {
        spdlog::debug("[NPCAI] {} found no eligible {} relics", actor->GetName(), inCombat ? "callable" : "stolen");
    }
    return candidate;
}

void NPCAI::SweepRelics()
{
    if (state != State::kIdle && state != State::kPositioning && state != State::kAiming && state != State::kSearching && state != State::kThrown)
        return;

    const auto now = GetTime();
    if (parent.IsInRage())
        return;

    if (IsCombatActive() && now >= nextIncomingSearchTime) {
        nextIncomingSearchTime = now + GetIdleThinkInterval();
        if (const auto candidate = FindRecallCandidate(true)) {
            StartCall(candidate);
            return;
        }
    }

    if (state == State::kThrown || state == State::kSearching || now < nextSearchTime)
        return;
    nextSearchTime = now + GetSearchInterval(IsCombatActive());

    if (const auto candidate = FindRecallCandidate()) {
        trackedRelicID = candidate;
        ChangeState(State::kSearching);
    }
}

void NPCAI::Reset()
{
    CancelTasks();
    ChangeState(State::kIdle);

    if (const auto caller = parent.GetCapabilityAs<Caller>())
        caller->CancelCall();
    ClearThrowButtons();
    aimRestorePending = false;
    ReleaseCallButton();
    targetHandle.reset();
    trackedRelicID = 0u;
    nextIncomingSearchTime = 0.f;
}

void NPCAI::ScheduleThink(const float a_delay)
{
    if (!enabled)
        return;
    auto& tasks = NPCAIManager::GetSingleton().GetTaskManager();
    tasks.CancelTask(thinkTaskID);
    thinkTaskID = tasks.AddDelayedTask(a_delay, [this]() { Think(); });
}

void NPCAI::CancelTasks()
{
    NPCAIManager::GetSingleton().GetTaskManager().CancelTask(thinkTaskID);
    thinkTaskID = 0u;
}
