#include "Aimer.h"
#include "../BaseActor.h"
#include "Thrower.h"
#include "settings.h"
#include "util.h"
#include "DebugUtil.h"

using namespace MathUtil;

namespace
{
    constexpr float kMaxRayLength = 6969.69f;

    [[nodiscard]] RE::PlayerCamera* GetPlayerCamera() noexcept
    {
        return RE::PlayerCamera::GetSingleton();
    }
}

bool Aimer::IsWeaponValid() const
{
    const auto actor = parent && parent->IsValid() ? parent->GetActor() : nullptr;
    if (!actor) return false;

    auto rObject = actor->GetEquippedObject(false);
    auto rWeapon = rObject ? rObject->As<RE::TESObjectWEAP>() : nullptr;
    if (!rWeapon) return false;

    if (rWeapon->IsBow() || rWeapon->IsCrossbow()) return false;

    return parent->GetRightHandRelic() != nullptr;
}
bool Aimer::IsActorValid() const
{
    const auto actor = parent && parent->IsValid() ? parent->GetActor() : nullptr;
    if (!actor) return false;

    if (actor->IsPlayerRef()) {
        auto playerCamera = GetPlayerCamera();
        if (!playerCamera || !playerCamera->IsInThirdPerson()) return false;
    }

    return !(!actor->AsActorState()->IsWeaponDrawn()
        || actor->IsOnMount()
        || actor->IsSneaking());
}
bool Aimer::IsAiming() const
{
    const auto actor = parent && parent->IsValid() ? parent->GetActor() : nullptr;
    if (!actor) return false;

    bool isAiming = false;
    if (actor->GetGraphVariableBool("bIsAiming", isAiming))
        return isAiming;
    return false;
}
bool Aimer::IsWantAim() const
{
    const auto actor = parent && parent->IsValid() ? parent->GetActor() : nullptr;
    if (!actor) return false;

    bool bIsWantAim = false;
    actor->GetGraphVariableBool("bIsWantAim", bIsWantAim);
    return _isWantAim ? _isWantAim : bIsWantAim;
}
bool Aimer::IsActive() const
{
    return parent && parent->IsValid();
}

void Aimer::OnAttach(BaseActor* a_actor)
{
    ActorCapability::OnAttach(a_actor);
}
void Aimer::OnDetach(BaseActor* a_actor)
{
    if (parent && parent->IsValid()) {
        const auto actor = parent->GetActor();
        if (actor) {
            if (_savedSpeedMult >= 0.f) {
                if (auto avo = actor->AsActorValueOwner())
                    avo->SetBaseActorValue(RE::ActorValue::kSpeedMult, _savedSpeedMult);
                _savedSpeedMult = -1.f;
            }
            RestoreAimGraphState(actor);
        }
    }
    ReleaseTDMYawControl();
    ActorCapability::OnDetach(a_actor);
}

