#include "Caller.h"
#include "Weapons/SmartRelicWeapon.h"
#include "Actors/BaseActor.h"
#include "RelicManager.h"
#include "util.h"

Caller::Caller()
{
}

void Caller::CallWeapon(SmartRelicWeapon* a_weaponToCall)
{
    if (parent && parent->IsValid()) {
        bool success = false;
        if (a_weaponToCall && (success = a_weaponToCall->Call(this, false))) {
            spdlog::info("{} is calling {}", parent->GetActor()->GetName(), a_weaponToCall->weap->fullName);
            return;
        } else if (auto weaponToCall = _weaponToCall ? _weaponToCall->As<SmartRelicWeapon>() : nullptr; weaponToCall) {
            std::optional<float> delay = (weaponToCall && weaponToCall->GetType() == RelicType::kMjolnir) ? Config::MjolnirArrivingDelay : std::nullopt;
            if (auto wielder = weaponToCall->GetWielder()) {
                if (auto wielderActor = wielder->GetActor(); wielderActor && wielderActor != parent->GetActor()) {
                    auto container = weaponToCall->EnsureWeaponContainer(wielderActor);
                    if (!container) {
                        spdlog::info("{} can't be forcefully called from {}: no weapon container", weaponToCall->weap->fullName, wielderActor->GetName());
                    } else {
                        const auto weaponForm = weaponToCall->GetWeapon();
                        const auto relicUniqueID = static_cast<std::uint16_t>(weaponToCall->relicIdentity & 0xFFFFu);
                        auto xDataList = ExtraDataUtil::FindExactRelicExtraList(wielderActor, weaponForm, relicUniqueID);
                        if (!xDataList && ExtraDataUtil::StampWornIdentity(wielderActor, weaponForm, relicUniqueID))
                            xDataList = ExtraDataUtil::FindExactRelicExtraList(wielderActor, weaponForm, relicUniqueID);
                        if (!xDataList && ExtraDataUtil::EnsureInventoryIdentity(wielderActor, weaponForm, relicUniqueID))
                            xDataList = ExtraDataUtil::FindExactRelicExtraList(wielderActor, weaponForm, relicUniqueID);
                        if (!xDataList) {
                            spdlog::error("Caller: {} instance {:04X} has no exact inventory list in {}", weaponForm->GetFullName(), relicUniqueID, wielderActor->GetName());
                        } else if (success = weaponToCall->Call(this, false); success) {
                            ObjectUtil::Actor::UnEquipItem(wielderActor, false, false, false, true, true, true);
                            ObjectUtil::Actor::ResetEquipAnimationAfter(100, wielderActor);
                            xDataList = ExtraDataUtil::FindExactRelicExtraList(wielderActor, weaponForm, relicUniqueID);
                            if (!xDataList && ExtraDataUtil::EnsureInventoryIdentity(wielderActor, weaponForm, relicUniqueID))
                                xDataList = ExtraDataUtil::FindExactRelicExtraList(wielderActor, weaponForm, relicUniqueID);
                            if (xDataList) {
                                spdlog::debug("Caller: {} instance {:04X} source list {:p} resolved after unequip", weaponForm->GetFullName(), relicUniqueID, static_cast<void*>(xDataList));
                                const auto beforeInventory = container->GetInventory([weaponForm](RE::TESBoundObject& a_object) { return &a_object == weaponForm; });
                                const auto beforeCount = beforeInventory.contains(weaponForm) ? beforeInventory.at(weaponForm).first : 0;
                                const auto previousLists = ExtraDataUtil::GetInventoryExtraListSnapshot(container, weaponForm);
                                wielderActor->RemoveItem(weaponForm, 1, RE::ITEM_REMOVE_REASON::kStoreInContainer, xDataList, container);
                                const auto afterInventory = container->GetInventory([weaponForm](RE::TESBoundObject& a_object) { return &a_object == weaponForm; });
                                const auto afterCount = afterInventory.contains(weaponForm) ? afterInventory.at(weaponForm).first : 0;
                                const auto transferredList = afterCount > beforeCount
                                    ? ExtraDataUtil::FindTransferredExtraList(container, weaponForm, xDataList, previousLists, relicUniqueID)
                                    : nullptr;
                                if (transferredList) {
                                    wielder->SetRightHandRelic(nullptr);
                                    weaponToCall->SetWielder(nullptr);
                                    FenixUtils::stagger(10.f, wielderActor, parent->GetActor());
                                    spdlog::info("{} forcefully called from {} by {}", weaponForm->GetFullName(), wielderActor->GetName(), parent->GetActor()->GetName());
                                } else {
                                    spdlog::error("Caller: {} instance {:04X} was transferred from {} without a verifiable container identity", weaponForm->GetFullName(), relicUniqueID, wielderActor->GetName());
                                }
                            } else {
                                spdlog::error("Caller: {} instance {:04X} lost its exact inventory list during unequip", weaponForm->GetFullName(), relicUniqueID);
                            }
                        } else {
                            spdlog::info("{} has failed to forcefully call {}", parent->GetActor()->GetName(), weaponToCall->weap->fullName);
                        }
                    }
                }
            } else if (success = weaponToCall->Call(this, false, delay); success) {
                spdlog::info("{} has successfully called {}", parent->GetActor()->GetName(), weaponToCall->weap->fullName);
            } else {
                spdlog::info("{} has failed to call {}", parent->GetActor()->GetName(), weaponToCall->weap->fullName);
            }
            auto& rHandBone = parent->GetRHandBone();
            weaponToCall->GetSoundManager().PlayCallingHandSounds(reinterpret_cast<RE::NiAVObject**>(&rHandBone));
        } else {
            spdlog::info("no callable weapon found!");
        }
    }
}
bool Caller::IsStowedForNPC(RelicWeapon* a_relic) const
{
    const auto actor = parent && parent->IsValid() ? parent->GetActor() : nullptr;
    if (!actor || actor->IsPlayerRef() || !a_relic || a_relic->GetWielder())
        return false;

    const auto throwableRelic = a_relic->As<ThrowableRelicWeapon>();
    if (!throwableRelic)
        return true;
    const auto hasWeapon = [a_relic](BaseActor* a_actor) {
        const auto actor = a_actor && a_actor->IsValid() ? a_actor->GetActor() : nullptr;
        if (!actor || !a_relic->weap)
            return false;
        if (actor->GetEquippedObject(false) == a_relic->weap || actor->GetEquippedObject(true) == a_relic->weap)
            return true;
        const auto inventory = actor->GetInventory([a_relic](RE::TESBoundObject& a_object) { return &a_object == a_relic->weap; });
        const auto it = inventory.find(a_relic->weap);
        return it != inventory.end() && it->second.first > 0;
    };
    if (hasWeapon(a_relic->GetOwner()) || hasWeapon(a_relic->GetLastWielder()))
        return false;
    return !throwableRelic->IsOutsideInventory();
}
RelicWeapon* Caller::FindCallableRelic() const noexcept
{
    const auto options = FindCallableRelics(false, Config::HProjectileTargetRange);
    return options.empty() ? nullptr : options.front();
}
std::vector<RelicWeapon*> Caller::FindCallableRelics(const bool a_stolenOnly, const float a_radius, const bool a_includeSkillBlocked, const bool a_inventoryRestricted, const bool a_incomingOnly, const bool a_excludeIncomingHostile) const noexcept
{
    std::vector<RelicWeapon*> result;
    const auto actor = parent && parent->IsValid() ? parent->GetActor() : nullptr;
    if (!actor)
        return result;
    const auto parentAVO = actor->AsActorValueOwner();
    const float alterationLevel = parentAVO ? parentAVO->GetActorValue(RE::ActorValue::kAlteration) : this->alterationLevel;
    const auto manager = RelicManager::GetSingleton();
    std::vector<std::pair<RelicWeapon*, std::uint16_t>> candidates;
    const auto& knownRelics = parent->GetKnownRelics();
    candidates.reserve(knownRelics.size());
    for (std::uint16_t i = 0u; i < knownRelics.size(); ++i)
        if (auto relic = manager->GetActiveRelic(knownRelics[i]))
            candidates.emplace_back(relic, i);
    for (auto relic : manager->GetNearbyCallableRelics(actor, a_incomingOnly ? FLT_MAX : std::max(a_radius, Config::NearHostileRelicRange), a_stolenOnly ? a_radius : FLT_MAX, a_incomingOnly))
        if (relic && std::none_of(candidates.begin(), candidates.end(), [relic](const auto& a_candidate) { return a_candidate.first == relic; }))
            candidates.emplace_back(relic, 0u);

    const auto hostileTargets = ObjectUtil::Actor::GetNearCombatTargetHandles<std::vector<RE::ActorHandle>>(actor, FLT_MAX);
    const auto isHostile = [&hostileTargets](RE::Actor* a_other) {
        return a_other && std::any_of(hostileTargets.begin(), hostileTargets.end(), [a_other](const auto& a_handle) {
            return a_handle.get().get() == a_other;
        });
    };
    const auto canStealFrom = [actor, this, &isHostile](BaseActor* a_holder) {
        if (actor->IsPlayerRef() || !a_holder || a_holder == parent)
            return true;
        const auto holderActor = a_holder->IsValid() ? a_holder->GetActor() : nullptr;
        return !holderActor || holderActor->IsDead() || isHostile(holderActor);
    };
    const auto getImpactTime = [actor, &isHostile](ThrownWeapon* a_runtime, bool& a_isHostileProjectile, RE::Actor*& a_throwerActor) -> std::optional<float> {
        if (!a_runtime || !a_runtime->projectile || a_runtime->isAuxiliary || a_runtime->isDestroyed.load(std::memory_order_acquire)
            || a_runtime->projectileHandle.get().get() != a_runtime->projectile || a_runtime->projState >= ThrownWeapon::ProjectileState::kStucked)
            return std::nullopt;
        a_throwerActor = a_runtime->throwerParent && a_runtime->throwerParent->IsValid() ? a_runtime->throwerParent->GetActor() : nullptr;
        a_isHostileProjectile = isHostile(a_throwerActor);
        if (!a_isHostileProjectile)
            return std::nullopt;
        const auto actorPosition = actor->GetPosition();
        const float actorHeight = actor->GetBoundMax().z - actor->GetBoundMin().z;
        const auto& velocity = a_runtime->velocity;
        const float toX = actorPosition.x - a_runtime->position.x;
        const float toY = actorPosition.y - a_runtime->position.y;
        const float toZ = actorPosition.z + actorHeight * 0.5f - a_runtime->position.z;
        const float speedSquared = velocity.x * velocity.x + velocity.y * velocity.y + velocity.z * velocity.z;
        if (speedSquared <= 1.f)
            return std::nullopt;
        const float impactTime = (toX * velocity.x + toY * velocity.y + toZ * velocity.z) / speedSquared;
        if (impactTime <= 0.f)
            return std::nullopt;
        const float missX = toX - velocity.x * impactTime;
        const float missY = toY - velocity.y * impactTime;
        const float missZ = toZ - velocity.z * impactTime;
        constexpr float catchRadius = 50.f;
        if (missX * missX + missY * missY + missZ * missZ > catchRadius * catchRadius)
            return std::nullopt;
        return impactTime;
    };

    std::vector<CallableOption> options;
    for (const auto& [relic, recency] : candidates) {
        if (!relic || !relic->HasAbility(RelicAbility::kCallable)) continue;
        auto owner = relic->GetOwner();
        if (relic->GetWielder() && relic->currentReference) {
            relic->currentReference = nullptr;
            relic->currentReferenceHandle = RE::ObjectRefHandle();
        }
        const auto throwableRelic = relic->As<ThrowableRelicWeapon>();
        const auto runtime = throwableRelic ? throwableRelic->GetLastThrownWeapon() : nullptr;
        const bool isDropped = relic->ValidateCurrentReference();
        const float droppedDistance = isDropped ? actor->GetPosition().GetDistance(relic->currentReference->GetPosition()) : FLT_MAX;
        bool isHostileProjectile = false;
        RE::Actor* throwerActor = nullptr;
        const auto impactTime = getImpactTime(runtime, isHostileProjectile, throwerActor);
        if (a_incomingOnly) {
            if (!impactTime || *impactTime > Config::HostileRelicImpactTime)
                continue;
            bool losState = false;
            if (!throwerActor || !actor->HasLineOfSight(throwerActor, losState))
                continue;
            const auto projectileID = runtime->projectile->formID;
            const auto now = AsyncUtil::GameTime::GetEngineTime();
            std::erase_if(attemptedIncomingProjectiles, [now](const auto& a_attempt) { return now >= a_attempt.second; });
            if (std::any_of(attemptedIncomingProjectiles.begin(), attemptedIncomingProjectiles.end(), [projectileID](const auto& a_attempt) {
                return a_attempt.first == projectileID;
            }))
                continue;
            attemptedIncomingProjectiles.emplace_back(projectileID, now + 3.f);
            const auto actorValueOwner = actor->AsActorValueOwner();
            const float block = actorValueOwner ? std::clamp(actorValueOwner->GetActorValue(RE::ActorValue::kBlock), 0.f, 100.f) : 0.f;
            const float timeFactor = std::clamp(*impactTime / Config::HostileRelicImpactTime, 0.f, 1.f);
            const float chance = std::clamp((0.20f + block * 0.0049f) * timeFactor * Config::NPCIncomingCatchChanceMultiplier, 0.f, 1.f);
            const float roll = MathUtil::Algebra::GenerateRandomFloat(0.f, 1.f);
            spdlog::debug("[Caller] {} incoming {}: Block {:.0f}, impact {:.2f}s, catch chance {:.0f}%, roll {:.0f}%",
                actor->GetName(), relic->weap->GetFullName(), block, *impactTime, chance * 100.f, roll * 100.f);
            if (roll > chance)
                continue;
            options.emplace_back(relic, CallableOption::State::kArrivingHostile, recency);
            continue;
        }
        if (impactTime && *impactTime <= Config::HostileRelicImpactTime) {
            if (a_excludeIncomingHostile)
                continue;
            bool losState = false;
            if (!throwerActor || !actor->HasLineOfSight(throwerActor, losState))
                continue;
            options.emplace_back(relic, CallableOption::State::kArrivingHostile, recency);
            spdlog::debug("[Caller] {} detected hostile projectile {} with {:.2f}s to impact", actor->GetName(), relic->weap->GetFullName(), *impactTime);
            continue;
        }
        const bool isProjectileOutside = runtime && runtime->projectile && runtime->projectileHandle.get().get() == runtime->projectile
            && !runtime->isAuxiliary && !runtime->isDestroyed.load(std::memory_order_acquire);
        const float projectileDistance = isProjectileOutside ? actor->GetPosition().GetDistance(runtime->position) : FLT_MAX;
        const bool knownRelic = std::find(knownRelics.begin(), knownRelics.end(), relic->relicIdentity) != knownRelics.end();
        const auto wielder = relic->GetWielder();
        const auto carrier = wielder ? wielder : relic->GetCarrier();
        const auto carrierActor = carrier && carrier->IsValid() ? carrier->GetActor() : nullptr;
        const bool nearbyCarrier = !isDropped && !isProjectileOutside && carrierActor && actor->GetPosition().GetDistance(carrierActor->GetPosition()) <= a_radius;
        if (!a_stolenOnly && !knownRelic && droppedDistance > a_radius && projectileDistance > a_radius && !nearbyCarrier)
            continue;
        const bool wasOwnedByParent = owner == parent || relic->GetLastWielder() == parent || wielder == parent;
        const auto ownerActor = owner && owner->IsValid() ? owner->GetActor() : nullptr;
        if (ownerActor && isHostile(ownerActor) && !wielder && (isDropped || isProjectileOutside)) {
            const float distance = std::min(droppedDistance, projectileDistance);
            if (distance <= Config::NearHostileRelicRange) {
                if (isProjectileOutside && isHostileProjectile) {
                    bool losState = false;
                    if (!throwerActor || !actor->HasLineOfSight(throwerActor, losState))
                        continue;
                }
                options.emplace_back(relic, CallableOption::State::kNearHostile, recency);
                spdlog::debug("[Caller] {} found nearby hostile relic {} owned by {} at {:.0f} units",
                    actor->GetName(), relic->weap->GetFullName(), ownerActor->GetName(), distance);
                continue;
            }
        }
        if (isDropped) {
            if (wasOwnedByParent) {
                options.emplace_back(relic, CallableOption::State::kDropped, recency);
                spdlog::debug("{} is a dropped callable relic of {} at reference {:08X}", relic->weap->GetFullName(), actor->GetName(), relic->currentReference->formID);
            } else if (owner && !canStealFrom(owner)) {
                spdlog::debug("[Caller] {} skipped dropped {} owned by living non-hostile {}", actor->GetName(), relic->weap->GetFullName(), ownerActor ? ownerActor->GetName() : "unknown");
            } else if (owner && alterationLevel > owner->meleeSkill * 3.f) {
                options.emplace_back(relic, CallableOption::State::kStealing, recency);
            } else if (owner && alterationLevel <= owner->meleeSkill * 3.f) {
                spdlog::debug("[Caller] {} cannot steal dropped {} from {}: Alteration {:.1f}, required {:.1f}",
                    actor->GetName(), relic->weap->GetFullName(), ownerActor ? ownerActor->GetName() : "unknown", alterationLevel, owner->meleeSkill * 3.f);
                if (a_includeSkillBlocked)
                    options.emplace_back(relic, CallableOption::State::kStealing, recency);
            } else if (!owner) {
                options.emplace_back(relic, CallableOption::State::kAbandoned, recency);
            }
            continue;
        }
        if (throwableRelic && wasOwnedByParent && throwableRelic->HasStuckedThrownWeapon()) {
            options.emplace_back(relic, CallableOption::State::kStucked, recency);
            spdlog::debug("{} is a stuck callable relic of {}", relic->weap->GetFullName(), actor->GetName());
            continue;
        }
        if (owner && owner == parent) {
            if (auto wielder = relic->GetWielder()) {
                if (wielder == parent) {
                    options.emplace_back(relic, CallableOption::State::kSheathed, recency);
                    spdlog::debug("[Caller] {} has its registered {} equipped", actor->GetName(), relic->weap->GetFullName());
                    continue;
                } else if (alterationLevel > wielder->meleeSkill * 2.f) {
                    options.emplace_back(relic, CallableOption::State::kStolen, recency);
                    continue;
                } else {
                    spdlog::debug("[Caller] {} cannot recover stolen {} from {}: Alteration {:.1f}, required {:.1f}",
                        actor->GetName(), relic->weap->GetFullName(), wielder->GetActor() ? wielder->GetActor()->GetName() : "unknown", alterationLevel, wielder->meleeSkill * 2.f);
                    if (a_includeSkillBlocked)
                        options.emplace_back(relic, CallableOption::State::kStolen, recency);
                }
            } else if (throwableRelic) {
                const auto carrier = relic->GetCarrier();
                if (carrier && carrier != parent) {
                    options.emplace_back(relic, CallableOption::State::kStolen, recency);
                    continue;
                } else if (carrier == parent) {
                    options.emplace_back(relic, CallableOption::State::kSheathed, recency);
                    continue;
                } else {
                    options.emplace_back(relic, CallableOption::State::kIdle, recency);
                    continue;
                }
            }
        } else if (auto wielder = relic->GetWielder()) {
            if (wielder == parent) {
                options.emplace_back(relic, CallableOption::State::kSheathed, recency);
                spdlog::debug("[Caller] {} has its registered {} equipped", actor->GetName(), relic->weap->GetFullName());
                continue;
            } else if (!canStealFrom(owner) || !canStealFrom(wielder)) {
                const auto holderActor = wielder->IsValid() ? wielder->GetActor() : nullptr;
                spdlog::debug("[Caller] {} skipped {} held by living non-hostile {}", actor->GetName(), relic->weap->GetFullName(), holderActor ? holderActor->GetName() : "unknown");
            } else if (alterationLevel > wielder->meleeSkill * 3.f) {
                options.emplace_back(relic, CallableOption::State::kStealing, recency);
                continue;
            } else {
                spdlog::debug("[Caller] {} cannot steal {} from {}: Alteration {:.1f}, required {:.1f}",
                    actor->GetName(), relic->weap->GetFullName(), wielder->GetActor() ? wielder->GetActor()->GetName() : "unknown", alterationLevel, wielder->meleeSkill * 3.f);
                if (a_includeSkillBlocked)
                    options.emplace_back(relic, CallableOption::State::kStealing, recency);
            }
        } else if (throwableRelic) {
            const auto carrier = relic->GetCarrier();
            const auto holder = carrier ? carrier : owner;
            if (!holder) {
                options.emplace_back(relic, CallableOption::State::kAbandoned, recency);
                continue;
            } else if (!canStealFrom(owner) || !canStealFrom(holder)) {
                const auto holderActor = holder->IsValid() ? holder->GetActor() : nullptr;
                spdlog::debug("[Caller] {} skipped {} carried by living non-hostile {}", actor->GetName(), relic->weap->GetFullName(), holderActor ? holderActor->GetName() : "unknown");
            } else if (holder != parent && alterationLevel > holder->meleeSkill * 3.f) {
                options.emplace_back(relic, CallableOption::State::kStealing, recency);
                continue;
            } else if (holder != parent) {
                spdlog::debug("[Caller] {} cannot steal {} from {}: Alteration {:.1f}, required {:.1f}",
                    actor->GetName(), relic->weap->GetFullName(), holder->GetActor() ? holder->GetActor()->GetName() : "unknown", alterationLevel, holder->meleeSkill * 3.f);
                if (a_includeSkillBlocked)
                    options.emplace_back(relic, CallableOption::State::kStealing, recency);
            } else if (holder == parent) {
                options.emplace_back(relic, CallableOption::State::kSheathed, recency);
                continue;
            }
        }
    }

    options.erase(std::remove_if(options.begin(), options.end(), [a_stolenOnly, a_inventoryRestricted, a_incomingOnly](const auto& a_option) {
        if (a_incomingOnly)
            return a_option.state != CallableOption::State::kArrivingHostile;
        if (a_inventoryRestricted)
            return a_option.state != CallableOption::State::kStolen && a_option.state != CallableOption::State::kNearHostile
                && a_option.state != CallableOption::State::kArrivingHostile;
        return a_stolenOnly && a_option.state != CallableOption::State::kStolen;
    }), options.end());
    std::stable_sort(options.begin(), options.end(), [](const auto& a, const auto& b) {
        if (a.state != b.state) return a.state > b.state;
        return a.recency > b.recency;
    });
    result.reserve(options.size());
    for (const auto& option : options) {
        const auto owner = option.weapon->GetOwner();
        const auto wielder = option.weapon->GetWielder();
        const auto ownerActor = owner && owner->IsValid() ? owner->GetActor() : nullptr;
        const auto wielderActor = wielder && wielder->IsValid() ? wielder->GetActor() : nullptr;
        spdlog::debug("callable option: {} state {} recency {} owner {} wielder {}", option.weapon->weap->GetFullName(),
            static_cast<std::uint8_t>(option.state), option.recency, ownerActor ? ownerActor->GetName() : "none", wielderActor ? wielderActor->GetName() : "none");
        result.emplace_back(option.weapon);
    }
    if (a_incomingOnly) {
        if (!result.empty())
            spdlog::debug("[Caller] {} incoming projectile scan: {} eligible candidates", actor->GetName(), result.size());
    } else if (a_stolenOnly)
        spdlog::debug("[Caller] {} callable scan: {} stolen candidates (any distance)", actor->GetName(), result.size());
    else
        spdlog::debug("[Caller] {} callable scan: {} candidates within {:.0f} units, plus incoming projectile scan", actor->GetName(), result.size(), a_radius);
    return result;
}

