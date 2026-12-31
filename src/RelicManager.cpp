#include "RelicManager.h"

#include "RelicFactory.h"
#include "Assets.h"
#include "Actors/BaseActor.h"
#include "Actors/Kratos.h"
#include "Actors/Capabilities/Rager.h"
#include "Actors/Capabilities/Thrower.h"
#include "Actors/Capabilities/Caller.h"
#include "Actors/Capabilities/Aimer.h"
#include "Actors/NPCAIManager.h"
#include "Weapons/RelicWeapon.h"
#include "Weapons/ThrowableRelicWeapon.h"
#include "Weapons/SmartRelicWeapon.h"
#include "Weapons/ThrownSmartWeapon.h"
#include "settings.h"
#include "util.h"

using namespace ExtraDataUtil;

#pragma region Relic Identity
std::optional<RelicManager::RelicIdentity> RelicManager::GetRelicIdentityFromExtraList(RE::TESBoundObject* a_object, RE::ExtraDataList* a_extraList)
{
    if (!a_object || !a_extraList || a_object->formID == 0x0) return std::nullopt;

    if (auto xUID = a_extraList->GetByType<RE::ExtraUniqueID>(); xUID && xUID->uniqueID != 0x0 && xUID->baseID == a_object->formID && xUID->pad16 == 6969u)
        return MakeRelicIdentity(a_object->formID, xUID->uniqueID);

    return std::nullopt;
}

std::optional<RelicManager::RelicIdentity> RelicManager::GetStampedRelicIdentity(RE::Actor* a_actor, RE::TESBoundObject* a_object, RE::ExtraDataList* a_extraList)
{
    if (!a_actor || !a_object) return std::nullopt;

    const RE::FormID formID = a_object->formID;
    if (formID == 0x0) return std::nullopt;
    if (a_extraList)
        return GetRelicIdentityFromExtraList(a_object, a_extraList);

    auto entry = ExtraDataUtil::GetInventoryEntry(a_actor, a_object);
    if (entry && entry->extraLists) {
        for (auto* xList : *entry->extraLists) {
            if (!xList)
                continue;
            if (auto xUID = xList->GetByType<RE::ExtraUniqueID>(); xUID && xUID->uniqueID != 0x0 && xUID->baseID == formID && xUID->pad16 == 6969u)
                return MakeRelicIdentity(formID, xUID->uniqueID);
        }
    }

    if (auto uniqueID = GetUniqueID(a_actor, a_object, 6969u).value_or(0x0); uniqueID != 0x0)
        return MakeRelicIdentity(formID, uniqueID);

    return std::nullopt;
}

std::optional<RelicManager::RelicIdentity> RelicManager::FindRegisteredRelicByForm(RE::Actor* a_actor, RE::TESBoundObject* a_object)
{
    if (!a_actor || !a_object || a_object->formID == 0x0) return std::nullopt;

    const RE::FormID formID = a_object->formID;
    const auto involvesActor = [a_actor](BaseActor* a_wrapper) {
        return a_wrapper && (a_wrapper->GetActor() == a_actor || a_wrapper->GetActorFormID() == a_actor->formID);
    };

    ReadLocker lock(activeRelicsMapLock);
    std::optional<RelicIdentity> relatedIdentity;
    std::uint32_t relatedCount = 0u;
    for (const auto& [identity, relic] : activeRelics) {
        if (!relic || GetRelicBaseFormID(*relic) != formID)
            continue;
        if (involvesActor(relic->GetWielder()) || involvesActor(relic->GetLastWielder()) || involvesActor(relic->GetOwner())) {
            ++relatedCount;
            relatedIdentity = identity;
        }
    }
    return relatedCount == 1u ? relatedIdentity : std::nullopt;
}

std::optional<RelicManager::RelicIdentity> RelicManager::GetRelicIdentity(RE::Actor* a_actor, RE::TESBoundObject* a_object, RE::ExtraDataList* a_extraList)
{
    if (!a_actor || !a_object) return std::nullopt;

    const RE::FormID formID = a_object->formID;
    if (formID == 0x0) return std::nullopt;

    const auto stamped = GetStampedRelicIdentity(a_actor, a_object, a_extraList);
    if (stamped && GetActiveRelic(*stamped))
        return stamped;

    auto entry = ExtraDataUtil::GetInventoryEntry(a_actor, a_object);
    const auto resolveRelatedInventoryRelic = [&]() -> std::optional<RelicIdentity> {
        if (!entry || entry->countDelta != 1u)
            return std::nullopt;
        const auto identity = FindRegisteredRelicByForm(a_actor, a_object);
        auto relic = identity ? GetActiveRelic(*identity) : nullptr;
        if (!relic)
            return std::nullopt;
        const auto throwable = relic->As<ThrowableRelicWeapon>();
        if (throwable && throwable->IsOutsideInventory())
            return std::nullopt;
        const auto isActor = [a_actor](BaseActor* a_wrapper) {
            return a_wrapper && a_wrapper->GetActorFormID() == a_actor->formID;
        };
        if (isActor(relic->GetWielder()) || isActor(relic->GetCarrier()))
            return identity;
        return std::nullopt;
    };
    if (a_extraList) {
        if (auto xUID = a_extraList->GetByType<RE::ExtraUniqueID>(); xUID && xUID->uniqueID != 0u && xUID->baseID == formID) {
            const auto identity = MakeRelicIdentity(formID, xUID->uniqueID);
            if (auto relic = GetActiveRelic(identity)) {
                const auto isActor = [a_actor](BaseActor* a_wrapper) {
                    return a_wrapper && a_wrapper->GetActorFormID() == a_actor->formID;
                };
                if (xUID->pad16 == 6969u || isActor(relic->GetOwner()) || isActor(relic->GetWielder()) || isActor(relic->GetLastWielder()))
                    return identity;
            }
        }
        if (entry && entry->extraLists
            && std::find(entry->extraLists->begin(), entry->extraLists->end(), a_extraList) != entry->extraLists->end()) {
            if (auto identity = resolveRelatedInventoryRelic())
                return identity;
            if (stamped)
                spdlog::debug("GetRelicIdentity: {} inventory instance identity {:x} is not registered", a_object->GetName(), *stamped);
            return std::nullopt;
        }
    }

    if (entry && entry->extraLists) {
        for (auto* xList : *entry->extraLists) {
            if (auto xUID = xList ? xList->GetByType<RE::ExtraUniqueID>() : nullptr; xUID && xUID->uniqueID != 0u && xUID->baseID == formID) {
                const auto identity = MakeRelicIdentity(formID, xUID->uniqueID);
                if (auto relic = GetActiveRelic(identity)) {
                    const auto isActor = [a_actor](BaseActor* a_wrapper) {
                        return a_wrapper && a_wrapper->GetActorFormID() == a_actor->formID;
                    };
                    if (xUID->pad16 == 6969u || isActor(relic->GetOwner()) || isActor(relic->GetWielder()) || isActor(relic->GetLastWielder()))
                        return identity;
                }
            }
        }
    }

    if (auto registered = resolveRelatedInventoryRelic())
        return registered;

    if (stamped)
        spdlog::debug("GetRelicIdentity: {} identity {:x} is stamped but not registered", a_object->GetName(), *stamped);
    return stamped;
}

std::optional<RelicManager::RelicIdentity> RelicManager::GetOrCreateEquippedRelicIdentity(RE::Actor* a_actor, const bool a_isLeft)
{
    if (!a_actor) return std::nullopt;

    auto ieData = a_actor->GetEquippedEntryData(a_isLeft);
    if (!ieData || !ieData->object) return std::nullopt;

    auto obj    = ieData->object;
    auto formID = obj->formID;
    if (formID == 0) return std::nullopt;

    auto existing = GetStampedRelicIdentity(a_actor, obj);
    if (!existing)
        existing = FindRegisteredRelicByForm(a_actor, obj);
    if (existing) {
        if (!a_isLeft)
            (void)ExtraDataUtil::StampWornIdentity(a_actor, obj, static_cast<std::uint16_t>(*existing & 0xFFFFu));
        spdlog::debug("{} found existing relicID {:08x}", a_actor->GetName(), existing.value());
        return existing;
    }

    auto changes = a_actor->GetInventoryChanges();
    auto entry = ExtraDataUtil::GetInventoryEntry(a_actor, obj);
    if (!changes || !entry) return std::nullopt;

    RE::ExtraDataList* xList = nullptr;
    std::uint32_t nonWornCount = 0u;
    bool hasWornList = false;
    const bool hasExtraLists = entry->extraLists && !entry->extraLists->empty();
    if (entry->extraLists) {
        for (auto* candidate : *entry->extraLists) {
            if (!candidate)
                continue;
            if (ExtraDataUtil::IsWornList(candidate)) {
                hasWornList = true;
                continue;
            }
            xList = candidate;
            ++nonWornCount;
        }
    }
    if (hasWornList || nonWornCount != 1u)
        xList = nullptr;

    bool createdList = false;
    if (!xList && !hasExtraLists && entry->countDelta == 1) {
        xList = ExtraDataUtil::CreateExtraDataList();
        createdList = xList != nullptr;
    }

    auto uniqueID = xList ? ExtraDataUtil::GetUniqueIDFromExtraList(xList, std::nullopt) : std::nullopt;
    if (!uniqueID) {
        const auto nextUID = changes->GetNextUniqueID();
        if (nextUID == 0x0) {
            if (createdList)
                ExtraDataUtil::FreeExtraDataList(xList);
            return std::nullopt;
        }
        uniqueID = nextUID;
    }

    if (xList && !ExtraDataUtil::SetRelicIdentity(xList, formID, *uniqueID)) {
        if (createdList)
            ExtraDataUtil::FreeExtraDataList(xList);
        return std::nullopt;
    }
    if (createdList)
        entry->AddExtraList(xList);

    if (!xList)
        spdlog::debug("{} has no safe inventory extra list for {}; identity will remain registry-backed", a_actor->GetName(), obj->GetName());

    return MakeRelicIdentity(formID, *uniqueID);
}

RelicType RelicManager::GetRelicType(RE::Actor* a_actor, RE::TESBoundObject* a_weapon)
{
    if (auto identity = GetRelicIdentity(a_actor, a_weapon)) {
        auto it = activeRelics.find(identity.value());
        if (it != activeRelics.end() && it->second)
            return it->second->GetType();
    }
    return RelicType::kNone;
}


constexpr RelicIdentity RelicManager::MakeRelicIdentity(RE::FormID a_baseFormID, std::uint16_t a_uniqueID)
{
    return (static_cast<RelicIdentity>(a_baseFormID) << 16) | a_uniqueID;
}
constexpr std::uint16_t RelicManager::GetRelicUniqueID(const RelicWeapon& a_relic)
{
    return static_cast<std::uint16_t>(a_relic.relicIdentity & 0xFFFFu);
}
constexpr RE::FormID RelicManager::GetRelicBaseFormID(const RelicWeapon& a_relic)
{
    return static_cast<RE::FormID>(a_relic.relicIdentity >> 16);
}
RelicManager::SavedRelicKey RelicManager::MakeSavedRelicKey(const RelicWeapon& a_relic)
{
    return {GetRelicBaseFormID(a_relic), GetRelicUniqueID(a_relic)};
}

#pragma endregion

#pragma region NPC Registration
std::vector<RelicManager::NearbyNPC> RelicManager::GetNearbyNPCs(const float a_radius)
{
    std::vector<NearbyNPC> result;
    const auto playerCharacter = RE::PlayerCharacter::GetSingleton();
    const auto processLists = RE::ProcessLists::GetSingleton();
    if (!playerCharacter || !processLists || a_radius <= 0.f)
        return result;

    const auto playerPosition = playerCharacter->GetPosition();
    static std::vector<NearbyNPC> cachedNPCs;
    static RE::NiPoint3 cachedPlayerPosition;
    static float cachedRadius = -1.f;
    static float lastScanTime = -1.f;
    const auto now = AsyncUtil::GameTime::GetEngineTime();
    if (cachedRadius == a_radius && lastScanTime >= 0.f && now >= lastScanTime && now - lastScanTime < 0.5f &&
        playerPosition.GetDistance(cachedPlayerPosition) < 100.f)
        return cachedNPCs;

    const auto nearbyActors = ObjectUtil::Actor::GetNearbyActors(playerPosition, a_radius, [](RE::Actor* a_actor) {
        return a_actor && !a_actor->IsPlayerRef() && !a_actor->IsDead() && a_actor->IsHumanoid();
    });
    result.reserve(nearbyActors.size());
    for (const auto& nearbyActor : nearbyActors)
        result.push_back({ nearbyActor.handle, nearbyActor.distance });
    cachedNPCs = result;
    cachedPlayerPosition = playerPosition;
    cachedRadius = a_radius;
    lastScanTime = now;
    return result;
}

std::uint32_t RelicManager::GetNPCAbilities(const RE::ActorHandle& a_handle)
{
    const auto activeActor = GetActiveActor(a_handle);
    const auto kratos = activeActor ? static_cast<Kratos*>(activeActor) : nullptr;
    return kratos ? kratos->GetRegisteredAbilities() : 0u;
}

bool RelicManager::SetNPCAbilities(const RE::ActorHandle& a_handle, const std::uint32_t a_abilities)
{
    const auto actor = a_handle ? a_handle.get().get() : nullptr;
    if (!actor || actor->IsPlayerRef() || actor->IsDead() || !actor->IsHumanoid())
        return false;

    auto activeActor = a_abilities ? GetOrCreateActiveActor(a_handle) : GetActiveActor(a_handle);
    auto kratos = activeActor ? static_cast<Kratos*>(activeActor) : nullptr;
    if (!kratos)
        return a_abilities == 0u;

    kratos->SetRegisteredAbilities(a_abilities);
    if (a_abilities & Kratos::kThrowerAbility)
        RegisterActorWeapon(actor, RelicType::kLeviathanAxe);
    return true;
}

void RelicManager::OnNPCConfigChanged()
{
    if (Config::NPC_AI_Enabled && Config::NPCMayhemMode)
        StartCombatTargetConversion();
    else
        StopCombatTargetConversion();

    for (auto& [handle, activeActor] : activeActors) {
        if (activeActor)
            static_cast<Kratos*>(activeActor.get())->RefreshAIState();
    }
}

RelicWeapon* RelicManager::GetActiveRelic(RelicManager::RelicIdentity a_identity)
{
    ReadLocker lock(activeRelicsMapLock);
    auto it = activeRelics.find(a_identity);
    return it != activeRelics.end() ? it->second.get() : nullptr;
}
std::vector<RelicWeapon*> RelicManager::GetNearbyCallableRelics(RE::Actor* a_actor, const float a_radius, const float a_projectileRadius, const bool a_projectilesOnly)
{
    std::vector<RelicWeapon*> result;
    if (!a_actor || a_radius <= 0.f)
        return result;

    const auto origin = a_actor->GetPosition();
    std::unordered_set<RE::FormID> scannedActors;
    std::unordered_set<RelicIdentity> addedRelics;
    const auto addInventory = [&](RE::Actor* a_candidate) {
        if (!a_candidate || !scannedActors.insert(a_candidate->formID).second || origin.GetDistance(a_candidate->GetPosition()) > a_radius)
            return;
        const auto inventory = a_candidate->GetInventory([](RE::TESBoundObject& a_object) { return a_object.IsWeapon(); });
        for (const auto& [object, entry] : inventory) {
            const bool equipped = a_candidate->GetEquippedObject(false) == object || a_candidate->GetEquippedObject(true) == object;
            if (!object || (entry.first <= 0 && !equipped))
                continue;
            if (const auto identity = FindRegisteredRelicByForm(a_candidate, object)) {
                if (auto relic = GetActiveRelic(*identity); relic && relic->HasAbility(RelicAbility::kCallable) && addedRelics.insert(*identity).second)
                    result.emplace_back(relic);
            }
        }
    };

    if (!a_projectilesOnly) {
        addInventory(a_actor);
        if (player && player->IsValid())
            addInventory(player->GetActor());
        for (const auto& entry : activeActors)
            addInventory(entry.first ? entry.first.get().get() : nullptr);
    }

    std::vector<RelicWeapon*> relicSnapshot;
    {
        ReadLocker lock(activeRelicsMapLock);
        relicSnapshot.reserve(activeRelics.size());
        for (const auto& [identity, relic] : activeRelics)
            if (relic && relic->HasAbility(RelicAbility::kCallable) && !addedRelics.contains(identity))
                relicSnapshot.emplace_back(relic.get());
    }

    for (auto relic : relicSnapshot) {
        bool nearby = relic->ValidateCurrentReference() && origin.GetDistance(relic->currentReference->GetPosition()) <= a_radius;
        if (!nearby) {
            if (auto throwable = relic->As<ThrowableRelicWeapon>()) {
                for (const auto& [projectile, runtime] : throwable->thrownWeapons) {
                    if (projectile && runtime && runtime->projectile == projectile && !runtime->isAuxiliary && !runtime->isDestroyed.load(std::memory_order_acquire)
                        && origin.GetDistance(runtime->position) <= std::max(a_radius, a_projectileRadius)) {
                        nearby = true;
                        break;
                    }
                }
            }
        }
        if (nearby && addedRelics.insert(relic->relicIdentity).second)
            result.emplace_back(relic);
    }
    return result;
}

