#include "ThrownSmartWeapon.h"
#include "SmartRelicWeapon.h"
#include "Weapons/States/ArrivingState.h"
#include "Weapons/States/HomingState.h"
#include "Actors/BaseActor.h"
#include "Actors/Capabilities/Thrower.h"
#include "Actors/Capabilities/Caller.h"
#include "Actors/Capabilities/Rager.h"
#include "Actors/Capabilities/Charger.h"
#include "RelicManager.h"
#include "Assets.h"
#include "DebugUtil.h"
#include "util.h"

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

static bool FindCellLinkPoint(RE::TESObjectCELL* a_from, RE::TESObjectCELL* a_to, const RE::NiPoint3& a_reference, RE::NiPoint3& a_out)
{
    const bool toInterior = a_to->IsInteriorCell();
    const bool fromInterior = a_from->IsInteriorCell();
    auto doorCell = toInterior ? a_to : a_from;

    bool found = false;
    float bestDistance = FLT_MAX;
    doorCell->ForEachReference([&](RE::TESObjectREFR* a_ref) {
        auto xTeleport = a_ref ? a_ref->extraList.GetByType<RE::ExtraTeleport>() : nullptr;
        auto teleportData = xTeleport ? xTeleport->teleportData : nullptr;
        if (!teleportData)
            return RE::BSContainer::ForEachResult::kContinue;

        auto linkedDoor = teleportData->linkedDoor.get();
        auto linkedCell = linkedDoor ? linkedDoor->GetParentCell() : nullptr;

        float distance = 0.f;
        RE::NiPoint3 candidate;
        if (toInterior && fromInterior) {
            if (linkedCell != a_from)
                return RE::BSContainer::ForEachResult::kContinue;
            candidate = a_ref->GetPosition();
        } else if (toInterior) {
            if (linkedCell && linkedCell->IsInteriorCell())
                return RE::BSContainer::ForEachResult::kContinue;
            candidate = a_ref->GetPosition();
            distance = teleportData->position.GetDistance(a_reference);
        } else {
            if (linkedCell && linkedCell->IsInteriorCell())
                return RE::BSContainer::ForEachResult::kContinue;
            candidate = teleportData->position;
            distance = candidate.GetDistance(a_reference);
        }

        if (distance < bestDistance) {
            bestDistance = distance;
            a_out = candidate + RE::NiPoint3(0.f, 0.f, 70.f);
            found = true;
        }
        return RE::BSContainer::ForEachResult::kContinue;
    });
    return found;
}

