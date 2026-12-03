#include "ThrownSmartWeapon.h"
#include "SmartRelicWeapon.h"
#include "Weapons/States/ArrivingState.h"
#include "Weapons/States/HomingState.h"
#include "Actors/BaseActor.h"
#include "Actors/Capabilities/Thrower.h"
#include "Actors/Capabilities/Caller.h"
#include "Actors/Capabilities/Rager.h"
#include "Assets.h"
#include "DebugUtil.h"

ThrownSmartWeapon::ThrownSmartWeapon(SmartRelicWeapon& a_weapon)
    : ThrownWeapon(a_weapon), smartWeapon(a_weapon)
{
    ArrivingWeaponDummyProjectile = smartWeapon.GetArrivingWeaponDummyProjectile();
    ArrivingWeaponDummyAmmo = smartWeapon.GetArrivingWeaponDummyAmmo();
}
ThrownSmartWeapon::~ThrownSmartWeapon()
{
    if (delayedCallTaskID)
        AsyncUtil::TaskManager::GetSingleton().CancelTask(delayedCallTaskID);
}

void ThrownSmartWeapon::SetState(RelicWeaponState::Type a_type)
{
    smartWeapon.SetState(*this, a_type);
}
void ThrownSmartWeapon::SetState(std::unique_ptr<RelicWeaponState> a_state)
{
    if (currentState) {
        currentState->Exit();
    }

    currentState = std::move(a_state);

    if (currentState) {
        currentState->Enter();
        if (projState != ProjectileState::kTransition)
            projState = ProjectileState::kHoming;
    } else {    //  reset
        if (projState == ProjectileState::kHoming ||
            projState == ProjectileState::kTransition)
        {
            projState = ProjectileState::kNone;
        }
        SetThrowState(ThrowState::kNone);
    }
}

void ThrownSmartWeapon::GetPosition(RE::NiPoint3& a_point)
{
    auto callerActor = callerParent ? callerParent->GetActor() : nullptr;
    if (!callerActor) return;

    if (replacedProjectileModel) {
        transformW = GetWorldTransform();
        a_point = transformW.translate * 70.f;
        spdlog::debug("{} coming from weapon projectileModel location.", weap->GetFullName());
    } else if (auto droppedModel = currentReference ? currentReference->GetCurrent3D() : nullptr) {
        transformW = GetWorldTransform();
        a_point = transformW.translate * 70.f;
        spdlog::debug("{} coming from weapon droppedModel location.", weap->GetFullName());
    } else if (stuckedBone) {
        a_point = replacedProjectileModel ? transformW.translate : stuckedBone->world.translate;
        stuckedBone.reset();

        if (stuckedActor) {
#ifdef EXPERIMENTAL_EXTRAARROW
            ObjectUtil::Projectile::DeleteAnExtraArrow(stuckedActor, projectileModel);
#else
            stuckedActor.get()->RemoveExtraArrows3D();
#endif
            spdlog::debug("{}' stucked actor's extra arrows removed", weap->GetFullName());
            stuckedActor.reset();
        } else spdlog::debug("{} not stucked anybody", weap->GetFullName());
    } else if (const auto carrier = GetCarrier(); const auto carrierActor = carrier ? carrier->GetActor() : nullptr) {
        if (auto backWeaponSheathe = carrierActor->GetNodeByName("WeaponBack"); backWeaponSheathe) {
            const auto& backSheatheTransform = backWeaponSheathe->world;
            a_point = backSheatheTransform.translate;
            const auto& rightDir = backSheatheTransform.rotate * rightVec3;
            const auto& backDir = backSheatheTransform.rotate * backVec3;
            velocity = (0.69f * rightDir + 0.31f * backDir) * 2400.f;
            spdlog::debug("{} is coming from back sheathe of {}", weap->GetFullName(), carrierActor->GetName());
        }
    }

    const auto callerPos = callerActor->GetPosition();
    const float dist = callerPos.GetDistance(a_point);
    if (dist > 36000.f) {   // ~42000 is limit
        spdlog::info("{} is too far away from you! ({} m)", weap->GetFullName(), (int)dist / 100);
        auto dir = a_point - callerPos;
        dir.Unitize();
        a_point = callerPos + dir * 36000.f;
    }
}
ActorCapability* ThrownSmartWeapon::GetActiveController() const noexcept
{
    if (IsArriving() && GetCaller()) return GetCaller();
    if (IsHoming() && GetThrower()) return GetThrower();
    return nullptr;
}