#pragma endregion

#pragma region Runtime Events
void RelicManager::OnRevert()
{
    Config::WeaponAssignments.clear();
    Config::ShieldAssignments.clear();
    CancelRestoreRetry();
    ClearRuntimeState();
    ClearSavedState();
    spdlog::debug("states reverted");
}

void RelicManager::OnPreLoadGame()
{
    CancelRestoreRetry();
    if (GetOrInitializePlayer()) {
        player->GetActor()->SetGraphVariableBool("SkipEquipAnimation", _skipEquipAnim);
        player->GetActor()->SetGraphVariableInt("LoadBoundObjectDelay", _load3Ddelay);
        player->GetActor()->SetGraphVariableBool("Skip3DLoading", _skipLoad3D);
    }

    for (auto& relic : activeRelics) {
        if (relic.second) {
            relic.second->ResetCharge(relic.second->enchMag, relic.second->defaultEnchMag, false, true);
        }
    }

    for (auto& activeActor : activeActors) {
        if (auto actor = activeActor.first.get().get()) {
            actor->SetGraphVariableBool("SkipEquipAnimation", _skipEquipAnim);
            actor->SetGraphVariableInt("LoadBoundObjectDelay", _load3Ddelay);
            actor->SetGraphVariableBool("Skip3DLoading", _skipLoad3D);
        }
    }
}

void RelicManager::OnConfigClose()
{
    const auto playerActor = GetOrInitializePlayer();
    const auto playerRef = RE::PlayerCharacter::GetSingleton();
    const auto applyAssignments = [this](RE::Actor* a_actor) {
        if (!a_actor)
            return;
        const auto inventory = a_actor->GetInventory([](RE::TESBoundObject& a_object) { return a_object.IsWeapon(); });
        for (const auto& [object, entry] : inventory) {
            auto weapon = object ? object->As<RE::TESObjectWEAP>() : nullptr;
            const bool equipped = a_actor->GetEquippedObject(false) == object || a_actor->GetEquippedObject(true) == object;
            if (!weapon || (entry.first <= 0 && !equipped))
                continue;
            if (const auto assignment = Config::GetWeaponAssignment(a_actor->formID, weapon->formID)) {
                const auto type = static_cast<RelicType>(*assignment);
                if (type != RelicType::kNone || Config::TakeUnregistration(a_actor->formID, weapon->formID))
                    RegisterInventoryWeapon(a_actor, weapon, type);
            }
        }
    };

    if (playerRef && playerActor) {
        applyAssignments(playerRef);

        const auto lObject = playerRef->GetEquippedObject(true);
        const auto lWeapon = lObject ? lObject->As<RE::TESObjectWEAP>() : nullptr;
        auto rightRelic = playerActor->GetRightHandRelic();
        const auto leftRelic = playerActor->GetLeftHandRelic();
        const bool hasLeftAssignment = lWeapon && Config::GetWeaponAssignment(playerRef->formID, lWeapon->formID).has_value();
        if (rightRelic && rightRelic->GetType() == RelicType::kBladesOfChaos && lWeapon && !hasLeftAssignment)
            RegisterInventoryWeapon(playerRef, lWeapon, RelicType::kBladesOfChaos);
        else if (leftRelic && leftRelic->GetType() == RelicType::kBladesOfChaos && lWeapon && !hasLeftAssignment)
            RegisterInventoryWeapon(playerRef, lWeapon, RelicType::kNone);

        rightRelic = playerActor->GetRightHandRelic();
        if (Config::SpecialWeapon)
            Config::SpecialWeapon->value = rightRelic ? static_cast<std::uint8_t>(rightRelic->GetType()) : static_cast<std::uint8_t>(RelicType::kNone);
    }

    for (const auto& nearby : GetNearbyNPCs(Config::NPCRegistrationRadius * 100.f)) {
        const auto actor = nearby.handle ? nearby.handle.get().get() : nullptr;
        const auto abilities = GetNPCAbilities(nearby.handle);
        if (!actor || abilities == 0u)
            continue;
        applyAssignments(actor);
        const auto object = actor->GetEquippedObject(false);
        const auto weapon = object ? object->As<RE::TESObjectWEAP>() : nullptr;
        if (weapon && (Config::GetWeaponAssignment(actor->formID, weapon->formID) || (abilities & (Kratos::kThrowerAbility | Kratos::kChargerAbility))))
            RegisterActorWeapon(actor, RelicType::kLeviathanAxe);
    }
}

// The engine tears the dropped stack's extra lists down before DropObject runs.
// Resolve the identity using the dropped reference and the active relic registry.
std::optional<RelicManager::RelicIdentity> RelicManager::ResolveDroppedRelicIdentity(RE::TESBoundObject* a_object, RE::TESObjectREFR* a_droppedReference, RE::Actor* a_actor, const bool a_isPlayerDrop)
{
    if (!a_object || !a_actor) return std::nullopt;
    const RE::FormID formID = a_object->formID;
    if (formID == 0x0) return std::nullopt;

    if (a_droppedReference) {
        if (auto referenceList = GetReferenceExtraList(a_droppedReference)) {
            if (auto xUID = referenceList->GetByType<RE::ExtraUniqueID>(); xUID && xUID->baseID == formID && xUID->uniqueID != 0u) {
                const auto identity = MakeRelicIdentity(formID, xUID->uniqueID);
                ReadLocker lock(activeRelicsMapLock);
                if (activeRelics.contains(identity))
                    return identity;
            }
        }
    }

    auto activeActor = a_isPlayerDrop ? GetOrInitializePlayer() : (a_actor->IsPlayerRef() ? GetOrInitializePlayer() : GetActiveActor(a_actor->GetHandle()));
    const auto belongsToDropper = [a_actor, activeActor, a_isPlayerDrop](BaseActor* a_wrapper) {
        return a_wrapper && a_wrapper->IsValid() && (a_isPlayerDrop ? a_wrapper == activeActor : a_wrapper->GetActor() == a_actor);
    };
    if (activeActor) {
        if (auto relic = activeActor->GetLastRightHandRelic(); relic && relic->weap == a_object && (a_isPlayerDrop || belongsToDropper(relic->GetLastWielder())))
            return relic->relicIdentity;
        if (auto relic = activeActor->GetLastLeftHandRelic(); relic && relic->weap == a_object && (a_isPlayerDrop || belongsToDropper(relic->GetLastWielder())))
            return relic->relicIdentity;
    }
    {
        ReadLocker lock(activeRelicsMapLock);
        std::optional<RelicIdentity> relatedIdentity;
        for (const auto& [identity, relic] : activeRelics) {
            if (!relic || GetRelicBaseFormID(*relic) != formID)
                continue;
            if (belongsToDropper(relic->GetLastWielder()) || belongsToDropper(relic->GetOwner())) {
                if (relatedIdentity)
                    return std::nullopt;
                relatedIdentity = identity;
            }
        }
        if (relatedIdentity)
            return relatedIdentity;
        std::optional<RelicIdentity> matchingIdentity;
        for (const auto& [identity, relic] : activeRelics) {
            if (!relic || GetRelicBaseFormID(*relic) != formID)
                continue;
            if (matchingIdentity)
                return std::nullopt;
            matchingIdentity = identity;
        }
        return matchingIdentity;
    }
    return std::nullopt;
}

RE::TESObjectREFR* RelicManager::FindDroppedReference(RE::Actor* a_actor, RE::TESBoundObject* a_object, const RelicManager::RelicIdentity a_identity, const bool a_isPlayerDrop)
{
    if (!a_actor || !a_object || a_identity == 0x0) return nullptr;

    const auto expectedUniqueID = static_cast<std::uint16_t>(a_identity & 0xFFFFu);
    const auto formID = a_object->formID;
    auto player = RE::PlayerCharacter::GetSingleton();

    if (a_isPlayerDrop && player) {
        RE::TESObjectREFR* uniqueIDlessCandidate = nullptr;
        std::uint32_t candidateCount = 0;

        for (auto& handle : player->GetPlayerRuntimeData().droppedRefList) {
            auto reference = handle.get().get();
            if (!reference)
                continue;

            auto referenceObject = reference->GetObjectReference();
            if (!referenceObject || referenceObject->formID != formID)
                continue;

            ++candidateCount;
            const auto xUID = reference->extraList.GetByType<RE::ExtraUniqueID>();
            if (xUID) {
                if (xUID->baseID == formID && xUID->uniqueID == expectedUniqueID)
                    return reference;
            } else {
                uniqueIDlessCandidate = reference;
            }
        }

        if (candidateCount == 1u && uniqueIDlessCandidate)
            return uniqueIDlessCandidate;
    }

    RE::Actor* droppedInventoryOwner = a_isPlayerDrop && player ? static_cast<RE::Actor*>(player) : a_actor;
    auto droppedInventory = droppedInventoryOwner->GetDroppedInventory([formID](RE::TESBoundObject& a_droppedObject) {
        return a_droppedObject.formID == formID;
    });

    RE::TESObjectREFR* uniqueIDlessCandidate = nullptr;
    std::uint32_t candidateCount = 0;
    for (auto& [droppedObject, droppedData] : droppedInventory) {
        if (!droppedObject || droppedObject->formID != formID)
            continue;

        for (auto& handle : droppedData.second) {
            auto reference = handle.get().get();
            if (!reference)
                continue;

            auto referenceObject = reference->GetObjectReference();
            if (!referenceObject || referenceObject->formID != formID)
                continue;

            ++candidateCount;
            const auto xUID = reference->extraList.GetByType<RE::ExtraUniqueID>();
            if (xUID) {
                if (xUID->baseID == formID && xUID->uniqueID == expectedUniqueID)
                    return reference;
            } else {
                uniqueIDlessCandidate = reference;
            }
        }
    }

    if (candidateCount == 1u)
        return uniqueIDlessCandidate;
    return nullptr;
}

void RelicManager::OnDrop(RE::Actor* a_actor, const RE::TESBoundObject* a_object, RE::TESObjectREFR* a_droppedReference, const bool a_isPlayerDrop, const std::uint8_t a_attempt)
{
    if (!a_actor || !Config::SpecialWeapon) return;
    if (!a_object || !a_object->IsWeapon()) return;

    if (a_droppedReference)
        spdlog::debug("OnDrop entry: {} actor {} reference {:08X}, enabled {}, 3D {:p}, attempt {}",
            a_object->GetName(), a_actor->GetName(), a_droppedReference->formID, !a_droppedReference->IsDisabled(),
            static_cast<const void*>(a_droppedReference->GetCurrent3D()), a_attempt);

    if (a_isPlayerDrop) {
        if (auto player = RE::PlayerCharacter::GetSingleton())
            a_actor = player;
    }

    auto object = const_cast<RE::TESBoundObject*>(a_object);
    if (a_droppedReference) {
        auto droppedObject = a_droppedReference->GetObjectReference();
        if (!droppedObject || droppedObject->formID != a_object->formID) {
            spdlog::warn("OnDrop: reference {:08X} has object {:08X}, expected {:08X}",
                a_droppedReference->formID, droppedObject ? droppedObject->formID : 0x0, a_object->formID);
            a_droppedReference = nullptr;
        }
    }
    auto relicID = ResolveDroppedRelicIdentity(object, a_droppedReference, a_actor, a_isPlayerDrop);
    if (!relicID)
        relicID = ResolveDroppedRelicIdentity(object, nullptr, a_actor, a_isPlayerDrop);
    if (!a_droppedReference && relicID)
        a_droppedReference = FindDroppedReference(a_actor, object, *relicID, a_isPlayerDrop);

    if (!a_droppedReference || !relicID) {
        if (a_attempt < 20u) {
            const auto actorHandle = a_isPlayerDrop ? RE::ActorHandle{} : a_actor->GetHandle();
            const auto objectFormID = a_object->formID;
            AsyncUtil::TaskManager::GetSingleton().AddDelayedTask(0.05f, [actorHandle, objectFormID, a_isPlayerDrop, a_attempt]() {
                auto actor = a_isPlayerDrop ? static_cast<RE::Actor*>(RE::PlayerCharacter::GetSingleton()) : actorHandle.get().get();
                auto objectForm = RE::TESForm::LookupByID(objectFormID);
                auto object = objectForm ? objectForm->As<RE::TESBoundObject>() : nullptr;
                if (actor && object)
                    RelicManager::GetSingleton()->OnDrop(actor, object, nullptr, a_isPlayerDrop, static_cast<std::uint8_t>(a_attempt + 1u));
            });
        } else {
            spdlog::error("OnDrop: {} could not resolve dropped reference for {} after {} attempts (relic identity {:016X})",
                a_actor->GetName(), a_object->GetName(), a_attempt, relicID.value_or(0x0));
        }
        return;
    }

    WriteLocker lock(activeRelicsMapLock);
    auto it = activeRelics.find(*relicID);
    if (it == activeRelics.end() || !it->second) {
        spdlog::warn("OnDrop: resolved relic {:016X} is not in the active registry", *relicID);
        return;
    }

    auto relic = it->second.get();
    if (a_droppedReference->IsDisabled()) {
        spdlog::warn("OnDrop: newly dropped {} reference {:08X} was already disabled; re-enabling it",
            a_object->GetName(), a_droppedReference->formID);
        a_droppedReference->Enable(false);
    }
    if (!ExtraDataUtil::SetRelicIdentity(&a_droppedReference->extraList, GetRelicBaseFormID(*relic), GetRelicUniqueID(*relic)))
        spdlog::error("OnDrop: could not stamp relic identity {:016X} onto dropped reference {:08X}", *relicID, a_droppedReference->formID);
    const bool alreadyTracked = relic->currentReference == a_droppedReference;
    a_droppedReference->inGameFormFlags.set(RE::TESForm::InGameFormFlag::kForcedPersistent);
    if (!alreadyTracked) {
        if (auto wielder = relic->GetWielder(); wielder && (a_isPlayerDrop || wielder->GetActor() == a_actor))
            relic->SetWielder(nullptr);
        relic->SetCurrentReference(a_droppedReference);
    }
    spdlog::debug("OnDrop recorded: {} reference {:08X}, enabled {}, 3D {:p}, identity {:016X}, already tracked {}",
        a_object->GetName(), a_droppedReference->formID, !a_droppedReference->IsDisabled(),
        static_cast<const void*>(a_droppedReference->GetCurrent3D()), *relicID, alreadyTracked);

    const auto droppedHandle = a_droppedReference->CreateRefHandle();
    const auto droppedFormID = a_droppedReference->formID;
    for (const auto delay : { 0.03f, 0.10f, 0.30f }) {
        AsyncUtil::TaskManager::GetSingleton().AddDelayedTask(delay, [droppedHandle, droppedFormID, delay]() {
            auto reference = droppedHandle.get().get();
            if (!reference) {
                spdlog::warn("OnDrop state sample: reference {:08X} no longer resolves after {:.2f}s", droppedFormID, delay);
                return;
            }
            spdlog::debug("OnDrop state sample: reference {:08X} after {:.2f}s, enabled {}, 3D {:p}",
                droppedFormID, delay, !reference->IsDisabled(), static_cast<const void*>(reference->GetCurrent3D()));
        });
    }

    spdlog::info("{} type relic {} dropped by {} at reference {:08X}; callable reference recorded",
        static_cast<std::uint8_t>(relic->GetType()), relic->weap->GetFullName(), a_actor->GetName(), a_droppedReference->formID);
}

