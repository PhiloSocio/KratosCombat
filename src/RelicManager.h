#pragma once

#include "RelicFactory.h"
#include "Assets.h"
#include "Weapons/RelicWeapon.h"
#include "Actors/Kratos.h"
#include "Actors/Capabilities/Rager.h"
#include "Actors/Capabilities/Thrower.h"
#include "Actors/Capabilities/Aimer.h"
#include "Actors/NPCAIManager.h"

using namespace ExtraDataUtil;

class RelicManager
{
public:
    static RelicManager* GetSingleton() {
        static RelicManager singleton;
        return &singleton;
    }

    using RelicIdentity = std::uint64_t;
    using BaseActorPtr = std::unique_ptr<BaseActor>;
    using KratosPtr = std::unique_ptr<Kratos>;
    using RelicWeaponPtr = std::unique_ptr<RelicWeapon>;

    static constexpr std::uint32_t kRecordRelics = 'RELC';
    static constexpr std::uint32_t kRecordActors = 'ACTR';

    static constexpr std::uint32_t kRelicsVersion = 5;
    static constexpr std::uint32_t kActorsVersion = 2;

    static constexpr std::uint32_t kMinRelicsVersion = 1;
    static constexpr std::uint32_t kMinActorsVersion = 1;

    struct SavedRelicKey
    {
        RE::FormID baseFormID = 0;
        std::uint16_t uniqueID = 0;

        bool operator==(const SavedRelicKey& a_rhs) const
        {
            return baseFormID == a_rhs.baseFormID && uniqueID == a_rhs.uniqueID;
        }
    };
    struct SavedRelic
    {
        SavedRelicKey key;
        RE::FormID owner = 0x0;
        RE::FormID currentReferenceFormID = 0x0;
        RE::FormID weaponContainerFormID = 0x0;
        std::uint8_t type = (std::uint8_t)RelicType::kNone;
        bool hasLastThrownSmartWeapon = false;
        RE::FormID wielder = 0x0;
        RE::FormID lastWielder = 0x0;
    };
    struct SavedActor
    {
        RE::FormID formID  = 0x0;

        std::uint32_t titles = 0u;
        std::uint32_t abilities = 0u;

        float level = 0.f;
        float meleeSkill = 0.f;
        float damageMult = 1.f;

        std::vector<SavedRelicKey> knownRelicKeys;

        SavedRelicKey rightHandRelic;
        SavedRelicKey leftHandRelic;
        SavedRelicKey lastRightHandRelic;
        SavedRelicKey lastLeftHandRelic;
    };

    static constexpr RelicIdentity MakeRelicIdentity(RE::FormID a_baseFormID, std::uint16_t a_uniqueID)
    {
        return (static_cast<RelicIdentity>(a_baseFormID) << 16) | a_uniqueID;
    }
    static constexpr std::uint16_t GetRelicUniqueID(const RelicWeapon& a_relic)
    {
        return static_cast<std::uint16_t>(a_relic.relicIdentity & 0xFFFFu);
    }
    static constexpr RE::FormID GetRelicBaseFormID(const RelicWeapon& a_relic)
    {
        return static_cast<RE::FormID>(a_relic.relicIdentity >> 16);
    }

    std::optional<RelicIdentity> GetRelicIdentityFromExtraList(RE::TESBoundObject* a_object, RE::ExtraDataList* a_extraList)
    {
        if (!a_object || !a_extraList || a_object->formID == 0x0) return std::nullopt;

        if (auto xUID = a_extraList->GetByType<RE::ExtraUniqueID>(); xUID && xUID->uniqueID != 0x0 && xUID->pad16 == 6969u)
            return MakeRelicIdentity(a_object->formID, xUID->uniqueID);

        return std::nullopt;
    }
    std::optional<RelicIdentity> GetStampedRelicIdentity(RE::Actor* a_actor, RE::TESBoundObject* a_object, RE::ExtraDataList* a_extraList = nullptr)
    {
        if (!a_actor || !a_object) return std::nullopt;

        const RE::FormID formID = a_object->formID;
        if (formID == 0x0) return std::nullopt;

        auto entry = ExtraDataUtil::GetInventoryEntry(a_actor, a_object);
        if (entry && entry->extraLists) {
            for (auto* xList : *entry->extraLists) {
                if (!xList || (a_extraList && xList != a_extraList))
                    continue;
                if (auto xUID = xList->GetByType<RE::ExtraUniqueID>(); xUID && xUID->uniqueID != 0x0 && xUID->pad16 == 6969u)
                    return MakeRelicIdentity(formID, xUID->uniqueID);
            }
            if (a_extraList) {
                for (auto* xList : *entry->extraLists) {
                    if (!xList)
                        continue;
                    if (auto xUID = xList->GetByType<RE::ExtraUniqueID>(); xUID && xUID->uniqueID != 0x0 && xUID->pad16 == 6969u)
                        return MakeRelicIdentity(formID, xUID->uniqueID);
                }
            }
        }

        if (auto uniqueID = GetUniqueID(a_actor, a_object, 6969u).value_or(0x0); uniqueID != 0x0)
            return MakeRelicIdentity(formID, uniqueID);

        return std::nullopt;
    }
    std::optional<RelicIdentity> FindRegisteredRelicByForm(RE::Actor* a_actor, RE::TESBoundObject* a_object)
    {
        if (!a_actor || !a_object || a_object->formID == 0x0) return std::nullopt;

        const RE::FormID formID = a_object->formID;
        const auto involvesActor = [a_actor](BaseActor* a_wrapper) {
            return a_wrapper && a_wrapper->GetActor() == a_actor;
        };

        ReadLocker lock(activeRelicsMapLock);
        std::optional<RelicIdentity> onlyIdentity;
        std::optional<RelicIdentity> relatedIdentity;
        std::uint32_t candidateCount = 0u;
        std::uint32_t relatedCount = 0u;
        bool onlyBelongsToOther = false;
        for (const auto& [identity, relic] : activeRelics) {
            if (!relic || GetRelicBaseFormID(*relic) != formID)
                continue;
            ++candidateCount;
            onlyIdentity = identity;
            const bool related = involvesActor(relic->GetWielder()) || involvesActor(relic->GetLastWielder()) || involvesActor(relic->GetOwner());
            const auto carrier = relic->GetCarrier();
            const auto relicOwner = relic->GetOwner();
            onlyBelongsToOther = !related && ((carrier && carrier->GetActor() != a_actor) || (relicOwner && relicOwner->GetActor() && !relicOwner->GetActor()->IsPlayerRef() && relicOwner->GetActor() != a_actor));
            if (related) {
                ++relatedCount;
                relatedIdentity = identity;
            }
        }
        if (candidateCount == 1u) {
            if (onlyBelongsToOther && !a_actor->IsPlayerRef()) {
                spdlog::debug("FindRegisteredRelicByForm: {} has one registered relic {:x} but it belongs to another actor", a_actor->GetName(), *onlyIdentity);
                return std::nullopt;
            }
            spdlog::debug("FindRegisteredRelicByForm: {} resolved {:x} as the only registered relic of its form", a_actor->GetName(), *onlyIdentity);
            return onlyIdentity;
        }
        spdlog::debug("FindRegisteredRelicByForm: {} candidates {} related {} for form {:08X}", a_actor->GetName(), candidateCount, relatedCount, formID);
        if (relatedCount == 1u) return relatedIdentity;
        return std::nullopt;
    }
    std::optional<RelicIdentity> GetRelicIdentity(RE::Actor* a_actor, RE::TESBoundObject* a_object, RE::ExtraDataList* a_extraList = nullptr)
    {
        if (!a_actor || !a_object) return std::nullopt;

        const RE::FormID formID = a_object->formID;
        if (formID == 0x0) return std::nullopt;

        const auto stamped = GetStampedRelicIdentity(a_actor, a_object, a_extraList);
        if (stamped && GetActiveRelic(*stamped))
            return stamped;

        auto entry = ExtraDataUtil::GetInventoryEntry(a_actor, a_object);
        if (entry && entry->extraLists) {
            for (auto* xList : *entry->extraLists) {
                if (auto uniqueID = ExtraDataUtil::GetUniqueIDFromExtraList(xList)) {
                    const auto identity = MakeRelicIdentity(formID, *uniqueID);
                    if (GetActiveRelic(identity))
                        return identity;
                }
            }
        }

        if (auto registered = FindRegisteredRelicByForm(a_actor, a_object)) {
            if (stamped) {
                const bool healed = ExtraDataUtil::EnsureInventoryIdentity(a_actor, a_object, static_cast<std::uint16_t>(*registered & 0xFFFFu));
                spdlog::warn("{} carries stale relic identity {:x}, resolved to {:x} by form; re-stamp {}", a_object->GetName(), *stamped, *registered, healed ? "succeeded" : "skipped");
            }
            return registered;
        }

        if (stamped)
            spdlog::debug("GetRelicIdentity: {} identity {:x} is stamped but not registered", a_object->GetName(), *stamped);
        return stamped;
    }
    std::optional<RelicIdentity> GetOrCreateEquippedRelicIdentity(RE::Actor* a_actor, const bool a_isLeft = false)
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

