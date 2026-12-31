#pragma once

#include "Types.h"

class BaseActor;
class Kratos;
class RelicWeapon;

class RelicManager
{
public:
#pragma region Public API
    static RelicManager* GetSingleton() {
        static RelicManager singleton;
        return &singleton;
    }
    ~RelicManager();

    using RelicIdentity = std::uint64_t;

    struct NearbyNPC
    {
        RE::ActorHandle handle;
        float distance = 0.f;
    };

    [[nodiscard]] std::optional<RelicIdentity> GetRelicIdentityFromExtraList(RE::TESBoundObject* a_object, RE::ExtraDataList* a_extraList);
    [[nodiscard]] std::optional<RelicIdentity> GetStampedRelicIdentity(RE::Actor* a_actor, RE::TESBoundObject* a_object, RE::ExtraDataList* a_extraList = nullptr);
    [[nodiscard]] std::optional<RelicIdentity> FindRegisteredRelicByForm(RE::Actor* a_actor, RE::TESBoundObject* a_object);
    [[nodiscard]] std::optional<RelicIdentity> GetRelicIdentity(RE::Actor* a_actor, RE::TESBoundObject* a_object, RE::ExtraDataList* a_extraList = nullptr);
    [[nodiscard]] std::optional<RelicIdentity> GetOrCreateEquippedRelicIdentity(RE::Actor* a_actor, const bool a_isLeft = false);
    [[nodiscard]] RelicType GetRelicType(RE::Actor* a_actor, RE::TESBoundObject* a_weapon);
    [[nodiscard]] RelicWeapon* GetActiveRelic(RelicIdentity a_identity);

    [[nodiscard]] std::vector<RelicWeapon*> GetNearbyCallableRelics(RE::Actor* a_actor, const float a_radius, const float a_projectileRadius, const bool a_projectilesOnly = false);
    [[nodiscard]] std::vector<NearbyNPC> GetNearbyNPCs(const float a_radius);
    [[nodiscard]] std::uint32_t GetNPCAbilities(const RE::ActorHandle& a_handle);
    bool SetNPCAbilities(const RE::ActorHandle& a_handle, const std::uint32_t a_abilities);
    void OnNPCConfigChanged();

    void OnRevert();
    void OnPreLoadGame();
    void OnPostLoadGame(SKSE::SerializationInterface* a_intfc = nullptr);
    void OnSaveGame(SKSE::SerializationInterface* a_intfc = nullptr);
    void OnConfigClose();
    void OnRageConfigChanged();

    std::optional<RelicIdentity> ResolveDroppedRelicIdentity(RE::TESBoundObject* a_object, RE::TESObjectREFR* a_droppedReference, RE::Actor* a_actor, const bool a_isPlayerDrop);
    RE::TESObjectREFR* FindDroppedReference(RE::Actor* a_actor, RE::TESBoundObject* a_object, const RelicIdentity a_identity, const bool a_isPlayerDrop);
    void OnDrop(RE::Actor* a_actor, const RE::TESBoundObject* a_object, RE::TESObjectREFR* a_droppedReference, const bool a_isPlayerDrop, const std::uint8_t a_attempt = 0u);
    void OnPickUp(RE::Actor* a_actor, RE::TESBoundObject* a_object, std::int32_t a_count, RE::TESObjectREFR* a_fromRefr, std::optional<RelicIdentity> a_identity = std::nullopt, RE::ExtraDataList* a_transferList = nullptr);
    void OnWorldPickup(RE::Actor* a_actor, RE::TESBoundObject* a_object, RE::TESObjectREFR* a_fromRefr = nullptr, std::uint16_t a_uniqueID = 0u);
    void OnInventoryTransfer(RE::Actor* a_fromActor, RE::Actor* a_toActor, RE::TESBoundObject* a_object, std::uint16_t a_uniqueID);
    void OnEquip(RE::Actor* a_actor, RE::TESBoundObject* a_object, RE::ExtraDataList* a_extraData);
    void OnUnequip(RE::Actor* a_actor, RE::TESBoundObject* a_object, const RE::BGSEquipSlot* a_slotToReplace, RE::ExtraDataList* a_extraList);
    void BeforeDamage(RE::Actor* a_target, RE::HitData& a_this);
    void BeforeDamage(RE::Projectile* a_this, RE::hkpAllCdPointCollector* a_AllCdPointCollector);
    void OnMenuOpenCloseEvent(const bool a_opening);
    void OnProcessEvent(const RE::BSAnimationGraphEvent* a_event);

    [[nodiscard]] Kratos* GetPlayer() const { return player; }

    void UpdatePlayer(RE::PlayerCharacter* a_player, float a_delta);
    void UpdateNPC(RE::Actor* a_this, float a_delta);
    void LateUpdateNPC(RE::Actor* a_this);
    RelicWeapon* RegisterActorWeapon(RE::Actor* a_actor, const RelicType a_type);
    [[nodiscard]] RelicWeapon* FindEquippedRelic(RE::Actor* a_actor, RE::TESObjectWEAP* a_weapon, const bool a_isLeft, RE::ExtraDataList* a_extraList = nullptr);
    void ForgetRelic(RelicWeapon* a_relic);
    RelicWeapon* RegisterInventoryWeapon(RE::Actor* a_actor, RE::TESObjectWEAP* a_weapon, const RelicType a_type);
    void ConvertPlayerCombatTargets();
    void StartCombatTargetConversion();
    void StopCombatTargetConversion();
#pragma endregion

private:
#pragma region Serialization Data
    using BaseActorPtr = std::unique_ptr<BaseActor>;
    using KratosPtr = std::unique_ptr<Kratos>;
    using RelicWeaponPtr = std::unique_ptr<RelicWeapon>;