void RelicManager::OnPickUp(RE::Actor* a_actor, RE::TESBoundObject* a_object, std::int32_t a_count, RE::TESObjectREFR* a_fromRefr, std::optional<RelicManager::RelicIdentity> a_identity, RE::ExtraDataList* a_transferList)
{
    if (!a_actor || !Config::SpecialWeapon) return;
    if (!a_object || !a_object->IsWeapon()) return;

    std::optional<RelicIdentity> referenceIdentity;
    if (a_fromRefr) {
        ReadLocker lock(activeRelicsMapLock);
        for (const auto& [identity, relic] : activeRelics) {
            if (relic && relic->currentReference == a_fromRefr && GetRelicBaseFormID(*relic) == a_object->formID) {
                referenceIdentity = identity;
                break;
            }
        }
    }

    if (referenceIdentity && a_identity && *referenceIdentity != *a_identity)
        spdlog::warn("OnPickUp: source reference identity {:016X} differs from hook identity {:016X}; keeping source reference identity",
            *referenceIdentity, *a_identity);

    const auto isRegisteredIdentity = [this](const std::optional<RelicIdentity>& a_identity) {
        return a_identity && GetActiveRelic(*a_identity);
    };
    auto relicID = isRegisteredIdentity(referenceIdentity) ? referenceIdentity
        : isRegisteredIdentity(a_identity) ? a_identity
        : GetRelicIdentity(a_actor, a_object->As<RE::TESObjectWEAP>());
    if (!isRegisteredIdentity(relicID)) {
        spdlog::warn("OnPickUp: {} relic ID is not valid (hook {:016X}, reference {:016X})",
            a_object->GetName(), a_identity.value_or(0x0), referenceIdentity.value_or(0x0));
        return;
    }

    auto activeRelic = GetActiveRelic(*relicID);
    if (activeRelic) {
        const auto uniqueID = GetRelicUniqueID(*activeRelic);
        bool identityStored = false;
        auto entry = ExtraDataUtil::GetInventoryEntry(a_actor, a_object);
        const auto isTransferredList = [entry](RE::ExtraDataList* a_list) {
            return a_list && entry && entry->extraLists
                && std::find(entry->extraLists->begin(), entry->extraLists->end(), a_list) != entry->extraLists->end();
        };
        auto transferredList = isTransferredList(a_transferList) ? a_transferList : nullptr;
        if (!transferredList && a_fromRefr && a_fromRefr->GetBaseObject() == a_object) {
            auto sourceList = &a_fromRefr->extraList;
            if (isTransferredList(sourceList))
                transferredList = sourceList;
        }
        const auto stampTransferredList = [a_object, uniqueID](RE::ExtraDataList* a_list) {
            const auto xUID = a_list ? a_list->GetByType<RE::ExtraUniqueID>() : nullptr;
            if (ExtraDataUtil::IsRelicStamp(xUID, a_object->formID) && !ExtraDataUtil::HasRelicIdentity(a_list, a_object->formID, uniqueID))
                return false;
            return ExtraDataUtil::SetRelicIdentity(a_list, a_object->formID, uniqueID);
        };
        if (transferredList)
            identityStored = stampTransferredList(transferredList);
        const bool rightEquipped = a_actor->GetEquippedObject(false) == a_object;
        const bool leftEquipped = a_actor->GetEquippedObject(true) == a_object;
        if (!identityStored && (rightEquipped || leftEquipped)) {
            auto wornList = ExtraDataUtil::FindWornExtraList(a_actor, a_object, leftEquipped && !rightEquipped);
            const auto wornUID = wornList ? wornList->GetByType<RE::ExtraUniqueID>() : nullptr;
            if (wornList && (!wornUID || ExtraDataUtil::HasRelicIdentity(wornList, a_object->formID, uniqueID)))
                identityStored = ExtraDataUtil::SetRelicIdentity(wornList, a_object->formID, uniqueID);
        }
        if (!identityStored)
            identityStored = ExtraDataUtil::EnsureTransferInventoryIdentity(a_actor, a_object, uniqueID);
        if (!identityStored) {
            spdlog::warn("OnPickUp: {} instance {:04X} remains unassigned to {} because its inventory identity could not be verified; dropped reference retained",
                a_object->GetName(), uniqueID, a_actor->GetName());
            if (entry && entry->extraLists) {
                for (auto* xList : *entry->extraLists) {
                    const auto xUID = xList ? xList->GetByType<RE::ExtraUniqueID>() : nullptr;
                    spdlog::debug("OnPickUp unresolved list {:p}: base {:08X}, UID {:04X}, marker {}, worn {}",
                        static_cast<void*>(xList), xUID ? xUID->baseID : 0u, xUID ? xUID->uniqueID : 0u,
                        xUID ? xUID->pad16 : 0u, ExtraDataUtil::IsWornList(xList));
                }
            }
            return;
        }
        BaseActor* activeActor = a_actor->IsPlayerRef() ? GetOrInitializePlayer() : GetOrCreateActiveActor(a_actor->GetHandle());
        if (!activeActor) {
            spdlog::error("failed to get or initialize {}", a_actor->GetName());
            return;
        }
        activeRelic->OnEquip(activeActor);
        activeActor->TouchKnownRelic(activeRelic);
        spdlog::debug("OnPickUp: {} identity {:016X} retained by {}", a_object->GetName(), relicID.value(), a_actor->GetName());

        if (auto thrownWeapon = activeRelic->As<ThrowableRelicWeapon>()) {
            thrownWeapon->ResetProjectile();
        }
        spdlog::info("{} type relic {} picked up by {}", (uint8_t)activeRelic->GetType(), activeRelic->weap->GetFullName(), a_actor->GetName());
    }
}

void RelicManager::OnWorldPickup(RE::Actor* a_actor, RE::TESBoundObject* a_object, RE::TESObjectREFR* a_fromRefr, const std::uint16_t a_uniqueID)
{
    if (!a_actor || !a_object || !a_object->IsWeapon())
        return;

    if (!a_actor->IsPlayerRef()) {
        const bool hasSourceReference = a_fromRefr && a_fromRefr->GetObjectReference() == a_object;
        std::optional<RelicIdentity> relicID;
        if (hasSourceReference) {
            {
                ReadLocker lock(activeRelicsMapLock);
                for (const auto& [identity, relic] : activeRelics) {
                    if (relic && relic->currentReference == a_fromRefr && GetRelicBaseFormID(*relic) == a_object->formID) {
                        relicID = identity;
                        break;
                    }
                }
            }
            if (!relicID)
                relicID = GetRelicIdentityFromExtraList(a_object, &a_fromRefr->extraList);
        }
        if (!relicID && a_uniqueID != 0u) {
            const auto candidate = MakeRelicIdentity(a_object->formID, a_uniqueID);
            auto activeRelic = GetActiveRelic(candidate);
            if (activeRelic && activeRelic->currentReference && (!a_fromRefr || activeRelic->currentReference == a_fromRefr))
                relicID = candidate;
        }

        auto activeRelic = relicID ? GetActiveRelic(*relicID) : nullptr;
        if (activeRelic) {
            const auto uniqueID = GetRelicUniqueID(*activeRelic);
            auto entry = ExtraDataUtil::GetInventoryEntry(a_actor, a_object);
            auto sourceList = hasSourceReference ? &a_fromRefr->extraList : nullptr;
            RE::ExtraDataList* transferList = nullptr;
            if (entry && entry->extraLists) {
                if (sourceList && std::find(entry->extraLists->begin(), entry->extraLists->end(), sourceList) != entry->extraLists->end())
                    transferList = sourceList;
                if (!transferList)
                    transferList = ExtraDataUtil::FindExactRelicExtraList(a_actor, a_object, uniqueID);
                if (!transferList && entry->countDelta == 1 && entry->extraLists->size() == 1u)
                    transferList = entry->extraLists->front();
            }
            if (!transferList && entry && entry->countDelta == 1
                && ExtraDataUtil::EnsureTransferInventoryIdentity(a_actor, a_object, uniqueID))
                transferList = ExtraDataUtil::FindExactRelicExtraList(a_actor, a_object, uniqueID);
            if (!transferList || !ExtraDataUtil::SetRelicIdentity(transferList, a_object->formID, uniqueID)) {
                spdlog::warn("OnWorldPickup: {} instance {:04X} could not be matched to {}'s inventory list; source reference retained",
                    a_object->GetName(), uniqueID, a_actor->GetName());
                return;
            }

            auto wielder = activeRelic->GetWielder();
            if (!wielder || wielder->GetActor() != a_actor)
                OnPickUp(a_actor, a_object, 1, a_fromRefr, *relicID, transferList);
            spdlog::debug("OnWorldPickup: {} instance {:04X} identity restored for {} from reference {:08X}",
                a_object->GetName(), uniqueID, a_actor->GetName(), a_fromRefr ? a_fromRefr->formID : 0u);
            return;
        }
        spdlog::debug("OnWorldPickup: {} has no registered relic identity for source UID {:04X}", a_object->GetName(), a_uniqueID);
        return;
    }

    const auto uniqueID = GetUniqueID(a_actor, a_object, 6969u);
    if (!uniqueID)
        return;

    const auto relicID = MakeRelicIdentity(a_object->formID, *uniqueID);
    WriteLocker lock(activeRelicsMapLock);
    auto it = activeRelics.find(relicID);
    if (it != activeRelics.end() && it->second && it->second->currentReference) {
        it->second->currentReference = nullptr;
        spdlog::debug("OnWorldPickup: cleared dropped reference for {} after inventory identity {:016X} was restored",
            a_object->GetName(), relicID);
    }
}

void RelicManager::OnInventoryTransfer(RE::Actor* a_fromActor, RE::Actor* a_toActor, RE::TESBoundObject* a_object, const std::uint16_t a_uniqueID)
{
    if (!a_fromActor || !a_toActor || a_fromActor->IsPlayerRef() || !a_toActor->IsPlayerRef() || !a_object || !a_object->IsWeapon())
        return;

    std::optional<RelicIdentity> relicID;
    if (a_uniqueID != 0u) {
        const auto candidate = MakeRelicIdentity(a_object->formID, a_uniqueID);
        auto relic = GetActiveRelic(candidate);
        const auto belongsToSource = [a_fromActor](BaseActor* a_wrapper) {
            return a_wrapper && a_wrapper->GetActorFormID() == a_fromActor->formID;
        };
        if (relic && (relic->currentReference || belongsToSource(relic->GetOwner()) || belongsToSource(relic->GetWielder()) || belongsToSource(relic->GetLastWielder())))
            relicID = candidate;
    }
    if (!relicID)
        relicID = FindRegisteredRelicByForm(a_fromActor, a_object);
    if (!relicID)
        return;

    auto activeRelic = GetActiveRelic(*relicID);
    if (!activeRelic)
        return;

    const auto uniqueID = GetRelicUniqueID(*activeRelic);
    auto wielder = activeRelic->GetWielder();
    if (wielder && wielder->GetActorFormID() == a_toActor->formID && !activeRelic->currentReference
        && ExtraDataUtil::FindExactRelicExtraList(a_toActor, a_object, uniqueID))
        return;

    auto entry = ExtraDataUtil::GetInventoryEntry(a_toActor, a_object);
    RE::ExtraDataList* transferList = nullptr;
    if (entry && entry->extraLists) {
        for (auto* xList : *entry->extraLists) {
            const auto xUID = xList ? xList->GetByType<RE::ExtraUniqueID>() : nullptr;
            if (!xUID || xUID->uniqueID != uniqueID)
                continue;
            if (transferList) {
                transferList = nullptr;
                break;
            }
            if (ExtraDataUtil::IsRelicStamp(xUID, a_object->formID) && !ExtraDataUtil::HasRelicIdentity(xList, a_object->formID, uniqueID))
                break;
            transferList = xList;
        }
        if (transferList && !ExtraDataUtil::SetRelicIdentity(transferList, a_object->formID, uniqueID))
            transferList = nullptr;
    }
    OnPickUp(a_toActor, a_object, 1, nullptr, *relicID, transferList);
}

