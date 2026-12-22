#pragma once

#include "ActorCapability.h"
#include "Types.h"

class BaseActor;
class Thrower;

class Aimer : public ActorCapability
{
public:
    inline static constexpr auto kType = ActorType::kAimer;

    Aimer() = default;
    virtual ~Aimer() = default;

    void OnAttach(BaseActor* a_actor) override;
    void OnDetach(BaseActor* a_actor) override;

    void Update(float a_delta) override;
    void HandleAction(const ActionType a_action) override;

    [[nodiscard]] ActorType GetType() const override { return ActorType::kAimer; }
    [[nodiscard]] bool IsActive() const override;

    void AimStart();
    void AimStop(const bool a_fromAnimEvent = false, const bool a_forced = false);
    void AimAt(RE::Actor* a_target);

    [[nodiscard]] bool IsAiming() const;
    [[nodiscard]] bool IsWantAim() const;
    void SetWantAim(const bool a_wantAim) { _isWantAim = a_wantAim; }

    [[nodiscard]] bool IsWeaponValid() const;
    [[nodiscard]] bool IsActorValid() const;
    [[nodiscard]] bool IsAimingTDM() const { return _isAimingTDM; }
    [[nodiscard]] bool IsWantAimByButton() const { return _isWantAim; }

    void ReleaseTDMYawControl();

    inline static bool isYawRequestFine = false;

    static constexpr float smoothTime = 0.169f;

protected:
    void DrawCrosshair(RE::Actor* a_actor, const float a_delta);
    void RestoreAimGraphState(RE::Actor* a_actor);

    bool _isWantAim = false;
    bool _isAimingTDM = false;
    bool _isConflicting = false;
    float _savedSpeedMult = -1.f;
    bool _savedAimGraphState = false;
    bool _hadAimActive = false;
    bool _hadAimPitch = false;
    bool _hadAimHeading = false;
    bool _previousAimActive = false;
    float _previousAimPitch = 0.f;
    float _previousAimHeading = 0.f;

    RE::NiPointer<RE::NiAVObject> _aimReferenceBone;
    RE::NiPoint3 _smoothedOrigin;
};