RelicWeapon* Caller::GetCallableRelic() noexcept
{
    _weaponToCall = nullptr;
    if (!parent) return nullptr;
    const auto requested = std::exchange(_requestedRelic, 0u);
    if (requested != 0u && !parent->GetRightHandRelic()) {
        const auto actor = parent->GetActor();
        const auto actorValueOwner = actor ? actor->AsActorValueOwner() : nullptr;
        const float currentAlteration = actorValueOwner ? actorValueOwner->GetActorValue(RE::ActorValue::kAlteration) : alterationLevel;
        const auto canCallRelic = [this, currentAlteration](RelicWeapon* a_relic) {
            const auto wielder = a_relic->GetWielder();
            auto holder = wielder;
            const float skillMultiplier = a_relic->GetOwner() == parent && wielder ? 2.f : 3.f;
            if (!holder && a_relic->GetOwner() != parent)
                holder = a_relic->GetCarrier() ? a_relic->GetCarrier() : a_relic->GetOwner();
            if (holder && holder != parent && currentAlteration <= holder->meleeSkill * skillMultiplier) {
                spdlog::debug("[Caller] {} rejected {}: Alteration {:.1f}, required {:.1f}",
                    parent->GetActor()->GetName(), a_relic->weap->GetFullName(), currentAlteration, holder->meleeSkill * skillMultiplier);
                return false;
            }
            return true;
        };
        if (auto relic = RelicManager::GetSingleton()->GetActiveRelic(requested);
            relic && relic->HasAbility(RelicAbility::kCallable) && relic->GetWielder() != parent && canCallRelic(relic))
            _weaponToCall = relic;
        return _weaponToCall;
    }
    if (!parent->GetRightHandRelic()) {
        if (auto lastRelic = parent->GetLastRightHandRelic();
            lastRelic && !lastRelic->IsEquipped() &&
            lastRelic->GetCarrier() != parent &&
            !IsStowedForNPC(lastRelic) &&
        //    lastRelic->GetOwner() &&
        //    lastRelic->GetOwner() == parent &&
            lastRelic->HasAbility(RelicAbility::kCallable))
        {
            _weaponToCall = lastRelic;
            spdlog::debug("{} is the callable weapon of {}.", lastRelic->weap->GetFullName(), parent->GetActor()->GetName());
        } else if (_weaponToCall = FindCallableRelic(); _weaponToCall) {
            spdlog::error("{} is the callable weapon of {}.", _weaponToCall ? _weaponToCall->weap->GetFullName() : "null", parent->GetActor()->GetName());
        } else {
            spdlog::info("you don't have any relic weapon to call.");
        }
    } else {
        spdlog::info("you already have a relic weapon equipped.");
    }
    return _weaponToCall;
}