void RelicManager::OnEquip(RE::Actor* a_actor, RE::TESBoundObject* a_object, RE::ExtraDataList* a_extraData)
{
    if (!a_actor || !a_actor->IsHumanoid() || (a_actor->IsPlayerRef() && !Config::SpecialWeapon)) return;
    if (!a_object || !a_object->IsWeapon()) return;

    BaseActor* activeActor = a_actor->IsPlayerRef() ? GetOrInitializePlayer() : GetActiveActor(a_actor->GetHandle());
    if (!activeActor || !activeActor->IsValid()) {
        if (a_actor->IsPlayerRef()) {
            spdlog::warn("weird, {} player is not an active actor!", a_actor->GetName());
            return;
        } else {
            if (!Config::NPCMayhemMode)
                spdlog::debug("{} is not an active actor", a_actor->GetName());
            activeActor = nullptr;
        }
    }

    RelicWeapon* activeRelic = nullptr;

    auto rObject = a_actor->GetEquippedObject(false);
    auto lObject = a_actor->GetEquippedObject(true);
    auto rWeapon = rObject ? rObject->As<RE::TESObjectWEAP>() : nullptr;
    auto lWeapon = lObject ? lObject->As<RE::TESObjectWEAP>() : nullptr;

    bool isUnregisteredAssignment = false;
    if (rWeapon == a_object || lWeapon == a_object) {
        auto weapon = rWeapon == a_object ? rWeapon : lWeapon;
        const auto assignment = Config::GetWeaponAssignment(a_actor->formID, weapon->formID);
        const auto equippedRelic = FindEquippedRelic(a_actor, weapon, rWeapon != a_object, a_extraData);
        if (assignment && (!equippedRelic || equippedRelic->GetType() == static_cast<RelicType>(*assignment))) {
            if (!activeActor && !a_actor->IsPlayerRef())
                activeActor = GetOrCreateActiveActor(a_actor->GetHandle());
            const auto type = static_cast<RelicType>(*assignment);
            if (type != RelicType::kNone)
                RegisterInventoryWeapon(a_actor, weapon, type);
            if (type == RelicType::kNone) {
                isUnregisteredAssignment = true;
                if (rWeapon == a_object && activeActor) {
                    activeActor->OnEquip(nullptr);
                    if (lWeapon && !Config::GetWeaponAssignment(a_actor->formID, lWeapon->formID)
                        && activeActor->GetLeftHandRelic() && activeActor->GetLeftHandRelic()->GetType() == RelicType::kBladesOfChaos)
                        RegisterInventoryWeapon(a_actor, lWeapon, RelicType::kNone);
                } else if (activeActor) {
                    activeActor->SetLeftHandRelic(nullptr);
                    if (activeActor->GetLastLeftHandRelic() && activeActor->GetLastLeftHandRelic()->weap == weapon)
                        activeActor->SetLastLeftHandRelic(nullptr);
                }
            } else if (rWeapon == a_object && lWeapon && !Config::GetWeaponAssignment(a_actor->formID, lWeapon->formID)) {
                if (type == RelicType::kBladesOfChaos)
                    RegisterInventoryWeapon(a_actor, lWeapon, RelicType::kBladesOfChaos);
                else if (activeActor && activeActor->GetLeftHandRelic() && activeActor->GetLeftHandRelic()->GetType() == RelicType::kBladesOfChaos)
                    RegisterInventoryWeapon(a_actor, lWeapon, RelicType::kNone);
            }
        }
    }

    if (rWeapon == a_object && !isUnregisteredAssignment) {
        const auto relicID = GetRelicIdentity(a_actor, rWeapon, a_extraData).value_or(0x0);
        if (relicID == 0x0) {
            if (Config::NPCMayhemMode && !a_actor->IsPlayerRef())
                return;
            spdlog::warn("{} relic ID is not valid", rWeapon->GetFullName());
            return;
        }

        auto it = activeRelics.find(relicID);
        activeRelic = it != activeRelics.end() && it->second ? it->second.get() : nullptr;

        if (activeRelic) {
            if (!activeActor)
                activeActor = a_actor->IsPlayerRef() ? GetOrInitializePlayer() : GetOrCreateActiveActor(a_actor->GetHandle());
            if (!activeActor || !activeActor->IsValid()) {
                spdlog::error("failed to get or initialize {}", a_actor->GetName());
                return;
            }

            activeRelic->OnEquip(activeActor);

            spdlog::info("{} type relic {} equipped by {}", static_cast<std::uint8_t>(activeRelic->GetType()), activeRelic->weap->GetFullName(), a_actor->GetName());

            auto& knownRelics = activeActor->GetKnownRelics();
            if (std::find(knownRelics.rbegin(), knownRelics.rend(), relicID) == knownRelics.rend())
                knownRelics.emplace_back(relicID);
            if (auto thrownWeapon = activeRelic->As<ThrowableRelicWeapon>())
                thrownWeapon->ResetProjectile();
        }
    } else if (lWeapon == a_object && !isUnregisteredAssignment) {
        const auto relicID = GetRelicIdentity(a_actor, lWeapon, a_extraData).value_or(0x0);
        if (relicID == 0x0) {
            spdlog::warn("{} left-hand relic ID is not valid", lWeapon->GetFullName());
            if (activeActor)
                activeActor->SetLeftHandRelic(nullptr);
        } else {
            auto it = activeRelics.find(relicID);
            activeRelic = it != activeRelics.end() && it->second ? it->second.get() : nullptr;
            if (activeRelic) {
                if (!activeActor)
                    activeActor = a_actor->IsPlayerRef() ? GetOrInitializePlayer() : GetOrCreateActiveActor(a_actor->GetHandle());
                if (!activeActor || !activeActor->IsValid()) {
                    spdlog::error("failed to get or initialize {}", a_actor->GetName());
                    return;
                }

                activeRelic->OnEquip(activeActor);
                auto& knownRelics = activeActor->GetKnownRelics();
                if (std::find(knownRelics.rbegin(), knownRelics.rend(), relicID) == knownRelics.rend())
                    knownRelics.emplace_back(relicID);
                if (auto thrownWeapon = activeRelic->As<ThrowableRelicWeapon>())
                    thrownWeapon->ResetProjectile();
                spdlog::info("{} type relic {} equipped in left hand by {}", static_cast<std::uint8_t>(activeRelic->GetType()), activeRelic->weap->GetFullName(), a_actor->GetName());
            }
            if (activeActor)
                activeActor->SetLeftHandRelic(activeRelic);
        }
    } else if (!isUnregisteredAssignment) {
        spdlog::warn("weird, a weapon equipped some interesting node.");
        return;
    }

    if (activeActor && activeActor->IsValid()) {
        if (activeActor->IsInRage()) {
            if (auto rager = activeActor->GetCapabilityAs<Rager>(); rager && !rager->IsWantFinishRage())
                activeActor->EndRage(false, false, false);
        }

        if (rWeapon == a_object)
            activeActor->OnEquip(activeRelic);

        if (auto aimer = activeActor->GetCapabilityAs<Aimer>(); aimer) {
            if (!aimer->IsWeaponValid())
                activeActor->AimStop();
            else if (activeActor->IsWantAim())
                activeActor->AimStart();
            else
                activeActor->AimStop();
        }
    }

    if (a_actor->IsPlayer()) {
        const auto rightRelic = activeActor ? activeActor->GetRightHandRelic() : nullptr;
        Config::SpecialWeapon->value = rightRelic ? static_cast<std::uint8_t>(rightRelic->GetType()) : static_cast<std::uint8_t>(RelicType::kNone);
    }
}

void RelicManager::OnUnequip(RE::Actor* a_actor, RE::TESBoundObject* a_object, const RE::BGSEquipSlot* a_slotToReplace, RE::ExtraDataList* a_extraList)
{
    if (!a_actor || (a_actor->IsPlayerRef() && !Config::SpecialWeapon)) return;
    if (!a_object || !a_object->IsWeapon()) return;

    BaseActor* activeActor = a_actor->IsPlayerRef() ? GetOrInitializePlayer() : GetActiveActor(a_actor->GetHandle());
    if (!activeActor) {
        spdlog::error("{} is not an active actor", a_actor->GetName());
        return;
    }

    auto rObject = a_actor->GetEquippedObject(false);
    auto lObject = a_actor->GetEquippedObject(true);
    auto rWeapon = rObject ? rObject->As<RE::TESObjectWEAP>() : nullptr;
    auto lWeapon = lObject ? lObject->As<RE::TESObjectWEAP>() : nullptr;

    if (rWeapon == a_object) {
        const auto relicID = GetRelicIdentity(a_actor, rWeapon, a_extraList).value_or(0x0);
        if (relicID == 0x0) {
            spdlog::warn("OnUnequip: {} is not relic", rWeapon->GetFullName());
            activeActor->OnEquip(nullptr);
            return;
        }

        auto it = activeRelics.find(relicID);
        auto activeRelic = it != activeRelics.end() && it->second ? it->second.get() : nullptr;
        if (activeRelic) {
            if (auto thrownWeapon = activeRelic->As<ThrowableRelicWeapon>())
                static_cast<void>(thrownWeapon->CacheWeaponModel(activeActor->GetWeaponBone()));
            activeRelic->OnEquip(nullptr);
            a_slotToReplace = nullptr;
            spdlog::debug("{} type relic {} unequipped by {}", static_cast<std::uint8_t>(activeRelic->GetType()), activeRelic->weap->GetFullName(), a_actor->GetName());
        } else {
            spdlog::warn("weird, {} is not in the active relics list", rWeapon->GetFullName());
        }
        activeActor->OnEquip(nullptr);
    } else if (lWeapon == a_object) {
        const auto relicID = GetRelicIdentity(a_actor, lWeapon, a_extraList).value_or(0x0);
        if (relicID != 0x0) {
            auto it = activeRelics.find(relicID);
            if (it != activeRelics.end() && it->second) {
                it->second->OnEquip(nullptr);
                spdlog::debug("{} type relic {} unequipped from left hand by {}", static_cast<std::uint8_t>(it->second->GetType()), it->second->weap->GetFullName(), a_actor->GetName());
            }
        }
        activeActor->SetLeftHandRelic(nullptr);
    } else {
        spdlog::warn("weird, a weapon unequipped some interesting node.");
    }

    if (a_actor->IsPlayer()) {
        const auto rightRelic = activeActor->GetRightHandRelic();
        Config::SpecialWeapon->value = rightRelic ? static_cast<std::uint8_t>(rightRelic->GetType()) : static_cast<std::uint8_t>(RelicType::kNone);
    }
}

void RelicManager::BeforeDamage(RE::Actor* a_target, RE::HitData& a_this)
{
    if (a_target) {
        if (player && player->IsValid()) {
            player->BeforeDamage(a_target, a_this);
        }
        if (auto it = activeActors.find(a_target->GetHandle()); it != activeActors.end() && it->second) {
            it->second->BeforeDamage(a_target, a_this);
        } else if (auto it = activeActors.find(a_this.aggressor.get()->GetHandle()); it != activeActors.end() && it->second) {
            it->second->BeforeDamage(a_target, a_this);
        } 
    }
}

void RelicManager::BeforeDamage(RE::Projectile* a_this, RE::hkpAllCdPointCollector* a_AllCdPointCollector)
{
    if (a_this && a_AllCdPointCollector) {
        for (auto& point : a_AllCdPointCollector->hits) {
        //    const auto proj     = RE::TESHavokUtilities::FindCollidableRef(*point.rootCollidableA);
            const auto target   = RE::TESHavokUtilities::FindCollidableRef(*point.rootCollidableB);

            if (target && target->formType == RE::FormType::ActorCharacter) {
                if (const auto victim = target->As<RE::Actor>()) {
                    if (auto it = activeActors.find(victim->GetHandle()); it != activeActors.end() && it->second) {
                        it->second->BeforeDamage(a_this, true);
                    }
                }
                auto shooter = a_this->GetProjectileRuntimeData().shooter.get();
                if (const auto aggressor = shooter ? shooter->As<RE::Actor>() : nullptr) {
                    if (auto it = activeActors.find(aggressor->GetHandle()); it != activeActors.end() && it->second) {
                        it->second->BeforeDamage(a_this, false);
                    }
                }
            }
        }
    }
}

void RelicManager::OnMenuOpenCloseEvent(const bool a_opening)
{
    for (const auto& [id, relic] : activeRelics) {
        if (relic)
            relic->OnMenuOpenCloseEvent(a_opening);
    }
}

