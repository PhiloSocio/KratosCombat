#include "NPCAI.h"
#include "BaseActor.h"
#include "Capabilities/Aimer.h"
#include "Capabilities/Caller.h"
#include "Capabilities/Thrower.h"
#include "NPCAIManager.h"
#include "RelicManager.h"
#include "Weapons/ThrowableRelicWeapon.h"
#include "Weapons/ThrownSmartWeapon.h"
#include "util.h"

#ifdef NPC_AI_TESTS
#define NPCAI_LOG(...) spdlog::debug(__VA_ARGS__)
#else
#define NPCAI_LOG(...) static_cast<void>(0)
#endif

namespace
{
    [[nodiscard]] float GetTime() noexcept
    {
        return AsyncUtil::GameTime::GetEngineTime();
    }

    [[nodiscard]] float RandomRange(const float a_min, const float a_max) noexcept
    {
        return MathUtil::Algebra::GenerateRandomFloat(a_min, a_max);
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
        ScheduleThink(RandomRange(0.05f, kThinkIntervalIdle));
        NPCAI_LOG("[NPCAI] {} ({:08X}) controller created", parent.GetActor()->GetName(), parent.GetActor()->formID);
    }
}

NPCAI::~NPCAI()
{
    CancelTasks();
}

void NPCAI::OnThrownRelicHit(ThrownWeapon& a_weapon, RE::Actor* a_victim)
{
    if (trackedRelicID == 0u || a_weapon.weapon.relicIdentity != trackedRelicID)
        return;

    if (state == State::kThrowing && !IsTrackedRelicInHand())
        OnThrown();
    if (state != State::kThrown)
        return;

    NPCAI_LOG("[NPCAI] {} hit {}", parent.GetActor()->GetName(), a_victim ? a_victim->GetName() : "the world");
    BeginRecall(a_victim ? kRecallDelayOnHit : kRecallDelayOnMiss);
}

[[nodiscard]] RE::Actor* NPCAI::GetTargetActor() const noexcept
{
    return targetHandle ? targetHandle.get().get() : nullptr;
}

[[nodiscard]] bool NPCAI::IsCombatActive() const
{
#ifdef NPC_AI_TESTS
    const auto player = RE::PlayerCharacter::GetSingleton();
    return player && player->IsInCombat();
#else
    const auto actor = parent.GetActor();
    return actor && actor->IsInCombat();
#endif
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
    if (!isNPC || !IsAimingState() || !parent.IsValid())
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
    if (!isNPC || !IsAimingState())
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

    switch (state) {
    case State::kIdle:      ThinkIdle();      break;
    case State::kAiming:    ThinkAiming();    break;
    case State::kThrowing:  ThinkThrowing();  break;
    case State::kThrown:    ThinkThrown();    break;
    case State::kRecalling: ThinkRecalling(); break;
    case State::kCooldown:  break;
    }

    if (state == State::kCooldown)
        return;

    ScheduleThink(GetThinkInterval() + RandomRange(0.05f, kThinkJitter));
}