    RelicType GetRelicType(RE::Actor* a_actor, RE::TESBoundObject* a_weapon)
    {
        if (auto identity = GetRelicIdentity(a_actor, a_weapon)) {
            auto it = activeRelics.find(identity.value());
            if (it != activeRelics.end() && it->second)
                return it->second->GetType();
        }
        return RelicType::kNone;
    }

    SavedRelicKey MakeSavedRelicKey(const RelicWeapon& a_relic)
    {
        return {GetRelicBaseFormID(a_relic), GetRelicUniqueID(a_relic)};
    }

    struct NearbyNPC
    {
        RE::ActorHandle handle;
        float distance = 0.f;
    };

    [[nodiscard]] std::vector<NearbyNPC> GetNearbyNPCs(const float a_radius)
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

    [[nodiscard]] std::uint32_t GetNPCAbilities(const RE::ActorHandle& a_handle)
    {
        const auto activeActor = GetActiveActor(a_handle);
        const auto kratos = activeActor ? static_cast<Kratos*>(activeActor) : nullptr;
        return kratos ? kratos->GetRegisteredAbilities() : 0u;
    }

    bool SetNPCAbilities(const RE::ActorHandle& a_handle, const std::uint32_t a_abilities)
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

    void OnNPCConfigChanged()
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

    [[nodiscard]] RelicWeapon* GetActiveRelic(RelicIdentity a_identity)
    {
        ReadLocker lock(activeRelicsMapLock);
        auto it = activeRelics.find(a_identity);
        return it != activeRelics.end() ? it->second.get() : nullptr;
    }