void RelicManager::OnProcessEvent(const RE::BSAnimationGraphEvent* a_event)
{
    if (!a_event || !a_event->holder) return;

    using namespace Util; // for hash and _h operator

    const auto eventTag = hash(a_event->tag.data(), a_event->tag.size());
    switch (eventTag) {
    case "SkipNextEquipAnimation"_h:
    case "CallWeapon"_h:
    case "ThrowAttackStart"_h:
    case "ThrowWeapon"_h:
    case "ThrowWeaponL"_h:
    case "ThrowWeaponV"_h:
    case "ThrowWeaponH"_h:
    case "LeviChargeStart"_h:
    case "LeviChargeEnd"_h:
    case "MjolnirChargeStart"_h:
    case "MjolnirCharge1"_h:
    case "MjolnirCharge2"_h:
    case "MjolnirCharge3"_h:
    case "ThrowSpear"_h:
    case "DraupnirsCallStage1"_h:
    case "DraupnirsCallStage2"_h:
    case "DraupnirsCall"_h:
    case "RageFuryTriggerStart"_h:
    case "RageValorStart"_h:
    case "RageValorEnd"_h:
    case "RageFinish"_h:
    case "weaponSwing"_h:
    case "MCO_AttackInitiate"_h:
    case "MCO_PowerAttackInitiate"_h:
    case "MCO_SprintAttackInitiate"_h:
    case "MCO_SprintPowerAttackInitiate"_h:
    case "Bfco_AttackStartFX"_h:
    case "AttackWinStart"_h:
    case "MCO_WinOpen"_h:
    case "MCO_PowerWinOpen"_h:
    case "BFCO_NextWinStart"_h:
    case "BFCO_NextPowerWinStart"_h:
    case "Collision_AttackEnd"_h:
    case "InsertDraupnir"_h:
    case "RainOfSpear"_h:
    case "MCO_AttackStateExit"_h:
    case "tailCombatState"_h:
    case "tailCombatIdle"_h:
    case "attackStop"_h:
    case "IdleStop"_h:
    case "CastOKStop"_h:
    case "ThrowAttackEnd"_h:
    case "throwAttackReady"_h:
    case "throwPowerAttackReady"_h:
    case "throwAttackEndStart"_h:
    case "throwPowerAttackEndStart"_h:
    case "FootLeft"_h:
    case "FootRight"_h:
    case "PickNewIdle"_h:
        break;
    default:
        return;
    }

    auto actor = a_event->holder->As<RE::Actor>();
    if (!actor) return;

    const auto actorHandle = actor->GetHandle();
    auto taskInterface = SKSE::GetTaskInterface();
    if (!taskInterface) return;

    std::optional<ThrowSnapshot> throwSnapshot;
    switch (eventTag) {
    case "ThrowWeapon"_h:
    case "ThrowWeaponL"_h:
    case "ThrowWeaponV"_h:
    case "ThrowWeaponH"_h:
    case "ThrowSpear"_h:
        throwSnapshot = BaseActor::CaptureThrowSnapshot(actor);
        break;
    default:
        break;
    }

    taskInterface->AddTask([actorHandle, eventTag, throwSnapshot]() {
        auto gameActor = actorHandle.get().get();
        if (!gameActor) return;

        auto manager = RelicManager::GetSingleton();
        BaseActor* activeActor = gameActor->IsPlayerRef()
            ? manager->GetOrInitializePlayer()
            : manager->GetActiveActor(actorHandle);
        if (!activeActor || !activeActor->IsValid()) return;

        gameActor = activeActor->GetActor();
        if (!gameActor) return;

        switch (eventTag) {
        // Start phase
        case "SkipNextEquipAnimation"_h:
            activeActor->SetSkipEquipAnim(true);
            break;
//        case "BeginWeaponDraw"_h:
//            if (WeaponIdentify::isLeviathanAxe && Kratos::GetSingleton()->IsCanCallAxe()) {
//                if ((uint_fast8_t)LeviathanAxe::GetSingleton()->GetThrowState() > 1U && (uint_fast8_t)LeviathanAxe::GetSingleton()->GetThrowState() < 5U) LeviathanAxe::GetSingleton()->Call();
//            }
//            else if (WeaponIdentify::isMjolnir && Kratos::GetSingleton()->IsCanCallMjolnir()) {
//                if ((uint_fast8_t)Mjolnir::GetSingleton()->GetThrowState() > 1U && (uint_fast8_t)Mjolnir::GetSingleton()->GetThrowState() < 5U) Mjolnir::GetSingleton()->Call();
//            }
//            break;
        case "CallWeapon"_h:
            activeActor->CallWeapon();
            break;
        case "ThrowAttackStart"_h:
            if (auto rHandRelic = activeActor->GetRightHandRelic())
                rHandRelic->ResetCharge(rHandRelic->enchMag, rHandRelic->defaultEnchMag);
            break;
        case "ThrowWeapon"_h:
            activeActor->ThrowWeapon(RotationType::kNone, ThrowType::kNormalThrow, throwSnapshot);
            break;
        case "ThrowWeaponL"_h:
            activeActor->ThrowWeapon(RotationType::kSpinLateral, ThrowType::kNormalThrow, throwSnapshot);
            break;
        case "ThrowWeaponV"_h:
            activeActor->ThrowWeapon(RotationType::kSpinVertical, ThrowType::kPowerThrow, throwSnapshot);
            break;
        case "ThrowWeaponH"_h:
            activeActor->ThrowWeapon(RotationType::kSpinLateral, ThrowType::kHomingThrow, throwSnapshot);
            break;
        case "LeviChargeStart"_h:
            activeActor->StartWeaponCharging();
            break;
        case "LeviChargeEnd"_h:
            activeActor->StopWeaponCharging();
            break;
        case "MjolnirChargeStart"_h:
            if (auto assets = Assets::GetSingleton(); assets && gameActor) {
                auto rHandBone = activeActor->GetRHandBone();
                if (auto handEffect = assets->VFXeffects.handShock; handEffect && rHandBone)
                    gameActor->ApplyArtObject(handEffect, 1.f, nullptr, false, false, rHandBone, false);
                if (auto soundEffect = assets->soundEffects.chargeLevi; soundEffect && rHandBone)
                    ObjectUtil::Sound::PlaySound(soundEffect, rHandBone, 5.f);
            }
            break;
        case "MjolnirCharge1"_h:
            activeActor->ChargeWeapon(1u);
            break;
        case "MjolnirCharge2"_h:
            activeActor->ChargeWeapon(2u);
            break;
        case "MjolnirCharge3"_h:
            activeActor->ChargeWeapon(3u);
            break;
//        case "MjolnirChargeEnd"_h:
    //    activeActor->ChargeEnd();
    //        if (auto manager = Kratos::GetSingleton(); manager && manager->IsCanCharge(PlayerCharacter::GetSingleton(), RelicType::kMjolnir))
    //            if (auto mjolnir = Mjolnir::GetSingleton())
    //                mjolnir->Charge(Config::ChargeHitCount, Config::ChargeMagnitude, 3u, -1);
    //        break;
        case "ThrowSpear"_h:
            activeActor->ThrowWeapon(RotationType::kNone, ThrowType::kNormalThrow, throwSnapshot);
            break;
        case "DraupnirsCallStage1"_h:
            activeActor->ChargeWeapon(1u);
            break;
        case "DraupnirsCallStage2"_h:
            activeActor->ChargeWeapon(2u);
            break;
        case "DraupnirsCall"_h:
            activeActor->ChargeWeapon(3u);
            break;
        //  rage
        case "RageFuryTriggerStart"_h:
            activeActor->SetRageType(RageType::kFury);
            activeActor->StartRage();
            break;
        case "RageValorStart"_h:
            activeActor->SetRageType(RageType::kValor);
            activeActor->StartRage();
            break;
        case "RageValorEnd"_h:
            activeActor->EndRage(true);
            break;
        case "RageFinish"_h:
            activeActor->EndRage(true, false);
            break;
        case "weaponDraw"_h:
    //    activeActor->WeaponDrawEvent();
            break;
        case "weaponSwing"_h:
            if (activeActor->IsInRage())
                activeActor->RestoreRage(360.f, true);
            break;
    //    case "CastOKStart"_h:
        case "MCO_AttackInitiate"_h:
        case "MCO_PowerAttackInitiate"_h:
        case "MCO_SprintAttackInitiate"_h:
        case "MCO_SprintPowerAttackInitiate"_h:
        case "Bfco_AttackStartFX"_h:
            if (activeActor->IsInRage())
                activeActor->RestoreRageDirect(-(Config::RageDamageRate->value * 0.25f), false);
            if (auto rHandRelic = activeActor->GetRightHandRelic())
                rHandRelic->ResetCharge(rHandRelic->enchMag, rHandRelic->defaultEnchMag);
            break;
        case "AttackWinStart"_h:
        case "MCO_WinOpen"_h:
        case "MCO_PowerWinOpen"_h:
        case "BFCO_NextWinStart"_h:
        case "BFCO_NextPowerWinStart"_h:
        case "Collision_AttackEnd"_h:
            if (activeActor->IsInRage())
                activeActor->RestoreRageDirect(-(Config::RageDamageRate->value * 0.25f), false);
            if (auto rHandRelic = activeActor->GetRightHandRelic())
                rHandRelic->ResetCharge(rHandRelic->enchMag, rHandRelic->defaultEnchMag, true);
            break;
        case "InsertDraupnir"_h:
            activeActor->ThrowWeapon(RotationType::kNone, ThrowType::kMelee);
            break;
        case "ThrowAttackEnd"_h:
            if (auto aimer = activeActor->GetCapabilityAs<Aimer>(); aimer) {
                if (!aimer->IsWeaponValid() || !activeActor->IsWantAim())
                    activeActor->AimStop();
            }
            break;
        case "RainOfSpear"_h:
            activeActor->ThrowWeapon(RotationType::kNone, ThrowType::kArtilleryThrow);
            break;
//        case "BFCO_DIY_recovery"_h:
//        case "MCO_Recovery"_h:
        case "MCO_AttackStateExit"_h:
        case "tailCombatState"_h:
        case "tailCombatIdle"_h:
        case "attackStop"_h:
        case "IdleStop"_h:
        case "CastOKStop"_h:
            if (activeActor->IsInRage())
                activeActor->RestoreRageDirect(-(Config::RageDamageRate->value * 0.25f), false);
            if (Config::IsAdvancedThrowingInstalled) {
                activeActor->StopChargingThrow();
            }
            if (auto aimer = activeActor->GetCapabilityAs<Aimer>(); aimer) {
                if (!aimer->IsWeaponValid())
                    activeActor->AimStop();
                else if (activeActor->IsWantAim())
                    activeActor->AimStart();
                else
                    activeActor->AimStop();
            }
    //    activeActor->OnCombatReadyStateStart();
#ifdef EXPERIMENTAL_SHIELD
            //  animated shield
            ObjectUtil::Actor::SendAnimationEvent(gameActor, "shieldClose");
#endif
            break;
    //            if (auto BoC = BladeOfChaos::GetSingleton()) {
    //                BoC->HideChains(true);
    //            }
        case "chainOpenR"_h:
    //        if (auto BoC = BladeOfChaos::GetSingleton()) {
    //            BoC->HideChains(false);
    //        }
            break;
        case "chainOpenL"_h:
    //        if (auto BoC = BladeOfChaos::GetSingleton()) {
    //            BoC->HideChains(false);
    //        }
            break;
        case "FlameWhiplashStart"_h:
    //    if (auto BoC = BladeOfChaos::GetSingleton()) {
    //        BoC->SetIsScorching();
    //        BoC->SetScorchingSpeed(0.5f);
    //    }
            break;
        case "FlameWhiplashLoop"_h:
    //        if (auto BoC = BladeOfChaos::GetSingleton()) {
    //            if (BoC->IsQueueEnd()) {
    //                gameActor->NotifyAnimationGraph("chainCloseR");
    //                gameActor->NotifyAnimationGraph("IdleStop");
    //            }
    //        }
            break;
        case "FlameWhiplashEnd"_h:
    //        if (auto BoC = BladeOfChaos::GetSingleton()) {
    //            BoC->SetIsScorching(false);
    //        }
            break;
        case "throwAttackReady"_h:
        case "throwPowerAttackReady"_h:
            if (Config::IsAdvancedThrowingInstalled) {
                if (auto thrower = activeActor->GetRightHandRelic() ? activeActor->GetCapabilityAs<Thrower>() : nullptr; thrower && thrower->IsThrowing()) {
                    bool isChargingThrow = false;
                    gameActor->GetGraphVariableBool("bIsPressingAttackButton", isChargingThrow);
                    if (!isChargingThrow) gameActor->GetGraphVariableBool("bIsPressingPowerAttackButton", isChargingThrow);
                    if (isChargingThrow) activeActor->StartChargingThrow();
                }
            }
            break;
        case "throwAttackEndStart"_h:
        case "throwPowerAttackEndStart"_h:
            if (Config::IsAdvancedThrowingInstalled) {
                activeActor->StopChargingThrow();
            }
            break;
        case "FootLeft"_h:
        case "FootRight"_h:
        case "PickNewIdle"_h:
            if (activeActor->IsInRage())
                activeActor->RestoreRageDirect(-(Config::RageDamageRate->value * 0.25f), false);
            break;
        }
    });
}

#pragma endregion

#pragma region Actor Updates and Mayhem
void RelicManager::OnRageConfigChanged()
{
    if (GetOrInitializePlayer())
        player->SetRageType((RageType)Config::RageType);
}

void RelicManager::UpdatePlayer(RE::PlayerCharacter* a_player, float a_delta)
{
    const auto activePlayer = GetOrInitializePlayer();
    NPCAIManager::GetSingleton().Update();
    if (activePlayer) {
        activePlayer->Update(a_delta);
    }

    for (auto& relic : activeRelics) {
        if (relic.second)
            relic.second->Update();
    }
}

void RelicManager::UpdateNPC(RE::Actor* a_this, float a_delta)
{
    if (!a_this || a_this->IsPlayerRef()) {
        return;
    }

    NPCAIManager::GetSingleton().Update();

    if (auto it = activeActors.find(a_this->GetHandle()); it != activeActors.end() && it->second) {
        const auto kratos = static_cast<Kratos*>(it->second.get());
        const auto abilities = kratos->GetRegisteredAbilities() | kratos->GetMayhemAbilities();
        if ((abilities & Kratos::kThrowerAbility) && it->second->GetKnownRelics().empty())
            RegisterActorWeapon(a_this, RelicType::kLeviathanAxe);
        it->second->Update(a_delta);
    }
}

void RelicManager::LateUpdateNPC(RE::Actor* a_this)
{
    if (!a_this || a_this->IsPlayerRef())
        return;

    if (auto it = activeActors.find(a_this->GetHandle()); it != activeActors.end() && it->second)
        it->second->LateUpdate();
}

RelicWeapon* RelicManager::FindEquippedRelic(RE::Actor* a_actor, RE::TESObjectWEAP* a_weapon, const bool a_isLeft, RE::ExtraDataList* a_extraList)
{
    auto identity = GetRelicIdentityFromExtraList(a_weapon, a_extraList);
    if (!identity)
        identity = GetRelicIdentityFromExtraList(a_weapon, ExtraDataUtil::FindWornExtraList(a_actor, a_weapon, a_isLeft));
    return identity ? GetActiveRelic(*identity) : nullptr;
}

void RelicManager::ForgetRelic(RelicWeapon* a_relic)
{
    if (!a_relic)
        return;
    if (player)
        player->ForgetRelic(a_relic);
    for (auto& [handle, activeActor] : activeActors)
        if (activeActor)
            activeActor->ForgetRelic(a_relic);
}

RelicWeapon* RelicManager::RegisterInventoryWeapon(RE::Actor* a_actor, RE::TESObjectWEAP* a_weapon, const RelicType a_type)
{
    if (!a_actor || !a_weapon || a_weapon->formID == 0u || !a_weapon->IsMelee())
        return nullptr;

    auto activeActor = a_actor->IsPlayerRef() ? GetOrInitializePlayer() : GetActiveActor(a_actor->GetHandle());
    if (!activeActor || !activeActor->IsValid())
        return nullptr;

    if (static_cast<std::uint8_t>(a_type) > static_cast<std::uint8_t>(RelicType::kTrident))
        return nullptr;

    const bool isRightEquipped = a_actor->GetEquippedObject(false) == a_weapon;
    const bool isLeftEquipped = a_actor->GetEquippedObject(true) == a_weapon;
    RelicWeapon* existing = isRightEquipped || isLeftEquipped ? FindEquippedRelic(a_actor, a_weapon, !isRightEquipped) : nullptr;
    if (!existing) {
        ReadLocker lock(activeRelicsMapLock);
        for (const auto& [identity, relic] : activeRelics) {
            if (relic && relic->weap == a_weapon && (relic->GetOwner() == activeActor || relic->GetLastWielder() == activeActor || relic->GetWielder() == activeActor)) {
                existing = relic.get();
                break;
            }
        }
    }

    const auto identity = existing ? existing->relicIdentity : RelicIdentity{};
    const auto removeExisting = [&]() {
        if (!existing)
            return;
        if (auto thrownWeapon = existing->As<ThrowableRelicWeapon>())
            thrownWeapon->ResetProjectile();
        existing->OnEquip(nullptr);
        ForgetRelic(existing);
        WriteLocker lock(activeRelicsMapLock);
        activeRelics.erase(existing->relicIdentity);
        existing = nullptr;
    };

    if (a_type == RelicType::kNone) {
        if (existing)
            ExtraDataUtil::ReleaseRelicIdentity(a_actor, a_weapon, static_cast<std::uint16_t>(existing->relicIdentity & 0xFFFFu));
        removeExisting();
        return nullptr;
    }

    if (existing && existing->GetType() == a_type) {
        existing->SetOwner(activeActor);
        if (isRightEquipped) {
            existing->OnEquip(activeActor);
            activeActor->OnEquip(existing);
        } else if (isLeftEquipped) {
            existing->OnEquip(activeActor);
            activeActor->SetLeftHandRelic(existing);
            activeActor->SetLastLeftHandRelic(existing);
            activeActor->TouchKnownRelic(existing);
        } else {
            (void)ExtraDataUtil::EnsureInventoryIdentity(a_actor, a_weapon, static_cast<std::uint16_t>(existing->relicIdentity & 0xFFFFu));
            activeActor->TouchKnownRelic(existing);
        }
        return existing;
    }

    auto relicPtr = RelicFactory::Create(a_type, a_weapon);
    if (!relicPtr)
        return nullptr;

    RelicIdentity newIdentity = identity;
    BaseActor* previousWielder = existing ? existing->GetLastWielder() : nullptr;
    RE::NiPointer<RE::NiNode> cachedWeaponModel;
    if (existing) {
        if (auto throwable = existing->As<ThrowableRelicWeapon>())
            cachedWeaponModel = throwable->GetCachedWeaponModel();
    }
    if (!newIdentity) {
        if (const auto stamped = GetStampedRelicIdentity(a_actor, a_weapon); stamped && !GetActiveRelic(*stamped))
            newIdentity = *stamped;
    }
    if (!newIdentity) {
        const auto changes = a_actor->GetInventoryChanges();
        auto uniqueID = changes ? changes->GetNextUniqueID() : std::uint16_t{ 1u };
        WriteLocker lock(activeRelicsMapLock);
        for (std::uint32_t attempt = 0u; attempt < 0xFFFFu; ++attempt, ++uniqueID) {
            if (uniqueID == 0u)
                continue;
            newIdentity = MakeRelicIdentity(a_weapon->formID, uniqueID);
            if (!activeRelics.contains(newIdentity))
                break;
            newIdentity = 0u;
        }
        if (!newIdentity)
            return nullptr;
        relicPtr->relicIdentity = newIdentity;
        activeRelics.emplace(newIdentity, std::move(relicPtr));
    } else {
        relicPtr->relicIdentity = newIdentity;
        removeExisting();
        WriteLocker lock(activeRelicsMapLock);
        activeRelics.emplace(newIdentity, std::move(relicPtr));
    }

    auto registered = GetActiveRelic(newIdentity);
    if (!registered)
        return nullptr;
    registered->SetOwner(activeActor);
    registered->lastWielder = previousWielder;
    if (cachedWeaponModel) {
        if (auto throwable = registered->As<ThrowableRelicWeapon>())
            (void)throwable->CacheWeaponModel(cachedWeaponModel.get());
    }
    if (isRightEquipped) {
        registered->OnEquip(activeActor);
        activeActor->OnEquip(registered);
        (void)ExtraDataUtil::StampWornIdentity(a_actor, a_weapon, static_cast<std::uint16_t>(newIdentity & 0xFFFFu));
    } else if (isLeftEquipped) {
        registered->OnEquip(activeActor);
        activeActor->SetLeftHandRelic(registered);
        activeActor->SetLastLeftHandRelic(registered);
        activeActor->TouchKnownRelic(registered);
        (void)ExtraDataUtil::StampWornIdentity(a_actor, a_weapon, static_cast<std::uint16_t>(newIdentity & 0xFFFFu));
    } else {
        (void)ExtraDataUtil::EnsureInventoryIdentity(a_actor, a_weapon, static_cast<std::uint16_t>(newIdentity & 0xFFFFu));
        activeActor->TouchKnownRelic(registered);
    }
    spdlog::info("{} is registered as type {} relic for {} ({:x})", a_weapon->GetFullName(), static_cast<std::uint8_t>(a_type), a_actor->GetName(), newIdentity);
    return registered;
}