    static constexpr std::uint32_t kRecordRelics = 'RELC';
    static constexpr std::uint32_t kRecordActors = 'ACTR';
    static constexpr std::uint32_t kRelicsVersion = 1u;
    static constexpr std::uint32_t kActorsVersion = 1u;
    static constexpr std::uint32_t kRelicsSchemaMagic = 'RLC1';
    static constexpr std::uint32_t kActorsSchemaMagic = 'ACT1';

    struct SavedRelicKey
    {
        RE::FormID baseFormID = 0u;
        std::uint16_t uniqueID = 0u;

        bool operator==(const SavedRelicKey& a_rhs) const
        {
            return baseFormID == a_rhs.baseFormID && uniqueID == a_rhs.uniqueID;
        }
    };
    struct SavedRelic
    {
        SavedRelicKey key;
        RE::FormID owner = 0u;
        RE::FormID wielder = 0u;
        RE::FormID lastWielder = 0u;
        RE::FormID currentReferenceFormID = 0u;
        RE::FormID weaponContainerFormID = 0u;
        std::uint8_t type = static_cast<std::uint8_t>(RelicType::kNone);
        bool hasLastThrownSmartWeapon = false;
        bool runtimeStateRestored = false;
    };
    struct SavedRagerState
    {
        float rageAmount = 0.f;
        float rageLimit = 600.f;
        float rageBuffAmount = 20.f;
        float rageDamageAmount = 3.f;
        std::uint8_t rageType = 0u;
        std::uint8_t lastTriggeredRageType = 0u;
        RE::FormID lastEquippedObjectR = 0u;
        RE::FormID lastEquippedObjectL = 0u;
        bool isInRage = false;
        bool gettingHittedInValor = false;
    };
    struct SavedActor
    {
        RE::FormID formID = 0u;
        std::uint32_t titles = 0u;
        std::uint32_t abilities = 0u;
        float level = 0.f;
        float meleeSkill = 0.f;
        float damageMult = 1.f;
        bool isBarehanded = false;
        bool hasRagerState = false;
        SavedRagerState rager;
        bool actorStateRestored = false;
        bool ragerStateRestored = false;
        bool linksRestored = false;
        std::vector<SavedRelicKey> knownRelicKeys;
        SavedRelicKey rightHandRelic;
        SavedRelicKey leftHandRelic;
        SavedRelicKey lastRightHandRelic;
        SavedRelicKey lastLeftHandRelic;
    };

    static constexpr RelicIdentity MakeRelicIdentity(RE::FormID a_baseFormID, std::uint16_t a_uniqueID);
    static constexpr std::uint16_t GetRelicUniqueID(const RelicWeapon& a_relic);
    static constexpr RE::FormID GetRelicBaseFormID(const RelicWeapon& a_relic);
    static SavedRelicKey MakeSavedRelicKey(const RelicWeapon& a_relic);
#pragma endregion

#pragma region Runtime State
    static constexpr float kCombatConversionInterval = 3.f;
    static constexpr float kCombatConversionDuration = 1.0e9f;
    std::uint64_t combatConversionTaskID = 0u;
    std::unordered_set<RE::ActorHandle> mayhemActors;

    Lock activeActorsMapLock;
    Lock activeRelicsMapLock;
    KratosPtr playerPtr;
    Kratos* player = nullptr;
    std::unordered_map<RE::ActorHandle, BaseActorPtr> activeActors;
    std::unordered_map<RelicIdentity, RelicWeaponPtr> activeRelics;
#pragma endregion

#pragma region Serialization
    std::vector<SavedRelic> savedRelics;
    std::vector<SavedActor> savedActors;
    bool restorePending = false;
    std::uint32_t restoreAttempts = 0u;
    std::uint64_t restoreTaskID = 0u;

    RelicWeapon* FindRuntimeRelic(const SavedRelicKey& a_key);
    bool RelinkActorsToRelics();
    bool RestoreRelics();
    bool RestoreActors();
    void RestoreSavedState();
    void ScheduleRestoreRetry();
    void RetryRestoreSavedState();
    void CancelRestoreRetry();
    static bool ResolveSavedFormID(SKSE::SerializationInterface* a_intfc, RE::FormID& a_formID);
    void ClearRuntimeState();
    void ClearSavedState();
    static bool ReadRelicKey(SKSE::SerializationInterface* a_intfc, SavedRelicKey& a_key);
    bool ReadRelicsV1(SKSE::SerializationInterface* a_intfc);
    bool ReadActorsV1(SKSE::SerializationInterface* a_intfc);
    bool WriteRelicsV1(SKSE::SerializationInterface* a_intfc);
    bool WriteActorsV1(SKSE::SerializationInterface* a_intfc);
    void ReadRelicsRecord(SKSE::SerializationInterface* a_intfc, std::uint32_t a_version);
    void ReadActorsRecord(SKSE::SerializationInterface* a_intfc, std::uint32_t a_version);
    BaseActor* GetOrInitializePlayer();
    BaseActor* GetOrCreateActiveActor(RE::ActorHandle a_actorHandle);
    BaseActor* GetActiveActor(RE::ActorHandle a_actorHandle);
    RelicManager();
#pragma endregion
};