void NPCAI::UpdateCombatMovement()
{
    const auto actor = parent.GetActor();
    if (!actor)
        return;

    const auto eventSource = ObjectUtil::Actor::GetAnimationEventSource(actor);
#ifdef NPC_AI_TESTS
    const auto player = RE::PlayerCharacter::GetSingleton();
    const bool shouldEnable = (actor->IsInCombat() || (player && player->IsInCombat())) && !actor->IsDead();
#else
    const bool shouldEnable = actor->IsInCombat() && !actor->IsDead();
#endif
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

    bool advanceValues = true;
    advanceValues &= actor->SetGraphVariableFloat("CPR_InnerRadiusMin", 300.f);
    advanceValues &= actor->SetGraphVariableFloat("CPR_InnerRadiusMid", 400.f);
    advanceValues &= actor->SetGraphVariableFloat("CPR_InnerRadiusMax", 500.f);
    advanceValues &= actor->SetGraphVariableFloat("CPR_OuterRadiusMin", 600.f);
    advanceValues &= actor->SetGraphVariableFloat("CPR_OuterRadiusMid", 750.f);
    advanceValues &= actor->SetGraphVariableFloat("CPR_OuterRadiusMax", 800.f);
    const bool advanceEnabled = actor->SetGraphVariableBool("CPR_EnableAdvanceRadius", advanceValues) && advanceValues;

    bool backoffValues = true;
    backoffValues &= actor->SetGraphVariableFloat("CPR_BackoffMinDistMult", 1.15f);
    backoffValues &= actor->SetGraphVariableFloat("CPR_BackoffChance", 1.f);
    const bool backoffEnabled = actor->SetGraphVariableBool("CPR_EnableBackoff", backoffValues) && backoffValues;

    actor->SetGraphVariableBool("CPR_EnableCircling", false);
    actor->SetGraphVariableBool("CPR_EnableFallback", false);

    const bool wasEnabled = combatMovementEnabled;
    if (eventSource && advanceEnabled && backoffEnabled && !combatMovementEventSent) {
        RE::BSAnimationGraphEvent event1("CPR", actor, "EnableAdvance|7000|7500|8000|8500|9000|9500");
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
#ifndef NPC_AI_TESTS
    if (parent.IsInRage())
        return;
#endif

    if (!GetEquippedThrowableRelic()) {
        TryRecoverWeapon();
        return;
    }

    const auto actor = parent.GetActor();
    if (actor->IsDead() || !IsCombatActive()) {
        targetHandle.reset();
        return;
    }
    if (!actor->AsActorState()->IsWeaponDrawn())
        return;

    float distance = 0.f;
    if (!ValidateCachedTarget(false, distance)) {
        targetHandle.reset();
        if (!AcquireTarget(distance))
            return;
    }

    if (IsInsideAimWindow(distance) && GetTime() >= nextAimTime)
        BeginAim();
}

void NPCAI::ThinkAiming()
{
    if (!IsTrackedRelicInHand()) {
        AbortAim(true);
        return;
    }

    float distance = 0.f;
    if (!IsCombatActive()
#ifndef NPC_AI_TESTS
        || parent.IsInRage()
#endif
        || !ValidateCachedTarget(true, distance)) {
        AbortAim(false);
    }
}

void NPCAI::ThinkThrowing()
{
    if (!IsTrackedRelicInHand() && IsTrackedRelicInFlight()) {
        OnThrown();
        return;
    }

    [[maybe_unused]] const auto actor = parent.GetActor();
    const auto target = GetTargetActor();
    const auto now = GetTime();
    if (!target || target->IsDead()) {
        AbortAim(false);
        return;
    }

    const auto thrower = parent.GetCapabilityAs<Thrower>();
    const bool isThrowing = thrower && thrower->IsThrowing();

    if (now >= throwAnimDeadline) {
#ifdef NPC_AI_TESTS
        bool isAiming = false;
        std::int32_t relicType = -1;
        actor->GetGraphVariableBool("bIsAiming", isAiming);
        actor->GetGraphVariableInt("iRelicType", relicType);
        NPCAI_LOG("[NPCAI] {} never threw (bIsThrowing {}, bIsAiming {}, iRelicType {}, attack state {})", actor->GetName(), isThrowing, isAiming, relicType, static_cast<std::uint32_t>(actor->AsActorState()->actorState1.meleeAttackState));
#endif
        AbortAim(false);
        nextAimTime = now + kThrowFailDelay;
        return;
    }

    if (now < releaseTime)
        return;

    if (throwReleased && !isThrowing) {
        PressThrowButton();
        releaseTime = now + kThrowHoldDuration;
        return;
    }

    ReleaseThrowButton();
    releaseTime = now + kThrowRetryDelay;
}

void NPCAI::ThinkThrown()
{
    const auto relic = GetTrackedRelic();
    const auto runtime = relic ? relic->GetLastThrownWeapon() : nullptr;
    if (!runtime) {
        NPCAI_LOG("[NPCAI] {} lost the thrown runtime of {:016X}", parent.GetActor()->GetName(), trackedRelicID);
        StartCooldown();
        return;
    }

    const bool flightEnded = runtime->isDestroyed.load(std::memory_order_acquire)
                          || runtime->projState >= ThrownWeapon::ProjectileState::kStucked;
    if (flightEnded) {
        const auto smartWeapon = runtime->As<ThrownSmartWeapon>();
        const bool hitActor = smartWeapon && smartWeapon->GetLastHitActors().Size() > 0;
        BeginRecall(hitActor ? kRecallDelayOnHit : kRecallDelayOnMiss);
    } else if (GetTime() >= throwDeadline) {
        BeginRecall(0.f);
    }
}

void NPCAI::ThinkRecalling()
{
    if (IsTrackedRelicInHand()) {
        NPCAI_LOG("[NPCAI] {} caught its relic", parent.GetActor()->GetName());
        StartCooldown();
        return;
    }

    const auto relic = GetTrackedRelic();
    if (!relic) {
        StartCooldown();
        return;
    }

    const auto now = GetTime();
    if (recallIssued) {
        const auto runtime = relic->GetLastThrownWeapon();
        const auto smartRuntime = runtime ? runtime->As<ThrownSmartWeapon>() : nullptr;
        if (smartRuntime && smartRuntime->IsArriving()) {
            if (!returnTimed) {
                returnTimed = true;
                returnDeadline = now + kArrivalTimeout;
            }
            if (now < returnDeadline)
                return;
        } else if (now < recallDeadline) {
            return;
        }

        if (recallAttempts >= kMaxRecallAttempts) {
            GiveUpOnRelic();
            StartCooldown();
            return;
        }

        BeginRecall(0.f);
        return;
    }

    if (now >= recallCallTime)
        IssueRecall();
}

[[nodiscard]] float NPCAI::GetThinkInterval() const noexcept
{
    switch (state) {
    case State::kAiming:
    case State::kThrowing:  return kThinkIntervalAiming;
    case State::kThrown:    return kThinkIntervalThrown;
    case State::kRecalling: return kThinkIntervalRecalling;
    case State::kIdle:
    case State::kCooldown:
    default:                return kThinkIntervalIdle;
    }
}

[[nodiscard]] bool NPCAI::AcquireTarget(float& a_distance)
{
    a_distance = 0.f;

    const auto actor = parent.GetActor();
#ifdef NPC_AI_TESTS
    const auto player = RE::PlayerCharacter::GetSingleton();
    if (!player || player->IsDead() || !player->IsInCombat())
        return false;

    const auto distance = actor->GetPosition().GetDistance(player->GetPosition());
    if (distance > kMaxTargetDistance)
        return false;

    targetHandle = player->GetHandle();
    a_distance = distance;
    NPCAI_LOG("[NPCAI] {} targets the player at {:.0f} units", actor->GetName(), distance);
    return true;
#else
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
        if (IsInsideAimWindow(distance) && distance < nearestDistance) {
            nearestDistance = distance;
            nearest = handle;
        }
    }

    if (!nearest)
        return false;

    targetHandle = nearest;
    a_distance = nearestDistance;
    return true;
#endif
}