RelicWeapon* RelicManager::RegisterActorWeapon(RE::Actor* a_actor, const RelicType a_type)
{
    if (!a_actor || a_actor->IsPlayerRef() || a_actor->IsDead())
        return nullptr;
    const auto actorName = a_actor->GetName();

    auto activeActor = GetOrCreateActiveActor(a_actor->GetHandle());
    if (!activeActor) {
        spdlog::warn("[NPCAI] failed to create the active actor for {}", actorName);
        return nullptr;
    }

    const auto object = a_actor->GetEquippedObject(false);
    const auto weapon = object ? object->As<RE::TESObjectWEAP>() : nullptr;
    if (!weapon || weapon->formID == 0x0 || !weapon->IsMelee())
        return nullptr;

    const auto assignment = Config::GetWeaponAssignment(a_actor->formID, weapon->formID);
    const bool hasAssignment = assignment && *assignment <= static_cast<std::uint8_t>(RelicType::kTrident);
    auto relicType = hasAssignment ? static_cast<RelicType>(*assignment) : a_type;

    RelicWeapon* existing = nullptr;
    const auto wornList = ExtraDataUtil::FindWornExtraList(a_actor, weapon, false);
    if (wornList) {
        if (const auto identity = GetRelicIdentity(a_actor, weapon, wornList)) {
            const auto it = activeRelics.find(*identity);
            existing = it != activeRelics.end() && it->second ? it->second.get() : nullptr;
        }
    }
    if (!existing) {
        if (const auto identity = GetRelicIdentity(a_actor, weapon)) {
            const auto it = activeRelics.find(*identity);
            existing = it != activeRelics.end() && it->second ? it->second.get() : nullptr;
        }
    }
    if (!existing) {
        auto rightHandRelic = activeActor->GetRightHandRelic();
        const auto wornUID = wornList ? wornList->GetByType<RE::ExtraUniqueID>() : nullptr;
        const auto rightHandUniqueID = rightHandRelic ? static_cast<std::uint16_t>(rightHandRelic->relicIdentity & 0xFFFFu) : 0u;
        if (rightHandRelic && rightHandRelic->weap == weapon
            && (!wornUID || ExtraDataUtil::HasRelicIdentity(wornList, weapon->formID, rightHandUniqueID)))
            existing = rightHandRelic;
    }

    if (existing)
        relicType = existing->GetType();

    const auto changes = relicType != RelicType::kNone && a_actor->Is3DLoaded() ? a_actor->GetInventoryChanges() : nullptr;

    RelicIdentity identity = 0x0;
    if (existing && existing->GetType() == relicType) {
        existing->SetOwner(activeActor);
        existing->OnEquip(activeActor);
        activeActor->OnEquip(existing);
        (void)ExtraDataUtil::StampWornIdentity(a_actor, weapon, static_cast<std::uint16_t>(existing->relicIdentity & 0xFFFFu));
        return existing;
    }
    if (relicType != RelicType::kNone && !changes)
        return nullptr;

    std::unique_ptr<RelicWeapon> relicPtr;
    if (relicType != RelicType::kNone) {
        relicPtr = RelicFactory::Create(relicType, weapon);
        if (!relicPtr) {
            spdlog::warn("[NPCAI] failed to create relic type {} for {} using {} ({:08X})", static_cast<std::uint8_t>(relicType), actorName, weapon->GetFullName(), weapon->formID);
            return nullptr;
        }
    }

    if (relicType == RelicType::kNone)
        return nullptr;

    std::uint16_t uniqueID = static_cast<std::uint16_t>(changes->GetNextUniqueID());
    RelicWeapon* registered = nullptr;
    {
        WriteLocker lock(activeRelicsMapLock);
        for (std::uint32_t attempt = 0u; attempt < 0xFFFFu; ++attempt, ++uniqueID) {
            if (uniqueID == 0u)
                continue;
            if (!activeRelics.contains(MakeRelicIdentity(weapon->formID, uniqueID)))
                break;
        }
        identity = MakeRelicIdentity(weapon->formID, uniqueID);
        if (uniqueID == 0u || activeRelics.contains(identity)) {
            spdlog::warn("[NPCAI] no free unique ID for {} on {}", weapon->GetFullName(), actorName);
            return nullptr;
        }

        relicPtr->relicIdentity = identity;
        registered = relicPtr.get();
        activeRelics.emplace(identity, std::move(relicPtr));
    }

    registered->SetOwner(activeActor);
    registered->OnEquip(activeActor);
    activeActor->OnEquip(registered);
    (void)ExtraDataUtil::StampWornIdentity(a_actor, weapon, static_cast<std::uint16_t>(identity & 0xFFFFu));
    spdlog::info("[NPCAI] {} is registered as type {} relic for {} ({:x})", weapon->GetFullName(), static_cast<std::uint8_t>(relicType), actorName, identity);
    return registered;
}

void RelicManager::ConvertPlayerCombatTargets()
{
    if (!Config::NPC_AI_Enabled || !Config::NPCMayhemMode)
        return;

    const auto playerCharacter = RE::PlayerCharacter::GetSingleton();
    std::unordered_set<RE::ActorHandle> currentTargets;
    if (playerCharacter && GetOrInitializePlayer() && playerCharacter->IsInCombat() && playerCharacter->GetCombatGroup()) {
        const auto targetHandles = ObjectUtil::Actor::GetNearCombatTargetHandles<std::vector<RE::ActorHandle>>(playerCharacter, FLT_MAX);
        for (const auto& handle : targetHandles) {
            const auto target = handle.get().get();
            if (!target || target->IsPlayerRef() || target->IsDead() || !target->IsHumanoid())
                continue;

            auto activeActor = GetOrCreateActiveActor(handle);
            if (!activeActor)
                continue;
            static_cast<Kratos*>(activeActor)->SetMayhemAbilities(Kratos::kNPCCombatAbilityMask);
            currentTargets.insert(handle);
            RegisterActorWeapon(target, RelicType::kLeviathanAxe);
        }
    }

    for (auto it = mayhemActors.begin(); it != mayhemActors.end();) {
        if (currentTargets.contains(*it)) {
            ++it;
            continue;
        }
        if (auto activeActor = GetActiveActor(*it))
            static_cast<Kratos*>(activeActor)->SetMayhemAbilities(0u);
        it = mayhemActors.erase(it);
    }
    mayhemActors.insert(currentTargets.begin(), currentTargets.end());
}

void RelicManager::StartCombatTargetConversion()
{
    if (!Config::NPC_AI_Enabled || !Config::NPCMayhemMode || combatConversionTaskID != 0u)
        return;

    combatConversionTaskID = NPCAIManager::GetSingleton().GetTaskManager().AddPeriodicTask(
        kCombatConversionDuration, kCombatConversionInterval, []() { RelicManager::GetSingleton()->ConvertPlayerCombatTargets(); });
    if (combatConversionTaskID) {
        ConvertPlayerCombatTargets();
        spdlog::info("[NPCAI] Mayhem Mode registration started (task {}, interval {:.2f}s)", combatConversionTaskID, kCombatConversionInterval);
    } else {
        spdlog::error("[NPCAI] failed to schedule Mayhem Mode registration");
    }
}

void RelicManager::StopCombatTargetConversion()
{
    NPCAIManager::GetSingleton().GetTaskManager().CancelTask(combatConversionTaskID);
    combatConversionTaskID = 0u;
    for (const auto& handle : mayhemActors) {
        if (auto activeActor = GetActiveActor(handle))
            static_cast<Kratos*>(activeActor)->SetMayhemAbilities(0u);
    }
    mayhemActors.clear();
}

#pragma endregion

#pragma region Runtime State Cleanup
void RelicManager::ClearRuntimeState()
{
    CancelRestoreRetry();
    for (auto& relic : activeRelics) {
        if (relic.second) {
            if (auto thrownWeapon = relic.second->As<ThrowableRelicWeapon>())
                thrownWeapon->UnhookProjectiles();
        }
    }

    StopCombatTargetConversion();
    activeRelics.clear();
    activeActors.clear();

    playerPtr.reset();
    player = nullptr;

    if (Config::SpecialWeapon) Config::SpecialWeapon->value = (uint8_t)RelicType::kNone;
}

void RelicManager::ClearSavedState()
{
    savedRelics.clear();
    savedActors.clear();
    restorePending = false;
    restoreAttempts = 0u;
}

BaseActor* RelicManager::GetOrInitializePlayer()
{
    if (!player) {
        auto playerCharacter = RE::PlayerCharacter::GetSingleton();
        if (playerCharacter && playerCharacter->IsHandleValid())
            playerPtr = std::make_unique<Kratos>(playerCharacter->GetHandle());
        else 
            player = nullptr;

        if (playerPtr && playerPtr->IsValid()) {
            player = playerPtr.get();
            if (Config::NPC_AI_Enabled && Config::NPCMayhemMode)
                StartCombatTargetConversion();
        } else {
            playerPtr.reset();
        }
    }
    return player;
}

BaseActor* RelicManager::GetOrCreateActiveActor(RE::ActorHandle a_actorHandle)
{
    auto [it, inserted] = activeActors.try_emplace(a_actorHandle, nullptr);
    if (inserted)
        it->second = std::make_unique<Kratos>(a_actorHandle, 0u);
    if (!it->second || !it->second->IsValid()) {
        if (inserted) activeActors.erase(it);
        return nullptr;
    }
    if (inserted)
        spdlog::info("[NPCAI] active actor {} created ({:08X})", it->second->GetActor()->GetName(), it->second->GetActor()->formID);
    return it->second.get();
}

BaseActor* RelicManager::GetActiveActor(RE::ActorHandle a_actorHandle)
{
    if (auto it = activeActors.find(a_actorHandle); it != activeActors.end() && it->second && it->second->IsValid()) {
        return it->second.get();
    }
    return nullptr;
}

RelicManager::RelicManager()
{
    spdlog::info("[NPCAI] registration system initialized");
    activeActors.reserve(64);
    activeRelics.reserve(256);

    savedActors.reserve(64);
    savedRelics.reserve(256);
}

#pragma endregion

#pragma region Serialization V1
RelicWeapon* RelicManager::FindRuntimeRelic(const SavedRelicKey& a_key)
{
    if (a_key.baseFormID == 0u || a_key.uniqueID == 0u)
        return nullptr;

    const auto identity = MakeRelicIdentity(a_key.baseFormID, a_key.uniqueID);
    const auto it = activeRelics.find(identity);
    return it != activeRelics.end() ? it->second.get() : nullptr;
}

bool RelicManager::ResolveSavedFormID(SKSE::SerializationInterface* a_intfc, RE::FormID& a_formID)
{
    if (!a_intfc || a_formID == 0u)
        return a_formID == 0u;

    RE::FormID resolvedFormID = 0u;
    if (!a_intfc->ResolveFormID(a_formID, resolvedFormID))
        return false;

    a_formID = resolvedFormID;
    return true;
}

bool RelicManager::ReadRelicKey(SKSE::SerializationInterface* a_intfc, SavedRelicKey& a_key)
{
    return a_intfc && a_intfc->ReadRecordData(a_key.baseFormID) && a_intfc->ReadRecordData(a_key.uniqueID);
}

bool RelicManager::ReadRelicsV1(SKSE::SerializationInterface* a_intfc)
{
    std::uint32_t schemaMagic = 0u;
    std::uint32_t count = 0u;
    if (!a_intfc || !a_intfc->ReadRecordData(schemaMagic) || schemaMagic != kRelicsSchemaMagic ||
        !a_intfc->ReadRecordData(count) || count > 65536u) {
        spdlog::error("Serialization: invalid relics v1 record header");
        return false;
    }

    savedRelics.clear();
    savedRelics.reserve(count);
    for (std::uint32_t i = 0u; i < count; ++i) {
        SavedRelic saved;
        if (!ReadRelicKey(a_intfc, saved.key) ||
            !a_intfc->ReadRecordData(saved.type) ||
            !a_intfc->ReadRecordData(saved.owner) ||
            !a_intfc->ReadRecordData(saved.wielder) ||
            !a_intfc->ReadRecordData(saved.lastWielder) ||
            !a_intfc->ReadRecordData(saved.currentReferenceFormID) ||
            !a_intfc->ReadRecordData(saved.weaponContainerFormID) ||
            !a_intfc->ReadRecordData(saved.hasLastThrownSmartWeapon)) {
            spdlog::error("Serialization: truncated relics v1 record at entry {}", i);
            return false;
        }

        if (!ResolveSavedFormID(a_intfc, saved.key.baseFormID)) {
            spdlog::warn("Serialization: relic form {:08X} could not be resolved", saved.key.baseFormID);
            continue;
        }
        if (!ResolveSavedFormID(a_intfc, saved.owner))
            saved.owner = 0u;
        if (!ResolveSavedFormID(a_intfc, saved.wielder))
            saved.wielder = 0u;
        if (!ResolveSavedFormID(a_intfc, saved.lastWielder))
            saved.lastWielder = 0u;
        if (!ResolveSavedFormID(a_intfc, saved.currentReferenceFormID))
            saved.currentReferenceFormID = 0u;
        if (!ResolveSavedFormID(a_intfc, saved.weaponContainerFormID))
            saved.weaponContainerFormID = 0u;

        if (saved.key.baseFormID == 0u || saved.key.uniqueID == 0u)
            continue;
        if (saved.weaponContainerFormID == 0u)
            saved.hasLastThrownSmartWeapon = false;
        savedRelics.push_back(std::move(saved));
    }

    return true;
}

bool RelicManager::ReadActorsV1(SKSE::SerializationInterface* a_intfc)
{
    std::uint32_t schemaMagic = 0u;
    std::uint32_t count = 0u;
    if (!a_intfc || !a_intfc->ReadRecordData(schemaMagic) || schemaMagic != kActorsSchemaMagic ||
        !a_intfc->ReadRecordData(count) || count > 65536u) {
        spdlog::error("Serialization: invalid actors v1 record header");
        return false;
    }

    savedActors.clear();
    savedActors.reserve(count);
    for (std::uint32_t i = 0u; i < count; ++i) {
        SavedActor saved;
        if (!a_intfc->ReadRecordData(saved.formID) ||
            !a_intfc->ReadRecordData(saved.titles) ||
            !a_intfc->ReadRecordData(saved.abilities) ||
            !a_intfc->ReadRecordData(saved.level) ||
            !a_intfc->ReadRecordData(saved.meleeSkill) ||
            !a_intfc->ReadRecordData(saved.damageMult) ||
            !a_intfc->ReadRecordData(saved.isBarehanded) ||
            !a_intfc->ReadRecordData(saved.hasRagerState)) {
            spdlog::error("Serialization: truncated actors v1 record at entry {}", i);
            return false;
        }

        if (saved.hasRagerState &&
            (!a_intfc->ReadRecordData(saved.rager.rageAmount) ||
             !a_intfc->ReadRecordData(saved.rager.rageLimit) ||
             !a_intfc->ReadRecordData(saved.rager.rageBuffAmount) ||
             !a_intfc->ReadRecordData(saved.rager.rageDamageAmount) ||
             !a_intfc->ReadRecordData(saved.rager.rageType) ||
             !a_intfc->ReadRecordData(saved.rager.lastTriggeredRageType) ||
             !a_intfc->ReadRecordData(saved.rager.lastEquippedObjectR) ||
             !a_intfc->ReadRecordData(saved.rager.lastEquippedObjectL) ||
             !a_intfc->ReadRecordData(saved.rager.isInRage) ||
             !a_intfc->ReadRecordData(saved.rager.gettingHittedInValor))) {
            spdlog::error("Serialization: truncated rager state in actors v1 record at entry {}", i);
            return false;
        }

        std::uint32_t knownCount = 0u;
        if (!a_intfc->ReadRecordData(knownCount) || knownCount > 65536u) {
            spdlog::error("Serialization: invalid known relic count in actors v1 record");
            return false;
        }
        saved.knownRelicKeys.reserve(knownCount);
        for (std::uint32_t j = 0u; j < knownCount; ++j) {
            SavedRelicKey key;
            if (!ReadRelicKey(a_intfc, key)) {
                spdlog::error("Serialization: truncated known relic list in actors v1 record");
                return false;
            }
            if (!ResolveSavedFormID(a_intfc, key.baseFormID) || key.baseFormID == 0u || key.uniqueID == 0u)
                continue;
            saved.knownRelicKeys.push_back(key);
        }

        auto readOptionalRelic = [&](SavedRelicKey& a_key) {
            bool valid = false;
            if (!a_intfc->ReadRecordData(valid))
                return false;
            if (!valid) {
                a_key = {};
                return true;
            }
            if (!ReadRelicKey(a_intfc, a_key))
                return false;
            if (!ResolveSavedFormID(a_intfc, a_key.baseFormID) || a_key.baseFormID == 0u || a_key.uniqueID == 0u)
                a_key = {};
            return true;
        };

        if (!readOptionalRelic(saved.rightHandRelic) ||
            !readOptionalRelic(saved.leftHandRelic) ||
            !readOptionalRelic(saved.lastRightHandRelic) ||
            !readOptionalRelic(saved.lastLeftHandRelic)) {
            spdlog::error("Serialization: truncated equipped relic links in actors v1 record");
            return false;
        }

        if (saved.hasRagerState) {
            if (!ResolveSavedFormID(a_intfc, saved.rager.lastEquippedObjectR))
                saved.rager.lastEquippedObjectR = 0u;
            if (!ResolveSavedFormID(a_intfc, saved.rager.lastEquippedObjectL))
                saved.rager.lastEquippedObjectL = 0u;
        }
        if (!ResolveSavedFormID(a_intfc, saved.formID)) {
            spdlog::warn("Serialization: actor form could not be resolved");
            continue;
        }
        if (saved.formID != 0u)
            savedActors.push_back(std::move(saved));
    }

    return true;
}