bool ThrownSmartWeapon::Call(Caller* a_caller, const bool a_justDestroy, std::optional<float> a_delay)
{
    if (delayedCallTaskID) {
        AsyncUtil::TaskManager::GetSingleton().CancelTask(delayedCallTaskID);
        delayedCallTaskID = 0u;
    }
    caller = a_caller;
    callerParent = caller ? caller->GetParent() : nullptr;
    auto callerActor = callerParent && callerParent->IsValid() ? callerParent->GetActor() : nullptr;
    if (!callerActor) {
        spdlog::debug("caller is invalid");
        return false;
    }

    auto& rHandBone = callerParent->GetRHandBone();
    if (!weap ||
        !rHandBone ||
        !ArrivingWeaponDummyAmmo ||
        !ArrivingWeaponDummyProjectile)
    {
        spdlog::debug("called weapon is invalid");
        return false;
    }

    spdlog::debug("{} is calling...", weap->GetFullName());
    trailRemoveUpdate.Done();

    callerActor->SetGraphVariableBool("bLeviInCatchRange", false);

    if (weaponParentNode) {
        transformPW = weaponParentNode->world;
        transformPL = weaponParentNode->local;
    }

    GetSoundManager().FadeThrowingLoopSounds(369);

    if (a_justDestroy) {
        if (stuckedActor) {
#ifdef EXPERIMENTAL_EXTRAARROW
            ObjectUtil::Projectile::DeleteAnExtraArrow(stuckedActor, projectileModel);
#else
            stuckedActor.get()->RemoveExtraArrows3D();
#endif
            spdlog::debug("{}'s stucked actor's extra arrows removed", weap->GetFullName());
            stuckedActor.reset();
        } else {
            spdlog::debug("{} is not stucked anybody", weap->GetFullName());
        }
        return false;
    }

    if (a_delay.has_value() && a_delay.value() > *g_deltaTime) {
        delayedCallTaskID = AsyncUtil::TaskManager::GetSingleton().AddDelayedTask(a_delay.value(), [this]() {
            delayedCallTaskID = 0u;
            if (this)
                this->Call(caller);
        });
        projState = ProjectileState::kTransition;
        if (auto delayedProjectile = projectileHandle.get().get();
            delayedProjectile && !isDestroyed.load(std::memory_order_acquire) &&
            !delayedProjectile->GetProjectileRuntimeData().flags.all(RE::Projectile::Flags::kDestroyed))
            SetState(RelicWeaponState::Type::kArriving);
        return false;
    }

    bool isProjectileDestroyed = false, isParentsMatching = false, isProjectileActive = false, isProjectileMoving = false;
    projectile = projectileHandle.get().get();
    RE::ExtraDataList* prevProjXList = nullptr;//ExtraDataUtil::GetReferenceExtraList(projectile);
    RE::ExtraDataList* carriedXList = nullptr;
    if (projectile) {
        isParentsMatching     = projectile->GetParentCell() == callerActor->GetParentCell();
        isProjectileDestroyed = projectile->GetProjectileRuntimeData().flags.all(RE::Projectile::Flags::kDestroyed);
        isProjectileActive    = !projectile->GetProjectileRuntimeData().flags.all(RE::Projectile::Flags::kProcessedImpacts);
        isProjectileMoving    = isParentsMatching && isProjectileActive && !isProjectileDestroyed && !isDestroyed.load(std::memory_order_acquire);
    }

    if (!isProjectileMoving) {
        if (projectile) {
            if (projState != ProjectileState::kTransition && projState == ProjectileState::kStucked && projectileModel) {
                constexpr float wobbleDuration = 0.18f;
                Projectile::Manager::GetSingleton()->wobble.emplace_back(projectileModel->world.rotate, projectileHandle, 0.f);
                delayedCallTaskID = AsyncUtil::TaskManager::GetSingleton().AddDelayedTask(wobbleDuration, [this]() {
                    delayedCallTaskID = 0u;
                    if (this)
                        this->Call(caller);
                });
                projState = ProjectileState::kTransition;
                SetState(RelicWeaponState::Type::kArriving);
                spdlog::debug("{} is woobling to leave where it is stucked", weap->GetFullName());
                return false;
            } else {
                if (prevProjXList)
                    carriedXList = ExtraDataUtil::DeepCopyExtraDataList(prevProjXList);
                ResetProjectile();
            }
        }

        RE::NiPoint3 startPoint = position;
        GetPosition(startPoint);
        direction = rHandBone->world.translate - startPoint;
        projectileRotation = MathUtil::Algebra::VectorToPitchYaw(direction);
        SetThrowState(ThrowState::kNone);

        RE::Projectile::LaunchData lData(ArrivingWeaponDummyProjectile, callerActor, startPoint, projectileRotation);
    //    RE::Projectile::LaunchData lData(callerActor, startPoint, projectileRotation, ArrivingWeaponDummyAmmo, weap);

        lData.noDamageOutsideCombat = true; //  can be an option
        lData.weaponSource = weap;

        if (carriedXList) {
            const auto extraEnchCharge = carriedXList->GetByType<RE::ExtraCharge>();
            const auto extraEnch = (extraEnchCharge && extraEnchCharge->charge > 0.f) ? carriedXList->GetByType<RE::ExtraEnchantment>() : nullptr;
            const auto extraPoison = carriedXList->GetByType<RE::ExtraPoison>();
            if (extraPoison)
                lData.poison = extraPoison->poison;
            if (extraEnch)
                lData.enchantItem = extraEnch->enchantment;
        }

        currentGravity.store(ArrivingWeaponDummyProjectile->data.gravity);
        gravityFrozen.store(true);
        RE::ProjectileHandle pHandle;
        if (auto pHandlePtr = RE::Projectile::Launch(&pHandle, lData); pHandlePtr && pHandlePtr->get().get()) {
            projectileHandle = *pHandlePtr;
            launchTime = AsyncUtil::GameTime::GetEngineTime();
            auto arrivingProjectile = pHandlePtr->get().get();
            arrivingProjectile->inGameFormFlags.set(RE::TESForm::InGameFormFlag::kForcedPersistent);

            if (carriedXList) {
                if (auto arrivingXList = ExtraDataUtil::GetReferenceExtraList(arrivingProjectile))
                    ExtraDataUtil::TransferExtraDataList(carriedXList, arrivingXList);
                ExtraDataUtil::FreeExtraDataList(carriedXList);
                carriedXList = nullptr;
            }
            if (!smartWeapon.RebindProjectile(*this, arrivingProjectile, *pHandlePtr))
                return false;
        //    currentReference->Disable();

            if (!IsArriving())
                SetState(RelicWeaponState::Type::kArriving);
            if (projState == ProjectileState::kTransition)
                projState = ProjectileState::kNone;

            spdlog::info("{} is arriving to {}...", weap->GetFullName(), callerActor->GetDisplayFullName());

            projectileModel.reset();
            _modelInitiated = false;
            if (replacedProjectileModel) {
                weaponModelSterilizedCopy = std::move(replacedProjectileModel);
                weaponModelSterilizedCopy->SetMotionType(RE::hkpMotion::MotionType::kKeyframed, true, true, true);
                if (weaponModelSterilizedCopy->parent) {
                    weaponModelSterilizedCopy->parent->DetachChild(weaponModelSterilizedCopy.get());
                    weaponModelSterilizedCopy->parent = nullptr;
                }
            }
        } else {
            spdlog::warn("{} can't arrive to {}", weap->GetFullName(), callerActor->GetDisplayFullName());
            ExtraDataUtil::FreeExtraDataList(carriedXList);
            carriedXList = nullptr;
        }
    } else if (projectile) {
        spdlog::debug("the projectile is already active, changing its state to arriving state...");
        SetThrowState(ThrowState::kNone);
        if (!IsArriving())
            SetState(RelicWeaponState::Type::kArriving);
        if (projState == ProjectileState::kTransition) 
            projState = ProjectileState::kNone;

        spdlog::info("{} is arriving to {}...", weap->GetFullName(), callerActor->GetDisplayFullName());
    }

    lastHitActors.clear();
    lastHitForms.clear();

    targetLocalTranslation = RE::NiPoint3();
    _translationBlended = false;
    _hitTransformApplied = false;
    thrower = nullptr;
    throwerParent = nullptr;
    return true;
}
void ThrownSmartWeapon::Catch(const bool a_justDestroy)
{
    if (delayedCallTaskID) {
        AsyncUtil::TaskManager::GetSingleton().CancelTask(delayedCallTaskID);
        delayedCallTaskID = 0u;
    }
    isPenetrating = false;
    projectile = projectileHandle.get().get();  //  probably unnecessary but just in case.
    auto callerActor = (callerParent && callerParent->IsValid()) ? callerParent->GetActor() : nullptr;
    if (projectile) {
        if (!a_justDestroy && (!callerActor || callerParent->GetRightHandRelic())) {
            resetStateOnUpdate = true;
            caller = nullptr;
            return;
        }

        ResetProjectile();
        if (a_justDestroy) {
            RemoveTrail();
            return;
        }
    }

    if (callerActor) {
        callerActor->SetGraphVariableBool("bLeviInCatchRange", true);

        GetSoundManager().FadeArrivingNearSounds(469);
        GetSoundManager().FadeArrivingLoopSounds(469);
        GetSoundManager().StopArrivingLoopSounds(*g_deltaTime * 3200.f);

        bool success = false;
        if (weap && smartWeapon.droppedWeaponKeep.get().get()) {
        //    callerParent->DoAction(ActionType::kWeaponCall);
    //        callerActor->PickUpObject(currentReference, 1, false, false);
            RE::ExtraDataList* xDataList = ExtraDataUtil::FindExtraListWithUniqueID(smartWeapon.droppedWeaponKeep.get().get(), weap);
            smartWeapon.droppedWeaponKeep.get().get()->RemoveItem(weap, 1, RE::ITEM_REMOVE_REASON::kStoreInContainer, xDataList, callerActor);
            spdlog::debug("{} catched", weap->GetFullName());
            success = true;
        } else if (weap && callerParent == GetCarrier()) {
            spdlog::debug("{} catched from inventory", weap->GetFullName());
            success = true;
        } else spdlog::error("could not find the {}", weap->GetFullName());

        if (success) {
            if (ExtraDataUtil::GetInventoryEntry(callerActor, weap)) {
                callerParent->SetSkipEquipAnim(true);
                callerParent->SetUnequipWhenAnimEnds(false);
                ObjectUtil::Actor::EquipItem(callerActor, weap, callerParent->GetSkipEquipAnim(), 1U, true, false, false);
                ObjectUtil::Actor::ResetEquipAnimationAfter(100, callerActor);
                RE::ShakeCamera(0.3f, position, 0.5f);
                if (callerParent->GetSkipEquipAnim()) callerParent->SetSkipEquipAnim(false);

                SetThrowState(ThrowState::kArrived);

                auto assets = Assets::GetSingleton();
                auto& rHandBone = callerParent->GetRHandBone();
                GetSoundManager().PlayCatchingSounds(reinterpret_cast<RE::NiAVObject**>(&rHandBone));
                if (assets && assets->VFXeffects.handFrost)
                    callerActor->ApplyArtObject(assets->VFXeffects.handFrost, 1.f, nullptr, false, false, rHandBone);

                if (Config::UsePrecisionTrails) {
                    auto animObjectR = callerParent->GetAnimObjectRBone();
                    auto weaponBone = callerParent->GetWeaponBone();
                    if (animObjectR && animObjectR->AsNode() && weaponBone && weaponParentNode) {
                        if (animObjectR == weaponParentNode->parent) {
                            animObjectR->AsNode()->DetachChild(weaponParentNode.get());
                        }
                        animObjectR->AsNode()->AttachChild(weaponParentNode.get());
                        weaponParentNode->local.translate = RE::NiPoint3();
                        auto& localRotation = weaponParentNode->local.rotate;
                        const auto& desiredParentWorldRotate = weaponBone->world.rotate;
                        const auto& parentWorldRotate = animObjectR->world.rotate;
                        localRotation = parentWorldRotate.Transpose() * desiredParentWorldRotate;
                    }
                }

                smartWeapon.ResetCharge(smartWeapon.enchMag, smartWeapon.defaultEnchMag, true);
            }
        }

        if (stuckedBone)   stuckedBone.reset();
        if (stuckedActor)  stuckedActor.reset();
        lastHitActors.clear();
        lastHitForms.clear();
        trailRemoveUpdate.RegisterForUpdate(*g_deltaTime * 2.f, false);
    }
    caller = nullptr;
}