[[nodiscard]] bool NPCAI::ValidateCachedTarget(const bool a_useHoldWindow, float& a_distance) const
{
    a_distance = 0.f;

    const auto actor = parent.GetActor();
    const auto target = GetTargetActor();
    if (!actor || !target || target == actor || target->IsDead())
        return false;

    a_distance = actor->GetPosition().GetDistance(target->GetPosition());
#ifdef NPC_AI_TESTS
    return a_useHoldWindow ? CanHoldAim(a_distance) : a_distance <= kMaxTargetDistance;
#else
    return a_useHoldWindow ? CanHoldAim(a_distance) : IsInsideAimWindow(a_distance);
#endif
}

[[nodiscard]] RelicWeapon* NPCAI::GetEquippedThrowableRelic() const
{
    const auto relic = parent.GetRightHandRelic();
    if (!relic || !relic->HasAbility(RelicAbility::kCallable))
        return nullptr;
    return relic->As<ThrowableRelicWeapon>() ? relic : nullptr;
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

void NPCAI::BeginAim()
{
    const auto relic = GetEquippedThrowableRelic();
    if (!relic)
        return;

    trackedRelicID = relic->relicIdentity;
    recallIssued = false;
    recallAttempts = 0u;
    state = State::kAiming;

    const float aimDuration = RandomRange(kAimDurationMin, kAimDurationMax);
    auto& tasks = NPCAIManager::GetSingleton().GetTaskManager();
    releaseTaskID = tasks.AddDelayedTask(aimDuration, [this]() { StartThrow(); });

    EnterAimState();
    FaceTarget();

    NPCAI_LOG("[NPCAI] {} aims for {:.2f}s", parent.GetActor()->GetName(), aimDuration);
}

void NPCAI::StartThrow()
{
    releaseTaskID = 0u;
    if (state != State::kAiming)
        return;

    const auto actor = parent.IsValid() ? parent.GetActor() : nullptr;
    if (!actor || !IsTrackedRelicInHand()) {
        AbortAim(true);
        return;
    }

    if (actor->AsActorState()->actorState1.meleeAttackState != RE::ATTACK_STATE_ENUM::kNone) {
        auto& tasks = NPCAIManager::GetSingleton().GetTaskManager();
        releaseTaskID = tasks.AddDelayedTask(kAttackWaitDelay, [this]() { StartThrow(); });
        return;
    }

    state = State::kThrowing;
    powerThrow = RandomRange(0.f, 1.f) < kPowerThrowChance;
    throwAnimDeadline = GetTime() + kThrowAnimTimeout;
    releaseTime = GetTime() + kThrowHoldDuration;
    FaceTarget();
    PressThrowButton();
    ScheduleThink(kThinkIntervalAiming);
}

void NPCAI::PressThrowButton()
{
    const auto actor = parent.GetActor();
    if (!actor)
        return;

    throwReleased = false;
    actor->SetGraphVariableBool(powerThrow ? "bIsPressingPowerAttackButton" : "bIsPressingAttackButton", true);
    [[maybe_unused]] const bool accepted = actor->NotifyAnimationGraph(powerThrow ? "throwPowerAttackTrigger" : "throwAttackTrigger");
    NPCAI_LOG("[NPCAI] {} {} throw trigger (accepted {})", actor->GetName(), powerThrow ? "power" : "normal", accepted);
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

void NPCAI::OnThrown()
{
    if (state != State::kThrowing)
        return;

    state = State::kThrown;
    parent.SetWantAim(false);
    aimRestorePending = true;
    ClearThrowButtons();

    float distance = 0.f;
    (void)ValidateCachedTarget(true, distance);
    throwDistance = distance;

    const auto relic = GetTrackedRelic();
    const auto runtime = relic ? relic->GetLastThrownWeapon() : nullptr;
    const auto projectileBase = runtime ? runtime->ThrowableWeaponDummyProjectile : nullptr;
    const float speed = projectileBase ? std::max(projectileBase->data.speed, 1.f) : 1.f;
    throwDeadline = GetTime() + kThrowTimeout + (projectileBase ? distance / speed : 0.f);

    NPCAI_LOG("[NPCAI] {} threw its relic", parent.GetActor()->GetName());
}

void NPCAI::RestoreAim()
{
    if (!parent.IsValid())
        return;

    const auto thrower = parent.GetCapabilityAs<Thrower>();
    if (thrower && thrower->IsThrowing())
        return;

    parent.AimStop(false, false);
    aimRestorePending = false;
}

void NPCAI::AbortAim(const bool a_startCooldown)
{
    auto& tasks = NPCAIManager::GetSingleton().GetTaskManager();
    tasks.CancelTask(releaseTaskID);
    releaseTaskID = 0u;

    if (IsAimingState()) {
        const bool wasThrowing = state == State::kThrowing;
        ClearThrowButtons();
        ExitAimState(wasThrowing);
    }

    trackedRelicID = 0u;
    recallIssued = false;

    if (a_startCooldown) {
        StartCooldown();
    } else {
        state = State::kIdle;
        nextAimTime = GetTime() + kReaimDelay;
    }
}

void NPCAI::BeginRecall(const float a_delay)
{
    if (state != State::kThrown && state != State::kRecalling && state != State::kIdle) {
        return;
    }

    state = State::kRecalling;
    recallIssued = false;
    returnTimed = false;
    recallCallTime = GetTime() + a_delay;
    recallDeadline = recallCallTime + kRecallTimeout;

    auto& tasks = NPCAIManager::GetSingleton().GetTaskManager();
    tasks.CancelTask(recallTaskID);
    recallTaskID = tasks.AddDelayedTask(a_delay, [this]() { IssueRecall(); });
}

void NPCAI::IssueRecall()
{
    recallTaskID = 0u;
    if (state != State::kRecalling || recallIssued) {
        return;
    }

    recallIssued = true;
    recallAttempts++;

    const auto caller = parent.GetCapabilityAs<Caller>();
    const auto relicToCall = caller ? caller->GetCallableRelic() : nullptr;
    if (!caller || !relicToCall || relicToCall->relicIdentity != trackedRelicID) {
        NPCAI_LOG("[NPCAI] {} cannot recall {:016X} (selected {:016X}, attempt {})", parent.GetActor()->GetName(), trackedRelicID, relicToCall ? relicToCall->relicIdentity : 0u, recallAttempts);
        return;
    }

    NPCAI_LOG("[NPCAI] {} recalls its relic (attempt {})", parent.GetActor()->GetName(), recallAttempts);
    caller->CallWeapon();
}

void NPCAI::TryRecoverWeapon()
{
    const auto now = GetTime();
    if (now < nextRecoverTime) {
        return;
    }

    if (trackedRelicID == 0u) {
        const auto lastRelic = parent.GetLastRightHandRelic();
        if (!lastRelic || lastRelic->IsEquipped() || !lastRelic->HasAbility(RelicAbility::kCallable) ||
            !lastRelic->As<ThrowableRelicWeapon>() || lastRelic->GetCarrier()) {
            return;
        }

        const auto relic = RelicManager::GetSingleton()->GetActiveRelic(lastRelic->relicIdentity);
        if (!relic) {
            return;
        }

        trackedRelicID = relic->relicIdentity;
        recallAttempts = 0u;
        recallIssued = false;
    }

    const auto relic = GetTrackedRelic();
    if (!relic || relic->IsEquipped() || IsTrackedRelicInHand()) {
        trackedRelicID = 0u;
        recallIssued = false;
        return;
    }

    BeginRecall(kRecallDelayOnMiss);
}

void NPCAI::GiveUpOnRelic()
{
    NPCAI_LOG("[NPCAI] {} gave up on relic {:016X}", parent.GetActor()->GetName(), trackedRelicID);
    trackedRelicID = 0u;
    recallIssued = false;
    returnTimed = false;
    recallAttempts = 0u;
    nextRecoverTime = GetTime() + kRecoverRetryDelay;
}

void NPCAI::StartCooldown()
{
    if (IsTrackedRelicInHand()) {
        trackedRelicID = 0u;
    }
    recallIssued = false;
    returnTimed = false;
    state = State::kCooldown;

    const float cooldown = RandomRange(kCooldownMin, kCooldownMax);
    nextAimTime = GetTime() + cooldown;

    auto& tasks = NPCAIManager::GetSingleton().GetTaskManager();
    tasks.CancelTask(cooldownTaskID);
    cooldownTaskID = tasks.AddDelayedTask(cooldown, [this]() { EndCooldown(); });
}

void NPCAI::EndCooldown()
{
    cooldownTaskID = 0u;
    if (state != State::kCooldown) {
        return;
    }

    state = State::kIdle;
    ScheduleThink(kThinkIntervalIdle);
}

void NPCAI::Reset()
{
    CancelTasks();

    if (IsAimingState() && parent.IsValid()) {
        ClearThrowButtons();
        ExitAimState(true);
    }
    aimRestorePending = false;
    state = State::kIdle;
    targetHandle.reset();
    trackedRelicID = 0u;
    recallIssued = false;
    returnTimed = false;
    recallAttempts = 0u;
}

void NPCAI::ScheduleThink(const float a_delay)
{
    auto& tasks = NPCAIManager::GetSingleton().GetTaskManager();
    tasks.CancelTask(thinkTaskID);
    thinkTaskID = tasks.AddDelayedTask(a_delay, [this]() { Think(); });
}

void NPCAI::CancelTasks()
{
    auto& tasks = NPCAIManager::GetSingleton().GetTaskManager();

    tasks.CancelTask(thinkTaskID);
    tasks.CancelTask(releaseTaskID);
    tasks.CancelTask(recallTaskID);
    tasks.CancelTask(cooldownTaskID);

    thinkTaskID = 0u;
    releaseTaskID = 0u;
    recallTaskID = 0u;
    cooldownTaskID = 0u;
}