void ThrownSmartWeapon::GetPosition(RE::NiPoint3& a_point)
{
    auto callerActor = callerParent ? callerParent->GetActor() : nullptr;
    if (!callerActor) return;

    a_point = callerActor->GetPosition();
    RE::TESObjectCELL* sourceCell = nullptr;

    auto activeProjectile = projectileHandle.get().get();
    if (activeProjectile && activeProjectile == projectile && !isDestroyed.load(std::memory_order_acquire)
        && !activeProjectile->GetProjectileRuntimeData().flags.all(RE::Projectile::Flags::kDestroyed)) {
        a_point = activeProjectile->data.location;
        sourceCell = activeProjectile->GetParentCell();
        spdlog::debug("{} coming from active projectile runtime position.", weap->GetFullName());
    } else if (smartWeapon.ValidateCurrentReference()) {
        sourceCell = currentReference->GetParentCell();
        if (currentReference->GetCurrent3D()) {
            transformW = GetWorldTransform();
            a_point = transformW.translate * 70.f;
        } else {
            a_point = currentReference->GetPosition();
        }
        spdlog::debug("{} coming from dropped reference {:08X}.", weap->GetFullName(), currentReference->formID);
    } else if (stuckedBone) {
        a_point = stuckedBone->world.translate;
        spdlog::debug("{} coming from stucked bone {}.", weap->GetFullName(), stuckedBone->name);
        stuckedBone.reset();

        sourceCell = stuckedCellID ? RE::TESForm::LookupByID<RE::TESObjectCELL>(stuckedCellID) : nullptr;
        if (auto stuckedActorPtr = stuckedActor.get(); stuckedActorPtr && stuckedActorPtr->GetParentCell())
            sourceCell = stuckedActorPtr->GetParentCell();
        stuckedCellID = 0u;

        if (stuckedActor) {
            if (auto stuckedActorPtr = stuckedActor.get()) {
#ifdef EXPERIMENTAL_EXTRAARROW
                ObjectUtil::Projectile::DeleteAnExtraArrow(stuckedActor, projectileModel);
#else
                stuckedActorPtr->RemoveExtraArrows3D();
#endif
                spdlog::debug("{}' stucked actor's extra arrows removed", weap->GetFullName());
            } else spdlog::debug("{}' stucked actor is no longer available", weap->GetFullName());
            stuckedActor.reset();
        } else spdlog::debug("{} not stucked anybody", weap->GetFullName());
    } else if (replacedProjectileModel) {
        transformW = GetWorldTransform();
        a_point = transformW.translate * 70.f;
        spdlog::debug("{} coming from weapon projectileModel location.", weap->GetFullName());
    } else {
        auto sourceParent = GetCarrier();
        auto sourceActor = sourceParent && sourceParent->IsValid() ? sourceParent->GetActor() : nullptr;
        if (!sourceActor) {
            auto lastWielder = weapon.GetLastWielder();
            sourceActor = lastWielder && lastWielder->IsValid() ? lastWielder->GetActor() : nullptr;
        }

        if (sourceActor) {
            if (auto backWeaponSheathe = sourceActor->GetNodeByName("WeaponBack")) {
                const auto& backSheatheTransform = backWeaponSheathe->world;
                a_point = backSheatheTransform.translate;
                const auto& rightDir = backSheatheTransform.rotate * rightVec3;
                const auto& backDir = backSheatheTransform.rotate * backVec3;
                velocity = (0.69f * rightDir + 0.31f * backDir) * 2400.f;
                spdlog::debug("{} is coming from back sheathe of {}", weap->GetFullName(), sourceActor->GetName());
            } else {
                a_point = sourceActor->GetPosition();
                spdlog::debug("{} is coming from carrier position of {}", weap->GetFullName(), sourceActor->GetName());
            }
        } else {
            spdlog::warn("{} has no dropped reference or carrier; recall starts at caller position", weap->GetFullName());
        }
    }

    if (!sourceCell) {
        const auto sourceCellID = recallSourceCellID ? recallSourceCellID : stuckedCellID;
        sourceCell = sourceCellID ? RE::TESForm::LookupByID<RE::TESObjectCELL>(sourceCellID) : nullptr;
    }
    recallSourceCellID = 0u;
    stuckedCellID = 0u;

    const auto callerPos = callerActor->GetPosition();
    if (auto callerCell = callerActor->GetParentCell();
        sourceCell && callerCell && sourceCell != callerCell &&
        (sourceCell->IsInteriorCell() || callerCell->IsInteriorCell()))
    {
        const auto& reference = callerCell->IsInteriorCell() ? a_point : callerPos;
        RE::NiPoint3 linkPoint;
        if (FindCellLinkPoint(sourceCell, callerCell, reference, linkPoint)) {
            a_point = linkPoint;
            spdlog::debug("{} is coming through the door linking {} to {}.", weap->GetFullName(), sourceCell->GetFormID(), callerCell->GetFormID());
        } else {
            a_point = callerPos + RE::NiPoint3(0.f, 0.f, 100.f);
            spdlog::debug("{} has no door link between cells {:08X} and {:08X}; coming from above the caller.", weap->GetFullName(), sourceCell->GetFormID(), callerCell->GetFormID());
        }
    }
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
    const auto previousCaller = caller;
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
            if (auto stuckedActorPtr = stuckedActor.get()) {
#ifdef EXPERIMENTAL_EXTRAARROW
                ObjectUtil::Projectile::DeleteAnExtraArrow(stuckedActor, projectileModel);
#else
                stuckedActorPtr->RemoveExtraArrows3D();
#endif
                spdlog::debug("{}'s stucked actor's extra arrows removed", weap->GetFullName());
            } else spdlog::debug("{}'s stucked actor is no longer available", weap->GetFullName());
            stuckedActor.reset();
        } else {
            spdlog::debug("{} is not stucked anybody", weap->GetFullName());
        }
        return false;
    }

    if (a_delay.has_value() && a_delay.value() > *g_deltaTime) {
        auto delayedReference = smartWeapon.ValidateCurrentReference() ? currentReference : nullptr;
        spdlog::debug("{} recall delayed {:.3f}s by {} (reference {:08X}, enabled {}, 3D {:p})",
            weap->GetFullName(), a_delay.value(), callerActor->GetName(), delayedReference ? delayedReference->formID : 0u,
            delayedReference ? !delayedReference->IsDisabled() : false,
            static_cast<const void*>(delayedReference ? delayedReference->GetCurrent3D() : nullptr));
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
        auto droppedReference = smartWeapon.ValidateCurrentReference() ? currentReference : nullptr;
        const RE::NiPointer<RE::NiAVObject> droppedReferenceModelPtr(droppedReference ? droppedReference->GetCurrent3D() : nullptr);
        const auto droppedReferenceModel = droppedReferenceModelPtr.get();
        if (droppedReference)
            spdlog::debug("{} recall source: dropped reference {:08X}, enabled: {}, 3D: {:p}, cached model: {:p}", weap->GetFullName(), droppedReference->formID, !droppedReference->IsDisabled(), static_cast<const void*>(droppedReferenceModel), static_cast<const void*>(smartWeapon.GetCachedWeaponModel().get()));
        const auto releaseDroppedModel = [this]() {
            if (weaponParentNode && weaponParentNode->parent) {
                weaponParentNode->parent->DetachChild(weaponParentNode.get());
                weaponParentNode->parent = nullptr;
            }
            weaponParentNode.reset();
            if (replacedProjectileModel && replacedProjectileModel->parent) {
                replacedProjectileModel->parent->DetachChild(replacedProjectileModel.get());
                replacedProjectileModel->parent = nullptr;
            }
            replacedProjectileModel.reset();
            weaponModelSterilizedCopy.reset();
        };
        if (projectile) {
            if (auto projectileCell = projectile->GetParentCell())
                recallSourceCellID = projectileCell->GetFormID();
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

        if (droppedReference)
            releaseDroppedModel();

        RE::NiPoint3 startPoint = position;
        GetPosition(startPoint);

        bool modelReady = weaponModelSterilizedCopy || replacedProjectileModel;
        if (!modelReady && !droppedReferenceModel && !stuckedBone) {
            auto sourceParent = smartWeapon.GetCarrier();
            auto sourceActor = sourceParent && sourceParent->IsValid() ? sourceParent->GetActor() : nullptr;
            if (sourceActor && (sourceActor->GetEquippedObject(false) == weap || sourceActor->GetEquippedObject(true) == weap)) {
                auto sourceWeaponBone = sourceParent->GetWeaponBone();
                if (sourceWeaponBone && PrepareWeaponModel(sourceWeaponBone)) {
                    const auto previousCache = smartWeapon.GetCachedWeaponModel().get();
                    const auto cacheUpdated = smartWeapon.CacheWeaponModel(sourceWeaponBone);
                    modelReady = true;
                    spdlog::debug("{} recall uses live weapon model from {} at {:p}, cache updated {}, previous cache {:p}",
                        weap->GetFullName(), sourceActor->GetName(), static_cast<const void*>(sourceWeaponBone), cacheUpdated,
                        static_cast<const void*>(previousCache));
                }
            }
        }
        if (!modelReady && smartWeapon.GetCachedWeaponModel())
            modelReady = PrepareWeaponModel();
        if (!modelReady && droppedReferenceModel) {
            spdlog::debug("{} is preparing its recall model from dropped reference {:08X}", weap->GetFullName(), droppedReference ? droppedReference->formID : 0u);
            modelReady = PrepareWeaponModel(droppedReferenceModel);
            if (modelReady)
                ObjectUtil::Node::RemoveCollisionObjects(weaponModelSterilizedCopy.get());
        }
        if (!modelReady) {
            if (carriedXList)
                ExtraDataUtil::FreeExtraDataList(carriedXList);
            spdlog::error("{} recall cancelled: no usable model (dropped reference {:08X}, dropped 3D: {:p}, cached model: {:p})", weap->GetFullName(), droppedReference ? droppedReference->formID : 0u, static_cast<const void*>(droppedReferenceModel), static_cast<const void*>(smartWeapon.GetCachedWeaponModel().get()));
            return false;
        }
        if (currentState) {
            currentState->Exit();
            currentState.reset();
        }
        projState = ProjectileState::kNone;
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
            if (!arrivingProjectile->Get3D2()) {
                const auto loaded3D = arrivingProjectile->Load3D(false);
                spdlog::debug("{} recall projectile 3D load: {}, secondary node: {}", weap->GetFullName(), loaded3D != nullptr, arrivingProjectile->Get3D2() != nullptr);
            }

            if (carriedXList) {
                if (auto arrivingXList = ExtraDataUtil::GetReferenceExtraList(arrivingProjectile))
                    ExtraDataUtil::TransferExtraDataList(carriedXList, arrivingXList);
                ExtraDataUtil::FreeExtraDataList(carriedXList);
                carriedXList = nullptr;
            }
            if (!smartWeapon.RebindProjectile(*this, arrivingProjectile, *pHandlePtr))
                return false;
            if (droppedReference) {
                spdlog::debug("{} disabling dropped reference {:08X} after projectile rebind (enabled {}, 3D {:p})",
                    weap->GetFullName(), droppedReference->formID, !droppedReference->IsDisabled(),
                    static_cast<const void*>(droppedReference->GetCurrent3D()));
                if (!droppedReference->IsDisabled())
                    droppedReference->Disable();
                spdlog::debug("{} dropped reference {:08X} after disable (enabled {}, 3D {:p})",
                    weap->GetFullName(), droppedReference->formID, !droppedReference->IsDisabled(),
                    static_cast<const void*>(droppedReference->GetCurrent3D()));
            }

            if (replacedProjectileModel) {
                weaponModelSterilizedCopy = std::move(replacedProjectileModel);
                weaponModelSterilizedCopy->SetMotionType(RE::hkpMotion::MotionType::kKeyframed, true, true, true);
                if (weaponModelSterilizedCopy->parent) {
                    weaponModelSterilizedCopy->parent->DetachChild(weaponModelSterilizedCopy.get());
                    weaponModelSterilizedCopy->parent = nullptr;
                }
            }
            if (weaponParentNode) {
                if (weaponParentNode->parent) {
                    weaponParentNode->parent->DetachChild(weaponParentNode.get());
                    weaponParentNode->parent = nullptr;
                }
                weaponParentNode.reset();
            }
            projectileModel.reset();
            _modelInitiated = false;

            SetState(RelicWeaponState::Type::kArriving);

            spdlog::info("{} is arriving to {}...", weap->GetFullName(), callerActor->GetDisplayFullName());
        } else {
            spdlog::warn("{} can't arrive to {}", weap->GetFullName(), callerActor->GetDisplayFullName());
            ExtraDataUtil::FreeExtraDataList(carriedXList);
            carriedXList = nullptr;
        }
    } else if (projectile) {
        spdlog::debug("the projectile is already active, changing its state to arriving state...");
        SetThrowState(ThrowState::kNone);
        if (!IsArriving() || previousCaller != caller)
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
bool ThrownSmartWeapon::HoldsWeapon(RE::TESObjectREFR* a_container) const
{
    if (!a_container || !weap)
        return false;
    const auto inventory = a_container->GetInventory([this](RE::TESBoundObject& a_object) { return &a_object == weap; });
    const auto it = inventory.find(weap);
    return it != inventory.end() && it->second.first > 0;
}
bool ThrownSmartWeapon::IsIncomingTo(const BaseActor& a_actor) const noexcept
{
    if (!caller || caller->GetParent() != &a_actor)
        return false;
    return IsArriving() || delayedCallTaskID != 0u || catchPending.load(std::memory_order_acquire);
}
bool ThrownSmartWeapon::QueueCatch()
{
    bool expected = false;
    if (!catchPending.compare_exchange_strong(expected, true, std::memory_order_acq_rel))
        return true;

    catchReady.store(false, std::memory_order_release);
    const auto relicIdentity = smartWeapon.relicIdentity;
    const auto requestedHandle = projectileHandle;
    AsyncUtil::TaskManager::GetSingleton().AddDelayedTask(0.f, [relicIdentity, requestedHandle]() {
        ProcessQueuedCatch(relicIdentity, requestedHandle);
    });
    return true;
}
void ThrownSmartWeapon::ProcessQueuedCatch(const std::uint64_t a_relicIdentity, RE::ProjectileHandle a_projectileHandle, const std::uint32_t a_attempt)
{
    auto relic = RelicManager::GetSingleton()->GetActiveRelic(a_relicIdentity);
    auto smartRelic = relic ? relic->As<SmartRelicWeapon>() : nullptr;
    if (!smartRelic) return;

    const auto requestedProjectile = a_projectileHandle.get().get();
    if (!requestedProjectile) {
        if (auto runtime = smartRelic->GetLastThrownSmartWeapon(); runtime && !runtime->projectileHandle.get().get())
            runtime->catchPending.store(false, std::memory_order_release);
        return;
    }

    auto runtime = smartRelic->GetThrownWeapon(requestedProjectile);
    auto smartRuntime = runtime ? runtime->As<ThrownSmartWeapon>() : nullptr;
    if (!smartRuntime) return;
    if (smartRuntime->projectileHandle.get().get() != requestedProjectile) {
        smartRuntime->catchPending.store(false, std::memory_order_release);
        return;
    }

    if (!smartRuntime->catchReady.load(std::memory_order_acquire)) {
        if (a_attempt >= 100u) {
            smartRuntime->catchPending.store(false, std::memory_order_release);
            spdlog::error("{} catch was cancelled because its projectile state did not settle", smartRuntime->weap->GetFullName());
            return;
        }
        AsyncUtil::TaskManager::GetSingleton().AddDelayedTask(0.f, [a_relicIdentity, a_projectileHandle, a_attempt]() {
            ProcessQueuedCatch(a_relicIdentity, a_projectileHandle, a_attempt + 1u);
        });
        return;
    }

    smartRuntime->Catch();
}
void ThrownSmartWeapon::Catch(const bool a_justDestroy)
{
    catchPending.store(false, std::memory_order_release);
    catchReady.store(false, std::memory_order_release);
    catchReadyTime.store(0.f, std::memory_order_release);
    if (delayedCallTaskID) {
        AsyncUtil::TaskManager::GetSingleton().CancelTask(delayedCallTaskID);
        delayedCallTaskID = 0u;
    }
    isPenetrating = false;
    projectile = projectileHandle.get().get();  //  probably unnecessary but just in case.
    auto callerActor = (callerParent && callerParent->IsValid()) ? callerParent->GetActor() : nullptr;
    if (projectile) {
        if (!a_justDestroy && (!callerActor || callerParent->GetRightHandRelic())) {
            if (ArrivingWeaponDummyProjectile)
                currentGravity.store(ArrivingWeaponDummyProjectile->data.gravity, std::memory_order_relaxed);
            gravityFrozen.store(false, std::memory_order_relaxed);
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
        bool inventoryTransferred = false;
        const auto getInventoryCount = [this](RE::TESObjectREFR* a_container) {
            if (!a_container || !weap)
                return 0;
            const auto inventory = a_container->GetInventory([this](RE::TESBoundObject& a_object) { return &a_object == weap; });
            const auto it = inventory.find(weap);
            return it != inventory.end() ? it->second.first : 0;
        };
        const auto getCaughtIdentityList = [this, callerActor](const std::uint16_t a_uniqueID, RE::ExtraDataList* a_sourceList, const ExtraDataUtil::InventoryExtraListSnapshot& a_previousLists) -> RE::ExtraDataList* {
            return ExtraDataUtil::FindTransferredExtraList(callerActor, weap, a_sourceList, a_previousLists, a_uniqueID);
        };
        const auto logCaughtIdentityLists = [this, callerActor](const ExtraDataUtil::InventoryExtraListSnapshot& a_previousLists) {
            auto entry = ExtraDataUtil::GetInventoryEntry(callerActor, weap);
            if (!entry || !entry->extraLists)
                return;
            std::uint32_t newListCount = 0u;
            for (auto* xList : *entry->extraLists) {
                if (!xList)
                    continue;
                const bool isNew = std::find(a_previousLists.begin(), a_previousLists.end(), xList) == a_previousLists.end();
                if (isNew)
                    ++newListCount;
                const auto xUID = xList->GetByType<RE::ExtraUniqueID>();
                spdlog::debug("{} catch inventory list {:p}: new {}, base {:08X}, UID {:04X}, marker {}, worn {}",
                    weap->GetFullName(), static_cast<void*>(xList), isNew, xUID ? xUID->baseID : 0u,
                    xUID ? xUID->uniqueID : 0u, xUID ? xUID->pad16 : 0u, ExtraDataUtil::IsWornList(xList));
            }
            spdlog::error("{} catch inventory identity unresolved: count delta {}, extra lists {}, new lists {}",
                weap->GetFullName(), entry->countDelta, entry->extraLists->size(), newListCount);
        };
        RE::ExtraDataList* caughtIdentityList = nullptr;
        const auto lastWielder = smartWeapon.GetLastWielder();
        const auto lastWielderActor = lastWielder && lastWielder != callerParent && lastWielder->IsValid() ? lastWielder->GetActor() : nullptr;
        if (weap && smartWeapon.ValidateCurrentReference()) {
            auto droppedReference = currentReference;
            const auto droppedReferenceID = droppedReference->formID;
            const auto expectedUniqueID = static_cast<std::uint16_t>(smartWeapon.relicIdentity & 0xFFFFu);
            auto* droppedExtraList = &droppedReference->extraList;
            const auto droppedReferenceHandle = droppedReference->CreateRefHandle();
            const auto inventoryCount = getInventoryCount(callerActor);
            const auto previousLists = ExtraDataUtil::GetInventoryExtraListSnapshot(callerActor, weap);

            if (!ExtraDataUtil::SetRelicIdentity(droppedExtraList, weap->formID, expectedUniqueID))
                spdlog::error("{} identity {:04X} could not be stamped onto dropped reference {:08X}",
                    weap->GetFullName(), expectedUniqueID, droppedReferenceID);
            callerActor->PickUpObject(droppedReference, 1, false, false);

            if (!ExtraDataUtil::GetInventoryEntry(callerActor, weap)) {
                if (auto stillDroppedReference = droppedReferenceHandle.get().get()) {
                    if (stillDroppedReference->IsDisabled())
                        stillDroppedReference->Enable(false);
                    callerActor->PickUpObject(stillDroppedReference, 1, false, false);
                }
            }

            if (auto inventoryEntry = ExtraDataUtil::GetInventoryEntry(callerActor, weap)) {
                inventoryTransferred = getInventoryCount(callerActor) > inventoryCount;
                caughtIdentityList = getCaughtIdentityList(expectedUniqueID, droppedExtraList, previousLists);
                if (!caughtIdentityList)
                    caughtIdentityList = ExtraDataUtil::FindExactRelicExtraList(callerActor, weap, expectedUniqueID);
                success = caughtIdentityList != nullptr;
                inventoryTransferred = inventoryTransferred || success;
                if (success) {
                    if (smartWeapon.currentReference == droppedReference)
                        RelicManager::GetSingleton()->OnPickUp(callerActor, weap, 1, nullptr, smartWeapon.relicIdentity, caughtIdentityList);
                    spdlog::debug("{} instance {:04X} picked up from dropped reference {:08X}; inventory identity verified",
                        weap->GetFullName(), expectedUniqueID, droppedReferenceID);
                } else {
                    std::uint32_t entryListCount = 0u;
                    if (inventoryEntry->extraLists)
                        for (auto* xList : *inventoryEntry->extraLists)
                            if (xList) ++entryListCount;
                    spdlog::warn("{} instance {:04X} picked up from dropped reference {:08X} could not be verified in {}'s inventory (count delta: {}, extra lists: {})",
                        weap->GetFullName(), expectedUniqueID, droppedReferenceID, callerActor->GetName(), inventoryEntry->countDelta, entryListCount);
                    logCaughtIdentityLists(previousLists);
                }
            } else if (auto stillDroppedReference = droppedReferenceHandle.get().get()) {
                smartWeapon.SetCurrentReference(stillDroppedReference);
            }

            if (!success && !inventoryTransferred) {
                spdlog::error("{} instance {:04X} from dropped reference {:08X} could not be restored in {}'s inventory",
                    weap->GetFullName(), expectedUniqueID, droppedReferenceID, callerActor->GetName());
            }
        } else if (weap && HoldsWeapon(smartWeapon.droppedWeaponKeep.get().get())) {
        //    callerParent->DoAction(ActionType::kWeaponCall);
    //        callerActor->PickUpObject(currentReference, 1, false, false);
            auto weaponContainer = smartWeapon.droppedWeaponKeep.get().get();
            const auto expectedUniqueID = static_cast<std::uint16_t>(smartWeapon.relicIdentity & 0xFFFFu);
            auto containerEntry = ExtraDataUtil::GetInventoryEntry(weaponContainer, weap);
            if (!containerEntry || containerEntry->countDelta != 1) {
                spdlog::warn("{} stored-weapon container has an unexpected inventory entry (entry {}, count delta {})", weap->GetFullName(), containerEntry != nullptr, containerEntry ? containerEntry->countDelta : 0);
            }
            auto identityReady = ExtraDataUtil::EnsureTransferInventoryIdentity(weaponContainer, weap, expectedUniqueID);
            auto transferList = identityReady ? ExtraDataUtil::FindTransferExtraList(weaponContainer, weap, expectedUniqueID) : nullptr;
            const auto transferIdentity = transferList ? transferList->GetByType<RE::ExtraUniqueID>() : nullptr;
            if (transferIdentity && transferIdentity->baseID == weap->formID && transferIdentity->uniqueID == expectedUniqueID) {
                spdlog::debug("{} is leaving its stored-weapon container with instance {:04X} from extra list {:p}", weap->GetFullName(), expectedUniqueID, static_cast<void*>(transferList));
                const auto inventoryCount = getInventoryCount(callerActor);
                const auto previousLists = ExtraDataUtil::GetInventoryExtraListSnapshot(callerActor, weap);
                weaponContainer->RemoveItem(weap, 1, RE::ITEM_REMOVE_REASON::kStoreInContainer, transferList, callerActor);
                inventoryTransferred = getInventoryCount(callerActor) > inventoryCount;
                if (inventoryTransferred) {
                    caughtIdentityList = getCaughtIdentityList(expectedUniqueID, transferList, previousLists);
                    success = caughtIdentityList != nullptr;
                    if (!success)
                        logCaughtIdentityLists(previousLists);
                }
            } else {
                std::uint32_t containerListCount = 0u;
                if (containerEntry && containerEntry->extraLists)
                    for (auto* xList : *containerEntry->extraLists)
                        if (xList) ++containerListCount;
                spdlog::error("{} catch aborted: exact instance {:04X} has no safe transfer list in its stored-weapon container (entry: {}, count delta: {}, extra lists: {})",
                    weap->GetFullName(), expectedUniqueID, containerEntry != nullptr, containerEntry ? containerEntry->countDelta : 0, containerListCount);
            }
            if (success) {
                spdlog::debug("{} instance {:04X} transferred from its stored-weapon container to {}", weap->GetFullName(), expectedUniqueID, callerActor->GetName());
            } else if (inventoryTransferred) {
                spdlog::error("{} was transferred from its stored-weapon container but its inventory identity could not be resolved", weap->GetFullName());
            } else if (transferList) {
                spdlog::error("{} could not be transferred from the stored-weapon container (instance {:04X}, container entry: {})",
                    weap->GetFullName(), expectedUniqueID, ExtraDataUtil::GetInventoryEntry(weaponContainer, weap) != nullptr);
            }
        }

        if (!inventoryTransferred && weap && lastWielderActor && HoldsWeapon(lastWielderActor)) {
            const auto expectedUniqueID = static_cast<std::uint16_t>(smartWeapon.relicIdentity & 0xFFFFu);
            const bool isLeft = lastWielderActor->GetEquippedObject(true) == weap;
            if (lastWielderActor->GetEquippedObject(isLeft) == weap) {
                const auto wornList = ExtraDataUtil::FindWornExtraList(lastWielderActor, weap, isLeft);
                if (wornList && ExtraDataUtil::HasRelicIdentity(wornList, weap->formID, expectedUniqueID)) {
                    ObjectUtil::Actor::UnEquipItem(lastWielderActor, isLeft, false, false, true, true, true);
                    ObjectUtil::Actor::ResetEquipAnimationAfter(100, lastWielderActor);
                }
            }
            auto transferList = ExtraDataUtil::FindTransferExtraList(lastWielderActor, weap, expectedUniqueID);
            if (transferList && !ExtraDataUtil::HasRelicIdentity(transferList, weap->formID, expectedUniqueID))
                transferList = nullptr;
            if (!transferList && ExtraDataUtil::EnsureInventoryIdentity(lastWielderActor, weap, expectedUniqueID))
                transferList = ExtraDataUtil::FindTransferExtraList(lastWielderActor, weap, expectedUniqueID);
            if (transferList && ExtraDataUtil::HasRelicIdentity(transferList, weap->formID, expectedUniqueID)) {
                const auto inventoryCount = getInventoryCount(callerActor);
                const auto previousLists = ExtraDataUtil::GetInventoryExtraListSnapshot(callerActor, weap);
                lastWielderActor->RemoveItem(weap, 1, RE::ITEM_REMOVE_REASON::kStoreInContainer, transferList, callerActor);
                inventoryTransferred = getInventoryCount(callerActor) > inventoryCount;
                if (inventoryTransferred) {
                    caughtIdentityList = getCaughtIdentityList(expectedUniqueID, transferList, previousLists);
                    success = caughtIdentityList != nullptr;
                    if (!success)
                        logCaughtIdentityLists(previousLists);
                }
            }
        }
        if (!inventoryTransferred && weap && HoldsWeapon(callerActor) && (!lastWielderActor || !HoldsWeapon(lastWielderActor))) {
            const auto expectedUniqueID = static_cast<std::uint16_t>(smartWeapon.relicIdentity & 0xFFFFu);
            caughtIdentityList = ExtraDataUtil::FindExactRelicExtraList(callerActor, weap, expectedUniqueID);
            if (!caughtIdentityList) {
                auto activeRelic = RelicManager::GetSingleton()->GetActiveRelic(smartWeapon.relicIdentity);
                auto throwable = activeRelic ? activeRelic->As<ThrowableRelicWeapon>() : nullptr;
                const auto belongsToCaller = [callerActor](BaseActor* a_wrapper) {
                    return a_wrapper && a_wrapper->GetActorFormID() == callerActor->formID;
                };
                if (activeRelic && activeRelic->weap == weap
                    && (belongsToCaller(activeRelic->GetOwner()) || belongsToCaller(activeRelic->GetWielder()) || belongsToCaller(activeRelic->GetLastWielder()))
                    && (!throwable || !throwable->IsOutsideInventory())) {
                    if (callerParent->GetRightHandRelic() == activeRelic || callerParent->GetLastRightHandRelic() == activeRelic)
                        ExtraDataUtil::StampWornIdentity(callerActor, weap, expectedUniqueID);
                    caughtIdentityList = ExtraDataUtil::FindExactRelicExtraList(callerActor, weap, expectedUniqueID);
                    if (!caughtIdentityList && ExtraDataUtil::EnsureInventoryIdentity(callerActor, weap, expectedUniqueID))
                        caughtIdentityList = ExtraDataUtil::FindExactRelicExtraList(callerActor, weap, expectedUniqueID);
                }
            }
            success = caughtIdentityList != nullptr;
            if (success) {
                inventoryTransferred = true;
                spdlog::debug("{} catched from inventory", weap->GetFullName());
            }
        }

        if (success && caughtIdentityList && HoldsWeapon(callerActor)) {
            auto activeRelic = RelicManager::GetSingleton()->GetActiveRelic(smartWeapon.relicIdentity);
            if (activeRelic && activeRelic->GetWielder() != callerParent)
                RelicManager::GetSingleton()->OnPickUp(callerActor, weap, 1, nullptr, smartWeapon.relicIdentity, caughtIdentityList);
            callerParent->SetSkipEquipAnim(true);
            callerParent->SetUnequipWhenAnimEnds(false);
            ObjectUtil::Actor::SkipEquipAnimation(callerActor, callerParent->GetSkipEquipAnim());
            if (auto equipManager = RE::ActorEquipManager::GetSingleton())
                equipManager->EquipObject(callerActor, weap, caughtIdentityList, 1U, nullptr, true, false, false, false);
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
                    if (animObjectR == weaponParentNode->parent)
                        animObjectR->AsNode()->DetachChild(weaponParentNode.get());
                    animObjectR->AsNode()->AttachChild(weaponParentNode.get());
                    weaponParentNode->local.translate = RE::NiPoint3();
                    auto& localRotation = weaponParentNode->local.rotate;
                    const auto& desiredParentWorldRotate = weaponBone->world.rotate;
                    const auto& parentWorldRotate = animObjectR->world.rotate;
                    localRotation = parentWorldRotate.Transpose() * desiredParentWorldRotate;
                }
            }

            smartWeapon.ResetCharge(smartWeapon.enchMag, smartWeapon.defaultEnchMag, true);
            if (auto charger = callerParent->GetCapabilityAs<Charger>())
                charger->OnWeaponCaught(smartWeapon.relicIdentity);
        }

        if (!success && weap) {
            if (inventoryTransferred)
                spdlog::error("{} reached {}'s inventory but its exact identity could not be resolved or equipped", weap->GetFullName(), callerActor->GetName());
            else
                spdlog::error("could not transfer {} to {}'s inventory", weap->GetFullName(), callerActor->GetName());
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
    if (catchPending.load(std::memory_order_acquire)) return true;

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

        if (weaponParentNode && weaponParentNode->parent && !isArriving) {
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
//    std::thread thread([=](){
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
        stuckedCellID = a_this->GetParentCell() ? a_this->GetParentCell()->GetFormID() : 0u;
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

    if (throwerParent) {
        throwerParent->OnThrownRelicHit(*this, victim);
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
void ThrownSmartWeapon::HoldAtCaller()
{
    auto activeProjectile = projectileHandle.get().get();
    auto callerActor = (callerParent && callerParent->IsValid()) ? callerParent->GetActor() : nullptr;
    if (!activeProjectile || activeProjectile != projectile || !callerActor) return;

    auto& rHandBone = callerParent->GetRHandBone();
    auto& weaponBone = callerParent->GetWeaponBone();
    if (!rHandBone || !weaponBone) return;

    activeProjectile->data.location = rHandBone->world.translate;
    activeProjectile->GetProjectileRuntimeData().linearVelocity = RE::NiPoint3();
    currentGravity.store(0.f, std::memory_order_relaxed);
    gravityFrozen.store(true, std::memory_order_relaxed);

    if (weaponParentNode && weaponParentNode->parent) {
        weaponParentNode->local.translate = RE::NiPoint3();
        weaponParentNode->local.rotate = weaponParentNode->parent->world.rotate.Transpose() * weaponBone->world.rotate;
    }
    activeProjectile->Update3DPosition(true);
}
void ThrownSmartWeapon::UpdateProjectile(RE::Projectile* a_this, float a_delta)
{
    if (catchPending.load(std::memory_order_acquire)) {
        HoldAtCaller();
        return;
    }
    ThrownWeapon::UpdateProjectile(a_this, a_delta);
    if (currentState) {
        auto const state  = currentState.get();
        const auto status = currentState->Update(a_delta);
        if (status > RelicWeaponState::Status::kRunning && currentState.get() == state) {
            currentState->Exit();
            currentState.reset();
            resetStateOnUpdate = false;
            if (catchPending.load(std::memory_order_acquire)) {
                catchReadyTime.store(AsyncUtil::GameTime::GetEngineTime(), std::memory_order_release);
                catchReady.store(true, std::memory_order_release);
                HoldAtCaller();
            }
        }
    }
}