void Caller::OnAttach(BaseActor* a_actor)
{
    ActorCapability::OnAttach(a_actor);
    if (parent && parent->IsValid()) {
        if (auto callerAVO = parent->GetActor() ? parent->GetActor()->AsActorValueOwner() : nullptr) {
            alterationLevel = callerAVO->GetActorValue(RE::ActorValue::kAlteration);
        }
    }
}

void Caller::HandleAction(const ActionType a_action)
{
    switch (a_action)
    {
    case ActionType::kRage:
        break;
    case ActionType::kWeaponCharge:
        break;
    case ActionType::kSpecialIdle:
        break;
    case ActionType::kWeaponCall:
        if (!parent->IsInRage() && !parent->GetRightHandRelic()) {
            if (GetCallableRelic()) {
                auto parentActor = parent->GetActor();
                parentActor->SetGraphVariableInt("iNextWeaponToCall", (uint8_t)_weaponToCall->GetType());
                parentActor->SetGraphVariableBool("bLeviInCatchRange", false);
                parentActor->SetGraphVariableInt("iKratosActionType", (uint8_t)ActionType::kWeaponCharge);   //  intentional
                parentActor->NotifyAnimationGraph("DoKratosAction");
            }
        } else if (parent->IsInRage()) {
            //  todo
        }
        break;

    default:
        break;
    }
}