bool RelicManager::WriteRelicsV1(SKSE::SerializationInterface* a_intfc)
{
    if (!a_intfc)
        return false;

    std::vector<SavedRelic> records;
    records.reserve(activeRelics.size() + savedRelics.size());
    std::unordered_set<RelicIdentity> written;
    auto getActorFormID = [](BaseActor* a_actor) -> RE::FormID {
        return a_actor ? a_actor->GetActorFormID() : 0u;
    };

    for (const auto& [identity, relic] : activeRelics) {
        if (!relic || identity == 0u)
            continue;

        SavedRelic saved;
        saved.key = MakeSavedRelicKey(*relic);
        saved.type = static_cast<std::uint8_t>(relic->GetType());
        saved.owner = getActorFormID(relic->GetOwner());
        saved.wielder = getActorFormID(relic->GetWielder());
        saved.lastWielder = getActorFormID(relic->GetLastWielder());
        const auto throwable = relic->As<ThrowableRelicWeapon>();
        const auto weaponContainer = throwable ? throwable->GetWeaponContainer() : nullptr;
        saved.weaponContainerFormID = weaponContainer ? weaponContainer->formID : 0u;
        if (relic->ValidateCurrentReference() && (!weaponContainer || relic->currentReference->formID != weaponContainer->formID))
            saved.currentReferenceFormID = relic->currentReference->formID;
        const auto lastThrownWeapon = throwable ? throwable->GetLastThrownWeapon() : nullptr;
        saved.hasLastThrownSmartWeapon = throwable && relic->HasAbility(RelicAbility::kSmart) &&
            saved.weaponContainerFormID != 0u && lastThrownWeapon && lastThrownWeapon->GetThrowState() != ThrowState::kArrived;

        if (restorePending) {
            const auto previous = std::find_if(savedRelics.begin(), savedRelics.end(), [identity](const SavedRelic& a_saved) {
                return MakeRelicIdentity(a_saved.key.baseFormID, a_saved.key.uniqueID) == identity;
            });
            if (previous != savedRelics.end() && !previous->runtimeStateRestored) {
                if (saved.owner == 0u) saved.owner = previous->owner;
                if (saved.wielder == 0u && saved.lastWielder == 0u) saved.wielder = previous->wielder;
                if (saved.lastWielder == 0u) saved.lastWielder = previous->lastWielder;
                if (saved.currentReferenceFormID == 0u && !relic->IsEquipped()) saved.currentReferenceFormID = previous->currentReferenceFormID;
                if (saved.weaponContainerFormID == 0u) saved.weaponContainerFormID = previous->weaponContainerFormID;
                saved.hasLastThrownSmartWeapon = saved.hasLastThrownSmartWeapon || previous->hasLastThrownSmartWeapon;
            }
        }

        if (saved.key.baseFormID == 0u || saved.key.uniqueID == 0u)
            continue;
        records.push_back(saved);
        written.insert(identity);
    }

    if (restorePending) {
        for (const auto& saved : savedRelics) {
            const auto identity = MakeRelicIdentity(saved.key.baseFormID, saved.key.uniqueID);
            if (identity == 0u || written.contains(identity))
                continue;
            records.push_back(saved);
            written.insert(identity);
        }
    }

    if (records.size() > 65536u || !a_intfc->WriteRecordData(kRelicsSchemaMagic))
        return false;

    const auto count = static_cast<std::uint32_t>(records.size());
    if (!a_intfc->WriteRecordData(count))
        return false;
    for (const auto& saved : records) {
        if (!a_intfc->WriteRecordData(saved.key.baseFormID) ||
            !a_intfc->WriteRecordData(saved.key.uniqueID) ||
            !a_intfc->WriteRecordData(saved.type) ||
            !a_intfc->WriteRecordData(saved.owner) ||
            !a_intfc->WriteRecordData(saved.wielder) ||
            !a_intfc->WriteRecordData(saved.lastWielder) ||
            !a_intfc->WriteRecordData(saved.currentReferenceFormID) ||
            !a_intfc->WriteRecordData(saved.weaponContainerFormID) ||
            !a_intfc->WriteRecordData(saved.hasLastThrownSmartWeapon))
            return false;
    }

    return true;
}

bool RelicManager::WriteActorsV1(SKSE::SerializationInterface* a_intfc)
{
    if (!a_intfc)
        return false;

    BaseActor* playerActor = GetOrInitializePlayer();
    const auto isSerializable = [](BaseActor* a_actor) { return a_actor && a_actor->GetActorFormID() != 0u; };
    std::vector<SavedActor> records;
    records.reserve(activeActors.size() + savedActors.size() + (isSerializable(playerActor) ? 1u : 0u));
    std::unordered_set<RE::FormID> written;

    auto makeRelicKey = [](RelicWeapon* a_relic) {
        if (!a_relic || a_relic->relicIdentity == 0u)
            return SavedRelicKey{};
        return MakeSavedRelicKey(*a_relic);
    };
    auto addKnownRelic = [](std::vector<SavedRelicKey>& a_keys, const SavedRelicKey& a_key) {
        if (a_key.baseFormID == 0u || a_key.uniqueID == 0u)
            return;
        const auto it = std::find_if(a_keys.begin(), a_keys.end(), [&a_key](const SavedRelicKey& a_existing) {
            return a_existing == a_key;
        });
        if (it == a_keys.end())
            a_keys.push_back(a_key);
    };
    auto makeActorRecord = [&](BaseActor* a_actor) {
        SavedActor saved;
        saved.formID = a_actor->GetActorFormID();
        saved.titles = a_actor->GetTitles().underlying();
        saved.abilities = static_cast<Kratos*>(a_actor)->GetRegisteredAbilities();
        saved.level = a_actor->level;
        saved.meleeSkill = a_actor->meleeSkill;
        saved.damageMult = a_actor->damageMult;
        saved.isBarehanded = a_actor->IsBarehanded();
        const auto rager = a_actor->GetCapabilityAs<Rager>();
        saved.hasRagerState = rager != nullptr;
        if (rager) {
            const auto state = rager->CapturePersistentState();
            saved.rager.rageAmount = state.rageAmount;
            saved.rager.rageLimit = state.rageLimit;
            saved.rager.rageBuffAmount = state.rageBuffAmount;
            saved.rager.rageDamageAmount = state.rageDamageAmount;
            saved.rager.rageType = static_cast<std::uint8_t>(state.rageType);
            saved.rager.lastTriggeredRageType = static_cast<std::uint8_t>(state.lastTriggeredRageType);
            saved.rager.lastEquippedObjectR = state.lastEquippedObjectR;
            saved.rager.lastEquippedObjectL = state.lastEquippedObjectL;
            saved.rager.isInRage = state.isInRage;
            saved.rager.gettingHittedInValor = state.gettingHittedInValor;
        }

        const auto& knownRelics = a_actor->GetKnownRelics();
        saved.knownRelicKeys.reserve(knownRelics.size());
        for (const auto identity : knownRelics) {
            addKnownRelic(saved.knownRelicKeys, {
                static_cast<RE::FormID>(identity >> 16),
                static_cast<std::uint16_t>(identity & 0xFFFFu)
            });
        }
        saved.rightHandRelic = makeRelicKey(a_actor->GetRightHandRelic());
        saved.leftHandRelic = makeRelicKey(a_actor->GetLeftHandRelic());
        saved.lastRightHandRelic = makeRelicKey(a_actor->GetLastRightHandRelic());
        saved.lastLeftHandRelic = makeRelicKey(a_actor->GetLastLeftHandRelic());
        return saved;
    };

    auto mergePendingActor = [&](SavedActor& a_current) {
        if (!restorePending)
            return;
        const auto previous = std::find_if(savedActors.begin(), savedActors.end(), [&a_current](const SavedActor& a_saved) {
            return a_saved.formID == a_current.formID;
        });
        if (previous == savedActors.end())
            return;

        if (!previous->actorStateRestored) {
            a_current.titles = previous->titles;
            a_current.abilities = previous->abilities;
            a_current.level = previous->level;
            a_current.meleeSkill = previous->meleeSkill;
            a_current.damageMult = previous->damageMult;
            a_current.isBarehanded = previous->isBarehanded;
        }
        if (previous->hasRagerState && !previous->ragerStateRestored) {
            a_current.hasRagerState = true;
            a_current.rager = previous->rager;
        }
        if (!previous->linksRestored) {
            a_current.knownRelicKeys.clear();
            for (const auto& key : previous->knownRelicKeys)
                addKnownRelic(a_current.knownRelicKeys, key);
            a_current.rightHandRelic = previous->rightHandRelic;
            a_current.leftHandRelic = previous->leftHandRelic;
            a_current.lastRightHandRelic = previous->lastRightHandRelic;
            a_current.lastLeftHandRelic = previous->lastLeftHandRelic;
        }
    };

    if (isSerializable(playerActor)) {
        auto saved = makeActorRecord(playerActor);
        mergePendingActor(saved);
        written.insert(saved.formID);
        records.push_back(std::move(saved));
    }
    for (const auto& [handle, actor] : activeActors) {
        if (!isSerializable(actor.get()))
            continue;
        auto saved = makeActorRecord(actor.get());
        mergePendingActor(saved);
        if (written.insert(saved.formID).second)
            records.push_back(std::move(saved));
    }
    if (restorePending) {
        for (const auto& saved : savedActors) {
            if (saved.formID != 0u && written.insert(saved.formID).second)
                records.push_back(saved);
        }
    }

    if (records.size() > 65536u || std::any_of(records.begin(), records.end(), [](const SavedActor& a_saved) {
        return a_saved.knownRelicKeys.size() > 65536u;
    }) || !a_intfc->WriteRecordData(kActorsSchemaMagic))
        return false;

    const auto count = static_cast<std::uint32_t>(records.size());
    if (!a_intfc->WriteRecordData(count))
        return false;

    auto writeRelicKey = [a_intfc](const SavedRelicKey& a_key) {
        const bool valid = a_key.baseFormID != 0u && a_key.uniqueID != 0u;
        if (!a_intfc->WriteRecordData(valid))
            return false;
        return !valid || (a_intfc->WriteRecordData(a_key.baseFormID) && a_intfc->WriteRecordData(a_key.uniqueID));
    };
    for (const auto& saved : records) {
        if (!a_intfc->WriteRecordData(saved.formID) ||
            !a_intfc->WriteRecordData(saved.titles) ||
            !a_intfc->WriteRecordData(saved.abilities) ||
            !a_intfc->WriteRecordData(saved.level) ||
            !a_intfc->WriteRecordData(saved.meleeSkill) ||
            !a_intfc->WriteRecordData(saved.damageMult) ||
            !a_intfc->WriteRecordData(saved.isBarehanded) ||
            !a_intfc->WriteRecordData(saved.hasRagerState))
            return false;

        if (saved.hasRagerState) {
            if (!a_intfc->WriteRecordData(saved.rager.rageAmount) ||
                !a_intfc->WriteRecordData(saved.rager.rageLimit) ||
                !a_intfc->WriteRecordData(saved.rager.rageBuffAmount) ||
                !a_intfc->WriteRecordData(saved.rager.rageDamageAmount) ||
                !a_intfc->WriteRecordData(saved.rager.rageType) ||
                !a_intfc->WriteRecordData(saved.rager.lastTriggeredRageType) ||
                !a_intfc->WriteRecordData(saved.rager.lastEquippedObjectR) ||
                !a_intfc->WriteRecordData(saved.rager.lastEquippedObjectL) ||
                !a_intfc->WriteRecordData(saved.rager.isInRage) ||
                !a_intfc->WriteRecordData(saved.rager.gettingHittedInValor))
                return false;
        }

        const auto knownCount = static_cast<std::uint32_t>(saved.knownRelicKeys.size());
        if (!a_intfc->WriteRecordData(knownCount))
            return false;
        for (const auto& key : saved.knownRelicKeys) {
            if (!a_intfc->WriteRecordData(key.baseFormID) || !a_intfc->WriteRecordData(key.uniqueID))
                return false;
        }

        if (!writeRelicKey(saved.rightHandRelic) ||
            !writeRelicKey(saved.leftHandRelic) ||
            !writeRelicKey(saved.lastRightHandRelic) ||
            !writeRelicKey(saved.lastLeftHandRelic))
            return false;
    }

    return true;
}

void RelicManager::ReadRelicsRecord(SKSE::SerializationInterface* a_intfc, const std::uint32_t a_version)
{
    if (a_version != kRelicsVersion) {
        spdlog::warn("Serialization: unsupported relics record version {}, expected v1", a_version);
        return;
    }
    if (!ReadRelicsV1(a_intfc)) {
        savedRelics.clear();
        spdlog::error("Serialization: relics record was rejected");
    }
}

void RelicManager::ReadActorsRecord(SKSE::SerializationInterface* a_intfc, const std::uint32_t a_version)
{
    if (a_version != kActorsVersion) {
        spdlog::warn("Serialization: unsupported actors record version {}, expected v1", a_version);
        return;
    }
    if (!ReadActorsV1(a_intfc)) {
        savedActors.clear();
        spdlog::error("Serialization: actors record was rejected");
    }
}

static constexpr std::uint32_t kRecordEquipment = 'EQAS';

static bool WriteEquipmentAssignments(SKSE::SerializationInterface* a_intfc)
{
    auto write = [a_intfc](const auto& a_map) {
        const auto count = static_cast<std::uint32_t>(a_map.size());
        if (!a_intfc->WriteRecordData(count))
            return false;
        for (const auto& [key, type] : a_map) {
            const auto actor = static_cast<RE::FormID>(key >> 32);
            const auto item = static_cast<RE::FormID>(key);
            if (!a_intfc->WriteRecordData(actor) || !a_intfc->WriteRecordData(item) || !a_intfc->WriteRecordData(type))
                return false;
        }
        return true;
    };
    return write(Config::WeaponAssignments) && write(Config::ShieldAssignments);
}

