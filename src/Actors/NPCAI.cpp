#include "NPCAI.h"
#include "BaseActor.h"
#include "Capabilities/Caller.h"
#include "NPCAIManager.h"
#include "RelicManager.h"
#include "Weapons/ThrowableRelicWeapon.h"
#include "Weapons/ThrownSmartWeapon.h"
#include "util.h"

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
    parent.GetActor()->SetGraphVariableBool("bIsWantAim", true);
    parent.GetActor()->NotifyAnimationGraph("throwAttackAimStart");
    spdlog::debug("[NPCAI] {} is start aiming", parent.GetActor()->GetName());
}

void NPCAI::ExitAimState()
{
    parent.GetActor()->SetGraphVariableBool("bIsWantAim", false);
    parent.GetActor()->NotifyAnimationGraph("throwAttackAimStop");
    spdlog::debug("[NPCAI] {} is stop aiming", parent.GetActor()->GetName());
}

NPCAI::NPCAI(BaseActor& a_parent) :
    parent(a_parent)
{
    if (parent.IsValid() && parent.GetActor() && !parent.GetActor()->IsPlayerRef()) {
        isNPC = true;
        ScheduleThink(RandomRange(0.05f, kThinkIntervalIdle));
    }
}

NPCAI::~NPCAI()
{
    CancelTasks();
}

void NPCAI::OnThrownRelicHit(ThrownWeapon& a_weapon, RE::Actor* a_victim)
{
    if (trackedRelicID == 0u || a_weapon.weapon.relicIdentity != trackedRelicID) {
        return;
    }

    if (state == State::kAiming && !IsTrackedRelicInHand()) {
        ReleaseAim();
    }
    if (state != State::kThrown) {
        return;
    }

    spdlog::debug("[NPCAI] {}'s relic hit {}", parent.GetActor()->GetName(), a_victim ? a_victim->GetName() : "the world");
    BeginRecall(a_victim ? kRecallDelayOnHit : kRecallDelayOnMiss);
}

[[nodiscard]] RE::Actor* NPCAI::GetTargetActor() const noexcept
{
    return targetHandle ? targetHandle.get().get() : nullptr;
}

void NPCAI::Think()
{
    thinkTaskID = 0u;

    if (!parent.IsValid()) {
        Reset();
        return;
    }

    switch (state) {
    case State::kIdle:      ThinkIdle();      break;
    case State::kAiming:    ThinkAiming();    break;
    case State::kThrown:    ThinkThrown();    break;
    case State::kRecalling: ThinkRecalling(); break;
    case State::kCooldown:  break;
    }

    if (state == State::kCooldown) {
        return;
    }

    ScheduleThink(GetThinkInterval() + RandomRange(0.05f, kThinkJitter));
}

void NPCAI::ThinkIdle()
{
    if (parent.IsInRage()) {
        return;
    }

    if (!GetEquippedThrowableRelic()) {
        TryRecoverWeapon();
        return;
    }

    const auto actor = parent.GetActor();
    if (actor->IsDead() || !actor->IsInCombat()) {
        targetHandle.reset();
        return;
    }

    float distance = 0.f;
    if (!ValidateCachedTarget(false, distance)) {
        targetHandle.reset();
        if (!AcquireTarget(distance)) {
            return;
        }
    }

    if (GetTime() >= nextAimTime) {
        BeginAim();
    }
}

void NPCAI::ThinkAiming()
{
    if (!IsTrackedRelicInHand()) {
        if (IsTrackedRelicInFlight()) {
            ReleaseAim();
        } else {
            AbortAim(true);
        }
        return;
    }

    const auto actor = parent.GetActor();
    float distance = 0.f;
    if (actor->IsDead() || !actor->IsInCombat() || parent.IsInRage() || !ValidateCachedTarget(true, distance)) {
        AbortAim(false);
        return;
    }
}

void NPCAI::ThinkThrown()
{
    const auto relic = GetTrackedRelic();
    const auto runtime = relic ? relic->GetLastThrownWeapon() : nullptr;
    if (!runtime) {
        spdlog::debug("[NPCAI] {} lost track of its relic", parent.GetActor()->GetName());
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
                returnDeadline = now + kThrowTimeout + throwDistance / kThrowSpeedFloor;
            }
            if (now < returnDeadline) {
                return;
            }
        } else if (now < recallDeadline) {
            return;
        }

        if (recallAttempts >= kMaxRecallAttempts) {
            spdlog::warn("[NPCAI] {} could not call its relic back", parent.GetActor()->GetName());
            GiveUpOnRelic();
            StartCooldown();
            return;
        }

        spdlog::debug("[NPCAI] {} calls its relic again ({}.)", parent.GetActor()->GetName(), recallAttempts + 1u);
        BeginRecall(0.f);
        return;
    }

    if (now >= recallCallTime) {
        IssueRecall();
    }
}