void Aimer::AimStart()
{
    const auto actor = parent && parent->IsValid() ? parent->GetActor() : nullptr;
    if (!actor) return;

    actor->SetGraphVariableBool("bIsWantAim", true);
    actor->NotifyAnimationGraph("throwAttackAimStart");

    const auto actorState = actor->AsActorState();
    if (actorState && !actorState->IsSwimming()
        && (!actor->IsPlayerRef() || (!actorState->IsWalking() && !actor->IsOverEncumbered()))) {
        if (auto avo = actor->AsActorValueOwner(); avo && _savedSpeedMult < 0.f) {
            _savedSpeedMult = avo->GetBaseActorValue(RE::ActorValue::kSpeedMult);
            avo->SetBaseActorValue(RE::ActorValue::kSpeedMult, Config::AimMovementSpeed);
        }
    }
    if (actor->IsPlayerRef() && APIs::tdm) {
        if (APIs::tdm->GetDirectionalMovementState()) {
            if (auto playerCamera = GetPlayerCamera(); playerCamera) {
                if (auto apiResult = APIs::tdm->RequestYawControl(APIs::myPluginHandle, 1.8f);
                    (uint8_t)apiResult == 0U || (uint8_t)apiResult == 3U) {
                    APIs::tdm->SetPlayerYaw(APIs::myPluginHandle, playerCamera->GetRuntimeData2().yaw);
                    _isAimingTDM = true;
                    isYawRequestFine = true;
                } else {
                    spdlog::warn("Failed to request TDM yaw control for aiming, api result: {}", (uint8_t)apiResult);
                }
            }
        }
    }
}
void Aimer::AimStop(const bool a_fromAnimEvent, const bool a_forced)
{
    const auto actor = parent && parent->IsValid() ? parent->GetActor() : nullptr;
    if (!actor) return;

    const bool isThrowing = [this, actor]() {
        if (auto thrower = parent->GetCapabilityAs<Thrower>(); thrower)
            return thrower->IsThrowing();
        bool isThrowAttack = false;
        actor->GetGraphVariableBool("bIsThrowing", isThrowAttack);
        return isThrowAttack;
    }();

    if (!a_fromAnimEvent) {
        actor->SetGraphVariableBool("bIsWantAim", false);
        actor->NotifyAnimationGraph("throwAttackAimStop");

        if (!isThrowing || a_forced) {
            if (auto avo = actor->AsActorValueOwner()) {
                if (_savedSpeedMult >= 0.f) {
                    avo->SetBaseActorValue(RE::ActorValue::kSpeedMult, _savedSpeedMult);
                    _savedSpeedMult = -1.f;
                }
            }
            RestoreAimGraphState(actor);

            if (actor->IsPlayerRef() && APIs::tdm && _isAimingTDM) {
                APIs::tdm->ReleaseYawControl(APIs::myPluginHandle);
                _isAimingTDM = false;
            }
        }
    } else {
        if (auto avo = actor->AsActorValueOwner()) {
            if (_savedSpeedMult >= 0.f) {
                avo->SetBaseActorValue(RE::ActorValue::kSpeedMult, _savedSpeedMult);
                _savedSpeedMult = -1.f;
            }
        }
        RestoreAimGraphState(actor);

        if (actor->IsPlayerRef() && APIs::tdm && _isAimingTDM) {
            APIs::tdm->ReleaseYawControl(APIs::myPluginHandle);
            _isAimingTDM = false;
        }
    }

    if (a_forced && !isThrowing) {
        actor->NotifyAnimationGraph("IdleStop");
    }
}
void Aimer::AimAt(RE::Actor* a_target)
{
    const auto actor = parent && parent->IsValid() ? parent->GetActor() : nullptr;
    if (!actor || !a_target || actor->IsPlayerRef() || actor == a_target)
        return;

    auto origin = actor->GetPosition();
    if (const auto handBone = parent->GetRHandBone())
        origin = handBone->world.translate;

    auto targetPosition = a_target->GetPosition();
    targetPosition.z += (a_target->GetBoundMax().z - a_target->GetBoundMin().z) * 0.96f;
    const auto rotation = MathUtil::Algebra::VectorToPitchYaw(targetPosition - origin);

    if (!_savedAimGraphState) {
        _hadAimActive = actor->GetGraphVariableBool("bAimActive", _previousAimActive);
        _hadAimPitch = actor->GetGraphVariableFloat("aimPitchCurrent", _previousAimPitch);
        _hadAimHeading = actor->GetGraphVariableFloat("aimHeadingCurrent", _previousAimHeading);
        _savedAimGraphState = true;
    }

    actor->SetGraphVariableBool("bAimActive", true);
    actor->SetGraphVariableFloat("aimPitchCurrent", -rotation.x);
    actor->SetGraphVariableFloat("aimHeadingCurrent", actor->GetHeading(false) - rotation.z);
}

void Aimer::RestoreAimGraphState(RE::Actor* a_actor)
{
    if (!a_actor || !_savedAimGraphState)
        return;

    if (_hadAimActive)
        a_actor->SetGraphVariableBool("bAimActive", _previousAimActive);
    if (_hadAimPitch)
        a_actor->SetGraphVariableFloat("aimPitchCurrent", _previousAimPitch);
    if (_hadAimHeading)
        a_actor->SetGraphVariableFloat("aimHeadingCurrent", _previousAimHeading);

    _savedAimGraphState = false;
    _hadAimActive = false;
    _hadAimPitch = false;
    _hadAimHeading = false;
}

void Aimer::ReleaseTDMYawControl()
{
    if (_isAimingTDM && APIs::tdm) {
        APIs::tdm->ReleaseYawControl(APIs::myPluginHandle);
    }
    _isAimingTDM = false;
}