    void OnRevert()
    {
        ClearRuntimeState();
        ClearSavedState();
        spdlog::debug("states reverted");
    }
    void OnPreLoadGame()
    {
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
    void OnPostLoadGame(SKSE::SerializationInterface* a_intfc = nullptr)
    {
        if (!a_intfc) return;

        ClearRuntimeState();
        ClearSavedState();

        std::uint32_t type = 0;
        std::uint32_t version = 0;
        std::uint32_t length = 0;

        while (a_intfc->GetNextRecordInfo(type, version, length)) {
            if (type == kRecordRelics) {
                ReadRelicsRecord(a_intfc, version);
            } else if (type == kRecordActors) {
                ReadActorsRecord(a_intfc, version);
            }
        }

        restorePending = !savedRelics.empty() || !savedActors.empty();
        RestoreSavedState(a_intfc);
    }
    void OnSaveGame(SKSE::SerializationInterface* a_intfc = nullptr)
    {
        for (auto& relic : activeRelics) {
            if (relic.second)
                relic.second->ResetCharge(relic.second->enchMag, relic.second->defaultEnchMag, false, true);
        }

        if (GetOrInitializePlayer()) {
            player->GetActor()->SetGraphVariableBool("SkipEquipAnimation", _skipEquipAnim);
            player->GetActor()->SetGraphVariableInt("LoadBoundObjectDelay", _load3Ddelay);
            player->GetActor()->SetGraphVariableBool("Skip3DLoading", _skipLoad3D);
        }

        if (!a_intfc) return;

        spdlog::debug("saving (relics v{}, actors v{})...",
                      kRelicsVersion, kActorsVersion);

        //  ── RELICS ───────────────────────────────────────────────
        if (!a_intfc->OpenRecord(kRecordRelics, kRelicsVersion)) {
            spdlog::error("couldn't open record for relics.");
            return;
        }
        switch (kRelicsVersion) {
        case 5: WriteRelicsV5(a_intfc); break;
        default: break;
        }

        //  ── ACTORS ───────────────────────────────────────────────
        if (!a_intfc->OpenRecord(kRecordActors, kActorsVersion)) {
            spdlog::error("couldn't open record for actors.");
            return;
        }
        switch (kActorsVersion) {
        case 2: WriteActorsV2(a_intfc); break;
        default: break;
        }

        spdlog::debug("save success!");
    }
    void OnConfigClose()
    {
        if (auto player = RE::PlayerCharacter::GetSingleton(); player && GetOrInitializePlayer() && Config::SpecialWeapon) {
            const auto mcmSelectedRelic = static_cast<RelicType>(static_cast<std::uint8_t>(Config::SpecialWeapon->value));
            const auto rObject = player->GetEquippedObject(false);
            const auto lObject = player->GetEquippedObject(true);
            const auto rWeapon = rObject ? rObject->As<RE::TESObjectWEAP>() : nullptr;
            const auto lWeapon = lObject ? lObject->As<RE::TESObjectWEAP>() : nullptr;
            auto playerActor = GetPlayer();
            if (!playerActor) return;

            auto unregisterRelic = [&](const RelicIdentity a_identity) {
                if (a_identity == 0x0) return;
                auto it = activeRelics.find(a_identity);
                if (it == activeRelics.end()) return;

                if (it->second) {
                    auto relic = it->second.get();
                    if (auto thrownWeapon = relic->As<ThrowableRelicWeapon>())
                        thrownWeapon->ResetProjectile();
                    if (auto wielder = relic->GetWielder()) {
                        if (wielder->GetRightHandRelic() == relic)
                            wielder->SetRightHandRelic(nullptr);
                        if (wielder->GetLeftHandRelic() == relic)
                            wielder->SetLeftHandRelic(nullptr);
                    }
                    relic->OnEquip(nullptr);
                }
                activeRelics.erase(it);
            };

            auto registerRelic = [&](RE::TESObjectWEAP* a_weapon, const bool a_isLeft, const RelicType a_type) -> RelicWeapon* {
                if (!a_weapon) return nullptr;

                const auto identity = GetOrCreateEquippedRelicIdentity(player, a_isLeft).value_or(0x0);
                if (identity == 0x0) {
                    spdlog::warn("could not obtain relic identity for {}", a_weapon->GetFullName());
                    return nullptr;
                }

                auto it = activeRelics.find(identity);
                if (it != activeRelics.end()) {
                    if (it->second) {
                        if (it->second->GetType() == a_type || a_isLeft)
                            return it->second.get();
                    }
                    unregisterRelic(identity);
                }

                auto relicPtr = RelicFactory::Create(a_type, a_weapon);
                if (!relicPtr) {
                    spdlog::warn("failed to create relic type {}", static_cast<std::uint8_t>(a_type));
                    return nullptr;
                }

                relicPtr->relicIdentity = identity;
                relicPtr->OnEquip(playerActor);
                relicPtr->SetOwner(playerActor);
                auto relic = relicPtr.get();
                activeRelics.emplace(identity, std::move(relicPtr));
                spdlog::info("{} is registered by type {}", a_weapon->GetFullName(), static_cast<std::uint8_t>(a_type));
                return relic;
            };

            RelicWeapon* rightRelic = nullptr;
            if (rWeapon) {
                if (mcmSelectedRelic == RelicType::kNone) {
                    if (auto identity = GetRelicIdentity(player, rWeapon))
                        unregisterRelic(*identity);
                } else {
                    rightRelic = registerRelic(rWeapon, false, mcmSelectedRelic);
                }
            }

            RelicWeapon* leftRelic = playerActor->GetLeftHandRelic();
            if (rWeapon) {
                if (mcmSelectedRelic == RelicType::kBladesOfChaos && lWeapon) {
                    leftRelic = registerRelic(lWeapon, true, RelicType::kBladesOfChaos);
                } else if (leftRelic && leftRelic->GetType() == RelicType::kBladesOfChaos) {
                    unregisterRelic(leftRelic->relicIdentity);
                    leftRelic = nullptr;
                }
            }

            playerActor->OnEquip(rightRelic);
            playerActor->SetLeftHandRelic(leftRelic);
            if (leftRelic) {
                playerActor->SetLastLeftHandRelic(leftRelic);
                auto& knownRelics = playerActor->GetKnownRelics();
                if (std::find(knownRelics.rbegin(), knownRelics.rend(), leftRelic->relicIdentity) == knownRelics.rend())
                    knownRelics.emplace_back(leftRelic->relicIdentity);
            }
        }
    }
    //    The engine tears the dropped stack's extra lists down from the container BEFORE the DropObject
    //    vtable runs, so the dropper's inventory is unstable inside the drop hooks: only the new
    //    reference's own extra list and the active relic registry are read while resolving a drop.
    std::optional<RelicIdentity> ResolveDroppedRelicIdentity(RE::TESBoundObject* a_object, RE::TESObjectREFR* a_droppedReference, RE::Actor* a_actor, const bool a_isPlayerDrop)
    {
        if (!a_object || !a_actor) return std::nullopt;
        const RE::FormID formID = a_object->formID;
        if (formID == 0x0) return std::nullopt;

        if (a_droppedReference) {
            if (auto uniqueID = GetUniqueIDFromExtraList(GetReferenceExtraList(a_droppedReference)); uniqueID && *uniqueID != 0x0) {
                const auto identity = MakeRelicIdentity(formID, *uniqueID);
                ReadLocker lock(activeRelicsMapLock);
                if (activeRelics.contains(identity))
                    return identity;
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
            for (const auto& [identity, relic] : activeRelics) {
                if (!relic || GetRelicBaseFormID(*relic) != formID)
                    continue;
                if (belongsToDropper(relic->GetLastWielder()) || belongsToDropper(relic->GetOwner()))
                    return identity;
            }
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
    RE::TESObjectREFR* FindDroppedReference(RE::Actor* a_actor, RE::TESBoundObject* a_object, const RelicIdentity a_identity, const bool a_isPlayerDrop)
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
                if (auto uniqueID = GetUniqueIDFromExtraList(&reference->extraList)) {
                    if (*uniqueID == expectedUniqueID)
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
                if (auto uniqueID = GetUniqueIDFromExtraList(&reference->extraList)) {
                    if (*uniqueID == expectedUniqueID)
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
    void OnDrop(RE::Actor* a_actor, const RE::TESBoundObject* a_object, RE::TESObjectREFR* a_droppedReference, const bool a_isPlayerDrop, const std::uint8_t a_attempt = 0u)
    {
        if (!a_actor || !Config::SpecialWeapon) return;
        if (!a_object || !a_object->IsWeapon()) return;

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
        if (!ExtraDataUtil::SetRelicIdentity(&a_droppedReference->extraList, GetRelicBaseFormID(*relic), GetRelicUniqueID(*relic)))
            spdlog::error("OnDrop: could not stamp relic identity {:016X} onto dropped reference {:08X}", *relicID, a_droppedReference->formID);
        if (relic->currentReference == a_droppedReference) return;

        a_droppedReference->inGameFormFlags.set(RE::TESForm::InGameFormFlag::kForcedPersistent);
        if (auto wielder = relic->GetWielder(); wielder && (a_isPlayerDrop || wielder->GetActor() == a_actor))
            relic->SetWielder(nullptr);

        relic->SetCurrentReference(a_droppedReference);

        spdlog::info("{} type relic {} dropped by {} at reference {:08X}; callable reference recorded",
            static_cast<std::uint8_t>(relic->GetType()), relic->weap->GetFullName(), a_actor->GetName(), a_droppedReference->formID);
    }
    void OnPickUp(RE::Actor* a_actor, RE::TESBoundObject* a_object, std::int32_t a_count, RE::TESObjectREFR* a_fromRefr, std::optional<RelicIdentity> a_identity = std::nullopt)
    {
        if (!a_actor || !Config::SpecialWeapon) return;
        if (!a_object || !a_object->IsWeapon()) return;

        if (a_fromRefr) {
            WriteLocker lock(activeRelicsMapLock);
            for (auto& [identity, relic] : activeRelics) {
                if (relic && relic->currentReference == a_fromRefr) {
                    relic->currentReference = nullptr;
                    spdlog::debug("OnPickUp: cleared dropped reference {:08X} for {}", a_fromRefr->formID, a_object->GetName());
                    break;
                }
            }
        }

        auto relicID = (a_identity ? a_identity : GetRelicIdentity(a_actor, a_object->As<RE::TESObjectWEAP>())).value_or(0x0);
        if (relicID == 0x0) {
            spdlog::warn("OnPickUp: {} relic ID is not valid", a_object->GetName());
            return;
        }

        auto it = activeRelics.find(relicID);

        auto activeRelic = it != activeRelics.end() && it->second ? it->second.get() : nullptr;

        if (activeRelic) {
            BaseActor* activeActor = a_actor->IsPlayerRef() ? GetOrInitializePlayer() : GetOrCreateActiveActor(a_actor->GetHandle());
            if (!activeActor) {
                spdlog::error("failed to get or initialize {}", a_actor->GetName());
                return;
            }
            activeRelic->OnEquip(activeActor);

            if (auto thrownWeapon = activeRelic->As<ThrowableRelicWeapon>()) {
                thrownWeapon->ResetProjectile();
            }
            spdlog::info("{} type relic {} picked up by {}", (uint8_t)activeRelic->GetType(), activeRelic->weap->GetFullName(), a_actor->GetName());
        }
    }
    void OnWorldPickup(RE::Actor* a_actor, RE::TESBoundObject* a_object)
    {
        if (!a_actor || !a_object || !a_object->IsWeapon())
            return;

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
    void OnEquip(RE::Actor* a_actor, RE::TESBoundObject* a_object, RE::ExtraDataList* a_extraData)
    {
        if (!a_actor || !a_actor->IsHumanoid() || !Config::SpecialWeapon) return;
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

        if (rWeapon == a_object) {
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
        } else if (lWeapon == a_object) {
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
        } else {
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
    void OnUnequip(RE::Actor* a_actor, RE::TESBoundObject* a_object, const RE::BGSEquipSlot* a_slotToReplace, RE::ExtraDataList* a_extraList)
    {
        if (!a_actor || !Config::SpecialWeapon) return;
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
    void BeforeDamage(RE::Actor* a_target, RE::HitData& a_this)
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
    void BeforeDamage(RE::Projectile* a_this, RE::hkpAllCdPointCollector* a_AllCdPointCollector)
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

    void OnMenuOpenCloseEvent(const bool a_opening)
    {
        for (const auto& [id, relic] : activeRelics) {
            if (relic)
                relic->OnMenuOpenCloseEvent(a_opening);
        }
    }
    void OnProcessEvent(const BSAnimationGraphEvent* a_event)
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

    Kratos* GetPlayer() const {return player;}

    void OnRageConfigChanged()
    {
        if (GetOrInitializePlayer())
            player->SetRageType((RageType)Config::RageType);
    }
    void UpdatePlayer(RE::PlayerCharacter* a_player, float a_delta)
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
    void UpdateNPC(RE::Actor* a_this, float a_delta)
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

    void LateUpdateNPC(RE::Actor* a_this)
    {
        if (!a_this || a_this->IsPlayerRef())
            return;

        if (auto it = activeActors.find(a_this->GetHandle()); it != activeActors.end() && it->second)
            it->second->LateUpdate();
    }

    static constexpr float kCombatConversionInterval = 3.f;
    static constexpr float kCombatConversionDuration = 1.0e9f;

    RelicWeapon* RegisterActorWeapon(RE::Actor* a_actor, const RelicType a_type)
    {
        if (!a_actor || a_actor->IsPlayerRef() || a_type == RelicType::kNone)
            return nullptr;
        const auto actorName = a_actor->GetName();
        if (a_actor->IsDead())
            return nullptr;

        auto activeActor = GetOrCreateActiveActor(a_actor->GetHandle());
        if (!activeActor) {
            spdlog::warn("[NPCAI] failed to create the active actor for {}", actorName);
            return nullptr;
        }
        if (!a_actor->Is3DLoaded())
            return nullptr;

        const auto object = a_actor->GetEquippedObject(false);
        const auto weapon = object ? object->As<RE::TESObjectWEAP>() : nullptr;
        if (!weapon || weapon->formID == 0x0 || !weapon->IsMelee())
            return nullptr;

        if (const auto existing = activeActor->GetRightHandRelic())
            return existing;

        const auto changes = a_actor->GetInventoryChanges();
        if (!changes)
            return nullptr;

        auto relicPtr = RelicFactory::Create(a_type, weapon);
        if (!relicPtr) {
            spdlog::warn("[NPCAI] failed to create relic type {} for {} using {} ({:08X})", static_cast<std::uint8_t>(a_type), actorName, weapon->GetFullName(), weapon->formID);
            return nullptr;
        }

        std::uint16_t uniqueID = static_cast<std::uint16_t>(changes->GetNextUniqueID());
        RelicWeapon* registered = nullptr;
        RelicIdentity identity = 0x0;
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
        spdlog::info("[NPCAI] {} is registered as type {} relic for {} ({:x})", weapon->GetFullName(), static_cast<std::uint8_t>(a_type), actorName, identity);
        return registered;
    }

    void ConvertPlayerCombatTargets()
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

    void StartCombatTargetConversion()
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

    void StopCombatTargetConversion()
    {
        NPCAIManager::GetSingleton().GetTaskManager().CancelTask(combatConversionTaskID);
        combatConversionTaskID = 0u;
        for (const auto& handle : mayhemActors) {
            if (auto activeActor = GetActiveActor(handle))
                static_cast<Kratos*>(activeActor)->SetMayhemAbilities(0u);
        }
        mayhemActors.clear();
    }

private:
    AsyncUtil::TaskManager::TaskID combatConversionTaskID = 0u;
    std::unordered_set<RE::ActorHandle> mayhemActors;

    Lock activeActorsMapLock;
    Lock activeRelicsMapLock;

    KratosPtr playerPtr;
    Kratos* player = nullptr;
    std::unordered_map<RE::ActorHandle, BaseActorPtr> activeActors;

    std::unordered_map<RelicIdentity, RelicWeaponPtr> activeRelics;

    std::vector<SavedRelic> savedRelics;
    std::vector<SavedActor> savedActors;

    bool restorePending = false;

    RelicWeapon* FindRuntimeRelic(const SavedRelicKey& a_key, SKSE::SerializationInterface* a_serialization)
    {
        if (!a_serialization || a_key.baseFormID == 0 || a_key.uniqueID == 0) {
            return nullptr;
        }

        RE::FormID resolvedFormID = 0;

        if (!a_serialization->ResolveFormID(a_key.baseFormID, resolvedFormID)) {
            return nullptr;
        }

        const auto identity = MakeRelicIdentity(resolvedFormID, a_key.uniqueID);

        auto it = activeRelics.find(identity);

        return it != activeRelics.end() && it->second ? it->second.get() : nullptr;
    }
    bool RelinkActorsToRelics(SKSE::SerializationInterface* a_serialization)
    {
        if (!a_serialization) {
            return false;
        }

        bool unresolved = false;

        for (const auto& saved : savedActors) {

            RE::FormID resolvedActorFormID = 0;
            if (saved.formID == 0x0) {
                unresolved = true;
                continue;
            }

            if (!a_serialization->ResolveFormID(saved.formID, resolvedActorFormID)) {
                unresolved = true;
                continue;
            }

            auto form = RE::TESForm::LookupByID(resolvedActorFormID);
            auto actor = form ? form->As<RE::Actor>() : nullptr;

            if (!actor) {
                unresolved = true;
                continue;
            }

            BaseActor* baseActor = actor->IsPlayerRef()
                ? GetOrInitializePlayer()
                : GetOrCreateActiveActor(actor->GetHandle());

            if (!baseActor) {
                unresolved = true;
                continue;
            }

            auto& knownRelics = baseActor->GetKnownRelics();
            knownRelics.clear();

            for (const auto& key : saved.knownRelicKeys) {
                if (key.baseFormID == 0 || key.uniqueID == 0) {
                    unresolved = true;
                    continue;
                }

                RE::FormID resolvedFormID = 0;

                if (!a_serialization->ResolveFormID(key.baseFormID, resolvedFormID)) {
                    unresolved = true;
                    continue;
                }

                const auto identity = MakeRelicIdentity(resolvedFormID, key.uniqueID);

                if (activeRelics.contains(identity)) {
                    knownRelics.push_back(identity);
                } else {
                    unresolved = true;
                }
            }

            auto resolveOptional = [&](const SavedRelicKey& key) -> RelicWeapon* {
                if (key.baseFormID == 0 || key.uniqueID == 0) {
                    return nullptr;
                }

                auto relic = FindRuntimeRelic(key, a_serialization);

                if (!relic) {
                    unresolved = true;
                }

                return relic;
            };

            baseActor->SetRightHandRelic(resolveOptional(saved.rightHandRelic));
            baseActor->SetLeftHandRelic(resolveOptional(saved.leftHandRelic));
            baseActor->SetLastRightHandRelic(resolveOptional(saved.lastRightHandRelic));
            baseActor->SetLastLeftHandRelic(resolveOptional(saved.lastLeftHandRelic));

            baseActor->OnEquip(baseActor->GetRightHandRelic());
            if (baseActor->GetRightHandRelic()) {
                baseActor->GetRightHandRelic()->OnEquip(baseActor);
                if (actor->IsPlayerRef() && Config::SpecialWeapon)
                    Config::SpecialWeapon->value = (uint8_t)baseActor->GetRightHandRelic()->GetType();
            }
        }
        return !unresolved;
    }
    bool RestoreRelics(SKSE::SerializationInterface* a_serialization)
    {
        if (!a_serialization) {
            return false;
        }

        bool unresolved = false;

        auto resolveReference = [&](RE::FormID a_formID) -> RE::TESObjectREFR* {
            if (a_formID == 0x0)
                return nullptr;

            RE::FormID resolvedFormID = 0;
            if (!a_serialization->ResolveFormID(a_formID, resolvedFormID))
                return nullptr;

            auto form = RE::TESForm::LookupByID(resolvedFormID);
            return form ? form->As<RE::TESObjectREFR>() : nullptr;
        };
        auto resolveBaseActor = [&](RE::FormID a_formID, const char* a_role, const RelicIdentity a_identity) -> BaseActor* {
            if (a_formID == 0x0)
                return nullptr;

            RE::FormID resolvedActorID = 0;
            if (!a_serialization->ResolveFormID(a_formID, resolvedActorID)) {
                unresolved = true;
                spdlog::warn("RestoreRelics: {} form id {:x} could not be resolved for relic {:x}", a_role, a_formID, a_identity);
                return nullptr;
            }

            auto actorForm = RE::TESForm::LookupByID(resolvedActorID);
            auto actor = actorForm ? actorForm->As<RE::Actor>() : nullptr;
            if (!actor) {
                unresolved = true;
                spdlog::warn("RestoreRelics: {} form {:x} is not a loaded actor for relic {:x}", a_role, resolvedActorID, a_identity);
                return nullptr;
            }

            auto baseActor = actor->IsPlayerRef() ? GetOrInitializePlayer() : GetOrCreateActiveActor(actor->GetHandle());
            if (!baseActor) {
                unresolved = true;
                spdlog::warn("RestoreRelics: {} {} could not be wrapped into a BaseActor for relic {:x}", a_role, actor->GetName(), a_identity);
                return nullptr;
            }

            return baseActor;
        };

        for (const auto& saved : savedRelics) {
            if (saved.key.baseFormID == 0 || saved.key.uniqueID == 0)
                continue;

            RE::FormID resolvedFormID = 0;
            if (!a_serialization->ResolveFormID(saved.key.baseFormID, resolvedFormID)) {
                unresolved = true;
                continue;
            }

            auto form = RE::TESForm::LookupByID(resolvedFormID);
            auto weapon = form ? form->As<RE::TESObjectWEAP>() : nullptr;
            if (!weapon) {
                unresolved = true;
                continue;
            }

            const auto identity = MakeRelicIdentity(resolvedFormID, saved.key.uniqueID);
            RelicWeapon* relicRuntime = nullptr;

            if (auto it = activeRelics.find(identity); it != activeRelics.end()) {
                relicRuntime = it->second.get();
                if (relicRuntime && static_cast<std::uint8_t>(relicRuntime->GetType()) != saved.type) {
                    spdlog::error(
                        "Relic type mismatch for identity {:X}: runtime: {}, saved: {}",
                        identity,
                        static_cast<int>(relicRuntime->GetType()),
                        static_cast<int>(saved.type));
                    unresolved = true;
                    continue;
                }
            } else {
                auto relic = RelicFactory::Create(static_cast<RelicType>(saved.type), weapon);
                if (!relic) {
                    unresolved = true;
                    continue;
                }

                relic->relicIdentity = identity;
                relicRuntime = relic.get();
                activeRelics.emplace(identity, std::move(relic));
            }

            if (!relicRuntime) {
                unresolved = true;
                continue;
            }

            if (saved.owner != 0x0) {
                if (auto ownerBase = resolveBaseActor(saved.owner, "owner", identity))
                    relicRuntime->SetOwner(ownerBase);
            }

            auto wielderBase = resolveBaseActor(saved.wielder, "wielder", identity);
            auto lastWielderBase = resolveBaseActor(saved.lastWielder, "last wielder", identity);
            relicRuntime->RestoreWielderState(wielderBase, lastWielderBase);

            relicRuntime->currentReference = nullptr;
            if (saved.currentReferenceFormID != 0x0 && saved.currentReferenceFormID != saved.weaponContainerFormID) {
                auto currentReference = resolveReference(saved.currentReferenceFormID);
                if (currentReference) {
                    relicRuntime->SetCurrentReference(currentReference);
                } else {
                    unresolved = true;
                    spdlog::warn("RestoreRelics: current reference {:x} could not be resolved for relic {:x}", saved.currentReferenceFormID, identity);
                }
            } else if (saved.currentReferenceFormID != 0x0) {
                spdlog::debug("RestoreRelics: ignored legacy container reference {:x} for relic {:x}", saved.currentReferenceFormID, identity);
            }

            if (auto throwableRelic = relicRuntime->As<ThrowableRelicWeapon>()) {
                throwableRelic->droppedWeaponKeep.reset();
                auto weaponContainer = resolveReference(saved.weaponContainerFormID);
                if (weaponContainer) {
                    throwableRelic->droppedWeaponKeep = weaponContainer->CreateRefHandle();
                } else if (saved.weaponContainerFormID != 0x0) {
                    unresolved = true;
                    spdlog::warn("RestoreRelics: weapon container {:x} could not be resolved for relic {:x}", saved.weaponContainerFormID, identity);
                }

                if (saved.hasLastThrownSmartWeapon) {
                    if (!relicRuntime->HasAbility(RelicAbility::kSmart) || !throwableRelic->GetWeaponContainer() || !throwableRelic->RestoreLastThrownWeapon()) {
                        unresolved = true;
                        spdlog::warn("RestoreRelics: last thrown smart weapon could not be restored for relic {:x}", identity);
                    }
                }
            } else if (saved.hasLastThrownSmartWeapon) {
                unresolved = true;
            }
        }

        return !unresolved;
    }
    bool RestoreActors(SKSE::SerializationInterface* a_serialization)
    {
        if (!a_serialization) {
            return false;
        }

        bool unresolved = false;

        for (const auto& saved : savedActors) {

            RE::FormID resolvedFormID = 0;

            if (!a_serialization->ResolveFormID(saved.formID, resolvedFormID)) {
                unresolved = true;
                continue;
            }

            auto form = RE::TESForm::LookupByID(resolvedFormID);
            auto actor = form ? form->As<RE::Actor>() : nullptr;

            if (!actor) {
                unresolved = true;
                continue;
            }

            BaseActor* baseActor = actor->IsPlayerRef()
                ? GetOrInitializePlayer()
                : GetOrCreateActiveActor(actor->GetHandle());

            if (!baseActor) {
                unresolved = true;
                continue;
            }

            baseActor->level = saved.level;
            baseActor->meleeSkill = saved.meleeSkill;
            baseActor->damageMult = saved.damageMult;
            baseActor->SetTitles(saved.titles);
            if (!actor->IsPlayerRef())
                static_cast<Kratos*>(baseActor)->SetRegisteredAbilities(saved.abilities);
        }
        return !unresolved;
    }
    void RestoreSavedState(SKSE::SerializationInterface* a_serialization)
    {
        if (!restorePending || !a_serialization) {
            return;
        }
        spdlog::info("loading saved state...");

        bool pending = false;

        pending |= !RestoreRelics(a_serialization);
        pending |= !RestoreActors(a_serialization);
        pending |= !RelinkActorsToRelics(a_serialization);

        restorePending = pending;
        if (restorePending)
            spdlog::warn("save is not loaded successfully!");
        else 
            spdlog::info("save loaded successfully!");
    }

    void ClearRuntimeState()
    {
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
    void ClearSavedState()
    {
        savedRelics.clear();
        savedActors.clear();
        restorePending = false;
    }
    static bool ReadRelicKey(SKSE::SerializationInterface* a_intfc, SavedRelicKey& a_key)
    {
        if (!a_intfc) {
            return false;
        }
        return
            a_intfc->ReadRecordData(a_key.baseFormID) &&
            a_intfc->ReadRecordData(a_key.uniqueID);
    }

    void ReadRelicsV1(SKSE::SerializationInterface* a_intfc)
    {
        std::uint32_t count = 0;
        if (!a_intfc->ReadRecordData(count) || count > 65536) {
            ClearSavedState();
            return;
        }

        savedRelics.clear();
        savedRelics.reserve(count);

        for (std::uint32_t i = 0; i < count; i++) {
            SavedRelic saved;
            if (!ReadRelicKey(a_intfc, saved.key) ||
                !a_intfc->ReadRecordData(saved.type)) {
                ClearSavedState();
                return;
            }
            if (saved.key.baseFormID == 0 || saved.key.uniqueID == 0) continue;
            savedRelics.push_back(std::move(saved));
        }
    }
    void ReadRelicsV3(SKSE::SerializationInterface* a_intfc)
    {
        std::uint32_t count = 0;
        if (!a_intfc->ReadRecordData(count) || count > 65536) {
            ClearSavedState();
            return;
        }

        savedRelics.clear();
        savedRelics.reserve(count);

        for (std::uint32_t i = 0; i < count; i++) {
            SavedRelic saved;
            if (!ReadRelicKey(a_intfc, saved.key) ||
                !a_intfc->ReadRecordData(saved.type) ||
                !a_intfc->ReadRecordData(saved.owner)) {
                ClearSavedState();
                return;
            }
            if (saved.key.baseFormID == 0 || saved.key.uniqueID == 0) continue;
            savedRelics.push_back(std::move(saved));
        }
    }
    void ReadRelicsV4(SKSE::SerializationInterface* a_intfc)
    {
        std::uint32_t count = 0;
        if (!a_intfc->ReadRecordData(count) || count > 65536) {
            ClearSavedState();
            return;
        }

        savedRelics.clear();
        savedRelics.reserve(count);

        for (std::uint32_t i = 0; i < count; i++) {
            SavedRelic saved;
            if (!ReadRelicKey(a_intfc, saved.key) ||
                !a_intfc->ReadRecordData(saved.type) ||
                !a_intfc->ReadRecordData(saved.owner) ||
                !a_intfc->ReadRecordData(saved.currentReferenceFormID) ||
                !a_intfc->ReadRecordData(saved.weaponContainerFormID) ||
                !a_intfc->ReadRecordData(saved.hasLastThrownSmartWeapon)) {
                ClearSavedState();
                return;
            }
            if (saved.key.baseFormID == 0 || saved.key.uniqueID == 0) continue;
            savedRelics.push_back(std::move(saved));
        }
    }
    void ReadRelicsV5(SKSE::SerializationInterface* a_intfc)
    {
        std::uint32_t count = 0;
        if (!a_intfc->ReadRecordData(count) || count > 65536) {
            ClearSavedState();
            return;
        }

        savedRelics.clear();
        savedRelics.reserve(count);

        for (std::uint32_t i = 0; i < count; i++) {
            SavedRelic saved;
            if (!ReadRelicKey(a_intfc, saved.key) ||
                !a_intfc->ReadRecordData(saved.type) ||
                !a_intfc->ReadRecordData(saved.owner) ||
                !a_intfc->ReadRecordData(saved.currentReferenceFormID) ||
                !a_intfc->ReadRecordData(saved.weaponContainerFormID) ||
                !a_intfc->ReadRecordData(saved.hasLastThrownSmartWeapon) ||
                !a_intfc->ReadRecordData(saved.wielder) ||
                !a_intfc->ReadRecordData(saved.lastWielder)) {
                ClearSavedState();
                return;
            }
            if (saved.key.baseFormID == 0 || saved.key.uniqueID == 0) continue;
            savedRelics.push_back(std::move(saved));
        }
    }
    void ReadActorsV1(SKSE::SerializationInterface* a_intfc)
    {
        std::uint32_t count = 0;
        if (!a_intfc->ReadRecordData(count) || count > 65536) {
            ClearSavedState();
            return;
        }

        savedActors.reserve(count);

        for (std::uint32_t i = 0; i < count; i++) {
            SavedActor saved;

            if (!a_intfc->ReadRecordData(saved.formID) ||
                !a_intfc->ReadRecordData(saved.titles) ||
                !a_intfc->ReadRecordData(saved.level) ||
                !a_intfc->ReadRecordData(saved.meleeSkill) ||
                !a_intfc->ReadRecordData(saved.damageMult))
            {
                ClearSavedState();
                return;
            }

            std::uint32_t knownCount = 0;
            if (!a_intfc->ReadRecordData(knownCount) || knownCount > 65536) {
                ClearSavedState();
                return;
            }
            saved.knownRelicKeys.reserve(knownCount);

            for (std::uint32_t j = 0; j < knownCount; j++) {
                SavedRelicKey key;
                if (!ReadRelicKey(a_intfc, key)) {
                    ClearSavedState();
                    return;
                }
                saved.knownRelicKeys.push_back(key);
            }

            auto readOptionalRelic = [&](SavedRelicKey& a_key) -> bool {
                bool valid = false;
                if (!a_intfc->ReadRecordData(valid)) return false;
                if (!valid) { a_key = {}; return true; }
                return ReadRelicKey(a_intfc, a_key);
            };

            if (!readOptionalRelic(saved.rightHandRelic) ||
                !readOptionalRelic(saved.leftHandRelic) ||
                !readOptionalRelic(saved.lastRightHandRelic) ||
                !readOptionalRelic(saved.lastLeftHandRelic))
            {
                ClearSavedState();
                return;
            }

            if (saved.formID != 0x0) {
                savedActors.push_back(std::move(saved));
            }
        }
    }

    void ReadActorsV2(SKSE::SerializationInterface* a_intfc)
    {
        std::uint32_t count = 0;
        if (!a_intfc->ReadRecordData(count) || count > 65536) {
            ClearSavedState();
            return;
        }

        savedActors.reserve(count);

        for (std::uint32_t i = 0; i < count; i++) {
            SavedActor saved;

            if (!a_intfc->ReadRecordData(saved.formID) ||
                !a_intfc->ReadRecordData(saved.titles) ||
                !a_intfc->ReadRecordData(saved.abilities) ||
                !a_intfc->ReadRecordData(saved.level) ||
                !a_intfc->ReadRecordData(saved.meleeSkill) ||
                !a_intfc->ReadRecordData(saved.damageMult))
            {
                ClearSavedState();
                return;
            }

            std::uint32_t knownCount = 0;
            if (!a_intfc->ReadRecordData(knownCount) || knownCount > 65536) {
                ClearSavedState();
                return;
            }
            saved.knownRelicKeys.reserve(knownCount);

            for (std::uint32_t j = 0; j < knownCount; j++) {
                SavedRelicKey key;
                if (!ReadRelicKey(a_intfc, key)) {
                    ClearSavedState();
                    return;
                }
                saved.knownRelicKeys.push_back(key);
            }

            auto readOptionalRelic = [&](SavedRelicKey& a_key) -> bool {
                bool valid = false;
                if (!a_intfc->ReadRecordData(valid)) return false;
                if (!valid) { a_key = {}; return true; }
                return ReadRelicKey(a_intfc, a_key);
            };

            if (!readOptionalRelic(saved.rightHandRelic) ||
                !readOptionalRelic(saved.leftHandRelic) ||
                !readOptionalRelic(saved.lastRightHandRelic) ||
                !readOptionalRelic(saved.lastLeftHandRelic))
            {
                ClearSavedState();
                return;
            }

            if (saved.formID != 0x0) {
                savedActors.push_back(std::move(saved));
            }
        }
    }

    void WriteRelicsV1(SKSE::SerializationInterface* a_intfc)
    {
        std::uint32_t relicCount = 0;
        for (const auto& [identity, relic] : activeRelics) {
            if (relic) relicCount++;
        }

        if (!a_intfc->WriteRecordData(relicCount)) return;

        for (const auto& [identity, relic] : activeRelics) {
            if (!relic) continue;

            const auto key = MakeSavedRelicKey(*relic);
            if (!a_intfc->WriteRecordData(key.baseFormID) ||
                !a_intfc->WriteRecordData(key.uniqueID) ||
                !a_intfc->WriteRecordData((std::uint8_t)relic->GetType()))
            {
                return;
            }
        }
    }
    void WriteRelicsV3(SKSE::SerializationInterface* a_intfc)
    {
        std::uint32_t relicCount = 0;
        for (const auto& [identity, relic] : activeRelics) {
            if (relic) relicCount++;
        }

        if (!a_intfc->WriteRecordData(relicCount)) return;

        for (const auto& [identity, relic] : activeRelics) {
            if (!relic) continue;

            const auto key = MakeSavedRelicKey(*relic);

            RE::FormID ownerFormID = 0x0;
            if (auto ownerBase = relic->GetOwner(); ownerBase && ownerBase->GetActor())
                ownerFormID = ownerBase->GetActor()->formID;

            if (!a_intfc->WriteRecordData(key.baseFormID) ||
                !a_intfc->WriteRecordData(key.uniqueID) ||
                !a_intfc->WriteRecordData((std::uint8_t)relic->GetType()) ||
                !a_intfc->WriteRecordData(ownerFormID))
            {
                return;
            }
        }
    }
    void WriteRelicsV4(SKSE::SerializationInterface* a_intfc)
    {
        std::uint32_t relicCount = 0;
        for (const auto& [identity, relic] : activeRelics) {
            if (relic) relicCount++;
        }

        if (!a_intfc->WriteRecordData(relicCount)) return;

        for (const auto& [identity, relic] : activeRelics) {
            if (!relic) continue;

            const auto key = MakeSavedRelicKey(*relic);
            const auto throwableRelic = relic->As<ThrowableRelicWeapon>();

            RE::FormID ownerFormID = 0x0;
            if (auto ownerBase = relic->GetOwner(); ownerBase && ownerBase->GetActor())
                ownerFormID = ownerBase->GetActor()->formID;

            const RE::FormID currentReferenceFormID = relic->currentReference ? relic->currentReference->formID : 0x0;
            const auto weaponContainer = throwableRelic ? throwableRelic->GetWeaponContainer() : nullptr;
            const RE::FormID weaponContainerFormID = weaponContainer ? weaponContainer->formID : 0x0;
            const auto lastThrownWeapon = throwableRelic ? throwableRelic->GetLastThrownWeapon() : nullptr;
            const bool hasLastThrownSmartWeapon = throwableRelic &&
                relic->HasAbility(RelicAbility::kSmart) && weaponContainerFormID != 0x0 && lastThrownWeapon &&
                lastThrownWeapon->GetThrowState() != ThrowState::kArrived;

            if (!a_intfc->WriteRecordData(key.baseFormID) ||
                !a_intfc->WriteRecordData(key.uniqueID) ||
                !a_intfc->WriteRecordData(static_cast<std::uint8_t>(relic->GetType())) ||
                !a_intfc->WriteRecordData(ownerFormID) ||
                !a_intfc->WriteRecordData(currentReferenceFormID) ||
                !a_intfc->WriteRecordData(weaponContainerFormID) ||
                !a_intfc->WriteRecordData(hasLastThrownSmartWeapon))
            {
                return;
            }
        }
    }
    void WriteRelicsV5(SKSE::SerializationInterface* a_intfc)
    {
        std::uint32_t relicCount = 0;
        for (const auto& [identity, relic] : activeRelics) {
            if (relic) relicCount++;
        }

        if (!a_intfc->WriteRecordData(relicCount)) return;

        auto getActorFormID = [](BaseActor* a_actor) -> RE::FormID {
            return a_actor && a_actor->IsValid() && a_actor->GetActor() ? a_actor->GetActor()->formID : 0x0;
        };

        for (const auto& [identity, relic] : activeRelics) {
            if (!relic) continue;

            const auto key = MakeSavedRelicKey(*relic);
            const auto throwableRelic = relic->As<ThrowableRelicWeapon>();

            const RE::FormID ownerFormID = getActorFormID(relic->GetOwner());
            const RE::FormID wielderFormID = getActorFormID(relic->GetWielder());
            const RE::FormID lastWielderFormID = getActorFormID(relic->GetLastWielder());
            const RE::FormID currentReferenceFormID = relic->currentReference ? relic->currentReference->formID : 0x0;
            const auto weaponContainer = throwableRelic ? throwableRelic->GetWeaponContainer() : nullptr;
            const RE::FormID weaponContainerFormID = weaponContainer ? weaponContainer->formID : 0x0;
            const auto lastThrownWeapon = throwableRelic ? throwableRelic->GetLastThrownWeapon() : nullptr;
            const bool hasLastThrownSmartWeapon = throwableRelic &&
                relic->HasAbility(RelicAbility::kSmart) && weaponContainerFormID != 0x0 && lastThrownWeapon &&
                lastThrownWeapon->GetThrowState() != ThrowState::kArrived;

            if (!a_intfc->WriteRecordData(key.baseFormID) ||
                !a_intfc->WriteRecordData(key.uniqueID) ||
                !a_intfc->WriteRecordData(static_cast<std::uint8_t>(relic->GetType())) ||
                !a_intfc->WriteRecordData(ownerFormID) ||
                !a_intfc->WriteRecordData(currentReferenceFormID) ||
                !a_intfc->WriteRecordData(weaponContainerFormID) ||
                !a_intfc->WriteRecordData(hasLastThrownSmartWeapon) ||
                !a_intfc->WriteRecordData(wielderFormID) ||
                !a_intfc->WriteRecordData(lastWielderFormID))
            {
                return;
            }
        }
    }
    void WriteActorsV1(SKSE::SerializationInterface* a_intfc)
    {
        auto isValid = [](BaseActor* a) {
            return a && a->IsValid();
        };

        BaseActor* playerActor = GetOrInitializePlayer();
        const bool hasPlayer = isValid(playerActor);

        std::uint32_t actorCount = playerActor ? 1u : 0u;
        for (const auto& [handle, actor] : activeActors) {
            if (isValid(actor.get())) actorCount++;
        }

        if (!a_intfc->WriteRecordData(actorCount)) return;

        auto writeActor = [&](BaseActor* actor) -> bool {
            if (!isValid(actor)) return false;

            auto gameActor = actor->GetActor();
            const RE::FormID formID = gameActor->formID;

            if (!a_intfc->WriteRecordData(formID)) return false;

            const auto titles = actor->GetTitles().underlying();
            if (!a_intfc->WriteRecordData(titles) ||
                !a_intfc->WriteRecordData(actor->level) ||
                !a_intfc->WriteRecordData(actor->meleeSkill) ||
                !a_intfc->WriteRecordData(actor->damageMult))
            {
                return false;
            }

            const auto& knownRelics = actor->GetKnownRelics();
            std::vector<SavedRelicKey> knownRelicKeys;
            knownRelicKeys.reserve(knownRelics.size());

            for (const RelicIdentity identity : knownRelics) {
                if (identity == 0) continue;
                SavedRelicKey key;
                key.baseFormID = static_cast<RE::FormID>(identity >> 16);
                key.uniqueID   = static_cast<std::uint16_t>(identity & 0xFFFFu);
                if (key.baseFormID == 0 || key.uniqueID == 0) continue;
                knownRelicKeys.push_back(key);
            }

            const std::uint32_t knownCount =
                static_cast<std::uint32_t>(knownRelicKeys.size());
            if (!a_intfc->WriteRecordData(knownCount)) return false;

            for (const auto& key : knownRelicKeys) {
                if (!a_intfc->WriteRecordData(key.baseFormID) ||
                    !a_intfc->WriteRecordData(key.uniqueID))
                {
                    return false;
                }
            }

            auto writeRelicKey = [&](RelicWeapon* a_relic) -> bool {
                const bool valid = a_relic != nullptr;
                if (!a_intfc->WriteRecordData(valid)) return false;
                if (!valid) return true;
                const auto key = MakeSavedRelicKey(*a_relic);
                return a_intfc->WriteRecordData(key.baseFormID) &&
                       a_intfc->WriteRecordData(key.uniqueID);
            };

            if (!writeRelicKey(actor->GetRightHandRelic()) ||
                !writeRelicKey(actor->GetLeftHandRelic()) ||
                !writeRelicKey(actor->GetLastRightHandRelic()) ||
                !writeRelicKey(actor->GetLastLeftHandRelic()))
            {
                return false;
            }
            return true;
        };
            if (hasPlayer && !writeActor(playerActor)) return;

            for (const auto& [handle, actor] : activeActors) {
                if (!isValid(actor.get())) continue;
                if (!writeActor(actor.get())) return;
            }
    }

    void WriteActorsV2(SKSE::SerializationInterface* a_intfc)
    {
        auto isValid = [](BaseActor* a) {
            return a && a->IsValid();
        };

        BaseActor* playerActor = GetOrInitializePlayer();
        const bool hasPlayer = isValid(playerActor);

        std::uint32_t actorCount = playerActor ? 1u : 0u;
        for (const auto& [handle, actor] : activeActors) {
            if (isValid(actor.get())) actorCount++;
        }

        if (!a_intfc->WriteRecordData(actorCount)) return;

        auto writeActor = [&](BaseActor* actor) -> bool {
            if (!isValid(actor)) return false;

            auto gameActor = actor->GetActor();
            const RE::FormID formID = gameActor->formID;

            if (!a_intfc->WriteRecordData(formID)) return false;

            const auto titles = actor->GetTitles().underlying();
            const auto abilities = static_cast<Kratos*>(actor)->GetRegisteredAbilities();
            if (!a_intfc->WriteRecordData(titles) ||
                !a_intfc->WriteRecordData(abilities) ||
                !a_intfc->WriteRecordData(actor->level) ||
                !a_intfc->WriteRecordData(actor->meleeSkill) ||
                !a_intfc->WriteRecordData(actor->damageMult))
            {
                return false;
            }

            const auto& knownRelics = actor->GetKnownRelics();
            std::vector<SavedRelicKey> knownRelicKeys;
            knownRelicKeys.reserve(knownRelics.size());

            for (const RelicIdentity identity : knownRelics) {
                if (identity == 0) continue;
                SavedRelicKey key;
                key.baseFormID = static_cast<RE::FormID>(identity >> 16);
                key.uniqueID   = static_cast<std::uint16_t>(identity & 0xFFFFu);
                if (key.baseFormID == 0 || key.uniqueID == 0) continue;
                knownRelicKeys.push_back(key);
            }

            const std::uint32_t knownCount =
                static_cast<std::uint32_t>(knownRelicKeys.size());
            if (!a_intfc->WriteRecordData(knownCount)) return false;

            for (const auto& key : knownRelicKeys) {
                if (!a_intfc->WriteRecordData(key.baseFormID) ||
                    !a_intfc->WriteRecordData(key.uniqueID))
                {
                    return false;
                }
            }

            auto writeRelicKey = [&](RelicWeapon* a_relic) -> bool {
                const bool valid = a_relic != nullptr;
                if (!a_intfc->WriteRecordData(valid)) return false;
                if (!valid) return true;
                const auto key = MakeSavedRelicKey(*a_relic);
                return a_intfc->WriteRecordData(key.baseFormID) &&
                       a_intfc->WriteRecordData(key.uniqueID);
            };

            if (!writeRelicKey(actor->GetRightHandRelic()) ||
                !writeRelicKey(actor->GetLeftHandRelic()) ||
                !writeRelicKey(actor->GetLastRightHandRelic()) ||
                !writeRelicKey(actor->GetLastLeftHandRelic()))
            {
                return false;
            }
            return true;
        };
            if (hasPlayer && !writeActor(playerActor)) return;

            for (const auto& [handle, actor] : activeActors) {
                if (!isValid(actor.get())) continue;
                if (!writeActor(actor.get())) return;
            }
    }

    void ReadRelicsRecord(SKSE::SerializationInterface* a_intfc, std::uint32_t a_version)
    {
        if (a_version < kMinRelicsVersion) {
            spdlog::warn("relics record v{} < min v{}, skipping",
                         a_version, kMinRelicsVersion);
            return;   //  SKSE zaten kaydın sonuna atlar
        }
        if (a_version > kRelicsVersion) {
            spdlog::warn("relics record v{} is newer than this build (v{}), skipping",
                         a_version, kRelicsVersion);
            return;
        }

        switch (a_version) {
        case 1: ReadRelicsV1(a_intfc); break;
        case 3: ReadRelicsV3(a_intfc); break;
        case 4: ReadRelicsV4(a_intfc); break;
        case 5: ReadRelicsV5(a_intfc); break;

        default:
            spdlog::warn("unknown relics version {}, skipping", a_version);
            break;
        }
    }
    void ReadActorsRecord(SKSE::SerializationInterface* a_intfc, std::uint32_t a_version)
    {
        if (a_version < kMinActorsVersion) {
            spdlog::warn("actors record v{} < min v{}, skipping",
                         a_version, kMinActorsVersion);
            return;
        }
        if (a_version > kActorsVersion) {
            spdlog::warn("actors record v{} is newer than this build (v{}), skipping",
                         a_version, kActorsVersion);
            return;
        }

        switch (a_version) {
        case 1: ReadActorsV1(a_intfc); break;
        case 2: ReadActorsV2(a_intfc); break;

        default:
            spdlog::warn("unknown actors version {}, skipping", a_version);
            break;
        }
    }

    BaseActor* GetOrInitializePlayer()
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
    BaseActor* GetOrCreateActiveActor(RE::ActorHandle a_actorHandle)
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

    BaseActor* GetActiveActor(RE::ActorHandle a_actorHandle)
    {
        if (auto it = activeActors.find(a_actorHandle); it != activeActors.end() && it->second && it->second->IsValid()) {
            return it->second.get();
        }
        return nullptr;
    }

    RelicManager()
    {
        spdlog::info("[NPCAI] registration system initialized");
        activeActors.reserve(64);
        activeRelics.reserve(256);

        savedActors.reserve(64);
        savedRelics.reserve(256);
    }
};