bool ThrownSmartWeapon::OnHit(RE::ArrowProjectile* a_this, RE::hkpAllCdPointCollector* a_AllCdPointCollector)
{
    if (!a_this || projectile != a_this) return false;

    auto& rtData = projectile->GetProjectileRuntimeData();
    if (rtData.livingTime <= 1.69f * *g_deltaTime) return true;

    RE::Actor* shooter = nullptr;
    if (auto shooterRef = rtData.shooter.get()) shooter = shooterRef->As<RE::Actor>();

    bool isSameTarget     = false;
    const bool isHoming   = IsHoming();
    const bool isArriving = IsArriving();

    if (isArriving && Config::DontDamageWhileArrive) return true;
    if (!a_AllCdPointCollector || a_AllCdPointCollector->hits.empty()) return true;
    for (auto& point : a_AllCdPointCollector->hits) {
        auto target = RE::TESHavokUtilities::FindCollidableRef(*point.rootCollidableB);
        if (target == a_this)
            target = RE::TESHavokUtilities::FindCollidableRef(*point.rootCollidableA);

        if (!target || target == a_this)
            continue;

        bool isTargetActor = target ? target->formType == RE::FormType::ActorCharacter : false;
        const auto victim = target ? target->As<RE::Actor>() : nullptr;

        if (!isTargetActor && lastHitForms.Contains(target->GetHandle())) isSameTarget = true;
        else if (victim && shooter && victim != shooter) {
            if (lastHitActors.Contains(victim->GetHandle())) isSameTarget = true;
            if (!victim->IsDead()) {
                if (isHoming) {
                    auto homingState = GetCurrentState() ? GetCurrentState()->As<HomingState>() : nullptr;
                    if (homingState && victim == homingState->GetNextTarget() && rtData.livingTime > 0.5f) {
                        homingState->OnHit(victim);
                        spdlog::debug("{} is hit to {} ({:8x}) and passed through while homing", projectile->GetName(), target ? target->GetName() : "NULL",  target ? target->formID : 0x0);
                    }
                } else if (isArriving && !isSameTarget) {
                    auto arrivingState = GetCurrentState() ? GetCurrentState()->As<ArrivingState>() : nullptr;
                    if (arrivingState && victim == arrivingState->GetNextTarget() && rtData.livingTime > 0.5f) {
                        arrivingState->OnHit(victim);
                        spdlog::debug("{} is hit to {} ({:8x}) and passed through while arriving", projectile->GetName(), target ? target->GetName() : "NULL",  target ? target->formID : 0x0);
                    }
                } //else if (isPenetrating && !isSameTarget) {
                //    ObjectUtil::Actor::ProcessHitImpl(shooter, victim, projectile, false);
                //}

                if (!isArriving) stuckedActor = victim->GetHandle();

                if (weap && ench && ench->effects[0])
                    ObjectUtil::Enchantment::ChargeInventoryWeapon(shooter, weap, -ench->effects[0]->effectItem.magnitude);

                if (!isArriving && throwerParent) {
                    shooter->UseSkill(RE::ActorValue::kArchery, 1.8f, rtData.weaponSource);

                    throwerParent->RestoreRage(Config::RageBuffRate->value * 0.25f, true);
                }
            }
        }

        if (weaponParentNode && weaponParentNode->parent) {
            _hitTransformApplied = true;
            if (rotationType == RotationType::kNone) {
                break;
            }
            auto& localRotate = weaponParentNode->local.rotate;
            RE::NiPoint3 angles; localRotate.ToEulerAnglesXYZ(angles);
            auto surfaceNormal = MathUtil::Algebra::MatrixToVector3(point.contact.separatingNormal); surfaceNormal.Unitize();
            angles.z = Config::HitRotationZ;
        //    angles.z = std::atan2(localTarget.x, localTarget.y) + Config::HitRotationZ;   // wrong
            localRotate.SetEulerAnglesXYZ(angles);
            hitLocalRotation = localRotate;

            if (projectile && projectileModel) {
                projectile->Update3DPosition(true);
                MathUtil::Algebra::SetRotationMatrix(projectileModel->local.rotate, -direction.x, direction.y, direction.z);
            }
            if (Config::DebugModeOpen) {
                constexpr float duration = 6.f;
                const auto hitPoint = MathUtil::Algebra::HkVectorToNiPoint(point.contact.position) / havokWorldScale;
                const auto directionPoint = hitPoint + 60.f * direction;
                AsyncUtil::TaskManager::GetSingleton().AddPerFrameTask(
                    duration,
                    [hitPoint, directionPoint]() {
                        DebugRenderer::DrawLine(hitPoint, directionPoint, GRAY);
                    }
                );
                const auto surfaceNormalPoint = hitPoint + 30.f * MathUtil::Algebra::HkVectorToNiPoint(surfaceNormal);
                AsyncUtil::TaskManager::GetSingleton().AddPerFrameTask(
                    duration,
                    [hitPoint, surfaceNormalPoint]() {
                        DebugRenderer::DrawLine(hitPoint, surfaceNormalPoint, GOLD);
                    }
                );
                const auto hitRotationPoint = hitPoint - 30.f * (localRotate * frontVec3);
                AsyncUtil::TaskManager::GetSingleton().AddPerFrameTask(
                    duration,
                    [hitPoint, hitRotationPoint]() {
                        DebugRenderer::DrawLine(hitPoint, hitRotationPoint, ICEBLUE);
                    }
                );
            }
            spdlog::info("hit rotation is {}, {}, {}", angles.x, angles.y, angles.z);
        }
        break;
    }

    if (isSameTarget || isArriving || isHoming) {
        return true;
    }

    if (GetThrowState() == ThrowState::kThrown) SetThrowState(ThrowState::kCanArrive);

    return false;
}
void ThrownSmartWeapon::PostImpact(RE::ArrowProjectile* a_this, RE::Projectile::ImpactData* a_impactData, RE::TESObjectREFR* a_target, RE::NiPoint3* a_targetLoc, RE::NiPoint3* a_velocity, RE::hkpCollidable* a_collidable)
{
    if (!a_this || projectile != a_this || !a_impactData) return;

    const bool isTargetActor = a_target ? a_target->formType == RE::FormType::ActorCharacter : false;
    const auto victim = isTargetActor ? a_target->As<RE::Actor>() : nullptr;
    auto& rtDataMissile = a_this->GetMissileRuntimeData();
    auto& rtData = a_this->GetProjectileRuntimeData();
//    auto shooter = rtData.shooter ? rtData.shooter.get()->As<RE::Actor>() : nullptr;

//    currentReference->Enable(false);
//    std::jthread thread([=](){
//        RE::NiAVObject* droppedWeaponModel = nullptr;
//        while (droppedWeaponModel == nullptr || droppedWeaponModel->parent == nullptr) droppedWeaponModel = currentReference->GetCurrent3D();
//        if (droppedWeaponModel && replacedProjectileModel && droppedWeaponModel->parent) {
//            placeWeaponUpdate.RegisterForUpdate(0.f, true);
//        }
//    });
//    thread.detach();
//        placeWeaponUpdate.RegisterForUpdate(*g_deltaTime, true);

//    if (favoriteData)
//        currentReference->extraList.Add(favoriteData);
            //    currentReference->Set3D(replacedProjectileModel.get());
    bool stopSounds = true;

    if (isTargetActor) lastHitActors.Push(victim->GetHandle());
    else if (a_target) lastHitForms.Push(a_target->GetHandle());

    const bool itWillStick  = rtDataMissile.impactResult == RE::ImpactResult::kStick;
    const bool itWillBounce = rtDataMissile.impactResult == RE::ImpactResult::kBounce;
    if (itWillStick) {
        if (victim) {
            auto victimAVO = victim->AsActorValueOwner();
            if (victimAVO && rtData.weaponDamage > (victimAVO->GetActorValue(RE::ActorValue::kHealth) / 10.f)) {
                const auto power = rtData.power;
                const auto hitDirection = direction;
                SKSE::GetTaskInterface()->AddTask([victim, power, hitDirection]() {
                    ObjectUtil::Actor::PushActorAway(victim, power, hitDirection);
                });
            }
            if (victimAVO)
                spdlog::debug("victim health: {} damage: {}!", victimAVO->GetActorValue(RE::ActorValue::kHealth), rtData.weaponDamage);
            stuckedActor = victim->GetHandle();
        }
        stuckedBone.reset(a_impactData->damageRootNode);
    //    for (auto& impact : rtData.impacts) if (impact) impact->impactResult = RE::ImpactResult::kStick;
        spdlog::debug("{} is sticked to {}!", projectile->GetName(), stuckedBone ? stuckedBone->name : "NULL");
    } else if (itWillBounce) {
    //    for (auto& impact : rtData.impacts) if (impact) impact->impactResult = RE::ImpactResult::kBounce;
        spdlog::debug("{} is bounced from {}!", projectile->GetName(), a_impactData->damageRootNode ? a_impactData->damageRootNode->name : "NULL");
    }

    if (stopSounds)
        GetSoundManager().FadeThrowingLoopSounds(369);

    switch (rtDataMissile.impactResult) {
    case RE::ImpactResult::kBounce:  projState = ProjectileState::kHavok;   break;
    case RE::ImpactResult::kStick:   projState = ProjectileState::kStucked; break;
    case RE::ImpactResult::kDestroy: projState = ProjectileState::kNone;    break;
    case RE::ImpactResult::kImpale:  projState = ProjectileState::kNone;    break;
    case RE::ImpactResult::kNone:    projState = ProjectileState::kNone;    break;
    default: projState = ProjectileState::kNone; break;
    }

}
void ThrownSmartWeapon::OnTrailDelete()
{
    if (weaponParentNode) {
        if (weaponParentNode->parent) {
            weaponParentNode->parent->DetachChild(weaponParentNode.get());
            weaponParentNode->parent = nullptr;
        }
        weaponParentNode.reset();
    }
}
void ThrownSmartWeapon::Update(float a_delta)
{
    ThrownWeapon::Update(a_delta);
    if (resetStateOnUpdate) {
        if (currentState) {
            currentState->Exit();
            currentState.reset();
        }
        resetStateOnUpdate = false;
    } else if (!projectile && currentState) {
        currentState->Exit();
        currentState.reset();
    }
    if (Config::DebugModeOpen) {
        if (replacedProjectileModel) {
            const auto& world = replacedProjectileModel->world;
            auto forward = world.rotate * frontVec3; forward.Unitize();
            const auto& start = world.translate;
            const auto& end = world.translate + forward * 30.f / 2.f;
            DebugRenderer::DrawPoint(start, 5.f, RED);
            DebugRenderer::DrawPoint(end, 5.f, RED);
            DebugRenderer::DrawLine(start, end, RED);
        }
        if (projectileModel) {
            const auto& world = projectileModel->world;
            auto forward = world.rotate * frontVec3; forward.Unitize();
            const auto& start = world.translate;
            const auto& end = world.translate + forward * 30.f / 2.f;
            DebugRenderer::DrawPoint(start, 5.f, CYAN);
            DebugRenderer::DrawPoint(end, 5.f, CYAN);
            DebugRenderer::DrawLine(start, end, CYAN);
        }
        if (weaponParentNode) {
            const auto& world = weaponParentNode->world;
            auto forward = world.rotate * frontVec3; forward.Unitize();
            const auto& start = world.translate;
            const auto& end = world.translate + forward * 30.f / 2.f;
            DebugRenderer::DrawPoint(start, 5.f, YELLOW);
            DebugRenderer::DrawPoint(end, 5.f, YELLOW);
            DebugRenderer::DrawLine(start, end, YELLOW);
        }
    }
}
void ThrownSmartWeapon::UpdateProjectile(RE::Projectile* a_this, float a_delta)
{
    ThrownWeapon::UpdateProjectile(a_this, a_delta);
    if (currentState) {
        auto const state  = currentState.get();
        const auto status = currentState->Update(a_delta);
        if (status > RelicWeaponState::Status::kRunning && currentState.get() == state) {
            currentState->Exit();
            currentState.reset();
            resetStateOnUpdate = false;
        }
    }
}