void Aimer::DrawCrosshair(RE::Actor* a_actor, const float a_delta)
{
    if (!a_actor) return;

    if (_aimReferenceBone) {}
    else if (a_actor->GetNodeByName("AnimObjectR"))                 {_aimReferenceBone.reset(a_actor->GetNodeByName("AnimObjectR"));}
    else if (a_actor->GetNodeByName("NPC R UpperarmTwist1 [RUt1]")) {_aimReferenceBone.reset(a_actor->GetNodeByName("NPC R UpperarmTwist1 [RUt1]"));}
    else if (a_actor->GetNodeByName("NPC R UpperArm [RUar]"))       {_aimReferenceBone.reset(a_actor->GetNodeByName("NPC R UpperArm [RUar]"));}
    else if (a_actor->GetNodeByName("NPC Head [Head]"))             {_aimReferenceBone.reset(a_actor->GetNodeByName("NPC Head [Head]"));}
    else    {spdlog::error("can't found aim crosshair reference bone!"); return;}

    auto rawOrigin = _aimReferenceBone ? _aimReferenceBone->world.translate : RE::NiPoint3();
    const float alpha = 1.f - std::exp(-a_delta / smoothTime);
    if (_smoothedOrigin == RE::NiPoint3()) {
        _smoothedOrigin = rawOrigin;
    }
    _smoothedOrigin += (rawOrigin - _smoothedOrigin) * alpha;
    auto origin = _smoothedOrigin;
    auto aimVector = MathUtil::Algebra::PitchYawToVector(a_actor->GetAimAngle(), a_actor->GetAimHeading());
    aimVector.Unitize();
    auto ray = aimVector * kMaxRayLength;
    auto actorHeight = (a_actor->GetBoundMax() - a_actor->GetBoundMin());
    origin += aimVector * actorHeight.Length();
    auto farthestPoint = origin + ray;
    RE::hkVector4 from(origin * havokWorldScale);
    RE::hkVector4 to(farthestPoint * havokWorldScale);
    RE::hkpWorldRayCastInput rcInput(from, to);
    RE::hkpWorldRayCastOutput rcOutput;
    if (!a_actor->parentCell || !a_actor->parentCell->GetbhkWorld() || !a_actor->parentCell->GetbhkWorld()->GetWorld1()) return;
    a_actor->parentCell->GetbhkWorld()->GetWorld1()->CastRay(rcInput, rcOutput);
    auto targetPos = origin + ray * rcOutput.hitFraction;
    const float rayLength = (targetPos - origin).Length();
    const float rangeScalar = std::clamp((kMaxRayLength - rayLength) / kMaxRayLength, 0.0f, 1.0f);
    const float scale = MathUtil::Algebra::Remap(rangeScalar, 0.0f, 1.0f, Config::CrosshairMinDistSize, Config::CrosshairMaxDistSize);
    DebugRenderer::DrawPoint(
        targetPos,
        scale,
        SILVER);
}

void Aimer::Update(float a_delta)
{
    const auto actor = parent && parent->IsValid() ? parent->GetActor() : nullptr;
    if (!actor) return;

    //  keep the TDM yaw pinned to the camera while aiming (PC only)
    if (_isAimingTDM && APIs::tdm) {
        if (auto playerCamera = GetPlayerCamera(); playerCamera) {
            APIs::tdm->SetPlayerYaw(APIs::myPluginHandle, playerCamera->GetRuntimeData2().yaw);
        }
    }

    //  crosshair is drawn only for the local player while it is actually aiming;
    //  with TDM active the yaw control also gates the crosshair (Weapon Throwing parity)
    if (Config::DrawCrosshair && actor->IsPlayerRef()) {
        const auto thrower = parent->GetCapabilityAs<Thrower>();
        const bool isAimingNow = IsAiming() || (thrower && thrower->IsThrowing());
        if (isAimingNow && (!APIs::tdm || _isAimingTDM)) {
            DrawCrosshair(actor, a_delta);
        }
    }
}

void Aimer::HandleAction(const ActionType a_action)
{
    switch (a_action) {
    case ActionType::kAimStart:
        if (!parent->IsInRage() && IsWeaponValid())
            AimStart();
        break;
    case ActionType::kAimStop:
        AimStop(false, false);
        break;
    default:
        break;
    }
}