[[nodiscard]] float NPCAI::GetThinkInterval() const noexcept
{
    switch (state) {
    case State::kAiming:    return kThinkIntervalAiming;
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
    if (!actor->IsInCombat()) {
        return false;
    }
    const auto combatGroup = actor->GetCombatGroup();
    if (!combatGroup) {
        return false;
    }

    const auto& selfPosition = actor->GetPosition();
    const auto selfHandle = actor->GetHandle();

    RE::ActorHandle nearest;
    float nearestDistance = FLT_MAX;
    for (const auto& combatTarget : combatGroup->targets) {
        const auto& handle = combatTarget.targetHandle;
        const auto target = handle.get().get();
        if (!target || handle == selfHandle || target->IsDead()) {
            continue;
        }

        const float distance = selfPosition.GetDistance(target->GetPosition());
        if (!IsInsideAimWindow(distance)) {
            continue;
        }
        if (distance < nearestDistance) {
            nearestDistance = distance;
            nearest = handle;
        }
    }

    if (!nearest) {
        spdlog::debug("[NPCAI] {} can't acquire any combat target", actor->GetName());
        return false;
    }

    targetHandle = nearest;
    a_distance = nearestDistance;
    spdlog::debug("[NPCAI] {} acquired {} at {} units", actor->GetName(), nearest.get().get()->GetName(), (int)nearestDistance);
    return true;
}

[[nodiscard]] bool NPCAI::ValidateCachedTarget(const bool a_useHoldWindow, float& a_distance) const
{
    a_distance = 0.f;

    const auto actor = parent.GetActor();
    const auto target = GetTargetActor();
    if (!actor || !target || target == actor || target->IsDead()) {
        return false;
    }

    a_distance = actor->GetPosition().GetDistance(target->GetPosition());
    return a_useHoldWindow ? CanHoldAim(a_distance) : IsInsideAimWindow(a_distance);
}

[[nodiscard]] RelicWeapon* NPCAI::GetEquippedThrowableRelic() const
{
    const auto relic = parent.GetRightHandRelic();
    if (!relic || !relic->HasAbility(RelicAbility::kCallable)) {
        return nullptr;
    }
    return relic->As<ThrowableRelicWeapon>() ? relic : nullptr;
}

[[nodiscard]] ThrowableRelicWeapon* NPCAI::GetTrackedRelic() const
{
    if (trackedRelicID == 0u) {
        return nullptr;
    }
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
    if (!relic) {
        return;
    }

    trackedRelicID = relic->relicIdentity;
    recallIssued = false;
    recallAttempts = 0u;
    state = State::kAiming;

    const float aimDuration = RandomRange(kAimDurationMin, kAimDurationMax);
    auto& tasks = NPCAIManager::GetSingleton().GetTaskManager();
    releaseTaskID = tasks.AddDelayedTask(aimDuration, [this]() { ReleaseAim(); });

    EnterAimState();

    const auto target = GetTargetActor();
    spdlog::debug("[NPCAI] {} draws on {} for {:.2f}s", parent.GetActor()->GetName(), target ? target->GetName() : "nobody", aimDuration);
}

void NPCAI::ReleaseAim()
{
    auto& tasks = NPCAIManager::GetSingleton().GetTaskManager();
    tasks.CancelTask(releaseTaskID);
    releaseTaskID = 0u;

    if (state != State::kAiming) {
        return;
    }

    const bool releasedByAnimation = !parent.GetRightHandRelic();
    const auto relic = GetTrackedRelic();
    const auto previousRuntime = relic ? relic->GetLastThrownWeapon() : nullptr;
    if (!releasedByAnimation) {
        parent.ThrowWeapon(RotationType::kNone, ThrowType::kNormalThrow);
    }

    if (!IsTrackedRelicInFlight() || (!releasedByAnimation && (!relic || relic->GetLastThrownWeapon() == previousRuntime))) {
        spdlog::warn("[NPCAI] {} could not throw its relic", parent.GetActor()->GetName());
        AbortAim(true);
        return;
    }

    state = State::kThrown;

    float distance = 0.f;
    (void)ValidateCachedTarget(true, distance);
    throwDistance = distance;
    throwDeadline = GetTime() + kThrowTimeout + distance / kThrowSpeedFloor;

    spdlog::debug("[NPCAI] {} threw its relic{}", parent.GetActor()->GetName(), releasedByAnimation ? " (released by the aim animation)" : "");
}

void NPCAI::AbortAim(const bool a_startCooldown)
{
    auto& tasks = NPCAIManager::GetSingleton().GetTaskManager();
    tasks.CancelTask(releaseTaskID);
    releaseTaskID = 0u;

    if (state == State::kAiming) {
        ExitAimState();
    }

    trackedRelicID = 0u;
    recallIssued = false;

    if (a_startCooldown) {
        StartCooldown();
    } else {
        state = State::kIdle;
        nextAimTime = GetTime() + kReaimDelay;
        spdlog::debug("[NPCAI] {} drops its aim", parent.GetActor()->GetName());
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
    if (!relicToCall || relicToCall->relicIdentity != trackedRelicID) {
        spdlog::debug("[NPCAI] {}: the thrown relic is not callable right now", parent.GetActor()->GetName());
        return;
    }

    caller->CallWeapon();
    spdlog::debug("[NPCAI] {} calls its relic back", parent.GetActor()->GetName());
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