static bool ReadEquipmentAssignments(SKSE::SerializationInterface* a_intfc)
{
    auto resolve = [a_intfc](RE::FormID& a_id) {
        RE::FormID resolved = 0u;
        if (!a_id || !a_intfc->ResolveFormID(a_id, resolved))
            return false;
        a_id = resolved;
        return true;
    };
    auto read = [a_intfc, &resolve](auto& a_map) {
        std::uint32_t count = 0u;
        if (!a_intfc->ReadRecordData(count) || count > 65536u)
            return false;
        for (std::uint32_t i = 0u; i < count; ++i) {
            RE::FormID actor = 0u;
            RE::FormID item = 0u;
            std::uint8_t type = 0u;
            if (!a_intfc->ReadRecordData(actor) || !a_intfc->ReadRecordData(item) || !a_intfc->ReadRecordData(type))
                return false;
            if (resolve(actor) && resolve(item) && actor && item)
                a_map.insert_or_assign(Config::MakeEquipmentKey(actor, item), type);
        }
        return true;
    };
    decltype(Config::WeaponAssignments) weapons;
    decltype(Config::ShieldAssignments) shields;
    if (!read(weapons) || !read(shields))
        return false;
    Config::WeaponAssignments = std::move(weapons);
    Config::ShieldAssignments = std::move(shields);
    return true;
}

void RelicManager::OnPostLoadGame(SKSE::SerializationInterface* a_intfc)
{
    if (!a_intfc)
        return;

    CancelRestoreRetry();
    ClearRuntimeState();
    ClearSavedState();
    Config::WeaponAssignments.clear();
    Config::ShieldAssignments.clear();

    std::uint32_t type = 0u;
    std::uint32_t version = 0u;
    std::uint32_t length = 0u;
    while (a_intfc->GetNextRecordInfo(type, version, length)) {
        if (type == kRecordRelics)
            ReadRelicsRecord(a_intfc, version);
        else if (type == kRecordActors)
            ReadActorsRecord(a_intfc, version);
        else if (type == kRecordEquipment && version == 1u && !ReadEquipmentAssignments(a_intfc))
            spdlog::error("Serialization: equipment assignments record was rejected");
    }

    restorePending = !savedRelics.empty() || !savedActors.empty();
    if (restorePending) {
        RestoreSavedState();
        if (restorePending)
            ScheduleRestoreRetry();
    } else {
        spdlog::info("Serialization: no AnArchosCombat state to restore");
    }
}

void RelicManager::OnSaveGame(SKSE::SerializationInterface* a_intfc)
{
    if (restorePending)
        RestoreSavedState();

    for (auto& [identity, relic] : activeRelics) {
        if (relic)
            relic->ResetCharge(relic->enchMag, relic->defaultEnchMag, false, true);
    }

    if (GetOrInitializePlayer()) {
        player->GetActor()->SetGraphVariableBool("SkipEquipAnimation", _skipEquipAnim);
        player->GetActor()->SetGraphVariableInt("LoadBoundObjectDelay", _load3Ddelay);
        player->GetActor()->SetGraphVariableBool("Skip3DLoading", _skipLoad3D);
    }

    if (!a_intfc)
        return;

    if (!a_intfc->OpenRecord(kRecordEquipment, 1u) || !WriteEquipmentAssignments(a_intfc))
        spdlog::error("Serialization: failed to write equipment assignments");

    spdlog::debug("Serialization: saving relics v{} and actors v{}", kRelicsVersion, kActorsVersion);
    if (a_intfc->OpenRecord(kRecordRelics, kRelicsVersion)) {
        if (!WriteRelicsV1(a_intfc))
            spdlog::error("Serialization: failed to write relics v1 record");
    } else {
        spdlog::error("Serialization: could not open relics record");
    }

    if (a_intfc->OpenRecord(kRecordActors, kActorsVersion)) {
        if (!WriteActorsV1(a_intfc))
            spdlog::error("Serialization: failed to write actors v1 record");
    } else {
        spdlog::error("Serialization: could not open actors record");
    }
}

bool RelicManager::RestoreRelics()
{
    bool unresolved = false;
    auto resolveBaseActor = [this](const RE::FormID a_formID) -> BaseActor* {
        if (a_formID == 0u)
            return nullptr;
        auto form = RE::TESForm::LookupByID(a_formID);
        auto actor = form ? form->As<RE::Actor>() : nullptr;
        if (!actor)
            return nullptr;
        return actor->IsPlayerRef() ? GetOrInitializePlayer() : GetOrCreateActiveActor(actor->GetHandle());
    };

    for (auto& saved : savedRelics) {
        if (saved.runtimeStateRestored || saved.key.baseFormID == 0u || saved.key.uniqueID == 0u)
            continue;

        auto form = RE::TESForm::LookupByID(saved.key.baseFormID);
        auto weapon = form ? form->As<RE::TESObjectWEAP>() : nullptr;
        if (!weapon) {
            unresolved = true;
            continue;
        }
        if (saved.type == static_cast<std::uint8_t>(RelicType::kNone) || saved.type >= static_cast<std::uint8_t>(RelicType::kCount)) {
            spdlog::error("Serialization: invalid relic type {} for {:016X}", saved.type, MakeRelicIdentity(saved.key.baseFormID, saved.key.uniqueID));
            saved.runtimeStateRestored = true;
            continue;
        }

        const auto identity = MakeRelicIdentity(saved.key.baseFormID, saved.key.uniqueID);
        RelicWeapon* relic = FindRuntimeRelic(saved.key);
        if (relic && static_cast<std::uint8_t>(relic->GetType()) != saved.type) {
            spdlog::error("Serialization: relic type mismatch for {:016X}", identity);
            saved.runtimeStateRestored = true;
            continue;
        }
        if (!relic) {
            auto relicPtr = RelicFactory::Create(static_cast<RelicType>(saved.type), weapon);
            if (!relicPtr) {
                spdlog::error("Serialization: relic type {} is not supported by this build for {:016X}", saved.type, identity);
                saved.runtimeStateRestored = true;
                continue;
            }
            relicPtr->relicIdentity = identity;
            relic = relicPtr.get();
            activeRelics.emplace(identity, std::move(relicPtr));
        }

        bool relicUnresolved = false;
        auto owner = resolveBaseActor(saved.owner);
        auto wielder = resolveBaseActor(saved.wielder);
        auto lastWielder = resolveBaseActor(saved.lastWielder);
        if (saved.owner != 0u && !owner)
            relicUnresolved = true;
        if (saved.wielder != 0u && !wielder)
            relicUnresolved = true;
        if (saved.lastWielder != 0u && !lastWielder)
            relicUnresolved = true;
        if (saved.owner == 0u || owner)
            relic->SetOwner(owner);
        if ((saved.wielder == 0u || wielder) && (saved.lastWielder == 0u || lastWielder))
            relic->RestoreWielderState(wielder, lastWielder);

        if (saved.currentReferenceFormID == 0u || saved.currentReferenceFormID == saved.weaponContainerFormID) {
            relic->SetCurrentReference(nullptr);
        } else {
            auto referenceForm = RE::TESForm::LookupByID(saved.currentReferenceFormID);
            auto reference = referenceForm ? referenceForm->As<RE::TESObjectREFR>() : nullptr;
            if (reference)
                relic->SetCurrentReference(reference);
            else
                relicUnresolved = true;
        }

        auto throwable = relic->As<ThrowableRelicWeapon>();
        if (!throwable) {
            relicUnresolved |= saved.hasLastThrownSmartWeapon;
        } else {
            if (saved.weaponContainerFormID == 0u) {
                throwable->droppedWeaponKeep.reset();
            } else {
                auto containerForm = RE::TESForm::LookupByID(saved.weaponContainerFormID);
                auto container = containerForm ? containerForm->As<RE::TESObjectREFR>() : nullptr;
                if (container)
                    throwable->droppedWeaponKeep = container->CreateRefHandle();
                else
                    relicUnresolved = true;
            }

            if (saved.hasLastThrownSmartWeapon &&
                (!relic->HasAbility(RelicAbility::kSmart) || !throwable->GetWeaponContainer() || !throwable->RestoreLastThrownWeapon()))
                relicUnresolved = true;
        }

        saved.runtimeStateRestored = !relicUnresolved;
        unresolved |= relicUnresolved;
    }

    return !unresolved;
}

bool RelicManager::RestoreActors()
{
    bool unresolved = false;
    for (auto& saved : savedActors) {
        if (saved.formID == 0u)
            continue;

        auto form = RE::TESForm::LookupByID(saved.formID);
        auto actor = form ? form->As<RE::Actor>() : nullptr;
        if (!actor) {
            unresolved = true;
            continue;
        }

        auto baseActor = actor->IsPlayerRef() ? GetOrInitializePlayer() : GetOrCreateActiveActor(actor->GetHandle());
        if (!baseActor) {
            unresolved = true;
            continue;
        }

        if (!saved.actorStateRestored) {
            baseActor->level = std::isfinite(saved.level) ? saved.level : 0.f;
            baseActor->meleeSkill = std::isfinite(saved.meleeSkill) ? saved.meleeSkill : 0.f;
            baseActor->damageMult = std::isfinite(saved.damageMult) ? std::max(saved.damageMult, 0.f) : 1.f;
            baseActor->SetBarehanded(saved.isBarehanded);
            baseActor->SetTitles(saved.titles);
            static_cast<Kratos*>(baseActor)->SetRegisteredAbilities(saved.abilities);
            saved.actorStateRestored = true;
        }

        if (!saved.hasRagerState || saved.ragerStateRestored)
            continue;

        auto rager = baseActor->GetCapabilityAs<Rager>();
        if (!rager) {
            saved.ragerStateRestored = true;
            continue;
        }

        RE::TESBoundObject* lastEquippedObjectR = nullptr;
        RE::TESBoundObject* lastEquippedObjectL = nullptr;
        if (saved.rager.lastEquippedObjectR != 0u) {
            auto objectForm = RE::TESForm::LookupByID(saved.rager.lastEquippedObjectR);
            lastEquippedObjectR = objectForm ? objectForm->As<RE::TESBoundObject>() : nullptr;
            if (!lastEquippedObjectR)
                unresolved = true;
        }
        if (saved.rager.lastEquippedObjectL != 0u) {
            auto objectForm = RE::TESForm::LookupByID(saved.rager.lastEquippedObjectL);
            lastEquippedObjectL = objectForm ? objectForm->As<RE::TESBoundObject>() : nullptr;
            if (!lastEquippedObjectL)
                unresolved = true;
        }
        if ((saved.rager.lastEquippedObjectR != 0u && !lastEquippedObjectR) ||
            (saved.rager.lastEquippedObjectL != 0u && !lastEquippedObjectL))
            continue;

        Rager::PersistentState state;
        state.rageAmount = saved.rager.rageAmount;
        state.rageLimit = saved.rager.rageLimit;
        state.rageBuffAmount = saved.rager.rageBuffAmount;
        state.rageDamageAmount = saved.rager.rageDamageAmount;
        state.rageType = static_cast<RageType>(saved.rager.rageType);
        state.lastTriggeredRageType = static_cast<RageType>(saved.rager.lastTriggeredRageType);
        state.lastEquippedObjectR = saved.rager.lastEquippedObjectR;
        state.lastEquippedObjectL = saved.rager.lastEquippedObjectL;
        state.isInRage = saved.rager.isInRage;
        state.gettingHittedInValor = saved.rager.gettingHittedInValor;
        rager->RestorePersistentState(state, lastEquippedObjectR, lastEquippedObjectL);
        saved.ragerStateRestored = true;
    }

    return !unresolved;
}

bool RelicManager::RelinkActorsToRelics()
{
    bool unresolved = false;
    for (auto& saved : savedActors) {
        if (saved.formID == 0u || saved.linksRestored)
            continue;

        auto form = RE::TESForm::LookupByID(saved.formID);
        auto actor = form ? form->As<RE::Actor>() : nullptr;
        if (!actor) {
            unresolved = true;
            continue;
        }
        auto baseActor = actor->IsPlayerRef() ? GetOrInitializePlayer() : GetOrCreateActiveActor(actor->GetHandle());
        if (!baseActor) {
            unresolved = true;
            continue;
        }

        auto shouldWaitForRelic = [this](const SavedRelicKey& a_key) {
            return std::any_of(savedRelics.begin(), savedRelics.end(), [&a_key](const SavedRelic& a_relic) {
                return a_relic.key == a_key && !a_relic.runtimeStateRestored;
            });
        };
        std::vector<RelicIdentity> knownRelics;
        knownRelics.reserve(saved.knownRelicKeys.size());
        bool linksResolved = true;
        for (const auto& key : saved.knownRelicKeys) {
            if (FindRuntimeRelic(key))
                knownRelics.push_back(MakeRelicIdentity(key.baseFormID, key.uniqueID));
            else if (shouldWaitForRelic(key))
                linksResolved = false;
        }

        auto resolveOptionalRelic = [this, &linksResolved, &shouldWaitForRelic](const SavedRelicKey& a_key) -> RelicWeapon* {
            if (a_key.baseFormID == 0u && a_key.uniqueID == 0u)
                return nullptr;
            if (auto relic = FindRuntimeRelic(a_key))
                return relic;
            if (shouldWaitForRelic(a_key))
                linksResolved = false;
            return nullptr;
        };

        auto rightHandRelic = resolveOptionalRelic(saved.rightHandRelic);
        auto leftHandRelic = resolveOptionalRelic(saved.leftHandRelic);
        auto lastRightHandRelic = resolveOptionalRelic(saved.lastRightHandRelic);
        auto lastLeftHandRelic = resolveOptionalRelic(saved.lastLeftHandRelic);
        if (!linksResolved) {
            unresolved = true;
            continue;
        }

        baseActor->OnEquip(rightHandRelic);
        baseActor->SetBarehanded(saved.isBarehanded);
        baseActor->SetRightHandRelic(rightHandRelic);
        baseActor->SetLeftHandRelic(leftHandRelic);
        baseActor->SetLastRightHandRelic(lastRightHandRelic);
        baseActor->SetLastLeftHandRelic(lastLeftHandRelic);
        baseActor->GetKnownRelics() = std::move(knownRelics);
        baseActor->SyncRelicGraphState();

        if (rightHandRelic)
            rightHandRelic->OnEquip(baseActor);
        if (actor->IsPlayerRef() && Config::SpecialWeapon && rightHandRelic)
            Config::SpecialWeapon->value = static_cast<std::uint8_t>(rightHandRelic->GetType());
        saved.linksRestored = true;
    }

    return !unresolved;
}

void RelicManager::RestoreSavedState()
{
    if (!restorePending)
        return;

    const bool relicsRestored = RestoreRelics();
    const bool actorsRestored = RestoreActors();
    const bool linksRestored = RelinkActorsToRelics();
    restorePending = !(relicsRestored && actorsRestored && linksRestored);
    if (!restorePending) {
        savedRelics.clear();
        savedActors.clear();
        spdlog::info("Serialization: saved state restored successfully");
    } else {
        spdlog::debug("Serialization: restore is waiting for unresolved forms");
    }
}

void RelicManager::ScheduleRestoreRetry()
{
    if (!restorePending || restoreTaskID != 0u)
        return;

    restoreAttempts = 0u;
    restoreTaskID = NPCAIManager::GetSingleton().GetTaskManager().AddPeriodicTask(1.0e9f, 5.f, [this]() {
        RetryRestoreSavedState();
    });
    if (restoreTaskID == 0u)
        spdlog::error("Serialization: could not schedule deferred state restoration");
}

void RelicManager::RetryRestoreSavedState()
{
    if (!restorePending) {
        CancelRestoreRetry();
        return;
    }

    if (restoreAttempts < std::numeric_limits<std::uint32_t>::max())
        ++restoreAttempts;
    RestoreSavedState();
    if (!restorePending) {
        CancelRestoreRetry();
        return;
    }
    if (restoreAttempts % 12u == 0u)
        spdlog::warn("Serialization: still waiting for unresolved forms after {} restore attempts", restoreAttempts);
}

void RelicManager::CancelRestoreRetry()
{
    if (restoreTaskID != 0u)
        NPCAIManager::GetSingleton().GetTaskManager().CancelTask(restoreTaskID);
    restoreTaskID = 0u;
}

RelicManager::~RelicManager()
{
    CancelRestoreRetry();
    StopCombatTargetConversion();
}
#pragma endregion
