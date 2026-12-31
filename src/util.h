#pragma once

#define TWO_PI 6.2831853071795865f
#define ONEANDHALF_PI 4.71238898038469f
#define PI 3.1415926535897932f
#define TWOTHIRDS_PI 2.0943951023931955f
#define PI2 1.5707963267948966f
#define PI3 1.0471975511965977f
#define PI4 0.7853981633974483f
#define PI8 0.3926990816987242f
#define PI16 0.1963495408493621f
#define PI32 0.09817477042468105f

#define downVec     {0.f, 0.f, -1.f}
#define upVec       {0.f, 0.f, 1.f}
#define frontVec    {0.f, 1.f, 0.f}
#define backVec     {0.f, -1.f, 0.f}
#define rightVec    {1.f, 0.f, 0.f}
#define leftVec     {-1.f, 0.f, 0.f}

inline constexpr RE::NiPoint3 downVec3(downVec);
inline constexpr RE::NiPoint3 upVec3(upVec);
inline constexpr RE::NiPoint3 frontVec3(frontVec);
inline constexpr RE::NiPoint3 backVec3(backVec);
inline constexpr RE::NiPoint3 rightVec3(rightVec);
inline constexpr RE::NiPoint3 leftVec3(leftVec);

inline constexpr RE::NiColorA RED(1.f, 0.f, 0.f, 1.f);
inline constexpr RE::NiColorA GREEN(0.f, 1.f, 0.f, 1.f);
inline constexpr RE::NiColorA BLUE(0.f, 0.f, 1.f, 1.f);
inline constexpr RE::NiColorA ORANGE(1.f, 0.5f, 0.f, 1.f);
inline constexpr RE::NiColorA YELLOW(1.f, 1.f, 0.f, 1.f);
inline constexpr RE::NiColorA CYAN(0.f, 1.f, 1.f, 1.f);
inline constexpr RE::NiColorA MAGENTA(1.f, 0.f, 1.f, 1.f);
inline constexpr RE::NiColorA PURPLE(0.5f, 0.f, 0.5f, 1.f);
inline constexpr RE::NiColorA SILVER(0.75f, 0.75f, 0.75f, 1.f);
inline constexpr RE::NiColorA GOLD(1.f, 0.843f, 0.f, 1.f);
inline constexpr RE::NiColorA BROWN(0.6f, 0.4f, 0.2f, 1.f);
inline constexpr RE::NiColorA DARK_GREEN(0.f, 0.5f, 0.f, 1.f);
inline constexpr RE::NiColorA DARK_BLUE(0.f, 0.f, 0.5f, 1.f);
inline constexpr RE::NiColorA DARK_RED(0.5f, 0.f, 0.f, 1.f);
inline constexpr RE::NiColorA SKYBLUE(0.35f, 0.75f, 1.0f, 1.0f);
inline constexpr RE::NiColorA ICEBLUE(0.6f, 0.9f, 1.0f, 1.0f);
inline constexpr RE::NiColorA GRAY(0.5f, 0.5f, 0.5f, 1.f);
inline constexpr RE::NiColorA SEMITRANSPARENT(1.f, 1.f, 1.f, 0.5f);
inline constexpr RE::NiColorA BLACK(0.f, 0.f, 0.f, 1.f);
inline constexpr RE::NiColorA WHITE(1.f, 1.f, 1.f, 1.f);

inline constexpr float havokWorldScale = 0.0142857142857143f;
inline constexpr float kEpsilon = 1.0e-5F;

static float* g_deltaTime = (float*)RELOCATION_ID(523660, 410199).address();            //  sensitive to slow time spell
static float* g_deltaTimeRealTime = (float*)RELOCATION_ID(523661, 410200).address();    //  const
static float* g_engineTime = (float*)RELOCATION_ID(517597, 404125).address();           //  credits to https://github.com/jarari

static inline bool _skipEquipAnim, _skipLoad3D;
static inline int _load3Ddelay;

using namespace RE;

namespace GameSettingUtil
{
    constexpr float PlayerAttackDamageMultByDifficulty(const uint32_t a_difficulty) noexcept {
        switch (a_difficulty) {
        case 0u:    //  novice
            return 0.36666f;
        case 1u:    //  apprentice
            return 0.36666f;
        case 2u:    //  adept
            return 0.36666f;
        case 3u:    //  expert
            return 0.36666f;
        case 4u:    //  master
            return 0.36666f;
        case 5u:    //  legendary
            return 0.36666f;
        }   return 1.f;
    }
}

namespace FenixUtils   //credits to master fenix https://github.com/fenix31415/UselessFenixUtils
{
    static void stagger(float val, RE::Actor* victim, RE::Actor* attacker = nullptr)
    {
        if (victim) {
            float stagDir = 0.0f;
            if (attacker && victim->GetHandle() != attacker->GetHandle()) {
                auto heading = victim->GetHeadingAngle(attacker->GetPosition(), false);
                stagDir = (heading >= 0.0f) ? heading / 360.0f : (360.0f + heading) / 360.0f;
            }

            victim->SetGraphVariableFloat("staggerDirection", stagDir);
            victim->SetGraphVariableFloat("staggerMagnitude", val);
            victim->NotifyAnimationGraph("staggerStart");
        }
    }
    static void stagger(float val, RE::Actor* victim, RE::Projectile* hitProjectile = nullptr)
    {
        if (victim) {
            float stagDir = 0.0f;
            if (hitProjectile) {
                stagDir = hitProjectile->GetHeadingAngle(victim->GetPosition(), false);
            }
            stagDir = (stagDir >= 0.0f) ? stagDir / 360.0f : (360.0f + stagDir) / 360.0f;

            victim->SetGraphVariableFloat("staggerDirection", stagDir);
            victim->SetGraphVariableFloat("staggerMagnitude", val);
            victim->NotifyAnimationGraph("staggerStart");
        }
    }
}
namespace PointerUtil //yoinked po3's code
{
template <class T, class U>
inline auto adjust_pointer(U* a_ptr, std::ptrdiff_t a_adjust) noexcept
{
    auto addr = a_ptr ? reinterpret_cast<std::uintptr_t>(a_ptr) + a_adjust : 0;
    if constexpr (std::is_const_v<U> && std::is_volatile_v<U>) {
        return reinterpret_cast<std::add_cv_t<T>*>(addr);
    } else if constexpr (std::is_const_v<U>) {
        return reinterpret_cast<std::add_const_t<T>*>(addr);
    } else if constexpr (std::is_volatile_v<U>) {
        return reinterpret_cast<std::add_volatile_t<T>*>(addr);
    } else {
        return reinterpret_cast<T*>(addr);
    }
}
}
namespace AsyncUtil
{
    class GameTime
    {
    public:
        GameTime() = default;
        static float GetEngineTime() {return *g_engineTime;}
        void RegisterForUpdate(const float a_delaySeconds, const bool a_single = true) {_done = false; _single = a_single; _registerTime = GetEngineTime(); _updateTime = _registerTime + a_delaySeconds;}
        float GetUpdateTime() {return _updateTime;}
        bool IsTimeToUpdate() {if (!_done && GetEngineTime() >= _updateTime) {if (_single) _done = true; return true;} else return false;}
        void Done() {_done = true;}
    private:
        float _registerTime;
        float _updateTime;
        bool _single;
        bool _done = true;
    };

    using Lock = std::shared_mutex;
    using ReadLocker = std::shared_lock<Lock>;
    using WriteLocker = std::unique_lock<Lock>;

    class TaskManager {
    public:
        using TaskID = std::uint64_t;

        static TaskManager& GetSingleton() {
            static TaskManager singleton;
            return singleton;
        }

        inline TaskID AddDelayedTask(float a_delaySeconds, std::function<void()> a_task) {
            const auto taskID = _nextTaskID.fetch_add(1u, std::memory_order_relaxed) + 1u;
            const auto targetTime = GameTime::GetEngineTime() + a_delaySeconds;

            WriteLocker locker(_taskQueueLock);
            _taskQueue.push_back({taskID, targetTime, 0.f, targetTime, std::move(a_task)});
            return taskID;
        }
        inline TaskID AddPeriodicTask(float a_duration, float a_interval, std::function<void()> a_task) {
            if (a_duration < a_interval || a_interval <= 0.f) return 0u;

            const auto taskID = _nextTaskID.fetch_add(1u, std::memory_order_relaxed) + 1u;
            const auto startTime = GameTime::GetEngineTime();

            WriteLocker locker(_taskQueueLock);
            _taskQueue.push_back({taskID, startTime + a_interval, a_interval, startTime + a_duration, std::move(a_task)});
            return taskID;
        }
        inline bool CancelTask(TaskID a_taskID) {
            if (!a_taskID) return false;

            WriteLocker locker(_taskQueueLock);
            const auto task = std::find_if(_taskQueue.begin(), _taskQueue.end(), [a_taskID](const Task& a_task) {
                return a_task.id == a_taskID;
            });
            if (task == _taskQueue.end()) return false;

            _taskQueue.erase(task);
            return true;
        }
        inline TaskID AddPerFrameTask(float a_duration, std::function<void()> a_task) {
            return AddPeriodicTask(a_duration, *g_deltaTimeRealTime - kEpsilon, std::move(a_task));
        }

        inline void ProcessDelayedTasks() {
            const auto currentTime = GameTime::GetEngineTime();
            const auto lastTaskID = _nextTaskID.load(std::memory_order_relaxed);

            while (true) {
                std::function<void()> task;
                {
                    WriteLocker locker(_taskQueueLock);
                    const auto it = std::find_if(_taskQueue.begin(), _taskQueue.end(), [currentTime, lastTaskID](const Task& a_task) {
                        return a_task.id <= lastTaskID && currentTime >= a_task.targetTime;
                    });
                    if (it == _taskQueue.end()) break;

                    task = it->callback;
                    if (it->interval > 0.f && currentTime < it->endTime) {
                        auto nextTime = it->targetTime + it->interval;
                        if (nextTime <= currentTime)
                            nextTime = currentTime + it->interval;
                        if (nextTime <= it->endTime)
                            it->targetTime = nextTime;
                        else
                            _taskQueue.erase(it);
                    } else {
                        _taskQueue.erase(it);
                    }
                }

                try {
                    task();
                } catch (const std::exception& e) {
                    spdlog::error("Task execution failed: {}", e.what());
                }
            }
        }

        inline void ClearAllTasks() {
            WriteLocker locker(_taskQueueLock);
            _taskQueue.clear();
        }

    private:
        struct Task {
            TaskID id;
            float targetTime;
            float interval;
            float endTime;
            std::function<void()> callback;
        };

        Lock _taskQueueLock;
        std::atomic<TaskID> _nextTaskID{0u};
        std::vector<Task> _taskQueue;
    };
}
namespace ExtraDataUtil //  huge thanks to D7ry
{
    [[nodiscard]] inline static RE::InventoryEntryData* GetInventoryEntry(RE::TESObjectREFR* a_container, RE::TESBoundObject* a_object)
    {
        auto changes = (a_container && a_object) ? a_container->GetInventoryChanges() : nullptr;
        if (!changes || !changes->entryList) {
            return nullptr;
        }
        for (auto entry : *changes->entryList) {
            if (entry && entry->object == a_object) {
                return entry;
            }
        }
        return nullptr;
    }
    [[nodiscard]] inline static bool IsWornList(const RE::ExtraDataList* a_list)
    {
        return a_list && (a_list->HasType<RE::ExtraWorn>() || a_list->HasType<RE::ExtraWornLeft>());
    }
    [[nodiscard]] inline static std::optional<uint16_t> GetUniqueID(RE::TESObjectREFR* a_container, RE::TESBoundObject* a_object, std::optional<uint16_t> a_pad16 = 6969u)
    {
        if (!a_container || !a_object) return std::nullopt;

        auto eData = GetInventoryEntry(a_container, a_object);
        if (!eData || !eData->extraLists || eData->extraLists->empty()) return std::nullopt;

        for (auto xList : *eData->extraLists) {
            if (auto xUniqueID = xList ? xList->GetByType<RE::ExtraUniqueID>() : nullptr) {
                if (xUniqueID->uniqueID != 0 && (!a_pad16 || xUniqueID->pad16 == *a_pad16))
                    return xUniqueID->uniqueID;
            }
        }
        return std::nullopt;
    }
    //  Reads the persistent unique ID from a single extra data list.
    [[nodiscard]] inline static std::optional<uint16_t> GetUniqueIDFromExtraList(RE::ExtraDataList* a_xList, std::optional<uint16_t> a_pad16 = 6969u)
    {
        if (!a_xList) return std::nullopt;
        if (auto xUniqueID = a_xList->GetByType<RE::ExtraUniqueID>(); xUniqueID && xUniqueID->uniqueID != 0 && (!a_pad16 || xUniqueID->pad16 == *a_pad16))
            return xUniqueID->uniqueID;
        return std::nullopt;
    }
    [[nodiscard]] inline static bool IsRelicStamp(const RE::ExtraUniqueID* a_uniqueID, const RE::FormID a_baseFormID)
    {
        return a_uniqueID && a_uniqueID->pad16 == 6969u && a_uniqueID->baseID == a_baseFormID;
    }
    [[nodiscard]] inline static bool HasRelicIdentity(RE::ExtraDataList* a_xList, const RE::FormID a_baseFormID, const std::uint16_t a_uniqueID)
    {
        const auto xUniqueID = a_xList ? a_xList->GetByType<RE::ExtraUniqueID>() : nullptr;
        return xUniqueID && xUniqueID->baseID == a_baseFormID && xUniqueID->uniqueID == a_uniqueID;
    }
    [[nodiscard]] inline static RE::ExtraDataList* FindExactRelicExtraList(RE::TESObjectREFR* a_container, RE::TESBoundObject* a_object, const std::uint16_t a_uniqueID)
    {
        if (!a_container || !a_object || a_uniqueID == 0u)
            return nullptr;
        auto entry = GetInventoryEntry(a_container, a_object);
        if (!entry || !entry->extraLists)
            return nullptr;
        RE::ExtraDataList* result = nullptr;
        for (auto* xList : *entry->extraLists) {
            if (!HasRelicIdentity(xList, a_object->formID, a_uniqueID))
                continue;
            if (result)
                return nullptr;
            result = xList;
        }
        return result;
    }
    [[nodiscard]] inline static bool SetRelicIdentity(RE::ExtraDataList* a_xList, const RE::FormID a_baseFormID, const std::uint16_t a_uniqueID)
    {
        if (!a_xList || a_baseFormID == 0 || a_uniqueID == 0)
            return false;

        auto xUniqueID = a_xList->GetByType<RE::ExtraUniqueID>();
        if (!xUniqueID) {
            xUniqueID = RE::BSExtraData::Create<RE::ExtraUniqueID>();
            if (!xUniqueID)
                return false;
            a_xList->Add(xUniqueID);
        }

        xUniqueID->baseID = a_baseFormID;
        xUniqueID->uniqueID = a_uniqueID;
        xUniqueID->pad16 = 6969u;
        return true;
    }
    inline static void ReleaseRelicIdentity(RE::TESObjectREFR* a_container, RE::TESBoundObject* a_object, const std::uint16_t a_uniqueID)
    {
        if (!a_container || !a_object || a_uniqueID == 0u)
            return;
        auto changes = a_container->GetInventoryChanges();
        auto entry = GetInventoryEntry(a_container, a_object);
        if (!changes || !entry || !entry->extraLists)
            return;
        for (auto* xList : *entry->extraLists) {
            auto xUniqueID = xList ? xList->GetByType<RE::ExtraUniqueID>() : nullptr;
            if (IsRelicStamp(xUniqueID, a_object->formID) && xUniqueID->uniqueID == a_uniqueID) {
                xUniqueID->uniqueID = changes->GetNextUniqueID();
                xUniqueID->baseID = a_container->formID;
                xUniqueID->pad16 = 0u;
            }
        }
    }
    //  Returns the inventory entry's extra list that carries the persistent unique ID.
    //  The identity list is not necessarily the front one (the worn list can come first),
    //  so all lists are searched before falling back to the first non-worn list.
    [[nodiscard]] inline static RE::ExtraDataList* FindExtraListWithUniqueID(RE::TESObjectREFR* a_container, RE::TESBoundObject* a_object)
    {
        auto entry = GetInventoryEntry(a_container, a_object);
        if (!entry || !entry->extraLists) return nullptr;

        RE::ExtraDataList* fallback = nullptr;

        for (auto* xList : *entry->extraLists) {
            if (!xList) continue;
            if (GetUniqueIDFromExtraList(xList)) {
                return xList;
            }
            if (!fallback && !IsWornList(xList)) {
                fallback = xList;
            }
        }
        return fallback;
    }
    [[nodiscard]] inline static RE::ExtraDataList* FindTransferExtraList(RE::TESObjectREFR* a_container, RE::TESBoundObject* a_object, const std::uint16_t a_preferredUniqueID)
    {
        if (!a_container || !a_object || a_preferredUniqueID == 0u)
            return nullptr;
        auto entry = GetInventoryEntry(a_container, a_object);
        if (!entry || !entry->extraLists) return nullptr;

        RE::ExtraDataList* identityList = nullptr;
        RE::ExtraDataList* plainList = nullptr;
        std::uint32_t identityCount = 0u;
        std::uint32_t plainCount = 0u;
        bool hasWornList = false;
        bool hasOtherUniqueID = false;

        for (auto* xList : *entry->extraLists) {
            if (!xList) continue;
            const bool isWorn = IsWornList(xList);
            hasWornList = hasWornList || isWorn;
            const auto xUID = xList->GetByType<RE::ExtraUniqueID>();
            if (HasRelicIdentity(xList, a_object->formID, a_preferredUniqueID)) {
                identityList = xList;
                ++identityCount;
            } else if (xUID) {
                hasOtherUniqueID = true;
            } else if (!isWorn) {
                plainList = xList;
                ++plainCount;
            }
        }
        if (identityCount > 1u)
            return nullptr;
        if (identityCount == 1u)
            return identityList;
        return hasWornList || hasOtherUniqueID || plainCount != 1u ? nullptr : plainList;
    }
    using InventoryExtraListSnapshot = std::vector<RE::ExtraDataList*>;

    [[nodiscard]] inline static InventoryExtraListSnapshot GetInventoryExtraListSnapshot(RE::TESObjectREFR* a_container, RE::TESBoundObject* a_object)
    {
        InventoryExtraListSnapshot snapshot;
        auto entry = GetInventoryEntry(a_container, a_object);
        if (entry && entry->extraLists) {
            snapshot.reserve(entry->extraLists->size());
            for (auto* xList : *entry->extraLists)
                if (xList)
                    snapshot.emplace_back(xList);
        }
        return snapshot;
    }

    [[nodiscard]] inline static RE::ExtraDataList* FindTransferredExtraList(RE::TESObjectREFR* a_container, RE::TESBoundObject* a_object, RE::ExtraDataList* a_sourceList, const InventoryExtraListSnapshot& a_previousLists, const std::uint16_t a_uniqueID)
    {
        if (!a_container || !a_object || a_uniqueID == 0u)
            return nullptr;
        auto entry = GetInventoryEntry(a_container, a_object);
        if (!entry || !entry->extraLists)
            return nullptr;

        if (a_sourceList && std::find(entry->extraLists->begin(), entry->extraLists->end(), a_sourceList) != entry->extraLists->end())
            return SetRelicIdentity(a_sourceList, a_object->formID, a_uniqueID) ? a_sourceList : nullptr;

        RE::ExtraDataList* exactList = nullptr;
        RE::ExtraDataList* uidList = nullptr;
        RE::ExtraDataList* newList = nullptr;
        std::uint32_t exactCount = 0u;
        std::uint32_t uidCount = 0u;
        std::uint32_t newListCount = 0u;
        for (auto* xList : *entry->extraLists) {
            if (!xList || std::find(a_previousLists.begin(), a_previousLists.end(), xList) != a_previousLists.end() || IsWornList(xList))
                continue;
            if (HasRelicIdentity(xList, a_object->formID, a_uniqueID)) {
                exactList = xList;
                ++exactCount;
                continue;
            }
            const auto xUID = xList->GetByType<RE::ExtraUniqueID>();
            if (IsRelicStamp(xUID, a_object->formID))
                continue;
            if (xUID && xUID->uniqueID == a_uniqueID) {
                uidList = xList;
                ++uidCount;
            } else {
                newList = xList;
                ++newListCount;
            }
        }
        if (exactCount == 1u)
            return exactList;
        if (exactCount > 1u || uidCount > 1u)
            return nullptr;
        if (uidCount == 1u)
            return SetRelicIdentity(uidList, a_object->formID, a_uniqueID) ? uidList : nullptr;
        if (newListCount != 1u)
            return nullptr;
        return SetRelicIdentity(newList, a_object->formID, a_uniqueID) ? newList : nullptr;
    }

    inline static void StripWornData(RE::ExtraDataList* a_xList)
    {
        if (!a_xList) return;
        if (a_xList->HasType<RE::ExtraWorn>())
            a_xList->RemoveByType(RE::ExtraDataType::kWorn);
        if (a_xList->HasType<RE::ExtraWornLeft>())
            a_xList->RemoveByType(RE::ExtraDataType::kWornLeft);
    }
    static bool DeleteAnExtraArrow(RE::TESObjectREFR* a_victim, RE::BSFixedString& a_arrow3Dname)
    {
        bool result = false;
        if (a_victim) {
            if (auto* xList = &a_victim->extraList; xList) 
                if (auto xArrows = xList->GetByType<RE::ExtraAttachedArrows3D>(); xArrows)
                    if (!xArrows->data.empty())
                        for (auto& extraArrow : xArrows->data) {
                            if (extraArrow.arrow3D.get() && extraArrow.arrow3D.get()->name == a_arrow3Dname) {
                                extraArrow.timeStamp = 0; 
                                extraArrow.arrow3D.reset();
                                result = true; 
                            }
                        }
        } return result;
    }
    static bool DeleteAnExtraArrow(RE::TESObjectREFR* a_victim, RE::NiAVObject* a_arrow3D)
    {
        bool result = false;
        if (a_victim) {
            if (auto* xList = &a_victim->extraList; xList) 
                if (auto xArrows = xList->GetByType<RE::ExtraAttachedArrows3D>(); xArrows)
                    if (!xArrows->data.empty())
                        for (auto& extraArrow : xArrows->data) {
                            if (extraArrow.arrow3D.get() && extraArrow.arrow3D.get() == a_arrow3D) {
                                extraArrow.timeStamp = 0; 
                                extraArrow.arrow3D.reset();
                                result = true; 
                            }
                        }
        } return result;
    }

#define IMPORTANT_EXTRA_DATA_TYPES_FOR_WEAPONS(X) \
    X(RE::ExtraSoul,             ExtraDataType::kSoul)      \
    X(RE::ExtraCount,            ExtraDataType::kCount)      \
    X(RE::ExtraHealth,           ExtraDataType::kHealth)      \
    X(RE::ExtraCharge,           ExtraDataType::kCharge)       \
    X(RE::ExtraPoison,           ExtraDataType::kPoison)        \
    X(RE::ExtraHotkey,           ExtraDataType::kHotkey)         \
    X(RE::ExtraUniqueID,         ExtraDataType::kUniqueID)        \
    X(RE::ExtraOwnership,        ExtraDataType::kOwnership)        \
    X(RE::ExtraEnchantment,      ExtraDataType::kEnchantment)       \
    X(RE::ExtraTextDisplayData,  ExtraDataType::kTextDisplayData)

    [[nodiscard]] inline std::size_t GetExtraDataListRuntimeSize()
    {
    #if defined(EXCLUSIVE_SKYRIM_SE) || defined(EXCLUSIVE_SKYRIM_VR)
        return 0x18;
    #elif defined(EXCLUSIVE_SKYRIM_AE)
        // AE 1.6.629+ promoted BaseExtraList to virtual → 0x20
        return 0x20;
    #else // cross-runtime (CommonLibSSE-NG)
        if (REL::Module::IsAE()) {
            return REL::Module::get().version() >= SKSE::RUNTIME_SSE_1_6_629 ? 0x20 : 0x18;
        }
        return 0x18; // SE / VR
    #endif
    }
    inline void FreeExtraDataList(RE::ExtraDataList* a_list)
    {
        if (!a_list) return;

        a_list->~ExtraDataList(); 
        RE::MemoryManager::GetSingleton()->Deallocate(a_list, false);
    }
    [[nodiscard]] inline RE::ExtraDataList* InitExtraDataList(RE::ExtraDataList* a_list)
    {
        using func_t = RE::ExtraDataList* (*)(RE::ExtraDataList*);
        REL::Relocation<func_t> func{ RELOCATION_ID(11437, 11583) };
        return func(a_list);
    }
    [[nodiscard]] inline RE::ExtraDataList* CreateExtraDataList()
    {
        auto memoryManager = RE::MemoryManager::GetSingleton();
        auto newList = static_cast<RE::ExtraDataList*>(memoryManager->Allocate(GetExtraDataListRuntimeSize(), 0, false));
        if (newList) {
            std::memset(newList, 0, GetExtraDataListRuntimeSize());
            (void)InitExtraDataList(newList);
        }
        return newList;
    }
    inline static bool EnsureInventoryIdentity(RE::TESObjectREFR* a_container, RE::TESBoundObject* a_object, const std::uint16_t a_uniqueID)
    {
        if (!a_container || !a_object || a_object->formID == 0x0 || a_uniqueID == 0u)
            return false;

        auto entry = GetInventoryEntry(a_container, a_object);
        if (!entry)
            return false;

        RE::ExtraDataList* identityList = nullptr;
        RE::ExtraDataList* onlyList = nullptr;
        std::uint32_t listCount = 0u;
        std::uint32_t identityCount = 0u;
        bool hasWornList = false;
        bool hasConflictingMarkedIdentity = false;

        if (entry->extraLists) {
            for (auto* xList : *entry->extraLists) {
                if (!xList)
                    continue;
                onlyList = xList;
                ++listCount;
                hasWornList = hasWornList || IsWornList(xList);
                if (auto xUID = xList->GetByType<RE::ExtraUniqueID>()) {
                    if (HasRelicIdentity(xList, a_object->formID, a_uniqueID)) {
                        identityList = xList;
                        ++identityCount;
                    } else if (IsRelicStamp(xUID, a_object->formID)) {
                        hasConflictingMarkedIdentity = true;
                    }
                }
            }
        }

        if (identityCount > 1u)
            return false;
        if (identityCount == 1u)
            return SetRelicIdentity(identityList, a_object->formID, a_uniqueID);
        if (entry->countDelta != 1 || hasWornList || hasConflictingMarkedIdentity)
            return false;
        if (listCount == 1u)
            return SetRelicIdentity(onlyList, a_object->formID, a_uniqueID);
        if (listCount != 0u)
            return false;

        auto identityListNew = CreateExtraDataList();
        if (!identityListNew || !SetRelicIdentity(identityListNew, a_object->formID, a_uniqueID)) {
            FreeExtraDataList(identityListNew);
            return false;
        }
        entry->AddExtraList(identityListNew);
        return true;
    }
    inline static bool EnsureTransferInventoryIdentity(RE::TESObjectREFR* a_container, RE::TESBoundObject* a_object, const std::uint16_t a_uniqueID)
    {
        return EnsureInventoryIdentity(a_container, a_object, a_uniqueID);
    }

/*
    inline RE::ExtraDataList* DeepCopyExtraDataList(const RE::ExtraDataList* a_xListToCopy)
    {
        if (!a_xListToCopy || a_xListToCopy->GetCount() < 1) {
            return nullptr;
        }

        auto* newList = CreateExtraDataList();
        if (!newList) {
            return nullptr;
        }

        for (const auto& xData : *a_xListToCopy) {
            auto type = xData.GetType();

            #define COPY_IF_MATCH(TypeClass, EnumValue)                        \
                if (type == RE::EnumValue) {                                    \
                    auto* xDataSpecific = static_cast<const TypeClass*>(&xData); \
                    auto* newXData = RE::BSExtraData::Create<TypeClass>();        \
                    if (xDataSpecific && newXData) { \
                        *newXData = *xDataSpecific;   \
                        newXData->next = nullptr;      \
                        newList->Add(newXData);         \
                    }        \
                    continue; \
                }

            IMPORTANT_EXTRA_DATA_TYPES_FOR_WEAPONS(COPY_IF_MATCH)

            #undef COPY_IF_MATCH
        }

        return newList;
    }
*/
    [[nodiscard]] inline RE::ExtraDataList* DeepCopyExtraDataList(const RE::ExtraDataList* a_xListToCopy)
    {
        if (!a_xListToCopy || a_xListToCopy->GetCount() < 1) {
            return nullptr;
        }

        auto* newList = CreateExtraDataList();
        if (!newList) {
            return nullptr;
        }

        int i = 0;
        for (const auto& xData : *a_xListToCopy) {
            auto* current = std::addressof(xData);
            auto* next = current->next;

            spdlog::debug(
                "[{}] current={:p}, next={:p}, type={}",
                i++,
                static_cast<const void*>(current),
                static_cast<void*>(next),
                static_cast<int>(current->GetType())
            );
            switch (xData.GetType()) {

            case RE::ExtraDataType::kSoul: {
                auto* src = static_cast<const RE::ExtraSoul*>(&xData);
                auto* copy = RE::BSExtraData::Create<RE::ExtraSoul>();
                copy->soul = src->soul;
                newList->Add(copy);
                break;
            }

            case RE::ExtraDataType::kCount: {
                auto* src = static_cast<const RE::ExtraCount*>(&xData);
                auto* copy = RE::BSExtraData::Create<RE::ExtraCount>();
                copy->count = src->count;
                newList->Add(copy);
                break;
            }

            case RE::ExtraDataType::kHealth: {
                auto* src = static_cast<const RE::ExtraHealth*>(&xData);
                auto* copy = RE::BSExtraData::Create<RE::ExtraHealth>();
                copy->health = src->health;
                newList->Add(copy);
                break;
            }

            case RE::ExtraDataType::kHotkey: {
                auto* src = static_cast<const RE::ExtraHotkey*>(&xData);
                auto* copy = RE::BSExtraData::Create<RE::ExtraHotkey>();
                copy->hotkey = src->hotkey;
                newList->Add(copy);
                break;
            }

            case RE::ExtraDataType::kPoison: {
                auto* src = static_cast<const RE::ExtraPoison*>(&xData);
                auto* copy = RE::BSExtraData::Create<RE::ExtraPoison>();
                copy->poison = src->poison;
                copy->count = src->count;
                newList->Add(copy);
                break;
            }

            case RE::ExtraDataType::kCharge: {
                auto* src = static_cast<const RE::ExtraCharge*>(&xData);
                auto* copy = RE::BSExtraData::Create<RE::ExtraCharge>();
                copy->charge = src->charge;
                newList->Add(copy);
                break;
            }

            case RE::ExtraDataType::kUniqueID: {
                auto* src = static_cast<const RE::ExtraUniqueID*>(&xData);
                auto* copy = RE::BSExtraData::Create<RE::ExtraUniqueID>();
                copy->pad16 = src->pad16;
                copy->uniqueID = src->uniqueID;
                newList->Add(copy);
                break;
            }

            case RE::ExtraDataType::kOwnership: {
                auto* src = static_cast<const RE::ExtraOwnership*>(&xData);
                auto* copy = RE::BSExtraData::Create<RE::ExtraOwnership>();
                copy->owner = src->owner;
                newList->Add(copy);
                break;
            }

            case RE::ExtraDataType::kEnchantment: {
                auto* src = static_cast<const RE::ExtraEnchantment*>(&xData);
                auto* copy = RE::BSExtraData::Create<RE::ExtraEnchantment>();
                copy->enchantment = src->enchantment;
                copy->charge = src->charge;
                copy->removeOnUnequip = src->removeOnUnequip;
                newList->Add(copy);
                break;
            }

            case RE::ExtraDataType::kTextDisplayData: {
                auto* src = static_cast<const RE::ExtraTextDisplayData*>(&xData);
                auto* copy = RE::BSExtraData::Create<RE::ExtraTextDisplayData>();
                copy->displayName = src->displayName;
                copy->customNameLength = src->customNameLength;
                newList->Add(copy);
                break;
            }

            default:
                break;
            }
        }

        return newList;
    }
    [[nodiscard]] inline static RE::ExtraDataList* GetReferenceExtraList(RE::TESObjectREFR* a_refr)
    {
        return a_refr ? &a_refr->extraList : nullptr;
    }
    [[nodiscard]] inline static RE::ExtraDataList* FindBaseExtraList(RE::Actor* a_actor, RE::TESBoundObject* a_object, const bool a_initiateIfNotExists = false)
    {
        auto entry = GetInventoryEntry(a_actor, a_object);
        if (!entry) return nullptr;
        RE::ExtraDataList* baseList = nullptr;
        std::uint32_t baseCount = 0u;
        bool hasWornList = false;
        if (entry->extraLists) {
            for (auto* xList : *entry->extraLists) {
                if (!xList)
                    continue;
                if (IsWornList(xList)) {
                    hasWornList = true;
                    continue;
                }
                baseList = xList;
                ++baseCount;
            }
        }
        if (!hasWornList && baseCount == 1u)
            return baseList;
        if (a_initiateIfNotExists && baseCount == 0u && entry->countDelta == 1 && (!entry->extraLists || entry->extraLists->empty())) {
            auto fresh = CreateExtraDataList();
            if (fresh)
                entry->AddExtraList(fresh);
            return fresh;
        }
        return nullptr;
    }
    [[nodiscard]] inline static RE::ExtraDataList* FindWornExtraList(RE::Actor* a_actor, RE::TESBoundObject* a_object, const bool a_isLeft)
    {
        auto entry = GetInventoryEntry(a_actor, a_object);
        if (!entry || !entry->extraLists) return nullptr;
        for (auto* xList : *entry->extraLists) {
            if (xList && (a_isLeft ? xList->HasType<RE::ExtraWornLeft>() : xList->HasType<RE::ExtraWorn>())) {
                return xList;
            }
        }
        return nullptr;
    }
    inline static bool StampWornIdentity(RE::Actor* a_actor, RE::TESBoundObject* a_object, const std::uint16_t a_uniqueID)
    {
        if (!a_actor || !a_object || a_uniqueID == 0u) return false;
        auto wornList = FindWornExtraList(a_actor, a_object, false);
        if (!wornList) return false;
        if (auto xUID = wornList->GetByType<RE::ExtraUniqueID>(); IsRelicStamp(xUID, a_object->formID))
            return xUID->uniqueID == a_uniqueID;
        return SetRelicIdentity(wornList, a_object->formID, a_uniqueID);
    }
    inline void TransferExtraDataList(RE::ExtraDataList* a_source, RE::ExtraDataList* a_destination)
    {
        if (!a_source || !a_destination || a_source == a_destination) return;

        for (auto it = a_source->begin(); it != a_source->end();) {
            auto* xData = std::addressof(*it);
            const auto type = xData->GetType();
            ++it;
            if (!a_source->Remove(type, xData)) continue;
            xData->next = nullptr;
            a_destination->Add(xData);
        }
    }
    inline void CopyWeaponEffectsToProjectile(RE::Actor* a_actor, RE::TESBoundObject* a_object, RE::Projectile* a_projectile)
    {
        auto entry = GetInventoryEntry(a_actor, a_object);
        auto destination = GetReferenceExtraList(a_projectile);
        if (!entry || !entry->extraLists || !destination)
            return;

        auto identityList = FindExtraListWithUniqueID(a_actor, a_object);
        bool copiedEnchantment = false;
        bool copiedCharge = false;
        bool copiedPoison = false;

        auto copyEffects = [&](RE::ExtraDataList* a_source) {
            if (!a_source)
                return;

            if (!copiedEnchantment) {
                if (auto source = a_source->GetByType<RE::ExtraEnchantment>()) {
                    auto target = destination->GetByType<RE::ExtraEnchantment>();
                    if (!target) {
                        target = RE::BSExtraData::Create<RE::ExtraEnchantment>();
                        if (target)
                            destination->Add(target);
                    }
                    if (target) {
                        target->enchantment = source->enchantment;
                        target->charge = source->charge;
                        target->removeOnUnequip = source->removeOnUnequip;
                        copiedEnchantment = true;
                    }
                }
            }
            if (!copiedCharge) {
                if (auto source = a_source->GetByType<RE::ExtraCharge>()) {
                    auto target = destination->GetByType<RE::ExtraCharge>();
                    if (!target) {
                        target = RE::BSExtraData::Create<RE::ExtraCharge>();
                        if (target)
                            destination->Add(target);
                    }
                    if (target) {
                        target->charge = source->charge;
                        copiedCharge = true;
                    }
                }
            }
            if (!copiedPoison) {
                if (auto source = a_source->GetByType<RE::ExtraPoison>()) {
                    auto target = destination->GetByType<RE::ExtraPoison>();
                    if (!target) {
                        target = RE::BSExtraData::Create<RE::ExtraPoison>();
                        if (target)
                            destination->Add(target);
                    }
                    if (target) {
                        target->poison = source->poison;
                        target->count = source->count;
                        copiedPoison = true;
                    }
                }
            }
        };

        copyEffects(identityList);
        for (auto* xList : *entry->extraLists) {
            if (xList != identityList && (!copiedEnchantment || !copiedCharge || !copiedPoison))
                copyEffects(xList);
        }

        float equippedCharge = 0.f;
        if (a_actor->GetEquippedObject(false) == a_object) {
            if (auto values = a_actor->AsActorValueOwner())
                equippedCharge = values->GetActorValue(RE::ActorValue::kRightItemCharge);
        }
        if (equippedCharge > 0.f) {
            auto target = destination->GetByType<RE::ExtraCharge>();
            if (!target) {
                target = RE::BSExtraData::Create<RE::ExtraCharge>();
                if (target)
                    destination->Add(target);
            }
            if (target)
                target->charge = std::max(target->charge, equippedCharge);
        }
    }

}
namespace SystemUtil
{
    struct File 
    {
        static std::vector<std::string> GetConfigs(std::string_view a_folder, std::string_view a_suffix, std::string_view a_extension = ".ini"sv)
        {
            std::vector<std::string> configs{};

            for (const auto iterator = std::filesystem::directory_iterator(a_folder); const auto& entry : iterator) {
                if (entry.exists()) {
                    if (const auto& path = entry.path(); !path.empty() && path.extension() == a_extension) {
                        if (const auto& fileName = entry.path().string(); fileName.rfind(a_suffix) != std::string::npos) {
                            configs.push_back(fileName);
                        }
                    }
                }
            }

            std::ranges::sort(configs);

            return configs;
        }
    };
}

namespace KeyUtil 
{

    enum class MACRO_LIMITS {
        kMaxMacros = 282
    };

    enum class KBM_OFFSETS {
        // first 256 for keyboard, then 8 mouse buttons, then mouse wheel up, wheel down, then 16 gamepad buttons
        kMacro_KeyboardOffset = 0,      // not actually used, just for self-documentation
        kMacro_NumKeyboardKeys = 256,

        kMacro_MouseButtonOffset = kMacro_NumKeyboardKeys,  // 256
        kMacro_NumMouseButtons = 8,

        kMacro_MouseWheelOffset = kMacro_MouseButtonOffset + kMacro_NumMouseButtons,    // 264
        kMacro_MouseWheelDirections = 2,

        kMacro_GamepadOffset = kMacro_MouseWheelOffset + kMacro_MouseWheelDirections,   // 266
        kMacro_NumGamepadButtons = 16,

            // 282
    };

    enum class GAMEPAD_OFFSETS {
        kGamepadButtonOffset_DPAD_UP = static_cast<int>(KBM_OFFSETS::kMacro_GamepadOffset), // 266
        kGamepadButtonOffset_DPAD_DOWN,
        kGamepadButtonOffset_DPAD_LEFT,
        kGamepadButtonOffset_DPAD_RIGHT,
        kGamepadButtonOffset_START,
        kGamepadButtonOffset_BACK,
        kGamepadButtonOffset_LEFT_THUMB,
        kGamepadButtonOffset_RIGHT_THUMB,
        kGamepadButtonOffset_LEFT_SHOULDER,
        kGamepadButtonOffset_RIGHT_SHOULDER,
        kGamepadButtonOffset_A,
        kGamepadButtonOffset_B,
        kGamepadButtonOffset_X,
        kGamepadButtonOffset_Y,
        kGamepadButtonOffset_LT,
        kGamepadButtonOffset_RT // 281
    };


    struct Interpreter
    {
        public: 
        static uint32_t GamepadMaskToKeycode(uint32_t keyMask) {
    switch (keyMask) {
        case 0x001:     return static_cast<int>(GAMEPAD_OFFSETS::kGamepadButtonOffset_DPAD_UP);
        case 0x002:     return static_cast<int>(GAMEPAD_OFFSETS::kGamepadButtonOffset_DPAD_DOWN);
        case 0x004:     return static_cast<int>(GAMEPAD_OFFSETS::kGamepadButtonOffset_DPAD_LEFT);
        case 0x008:     return static_cast<int>(GAMEPAD_OFFSETS::kGamepadButtonOffset_DPAD_RIGHT);
        case 0x0010:    return static_cast<int>(GAMEPAD_OFFSETS::kGamepadButtonOffset_START);
        case 0x0020:    return static_cast<int>(GAMEPAD_OFFSETS::kGamepadButtonOffset_BACK);
        case 0x0040:    return static_cast<int>(GAMEPAD_OFFSETS::kGamepadButtonOffset_LEFT_THUMB);
        case 0x0080:    return static_cast<int>(GAMEPAD_OFFSETS::kGamepadButtonOffset_RIGHT_THUMB);
        case 0x0100:    return static_cast<int>(GAMEPAD_OFFSETS::kGamepadButtonOffset_LEFT_SHOULDER);
        case 0x0200:    return static_cast<int>(GAMEPAD_OFFSETS::kGamepadButtonOffset_RIGHT_SHOULDER);
        case 0x1000:    return static_cast<int>(GAMEPAD_OFFSETS::kGamepadButtonOffset_A);
        case 0x2000:    return static_cast<int>(GAMEPAD_OFFSETS::kGamepadButtonOffset_B);
        case 0x4000:    return static_cast<int>(GAMEPAD_OFFSETS::kGamepadButtonOffset_X);
        case 0x8000:    return static_cast<int>(GAMEPAD_OFFSETS::kGamepadButtonOffset_Y);
        case 0x9:       return static_cast<int>(GAMEPAD_OFFSETS::kGamepadButtonOffset_LT);
        case 0xA:       return static_cast<int>(GAMEPAD_OFFSETS::kGamepadButtonOffset_RT);
        default:        return 282; // Invalid
    }
}

    };

}

namespace Util
{
    struct String
    {
    //    static std::vector<std::string> Split(const std::string& a_str, std::string_view a_delimiter)
    //    {
    //        auto range = a_str | std::ranges::views::split(a_delimiter) | std::ranges::views::transform([](auto&& r) { return std::string_view(r); });
    //        return { range.begin(), range.end() };
    //    }



        static bool iContains(std::string_view a_str1, std::string_view a_str2)
        {
            if (a_str2.length() > a_str1.length()) {
                return false;
            }

            const auto subrange = std::ranges::search(a_str1, a_str2, [](unsigned char ch1, unsigned char ch2) {
                return std::toupper(ch1) == std::toupper(ch2);
            });

            return !subrange.empty();
        }

        static bool iEquals(std::string_view a_str1, std::string_view a_str2)
        {
            return std::ranges::equal(a_str1, a_str2, [](unsigned char ch1, unsigned char ch2) {
                return std::toupper(ch1) == std::toupper(ch2);
            });
        }

        // https://stackoverflow.com/a/35452044
        static std::string Join(const std::vector<std::string>& a_vec, std::string_view a_delimiter)
        {
            return std::accumulate(a_vec.begin(), a_vec.end(), std::string{},
                [a_delimiter](const auto& str1, const auto& str2) {
                    return str1.empty() ? str2 : str1 + a_delimiter.data() + str2;
                });
        }

        static std::vector<float> ToFloatVector(const std::vector<std::string> stringVector)
        {
            std::vector<float> floatNumbers; 
            for(auto str : stringVector)
            {
                float num = atof(str.c_str());
                floatNumbers.push_back(num);
            }
            return floatNumbers;
        }
        static std::string ToLower(std::string_view a_str)
        {
            std::string result(a_str);
            std::ranges::transform(result, result.begin(), [](unsigned char ch) { return static_cast<unsigned char>(std::tolower(ch)); });
            return result;
        }

        static std::string ToUpper(std::string_view a_str)
        {
            std::string result(a_str);
            std::ranges::transform(result, result.begin(), [](unsigned char ch) { return static_cast<unsigned char>(std::toupper(ch)); });
            return result;
        }
    };
    
    constexpr uint32_t hash(const char* data, size_t const size) noexcept
    {
        uint32_t hash = 5381;

        for (const char* c = data; c < data + size; ++c) {
            hash = ((hash << 5) + hash) + (unsigned char)*c;
        }

        return hash;
    }

    constexpr uint32_t operator""_h(const char* str, size_t size) noexcept
    {
        return hash(str, size);
    }

}

namespace MathUtil
{
    namespace Angle 
    {
        [[nodiscard]] constexpr static float DegreeToRadian(const float a_angle)
        {
            return a_angle * 0.017453292f;
        }

        [[nodiscard]] constexpr static float RadianToDegree(const float a_radian)
        {
            return a_radian * 57.295779513f;
        }

        [[nodiscard]] static NiPoint3 ToRadianVector(const float x, const float y, const float z) noexcept
        {
            RE::NiPoint3 rotationVector{ 0.f, 0.f, 0.f };

            rotationVector.x = DegreeToRadian(x); 
            rotationVector.y = DegreeToRadian(y); 
            rotationVector.z = DegreeToRadian(z); 
            return rotationVector; 
        }

        [[nodiscard]] static float NormalAbsoluteAngle(float a_angle) noexcept
        {
            while (a_angle < 0)
                a_angle += TWO_PI;
            while (a_angle > TWO_PI)
                a_angle -= TWO_PI;
            return a_angle;
        }

        [[nodiscard]] static float NormalRelativeAngle(float a_angle) noexcept
        {
            while (a_angle > PI)
                a_angle -= TWO_PI;
            while (a_angle < -PI)
                a_angle += TWO_PI;
            return a_angle;
        }

        [[nodiscard]] static float NormalizeSignedAngle(float a_angle) noexcept
        {
            while (a_angle < -PI)
                a_angle += TWO_PI;
            while (a_angle > PI)
                a_angle -= TWO_PI;
            return a_angle;
        }
    }; 

    namespace Algebra
    {
        [[nodiscard]] inline static RE::NiTransform hkTransformToNiTransform(const RE::hkTransform& a_hkTransform) noexcept
        {
            RE::NiTransform result{};

            result.rotate.entry[0][0] = a_hkTransform.rotation.col0.quad.m128_f32[0];
            result.rotate.entry[1][0] = a_hkTransform.rotation.col0.quad.m128_f32[1];
            result.rotate.entry[2][0] = a_hkTransform.rotation.col0.quad.m128_f32[2];

            result.rotate.entry[0][1] = a_hkTransform.rotation.col1.quad.m128_f32[0];
            result.rotate.entry[1][1] = a_hkTransform.rotation.col1.quad.m128_f32[1];
            result.rotate.entry[2][1] = a_hkTransform.rotation.col1.quad.m128_f32[2];

            result.rotate.entry[0][2] = a_hkTransform.rotation.col2.quad.m128_f32[0];
            result.rotate.entry[1][2] = a_hkTransform.rotation.col2.quad.m128_f32[1];
            result.rotate.entry[2][2] = a_hkTransform.rotation.col2.quad.m128_f32[2];

            result.translate.x = a_hkTransform.translation.quad.m128_f32[0];
            result.translate.y = a_hkTransform.translation.quad.m128_f32[1];
            result.translate.z = a_hkTransform.translation.quad.m128_f32[2];

            result.scale = 1.0f;

            return result;
        }
        [[nodiscard]] inline static RE::NiPoint3 MatrixToVector3(const RE::hkVector4& a_matrix)
        {
            return RE::NiPoint3(
                    a_matrix.quad.m128_f32[0],
                    a_matrix.quad.m128_f32[1],
                    a_matrix.quad.m128_f32[2]
                );
        }
        template<typename Vec>
        [[nodiscard]] inline Vec BlendVectors(const Vec& a, const Vec& b, float a_ratio, bool a_normalize = false)
        {
            a_ratio = std::clamp(a_ratio, 0.f, 1.f);
            Vec v = a * (1.f - a_ratio) + b * a_ratio;
            if (a_normalize) {
                const float len2 = v.SqrLength();
                if (len2 > 1e-12f) v *= (1.f / std::sqrt(len2));
            }
            return v;
        }
        template<typename Vec>
        [[nodiscard]] inline Vec RotateVectorRodrigues(const Vec& v,
                                                    const Vec& rotatingAxis,
                                                    float theta) {
            const float cosTheta = std::cos(theta);
            const float sinTheta = std::sin(theta);
            return v * cosTheta
                + rotatingAxis.Cross(v) * sinTheta
                + rotatingAxis * rotatingAxis.Dot(v) * (1.f - cosTheta);
        }
        template<typename Vec>
        [[nodiscard]] inline Vec SlerpDirection(const Vec& a_from,
                                                const Vec& a_to,
                                                float a_t) {
            const float dot   = std::clamp(a_from.Dot(a_to), -1.f, 1.f);
            const float theta = std::acos(dot);
            if (theta < 1e-4f) return a_to;

            Vec axis = a_from.Cross(a_to);
            if (axis.SqrLength() < 1e-8f) {
                axis = a_from.Cross(std::fabs(a_from.z) < 0.99f
                                        ? Vec{ 0.f, 0.f, 1.f }
                                        : Vec{ 1.f, 0.f, 0.f });
            }
            axis.Unitize();
            return RotateVectorRodrigues(a_from, axis, theta * a_t);
        }
        inline static void Unitize(RE::NiQuaternion& q)
        {
            float lenSqr = q.w * q.w + q.x * q.x + q.y * q.y + q.z * q.z;

            if (lenSqr > 1e-6f) {
                float invLen = 1.0f / std::sqrt(lenSqr);
                q.w *= invLen;
                q.x *= invLen;
                q.y *= invLen;
                q.z *= invLen;
            } else {
                // Geçersiz dönüş, identity quaternion’a sıfırla
                q.w = 1.f;
                q.x = q.y = q.z = 0.f;
            }
        }
        [[nodiscard]] inline static RE::NiQuaternion QuaternionWithAngleAxis(const float angleRadians, const RE::NiPoint3& axis)
        {
            RE::NiPoint3 normalizedAxis = axis;
            normalizedAxis.Unitize();

            float halfAngle = angleRadians * 0.5f;
            float sinHalf = std::sin(halfAngle);
            float cosHalf = std::cos(halfAngle);

            return RE::NiQuaternion{
                cosHalf,                    // w
                normalizedAxis.x * sinHalf, // x
                normalizedAxis.y * sinHalf, // y
                normalizedAxis.z * sinHalf  // z
            };
        }
        [[nodiscard]] inline static RE::NiQuaternion QuaternionWithAngleAxis(const float angleRadians, const float x, const float y, const float z)
        {
            return QuaternionWithAngleAxis(angleRadians, RE::NiPoint3{ x, y, z });
        }
        [[nodiscard]] inline static RE::NiMatrix3 QuaternionToMatrix(const RE::NiQuaternion& q)
        {
            RE::NiQuaternion normQ = q;
            Unitize(normQ);

            float x = normQ.x, y = normQ.y, z = normQ.z, w = normQ.w;
            
            float xx = x * x, yy = y * y, zz = z * z;
            float xy = x * y, xz = x * z, yz = y * z;
            float wx = w * x, wy = w * y, wz = w * z;

            RE::NiMatrix3 m;
            m.entry[0][0] = 1.f - 2.f * (yy + zz);
            m.entry[0][1] = 2.f * (xy - wz);
            m.entry[0][2] = 2.f * (xz + wy);

            m.entry[1][0] = 2.f * (xy + wz);
            m.entry[1][1] = 1.f - 2.f * (xx + zz);
            m.entry[1][2] = 2.f * (yz - wx);

            m.entry[2][0] = 2.f * (xz - wy);
            m.entry[2][1] = 2.f * (yz + wx);
            m.entry[2][2] = 1.f - 2.f * (xx + yy);

            return m;
        }
        [[nodiscard]] inline static RE::NiQuaternion MatrixToQuaternion(const RE::NiMatrix3& m)
        {
            RE::NiQuaternion q;
            float trace = m.entry[0][0] + m.entry[1][1] + m.entry[2][2];

            if (trace > 0.0f) {
                float s = 0.5f / std::sqrt(trace + 1.0f);
                q.w = 0.25f / s;
                q.x = (m.entry[2][1] - m.entry[1][2]) * s;
                q.y = (m.entry[0][2] - m.entry[2][0]) * s;
                q.z = (m.entry[1][0] - m.entry[0][1]) * s;
            } else if (m.entry[0][0] > m.entry[1][1] && m.entry[0][0] > m.entry[2][2]) {
                float s = 2.0f * std::sqrt(1.0f + m.entry[0][0] - m.entry[1][1] - m.entry[2][2]);
                q.w = (m.entry[2][1] - m.entry[1][2]) / s;
                q.x = 0.25f * s;
                q.y = (m.entry[0][1] + m.entry[1][0]) / s;
                q.z = (m.entry[0][2] + m.entry[2][0]) / s;
            } else if (m.entry[1][1] > m.entry[2][2]) {
                float s = 2.0f * std::sqrt(1.0f + m.entry[1][1] - m.entry[0][0] - m.entry[2][2]);
                q.w = (m.entry[0][2] - m.entry[2][0]) / s;
                q.x = (m.entry[0][1] + m.entry[1][0]) / s;
                q.y = 0.25f * s;
                q.z = (m.entry[1][2] + m.entry[2][1]) / s;
            } else {
                float s = 2.0f * std::sqrt(1.0f + m.entry[2][2] - m.entry[0][0] - m.entry[1][1]);
                q.w = (m.entry[1][0] - m.entry[0][1]) / s;
                q.x = (m.entry[0][2] + m.entry[2][0]) / s;
                q.y = (m.entry[1][2] + m.entry[2][1]) / s;
                q.z = 0.25f * s;
            }
            Unitize(q);
            return q;
        }
        inline static void QuaternionToAngleAxis(const RE::NiQuaternion& q, float& outAngle, RE::NiPoint3& outAxis)
        {
            RE::NiQuaternion normQ = q;
            Unitize(normQ);

            outAngle = 2.0f * std::acos(normQ.w);

            float s = std::sqrt(1.0f - normQ.w * normQ.w);
            if (s < 1e-6f) {
                outAxis = RE::NiPoint3{1.f, 0.f, 0.f};
            } else {
                outAxis = RE::NiPoint3{
                    normQ.x / s,
                    normQ.y / s,
                    normQ.z / s
                };
            }
        }
        [[nodiscard]] inline static RE::NiQuaternion MultiplyQuaternions(const RE::NiQuaternion& a, const RE::NiQuaternion& b)
        {
            return {
                a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z,                 // w
                a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y,                 // x
                a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x,                 // y
                a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w                  // z
            };
        }
        [[nodiscard]] inline static RE::NiQuaternion Slerp(const RE::NiQuaternion& a, const RE::NiQuaternion& b, const float t)
        {
            float dot = a.w * b.w + a.x * b.x + a.y * b.y + a.z * b.z;
            RE::NiQuaternion qb = b;
            if (dot < 0.0f) {
                dot = -dot;
                qb.w = -qb.w;
                qb.x = -qb.x;
                qb.y = -qb.y;
                qb.z = -qb.z;
            }

            const float threshold = 0.9995f;
            if (dot > threshold) {
                RE::NiQuaternion result;
                result.w = a.w + t * (qb.w - a.w);
                result.x = a.x + t * (qb.x - a.x);
                result.y = a.y + t * (qb.y - a.y);
                result.z = a.z + t * (qb.z - a.z);
                Unitize(result);
                return result;
            }

            float theta = std::acos(dot);
            float sinTheta = std::sin(theta);
            float w1 = std::sin((1.0f - t) * theta) / sinTheta;
            float w2 = std::sin(t * theta) / sinTheta;

            RE::NiQuaternion result;
            result.w = w1 * a.w + w2 * qb.w;
            result.x = w1 * a.x + w2 * qb.x;
            result.y = w1 * a.y + w2 * qb.y;
            result.z = w1 * a.z + w2 * qb.z;
            Unitize(result);
            return result;
        }

        [[nodiscard]] inline static float ParabolicClamp(const float t, const float minVal, const float maxVal)
        {
            float factor = 4.0f * t * (1.0f - t); // t = 0 and t = 1 min, t = 0.5 max
            return minVal + (maxVal - minVal) * factor;
        }

        struct BezierSample
        {
            RE::NiPoint3 point;
            RE::NiPoint3 tangent;
            float t;
            float distanceFromStart;
            BezierSample() = default;
            BezierSample(const RE::NiPoint3& a_point, const RE::NiPoint3& a_tangent, const float a_t, const float a_distanceFromStart) : point(a_point), tangent(a_tangent), t(a_t), distanceFromStart(a_distanceFromStart) {};
        };
        struct BezierCurve
        {
            std::vector<BezierSample> samples;
            float arcLength = 0.f;
            BezierCurve() = default;
            BezierCurve(std::vector<BezierSample>&& a_samples, const float a_arcLength) : samples(std::move(a_samples)), arcLength(a_arcLength) {};
        };
        [[nodiscard]] inline static RE::NiPoint3 BezierPoint(
            float t, 
            const RE::NiPoint3& P0, 
            const RE::NiPoint3& P1, 
            const RE::NiPoint3& P2, 
            const RE::NiPoint3& P3)
        {
            // t is expected to be in [0, 1]
            t = std::clamp(t, 0.0f, 1.0f);
            const float u = 1.0f - t;
            const float uu = u * u;
            const float uuu = uu * u;
            const float tt = t * t;
            const float ttt = tt * t;

            return  P0 * uuu + 
                    P1 * (3.f * uu * t) + 
                    P2 * (3.f * u * tt) + 
                    P3 * ttt;
        }
        [[nodiscard]] inline static RE::NiPoint3 BezierDerivative(
            float t,
            const RE::NiPoint3& P0,
            const RE::NiPoint3& P1,
            const RE::NiPoint3& P2,
            const RE::NiPoint3& P3)
        {
            t = std::clamp(t, 0.0f, 1.0f);

            const float u = 1.0f - t;

            return
                (P1 - P0) * (3.0f * u * u) +
                (P2 - P1) * (6.0f * u * t) +
                (P3 - P2) * (3.0f * t * t);
        }
        [[nodiscard]] static float BezierCurveLength(
            const RE::NiPoint3& P0, 
            const RE::NiPoint3& P1, 
            const RE::NiPoint3& P2, 
            const RE::NiPoint3& P3, 
            const uint16_t subdivisions)
        {
            if (subdivisions <= 0)
                return 0.0f;

            float length = 0.0f;
            RE::NiPoint3 prevPoint = P0;
            const float invSubdiv = 1.0f / static_cast<float>(subdivisions);

            for (int i = 1; i <= subdivisions; ++i) {
                const float t = static_cast<float>(i) * invSubdiv;
                const RE::NiPoint3 currentPoint = BezierPoint(t, P0, P1, P2, P3);
                length += (currentPoint - prevPoint).Length();
                prevPoint = currentPoint;
            }

            return length;
        }

        [[nodiscard]] static BezierCurve
        CalculateAndMeasureBezier(const RE::NiPoint3& P0, const RE::NiPoint3& P1, const RE::NiPoint3& P2, const RE::NiPoint3& P3, const uint16_t subdivisions)
        {
            std::vector<BezierSample> samples;
            samples.reserve(subdivisions + 1);

            float length = 0.0f;
            RE::NiPoint3 prevPoint = P0;
            samples.emplace_back(BezierSample(P0, RE::NiPoint3(), 0.f, 0.f));

            const float invSubdiv = 1.0f / static_cast<float>(subdivisions);

            for (int i = 1; i <= subdivisions; ++i) {
                float t = static_cast<float>(i) * invSubdiv;
                RE::NiPoint3 currentPoint = MathUtil::Algebra::BezierPoint(t, P0, P1, P2, P3);
                length += (currentPoint - prevPoint).Length();
                RE::NiPoint3 bezierDerivative = BezierDerivative(t, P0, P1, P2, P3);
                samples.emplace_back(BezierSample(currentPoint, bezierDerivative, t, length));
                prevPoint = currentPoint;
            }

            return BezierCurve(std::move(samples), length);
        }
        [[nodiscard]] static BezierCurve CalculateAndMeasureBezierSpline(
            const std::vector<RE::NiPoint3>& a_points,
            const uint16_t a_subdivisionsPerSegment,
            const RE::NiPoint3& a_startTangent,
            const RE::NiPoint3& a_endTangent,
            const float a_tension = 0.5f)
        {
            if (a_points.size() < 2u || a_subdivisionsPerSegment == 0u)
                return {};

            std::vector<RE::NiPoint3> tangents(a_points.size());
            tangents.front() = a_startTangent;
            tangents.back() = a_endTangent;
            for (std::size_t i = 1u; i + 1u < a_points.size(); ++i) {
                auto tangent = (a_points[i + 1u] - a_points[i - 1u]) * a_tension;
                const float maxLength = 2.f * std::min(a_points[i].GetDistance(a_points[i - 1u]), a_points[i].GetDistance(a_points[i + 1u]));
                const float tangentLength = tangent.Length();
                if (tangentLength > maxLength && tangentLength > 0.f)
                    tangent *= maxLength / tangentLength;
                tangents[i] = tangent;
            }

            const auto segmentCount = a_points.size() - 1u;
            std::vector<BezierSample> samples;
            samples.reserve(segmentCount * a_subdivisionsPerSegment + 1u);
            samples.emplace_back(a_points.front(), tangents.front(), 0.f, 0.f);

            float length = 0.f;
            RE::NiPoint3 previousPoint = a_points.front();
            for (std::size_t segment = 0u; segment < segmentCount; ++segment) {
                const auto& p0 = a_points[segment];
                const auto& p3 = a_points[segment + 1u];
                const auto p1 = p0 + tangents[segment] / 3.f;
                const auto p2 = p3 - tangents[segment + 1u] / 3.f;
                for (uint16_t step = 1u; step <= a_subdivisionsPerSegment; ++step) {
                    const float t = static_cast<float>(step) / static_cast<float>(a_subdivisionsPerSegment);
                    const auto currentPoint = BezierPoint(t, p0, p1, p2, p3);
                    length += (currentPoint - previousPoint).Length();
                    const auto derivative = BezierDerivative(t, p0, p1, p2, p3);
                    const float globalT = (static_cast<float>(segment) + t) / static_cast<float>(segmentCount);
                    samples.emplace_back(currentPoint, derivative, globalT, length);
                    previousPoint = currentPoint;
                }
            }

            return BezierCurve(std::move(samples), length);
        }
        [[nodiscard]] static std::size_t FindClosestBezierSampleIndex(const BezierCurve& a_curve, const RE::NiPoint3& a_position)
        {
            if (a_curve.samples.empty())
                return 0u;

            std::size_t closestIndex = 0u;
            float bestDistanceSquared = FLT_MAX;
            for (std::size_t i = 0u; i < a_curve.samples.size(); ++i) {
                const float distanceSquared = (a_curve.samples[i].point - a_position).SqrLength();
                if (distanceSquared < bestDistanceSquared) {
                    bestDistanceSquared = distanceSquared;
                    closestIndex = i;
                }
            }
            return closestIndex;
        }
        [[nodiscard]] static std::size_t FindBezierSampleIndexAtDistance(const BezierCurve& a_curve, const std::size_t a_startIndex, const float a_distance)
        {
            if (a_curve.samples.empty())
                return 0u;

            auto index = std::min(a_startIndex, a_curve.samples.size() - 1u);
            while (index + 1u < a_curve.samples.size() && a_curve.samples[index].distanceFromStart < a_distance)
                ++index;
            return index;
        }

        template <std::size_t n>
        [[nodiscard]] static float AttractToNearest(
            const float value,
            const std::array<float, n>& targets,
            const float strength)
        {
            if constexpr (n == 0)
                return value;

            float closest = targets[0];

            auto circularDistance = [](const float a, const float b) {
                const float diff = std::abs(a - b);
                return std::min(diff, TWO_PI - diff);
            };

            float minDist = circularDistance(value, closest);

            for (std::size_t i = 1; i < n; ++i) {
                const float target = targets[i];
                const float dist = circularDistance(value, target);

                if (dist < minDist) {
                    closest = target;
                    minDist = dist;
                }
            }

            const float t = std::clamp(strength, 0.f, 1.f);

            // Circular interpolation toward the closest target.
            float delta = closest - value;

            if (delta > PI)
                delta -= TWO_PI;
            else if (delta < -PI)
                delta += TWO_PI;

            return value + delta * t;
        }

        [[nodiscard]] static RE::Projectile::ProjectileRot VectorToPitchYaw(const float x, const float y, const float z) noexcept
        {
            RE::Projectile::ProjectileRot angles;

            // Calculate yaw (rotation around Z-axis in the XY plane)
            angles.z = std::atan2(x, y);

            // Calculate pitch (rotation up/down along the YZ plane)
            angles.x = std::atan2(-z, std::sqrt(x * x + y * y));
        //    angles.x = std::asin(-y);

            return angles;
        }

        [[nodiscard]] static RE::Projectile::ProjectileRot VectorToPitchYaw(const RE::NiPoint3& a_oriention) noexcept
        {
            return VectorToPitchYaw(a_oriention.x, a_oriention.y, a_oriention.z);
        }

        [[nodiscard]] static RE::NiPoint3 PitchYawToVector(const float a_pitch, const float a_yaw) {
            float cp = std::cos(a_pitch);
            float sp = std::sin(a_pitch);
            float cy = std::cos(a_yaw);
            float sy = std::sin(a_yaw);

            return RE::NiPoint3(cp * sy, cp * cy, -sp);
        }

        [[nodiscard]] static RE::NiPoint3 PitchYawToVector(const RE::Projectile::ProjectileRot& a_rotation) noexcept
        {
            return PitchYawToVector(a_rotation.x, a_rotation.z);
        }

        static inline RE::NiPoint3 GetForwardVector(const RE::Actor* a_actor)
        {
            RE::NiPoint3 forwardVector;
            if (a_actor) {
                const float yaw = a_actor->data.angle.z;
                forwardVector.x = std::sin(yaw);
                forwardVector.y = std::cos(yaw);
                forwardVector.z = 0.0f;
            }   return forwardVector;
        }

        [[nodiscard]] static inline float GenerateRandomFloat(const float lower, const float upper) {
            static std::default_random_engine generator;
            std::uniform_real_distribution<float> distribution(lower, upper);
                return distribution(generator);
        }
        static inline void SetRotationMatrix(RE::NiMatrix3& a_matrix, const float sacb, const float cacb, const float sb) {
            const float cb = std::sqrtf(1 - sb * sb);
            const float ca = cacb / cb;
            const float sa = sacb / cb;
            a_matrix.entry[0][0] = ca;
            a_matrix.entry[1][0] = sa;
            a_matrix.entry[2][0] = 0.0;
            a_matrix.entry[0][1] = -sacb;
            a_matrix.entry[1][1] = cacb;
            a_matrix.entry[2][1] = sb;
            a_matrix.entry[0][2] = sa * sb;
            a_matrix.entry[1][2] = -ca * sb;
            a_matrix.entry[2][2] = cb;
        }
        static void RotateMatrixAroundAxis(NiMatrix3& a_matrix, const float angleRad, const char* axis) {
            const float cosA = std::cos(angleRad);
            const float sinA = std::sin(angleRad);
            if (std::strcmp(axis, "x") == 0) {
                a_matrix.entry[0][0] = 1.0;
                a_matrix.entry[1][1] = cosA;
                a_matrix.entry[1][2] = -sinA;
                a_matrix.entry[2][1] = sinA;
                a_matrix.entry[2][2] = cosA;
            } else if (std::strcmp(axis, "y") == 0) {
                a_matrix.entry[0][0] = cosA;
                a_matrix.entry[0][2] = sinA;
                a_matrix.entry[1][1] = 1.0;
                a_matrix.entry[2][0] = -sinA;
                a_matrix.entry[2][2] = cosA;
            } else if (std::strcmp(axis, "z") == 0) {
                a_matrix.entry[0][0] = cosA;
                a_matrix.entry[0][1] = -sinA;
                a_matrix.entry[1][0] = sinA;
                a_matrix.entry[1][1] = cosA;
                a_matrix.entry[2][2] = 1.0;
            } else {
                return;
            }
        }
        static void RotateMatrixAroundAxisses(NiMatrix3& a_matrix, const float angleRadX, const float angleRadY, const float angleRadZ) {
            float cosX = std::cos(angleRadX);
            float sinX = std::sin(angleRadX);
            float cosY = std::cos(angleRadY);
            float sinY = std::sin(angleRadY);
            float cosZ = std::cos(angleRadZ);
            float sinZ = std::sin(angleRadZ);

            NiMatrix3 rotationMatrixX;
            rotationMatrixX.entry[0][0] = 1.0;
            rotationMatrixX.entry[1][1] = cosX;
            rotationMatrixX.entry[1][2] = -sinX;
            rotationMatrixX.entry[2][1] = sinX;
            rotationMatrixX.entry[2][2] = cosX;

            NiMatrix3 rotationMatrixY;
            rotationMatrixY.entry[0][0] = cosY;
            rotationMatrixY.entry[0][2] = sinY;
            rotationMatrixY.entry[1][1] = 1.0;
            rotationMatrixY.entry[2][0] = -sinY;
            rotationMatrixY.entry[2][2] = cosY;

            NiMatrix3 rotationMatrixZ;
            rotationMatrixZ.entry[0][0] = cosZ;
            rotationMatrixZ.entry[0][1] = -sinZ;
            rotationMatrixZ.entry[1][0] = sinZ;
            rotationMatrixZ.entry[1][1] = cosZ;
            rotationMatrixZ.entry[2][2] = 1.0;

            a_matrix = a_matrix * rotationMatrixX * rotationMatrixY * rotationMatrixZ;
        }
    //    [[nodiscard]] static NiMatrix3 SetRotationMatrixByVector(float Ax, float Ay, float Az, float Bx, float By, float Bz) {
    //        const float cosAxBx = std::cos(Bx);
    //        const float cosAxBy = std::cos(angleRadX);
    //        const float cosAxBz = std::cos(angleRadY);
    //        const float cosAyBx = std::cos(angleRadY);
    //        const float cosAyBy = std::cos(By);
    //        const float cosAyBz = std::cos(angleRadZ);
    //        const float cosAzBx = std::cos(angleRadY);
    //        const float cosAzBy = std::cos(angleRadZ);
    //        const float cosAzBz = std::cos(Bz);
//
    //        NiMatrix3 matrix;
    //        // X axis
    //        matrix.entry[0][0] = 1.0;
    //        matrix.entry[1][0] = cosX;
    //        matrix.entry[2][0] = -sinX;
//
    //        // Y axis
    //        matrix.entry[0][1] = cosY;
    //        matrix.entry[1][1] = sinY;
    //        matrix.entry[2][1] = 1.0;
//
    //        // Z axis
    //        matrix.entry[0][2] = sinZ;
    //        matrix.entry[1][2] = cosZ;
    //        matrix.entry[2][2] = 1.0;
//
    //        return matrix;
    //    }
        //http://www.iquilezles.org/www/articles/minispline/minispline.html
        [[nodiscard]] static RE::NiPoint3 CatmullRom(const RE::NiPoint3& a_p0, const RE::NiPoint3& a_p1, const RE::NiPoint3& a_p2, const RE::NiPoint3& a_p3, const float a_t)
        {
            RE::NiPoint3 a = a_p1 * 2.f;
            RE::NiPoint3 b = a_p2 - a_p0;
            RE::NiPoint3 c = a_p0 * 2.f - a_p1 * 5.f + a_p2 * 4.f - a_p3;
            RE::NiPoint3 d = -a_p0 + a_p1 * 3.f - a_p2 * 3.f + a_p3;

            RE::NiPoint3 ret = (a + (b * a_t) + (c * a_t * a_t) + (d * a_t * a_t * a_t)) * 0.5f;
            return ret;
        }
        [[nodiscard]] static RE::NiPoint3 HkVectorToNiPoint(const RE::hkVector4& vec) { return { vec.quad.m128_f32[0], vec.quad.m128_f32[1], vec.quad.m128_f32[2] }; }
        [[nodiscard]] static RE::NiMatrix3 HKMatrixToNiMatrix(const RE::hkMatrix3& hkMat)
        {
            RE::NiMatrix3 niMat;

            niMat.entry[0][0] = hkMat.col0.quad.m128_f32[0];
            niMat.entry[1][0] = hkMat.col0.quad.m128_f32[1];
            niMat.entry[2][0] = hkMat.col0.quad.m128_f32[2];

            niMat.entry[0][1] = hkMat.col1.quad.m128_f32[0];
            niMat.entry[1][1] = hkMat.col1.quad.m128_f32[1];
            niMat.entry[2][1] = hkMat.col1.quad.m128_f32[2];

            niMat.entry[0][2] = hkMat.col2.quad.m128_f32[0];
            niMat.entry[1][2] = hkMat.col2.quad.m128_f32[1];
            niMat.entry[2][2] = hkMat.col2.quad.m128_f32[2];

            return niMat;
        }
        [[nodiscard]] inline static RE::NiMatrix3 InterpolateRotation(const RE::NiMatrix3& from, const RE::NiMatrix3& to, const float t) {
            auto qFrom = MatrixToQuaternion(from);
            auto qTo   = MatrixToQuaternion(to);
            auto qBlend = Slerp(qFrom, qTo, t);
            return QuaternionToMatrix(qBlend);
        }
        inline static void InterpolateRotation(RE::NiMatrix3& matrix, const RE::NiMatrix3& target, const float t) {
            auto qFrom = MatrixToQuaternion(matrix);
            auto qTo   = MatrixToQuaternion(target);
            auto qBlend = Slerp(qFrom, qTo, t);
            matrix = QuaternionToMatrix(qBlend);
        }
        template<typename T>
        [[nodiscard]] static T Remap(T value, T inMin, T inMax, T outMin, T outMax) noexcept {
            T t = (value - inMin) / (inMax - inMin);
            return std::lerp(outMin, outMax, t);
        }
        template<typename T>
        [[nodiscard]] static T Interpolate(const float t, const T& min, const T& max) noexcept {
            return (min * (1.f - t) + max * t);
        }
    };
}
namespace ObjectUtil
{
    struct Capsule
    {
        RE::NiPoint3 a;
        RE::NiPoint3 b;
        float radius;
    };

    namespace Node
    {
        [[nodiscard]] inline static RE::bhkRigidBody* GetRigidBody(const RE::NiAVObject* a_object)
        {
            if (!a_object) return nullptr;

            if (auto collisionObject = a_object->GetCollisionObject()) {
                return collisionObject->GetRigidBody();
            }
            return nullptr;
        }
        inline static void ReplaceRigidBody(const RE::NiAVObject* a_object, const RE::bhkRigidBody* a_rigidBody)
        {
            if (auto rigidBody = GetRigidBody(a_object); rigidBody && a_rigidBody) {
                *rigidBody = *a_rigidBody;
            }
        }
        inline static void DisableCollision(RE::NiAVObject* a_object)
        {
            if (a_object) {
                a_object->RemoveExtraData("BSX");
                a_object->RemoveExtraData("BSXFlags");
                if (a_object->GetCollisionObject())
                    a_object->GetCollisionObject()->flags.reset(RE::bhkCollisionObject::Flag::kActive);
            }
        }
        inline static void RemoveCollisionObjects(RE::NiAVObject* a_object)
        {
            if (!a_object) return;
            DisableCollision(a_object);
            a_object->collisionObject.reset();
            if (auto node = a_object->AsNode()) {
                for (auto& child : node->GetChildren())
                    RemoveCollisionObjects(child.get());
            }
        }
        inline static void RemoveCollisionObject(RE::NiAVObject* a_object)
        {
            if (a_object) {
                DisableCollision(a_object);
                a_object->collisionObject.reset();
            }
        }
        inline static void ReplaceCollisionObject(RE::NiAVObject* a_object, RE::NiPointer<RE::NiCollisionObject>& a_collisionObject)
        {
            if (a_object) {
                if (a_object->GetCollisionObject())
                    a_object->collisionObject = a_collisionObject;
            }
        }
        [[nodiscard]] inline static bool ToggleMeshCollision(RE::NiAVObject* root, RE::bhkWorld* world, bool collisionState)
        {
            constexpr auto no_collision_flag = static_cast<std::uint32_t>(RE::CFilter::Flags::kNoCollision);
            if (root && world) {
                
                    RE::BSWriteLockGuard locker(world->worldLock);

                    RE::BSVisit::TraverseScenegraphCollision(root, [&](RE::bhkNiCollisionObject* a_col) -> RE::BSVisit::BSVisitControl {
                        if (auto hkpBody = a_col->body ? static_cast<RE::hkpWorldObject*>(a_col->body->referencedObject.get()) : nullptr; hkpBody) {
                            auto& filter = hkpBody->collidable.broadPhaseHandle.collisionFilterInfo.filter;
                            if (!collisionState) {
                                filter |= no_collision_flag;
                            } else {
                                filter &= ~no_collision_flag;
                            }
                        }
                        return RE::BSVisit::BSVisitControl::kContinue;
                    });
            }
            else 
            {
                return false;
            }
            return true;
        }
        [[nodiscard]] inline static RE::NiPoint3 GetVelocity(RE::NiAVObject* a_object, const float a_delta) noexcept
        {
            return a_object
                ? (a_object->world.translate - a_object->previousWorld.translate) / a_delta
                : RE::NiPoint3();
        }
        [[nodiscard]] inline static float GetLength(RE::NiAVObject* a_node) noexcept
        {
            float length = 0.f;
            if (a_node) {
                length = a_node->worldBound.radius;
            } return length;
        }
        [[nodiscard]] inline static RE::NiTransform GetLocalTransform(RE::NiAVObject* a_node, const RE::NiTransform& a_worldTransform, bool a_bUseOldParentTransform = false) noexcept
        {
            RE::NiPointer<RE::NiNode> parent(a_node->parent);
            if (parent) {
                RE::NiTransform inverseParent = (a_bUseOldParentTransform ? parent->previousWorld : parent->world).Invert();
                return inverseParent * a_worldTransform;
            }
            return a_worldTransform;
        }
        inline static void UpdateNodeTransformLocal(RE::NiAVObject* node, const RE::NiTransform& world) noexcept
        {
            if (!node || !node->parent)
                return;

            auto invParent = node->parent->world.Invert();

            node->local = invParent * world;
        }
        [[nodiscard]] inline static RE::bhkRigidBody* GetBHKRigidBody(const RE::NiAVObject* a_object, const bool a_checkParents = false)
        {
            if (!a_object)
                return nullptr;

            RE::bhkRigidBody* rigidBody = nullptr;
            if (!a_checkParents) {
                if (!a_object->collisionObject)
                    return rigidBody;

                auto collisionObject = skyrim_cast<RE::bhkCollisionObject*>(a_object->collisionObject.get());

                if (!collisionObject)
                    return rigidBody;

                rigidBody = collisionObject->GetRigidBody();
            } else {
                for (const RE::NiAVObject* current = a_object; current; current = current->parent) {
                    if (rigidBody = GetBHKRigidBody(current, false))
                        break;
                    else
                        continue;
                }
            }
            return rigidBody;
        }
        [[nodiscard]] inline static RE::hkpRigidBody* GetHKPRigidBody(const RE::NiAVObject* a_object)
        {
            if (!a_object)
                return {};

            for (const RE::NiAVObject* current = a_object; current; current = current->parent) {
                if (!current->collisionObject)
                    continue;

                auto collisionObject = GetRigidBody(current);

                if (!collisionObject)
                    continue;

                auto* rigidBody = collisionObject->GetRigidBody();

                if (rigidBody)
                    return rigidBody;
            }

            return nullptr;
        }
        [[nodiscard]] inline static bool GetCapsuleParams(RE::NiAVObject* a_object, Capsule& a_outCapsule, const bool a_checkParents = false)
        {
            if (a_checkParents) {
                if (auto hkpRigidBody = GetHKPRigidBody(a_object)) {
                    const RE::hkpShape* hkpShape = hkpRigidBody->collidable.shape;
                    if (hkpShape->type == RE::hkpShapeType::kCapsule) {
                        auto hkpCapsuleShape = static_cast<const RE::hkpCapsuleShape*>(hkpShape);
                        float bhkInvWorldScale = RE::bhkWorld::GetWorldScaleInverse();

                        a_outCapsule.radius = hkpCapsuleShape->radius * bhkInvWorldScale;
                        a_outCapsule.a = MathUtil::Algebra::HkVectorToNiPoint(hkpCapsuleShape->vertexA) * bhkInvWorldScale;
                        a_outCapsule.b = MathUtil::Algebra::HkVectorToNiPoint(hkpCapsuleShape->vertexB) * bhkInvWorldScale;

                        return true;
                    }
                }
            } else if (a_object && a_object->collisionObject) {
                auto collisionObject = static_cast<RE::bhkCollisionObject*>(a_object->collisionObject.get());
                auto rigidBody = collisionObject->GetRigidBody();

                if (rigidBody && rigidBody->referencedObject) {
                    RE::hkpRigidBody* hkpRigidBody = static_cast<RE::hkpRigidBody*>(rigidBody->referencedObject.get());
                    const RE::hkpShape* hkpShape = hkpRigidBody->collidable.shape;
                    if (hkpShape->type == RE::hkpShapeType::kCapsule) {
                        auto hkpCapsuleShape = static_cast<const RE::hkpCapsuleShape*>(hkpShape);
                        float bhkInvWorldScale = RE::bhkWorld::GetWorldScaleInverse();

                        a_outCapsule.radius = hkpCapsuleShape->radius * bhkInvWorldScale;
                        a_outCapsule.a = MathUtil::Algebra::HkVectorToNiPoint(hkpCapsuleShape->vertexA) * bhkInvWorldScale;
                        a_outCapsule.b = MathUtil::Algebra::HkVectorToNiPoint(hkpCapsuleShape->vertexB) * bhkInvWorldScale;

                        return true;
                    }
                }
            }

            return false;
        }
        [[nodiscard]] inline static RE::NiTransform GetHavokBHKRigidBodyWorldTransform(const RE::NiAVObject* a_object, const bool a_checkParents = false)
        {
            auto rigidBody = GetBHKRigidBody(a_object, a_checkParents);

            if (!rigidBody)
                return {};

            RE::hkTransform hkTransform;
            rigidBody->GetTransform(hkTransform);

            return MathUtil::Algebra::hkTransformToNiTransform(hkTransform);
        }
        [[nodiscard]] inline static RE::NiTransform GetHavokHKPRigidBodyWorldTransform(const RE::NiAVObject* a_object)
        {
            if (auto* rigidBody = GetHKPRigidBody(a_object); rigidBody) {
                RE::NiTransform niTransform;
                rigidBody->GetUserData()->GetTransform(niTransform);
                return niTransform;
            }

            return {};
        }
    };

    struct Projectile
    {
        static bool DeleteAnExtraArrow(RE::TESObjectREFR* a_victim, RE::NiAVObject* a_arrow3D)
        {
            bool result = false;
            if (a_victim && a_arrow3D) {
            //    auto attachedArrows = static_cast<RE::ExtraAttachedArrows3D*>(a_victim->extraList.GetByType(RE::ExtraDataType::kAttachedArrows3D));
            //    for (auto& extraArrow : attachedArrows->data) {
            //        if (extraArrow.arrow3D.get() == a_arrow3D) {extraArrow.timeStamp = (uint64_t)0; return true;}
            //    }
                if (auto* xList = &a_victim->extraList; xList) 
                    if (auto xArrows = xList->GetByType<RE::ExtraAttachedArrows3D>(); xArrows)
                        if (!xArrows->data.empty())
                            for (auto& extraArrow : xArrows->data) {
                                if (extraArrow.arrow3D.get() && extraArrow.arrow3D.get() == a_arrow3D) {
                                    extraArrow.timeStamp = 0;
                                    extraArrow.arrow3D = nullptr;
                                    result = true;
                                }
                            }
            } return result;
        }
        static bool DeleteAnExtraArrow(RE::TESObjectREFR* a_victim, RE::BSFixedString& a_arrow3Dname)
        {
            bool result = false;
            if (a_victim) {
                if (auto* xList = &a_victim->extraList; xList) 
                    if (auto xArrows = xList->GetByType<RE::ExtraAttachedArrows3D>(); xArrows)
                        if (!xArrows->data.empty())
                            for (auto& extraArrow : xArrows->data) {
                                if (extraArrow.arrow3D.get() && extraArrow.arrow3D.get()->name == a_arrow3Dname) {extraArrow.timeStamp = 0; result = true;}
                            }
            } return result;
        }
    };

    namespace Actor
    {
        struct NearbyActor
        {
            RE::ActorHandle handle;
            float distance = 0.f;
        };

        template <class Predicate>
        [[nodiscard]] inline static std::vector<NearbyActor> GetNearbyActors(
            const RE::NiPoint3& a_origin,
            const float a_radius,
            Predicate&& a_predicate)
        {
            std::vector<NearbyActor> result;
            const auto processLists = RE::ProcessLists::GetSingleton();
            if (!processLists || a_radius <= 0.f)
                return result;

            std::unordered_set<RE::FormID> visited;
            processLists->ForAllActors([&](RE::Actor* a_actor) {
                if (!a_actor || !visited.insert(a_actor->formID).second || !a_predicate(a_actor))
                    return RE::BSContainer::ForEachResult::kContinue;

                const float distance = a_origin.GetDistance(a_actor->GetPosition());
                if (distance <= a_radius)
                    result.push_back({ a_actor->GetHandle(), distance });
                return RE::BSContainer::ForEachResult::kContinue;
            });

            std::sort(result.begin(), result.end(), [](const NearbyActor& a_lhs, const NearbyActor& a_rhs) {
                return a_lhs.distance < a_rhs.distance;
            });
            return result;
        }
        [[nodiscard]] inline static std::vector<NearbyActor> GetNearbyActors(const RE::NiPoint3& a_origin, const float a_radius)
        {
            return GetNearbyActors(a_origin, a_radius, [](RE::Actor*) { return true; });
        }
        static RE::CameraState GetCameraState()
        {
            if (const auto playerCamera = RE::PlayerCamera::GetSingleton(); playerCamera && playerCamera->currentState)
                return playerCamera->currentState->id;
            return RE::CameraState::kTotal;
        }
        static RE::NiAVObject* GetBoneByName(const RE::Actor* a_target, const RE::BSFixedString& a_name)
        {
            if (a_target)  {
                if (const auto root = a_target->GetCurrent3D()) {
                    return root->GetObjectByName(a_name);
                }
            } return nullptr;
        }
        static RE::NiAVObject* GetBoneByName(const RE::Actor* a_target, const RE::BSFixedString& a_name, const bool a_1stP)
        {
            if (a_target)  {
                if (const auto root = a_target->Get3D(a_1stP)) {
                    return root->GetObjectByName(a_name);
                }
            } return nullptr;
        }
        static void PushActorAwayImpl(RE::AIProcess* a_AIprocess, RE::Actor* a_target, const RE::NiPoint3& a_direction, const float a_force) 
        {
            using func_t = decltype(&PushActorAwayImpl);
            REL::Relocation<func_t> func{ RELOCATION_ID(38858, 39895) };
            return func(a_AIprocess, a_target, a_direction, a_force);
        }
        static void PushActorAway(RE::Actor* a_target, const float a_force, const RE::NiPoint3& a_direction)
        {
            if (a_target && !a_target->IsDead() && a_target->Is3DLoaded()) {
                auto process = a_target->GetActorRuntimeData().currentProcess;
                if (process && process->InHighProcess()) {
                    return PushActorAwayImpl(process, a_target, a_direction, a_force);
                }
            }
        }
        static void ProcessHit(RE::Actor* a_target, RE::HitData* a_hitData)
        {
            using func_t = decltype(&ProcessHit);
            static REL::Relocation<func_t> func(RELOCATION_ID(37633, 38586));   //  0x16A, 0xFA
            return func(a_target, a_hitData);
        }
        static void ProcessHitImpl(RE::Actor* a_aggressor, RE::Actor* a_target, RE::Projectile* a_sourceProjectile, bool a_bLeftHand)
        {
            using func_t = decltype(&ProcessHitImpl);
            static REL::Relocation<func_t> func(RELOCATION_ID(37673, 38627));   //  0x3c0, 0x4A8, 0x3c0
            return func(a_aggressor, a_target, a_sourceProjectile, a_bLeftHand);
        }
        /*
        *   Requires my modder utility for this function: https://github.com/PhiloSocio/SkipEquipAnimation
        *   You can reset the graph variables by using ResetEquipAnimationAfter function
        *   ResetEquipAnimationAfter is a delayed task and has two options.
        *   I recommend hooking the update function of the game and use AsyncUtil::TaskManager
        *   Add the AsyncUtil::TaskManager::GetSingleton().ProcessDelayedTasks() function to the update loop.
        *   Or just use the threaded way, it is solid but other way is way safer.
        */
        static void SkipEquipAnimation(RE::Actor* a_this, const bool a_skip = true, int a_load3dDelayMS = 0, const bool a_skip3DLoading = false)
        {
            if (a_this) {
                a_this->SetGraphVariableBool("SkipEquipAnimation", a_skip);
                a_this->SetGraphVariableInt("LoadBoundObjectDelay", a_load3dDelayMS);
                a_this->SetGraphVariableBool("Skip3DLoading", a_skip3DLoading);
            }
        }
        static void ResetEquipAnimationAfter(int a_delayMS, RE::Actor* a_actor = RE::PlayerCharacter::GetSingleton(), const bool a_useThread = false)
        {
            if (!a_actor) return;
            if (a_delayMS <= 0) {SkipEquipAnimation(a_actor, _skipEquipAnim, _load3Ddelay, _skipLoad3D); return;}
            if (a_delayMS < (int)(*g_deltaTimeRealTime * 2.f * 1000.f)) a_delayMS = (int)(*g_deltaTimeRealTime * 2.f * 1000.f);
            if (a_useThread) {
                std::thread DisableEquipAnim([a_delayMS, a_actor]() {
                    std::this_thread::sleep_for(std::chrono::milliseconds(a_delayMS));
                    SkipEquipAnimation(a_actor, _skipEquipAnim, _load3Ddelay, _skipLoad3D);
                });
                DisableEquipAnim.detach();
            } else {
                AsyncUtil::TaskManager::GetSingleton().AddDelayedTask((float)a_delayMS / 1000.f, [a_actor]() {
                    SkipEquipAnimation(a_actor, _skipEquipAnim, _load3Ddelay, _skipLoad3D);
                });
            }
        }
        static RE::BSTEventSource<RE::BSAnimationGraphEvent>* GetAnimationEventSource(RE::Actor* a_this)
        {
            if (!a_this) return nullptr;
            RE::BSAnimationGraphManagerPtr graphManager;
            a_this->GetAnimationGraphManager(graphManager);
            if (!graphManager) return nullptr;
            for (auto& graph : graphManager->graphs) {
                if (graph) {
                    if (auto source = graph->GetEventSource<RE::BSAnimationGraphEvent>())
                        return source;
                }
            }
            return nullptr;
        }
        static void SendAnimationEvent(RE::Actor* a_this, const RE::BSFixedString& a_tag, const RE::BSFixedString& a_payload = "")
        {
            if (auto source = GetAnimationEventSource(a_this)) {
                RE::BSAnimationGraphEvent event{a_tag, a_this, a_payload};
                source->SendEvent(&event);
            }
        }
        static bool DoAction(RE::BGSAction* a_action, RE::Actor* a_actor = RE::PlayerCharacter::GetSingleton())
        {
            if (auto taskInterface = SKSE::GetTaskInterface(); taskInterface && a_action && a_actor) {
                taskInterface->AddTask([a_action, a_actor]() {
                    std::unique_ptr<TESActionData> data(TESActionData::Create());
                    if (data) {
                        //data->source = a_actor->As<TESObjectREFR>()->GetHandle().get();   //  alternate
                        data->source = NiPointer<TESObjectREFR>(a_actor);
                        data->action = a_action;
                        typedef bool func_t(TESActionData*);
                        REL::Relocation<func_t> func{ RELOCATION_ID(40551, 41557) };        //  credits to https://github.com/jarari
                        return func(data.get());
                    } return false;
                });
            } return false;
        }
        static RE::InventoryEntryData* GetInventoryEntryDataForBoundObject(RE::Actor* a_actor, RE::TESBoundObject* a_boundObj)
        {
            if (a_actor) {
                const auto invChanges = a_actor->GetInventoryChanges();
                RE::BSSimpleList<RE::InventoryEntryData *> *entries = nullptr;
                if (invChanges) entries = invChanges->entryList;
                if (entries && !entries->empty())
                    for (auto entry : *entries) {
                        if (entry && entry->object && entry->object->IsBoundObject() && entry->object == a_boundObj) {
                            return entry;
                        }
                    }
            } return nullptr;
        }
        static void EquipInventoryItem(RE::Actor* a_actor, RE::FormID a_formID, const bool a_skipAnim = false,
         uint32_t a_count = 1U, bool a_queueEquip = true, bool a_forceEquip = false, bool a_playSounds = true, bool a_applyNow = false,
         const RE::BGSEquipSlot *a_slot = (const RE::BGSEquipSlot *)nullptr, const bool a_skip3D = false) {
            if (a_actor) {
                SkipEquipAnimation(a_actor, a_skipAnim, 0, a_skip3D);
                auto eqManager = RE::ActorEquipManager::GetSingleton();
                auto invChanges = a_actor->GetInventoryChanges();
                auto entries = invChanges ? invChanges->entryList : nullptr;
                RE::ExtraDataList* xList = nullptr;
                if (entries)
                    for (auto entry : *entries) {
                        if (entry && eqManager && entry->extraLists && entry->object && entry->object->formID == a_formID) {
                            if (entry->extraLists->empty()) spdlog::warn("your bound object's extralist is empty!");
                            else xList = entry->extraLists->front();
                            eqManager->EquipObject(a_actor, entry->object, xList, a_count, a_slot, a_queueEquip, a_forceEquip, a_playSounds, a_applyNow);
                                break;
                        }
                    }
                else spdlog::warn("there is no inventory changes!");
            }
        }
        static void EquipItem(RE::Actor* a_actor, RE::TESBoundObject* a_boundObject, const bool a_skipAnim = false,
         uint32_t a_count = 1U, bool a_queueEquip = true, bool a_forceEquip = false, bool a_playSounds = true, bool a_applyNow = false,
         const RE::BGSEquipSlot *a_slot = (const RE::BGSEquipSlot *)nullptr, const bool a_skip3D = false) {
            if (a_actor) {
                SkipEquipAnimation(a_actor, a_skipAnim, 0, a_skip3D);
                auto eqManager = RE::ActorEquipManager::GetSingleton();
            //    auto invChanges = a_actor->GetInventoryChanges();
            //    auto entries = invChanges ? invChanges->entryList : nullptr;
            //    RE::ExtraDataList* xList = nullptr;
            //    if (entries)
            //        for (auto entry : *entries) {
            //            if (entry && eqManager && entry->extraLists) {
            //                if (entry->extraLists->empty()) spdlog::warn("your bound object's extralist is empty!");
            //                else xList = entry->extraLists->front();
            //                    break;
            //            }
            //        }
            //    else spdlog::warn("there is no inventory changes!");
                eqManager->EquipObject(a_actor, a_boundObject, nullptr, a_count, a_slot, a_queueEquip, a_forceEquip, a_playSounds, a_applyNow);
            }
        }
        static void UnEquipItem(RE::Actor* a_actor, const bool a_isLeft, const bool a_soundPlay, const bool a_forced = false, const bool a_immediately = false,
         const bool a_skipAnim = false, const bool a_skip3D = false)
        {
            if (a_actor) {
                SkipEquipAnimation(a_actor, a_skipAnim, 0, a_skip3D);
                auto eData = a_actor->GetEquippedEntryData(a_isLeft);
                auto obj = eData ? eData->object : nullptr;
                auto boundObj = obj ? obj->As<RE::TESBoundObject>() : nullptr;
                auto xList = ExtraDataUtil::FindWornExtraList(a_actor, boundObj, a_isLeft);
                auto eqManager = RE::ActorEquipManager::GetSingleton();
                if (boundObj && eqManager)
                    eqManager->UnequipObject(a_actor, boundObj, xList, 1u, nullptr, !a_immediately, a_forced, a_soundPlay, a_immediately, nullptr);
            }
        }
        static void CastSpell(RE::SpellItem* a_spell, RE::Actor* a_actor, RE::TESObjectREFR *a_target, RE::Actor *a_blameActor, 
         float a_magnitudeOverride = -1.f, const bool a_noHitEffectArt = false, const float a_effectiveness = 1.f, const bool a_hostileEffectivenessOnly = false)
        {
            if (a_actor && a_spell) {
                if (a_spell->effects[0] && a_magnitudeOverride < 0.f) a_magnitudeOverride = a_spell->effects[0]->GetMagnitude();
                if (auto mCaster = a_actor->GetMagicCaster(RE::MagicSystem::CastingSource::kInstant); mCaster) {
                    mCaster->CastSpellImmediate(a_spell, a_noHitEffectArt, a_target, a_effectiveness, a_hostileEffectivenessOnly, a_magnitudeOverride, a_blameActor);
                }
            }
        }
        static float GetAttackDamage(RE::Actor* a_attacker, RE::Actor* a_target)
        {
            float damage = 0.f;
            if (a_attacker && a_target && a_attacker->GetAttackingWeapon()) {
                RE::HitData hitData;
                hitData.Populate(a_attacker, a_target, a_attacker->GetAttackingWeapon());
                damage = hitData.totalDamage;
            } return damage;
        }
        static float GetWeaponAttackDamage(RE::Actor* a_attacker, RE::Actor* a_target, RE::TESObjectWEAP* a_weapon)
        {
            float damage = 0.f;
            if (a_attacker && a_target && a_weapon) {
                if (auto weaponIE = GetInventoryEntryDataForBoundObject(a_attacker, a_weapon); weaponIE) {
                    RE::HitData hitData;
                    hitData.Populate(a_attacker, a_target, weaponIE);
                    damage = hitData.totalDamage;
                }
            } return damage;
        }
        template <typename T>
        static T GetNearCombatTargets(RE::Actor* a_this, const float a_distance, const bool a_orderFromNearest = false) {
            T nearTargets; nearTargets;
            if (a_this && a_this->IsInCombat()) {
                auto allyCombatGroup = a_this->GetCombatGroup();
                if (!allyCombatGroup) return nearTargets;
                auto enemyCombatGroupArray = allyCombatGroup->targets;
                nearTargets.reserve(enemyCombatGroupArray.size());
                for (auto& enemyCombatGroup : enemyCombatGroupArray) {
                    if (auto target = enemyCombatGroup.targetHandle.get().get(); target) {
                        if (target->GetPosition().GetDistance(a_this->GetPosition()) <= a_distance) {
                            nearTargets.emplace_back(target);
                        }
                    }
                }
                if (a_orderFromNearest) {
                    std::sort(nearTargets.begin(), nearTargets.end(), 
                        [&](const auto& a, const auto& b) {
                            return a->GetPosition().GetDistance(a_this->GetPosition()) < 
                                   b->GetPosition().GetDistance(a_this->GetPosition());
                        }
                    );
                }
            }
            return nearTargets;
        }
        template <typename T>
        static T GetNearCombatTargetHandles(RE::Actor* a_this, const float a_distance, const bool a_orderFromNearest = false) {
            T nearTargets; nearTargets.clear();
            if (a_this && a_this->IsInCombat()) {
                auto allyCombatGroup = a_this->GetCombatGroup();
                if (!allyCombatGroup) return nearTargets;
                auto enemyCombatGroupArray = allyCombatGroup->targets;
                nearTargets.reserve(enemyCombatGroupArray.size());
                for (auto& enemyCombatGroup : enemyCombatGroupArray) {
                    if (auto target = enemyCombatGroup.targetHandle.get().get(); target) {
                        if (target->GetPosition().GetDistance(a_this->GetPosition()) <= a_distance) {
                            nearTargets.emplace_back(enemyCombatGroup.targetHandle);
                        }
                    }
                }
                if (a_orderFromNearest) {
                    std::sort(nearTargets.begin(), nearTargets.end(), 
                        [&](const RE::ActorHandle& a, const RE::ActorHandle& b) {
                            auto aRaw = a.get().get();
                            auto bRaw = b.get().get();
                            return aRaw->GetPosition().GetDistance(a_this->GetPosition()) < 
                                   bRaw->GetPosition().GetDistance(a_this->GetPosition());
                        }
                    );
                }
            }
            return nearTargets;
        }
    };

    struct Spell
    {
        static void SetMagnitude(RE::SpellItem* a_spell, const float a_magnitude) 
        {
            if (a_spell && a_spell->effects[0])
                a_spell->effects[0]->effectItem.magnitude = a_magnitude;
        }
        static void SetDuration(RE::SpellItem* a_spell, const uint8_t a_duration) 
        {
            if (a_spell && a_spell->effects[0])
                a_spell->effects[0]->effectItem.duration = a_duration;
        }
    };

    struct Poison
    {
        static RE::AlchemyItem* GetEquippedObjPoison(RE::Actor* a_actor, const bool a_isLeft = false)
        {
            if (a_actor) {
                if (auto eData = a_actor->GetEquippedEntryData(a_isLeft); eData) {
                    auto xList = eData->IsPoisoned() ? eData->extraLists : nullptr;
                    if (xList) return GetPoison(xList);
                }
            } return nullptr;
        }
        static RE::AlchemyItem* GetPoison(RE::BSSimpleList<RE::ExtraDataList *>* a_xList)
        {
            if (a_xList && !a_xList->empty()) {
                for (auto xData : *a_xList) {
                    if (xData)
                        if (auto xPoison = xData->GetByType<RE::ExtraPoison>(); auto poison = xPoison ? xPoison->poison : nullptr) {
                            return poison;
                        }
                }
            } return nullptr;
        }
    };

    struct Enchantment
    {
        //  setters
        static void EnchantEquippedWeapon(RE::Actor* a_actor, RE::EnchantmentItem* a_ench, const float a_charge = 500.f, const bool a_isLeft = false, const bool a_removeOnUnequip = false)
        {
            if (!a_actor || !a_ench) return;
            if (auto eData = a_actor->GetEquippedEntryData(a_isLeft); auto xList = eData ? eData->extraLists : nullptr) {
                if (xList) return EnchantItem(xList, a_ench, a_charge, a_removeOnUnequip);
            }
        }
        static void DisEnchantEquippedWeapon(RE::Actor* a_actor, const bool a_isLeft = false, const bool a_defaultEnch = false)
        {
            if (auto eData = a_actor->GetEquippedEntryData(a_isLeft); auto obj = a_actor->GetEquippedObject(a_isLeft)) {
                if (auto weap = obj->As<RE::TESObjectWEAP>(); weap) {
                    if (a_defaultEnch && weap->formEnchanting) {
                        weap->formEnchanting = nullptr;
                        weap->amountofEnchantment = 0;
                    }
                    if (auto xList = eData->extraLists; xList) {
                        return DisEnchantItem(xList);
                    }
                }
            }
        }
        static void ChargeEquippedWeapon(RE::Actor* a_actor, const float a_charge, const bool a_isLeft = false)
        {
            if (a_actor && a_actor->AsActorValueOwner()) {
                float maxCharge = 0.f;
                if (auto eData = a_actor->GetEquippedEntryData(a_isLeft); auto xList = eData ? eData->extraLists : nullptr) {
                    if (eData->object && eData->object->As<RE::TESObjectWEAP>()) {
                        maxCharge = eData->object->As<RE::TESObjectWEAP>()->amountofEnchantment;
                    } for (auto xData : *xList) {
                        if (auto xEnch = xData->GetByType<RE::ExtraEnchantment>(); xEnch) {
                            maxCharge = (float)xEnch->charge - 1.f;
                        }
                        if (auto xCharge = xData->GetByType<RE::ExtraCharge>(); xCharge) {
                            float sum = xCharge->charge + a_charge;
                            if (sum < 0.f) sum = 0.f;
                            xCharge->charge = sum >= maxCharge ? maxCharge : sum;
                                break;
                        }
                    }
                }
                const auto av = a_isLeft ? RE::ActorValue::kLeftItemCharge : RE::ActorValue::kRightItemCharge;
                const float sum = a_charge + a_actor->AsActorValueOwner()->GetActorValue(av);
                const float charge = sum >= maxCharge ? maxCharge : sum;
                a_actor->AsActorValueOwner()->SetActorValue(av, charge);
            }
        }
        static void ChargeInventoryWeapon(RE::Actor* a_actor, RE::TESBoundObject* a_weap, const float a_charge)
        {
            if (!a_actor || !a_weap) return;

            const auto actorHandle = a_actor->GetHandle();
            const auto weaponFormID = a_weap->formID;
            AsyncUtil::TaskManager::GetSingleton().AddDelayedTask(0.f, [actorHandle, weaponFormID, a_charge]() {
                auto actor = actorHandle.get().get();
                auto weaponForm = RE::TESForm::LookupByID(weaponFormID);
                auto weapon = weaponForm ? weaponForm->As<RE::TESBoundObject>() : nullptr;
                if (!actor || !weapon) return;

                auto invChanges = actor->GetInventoryChanges();
                if (auto entries = invChanges ? invChanges->entryList : nullptr; entries && !entries->empty())
                    for (auto entry : *entries) {
                        if (entry && entry->object == weapon && entry->object->IsWeapon())
                            ChargeWeapon(entry, a_charge);
                    }
            });
        }
        static void ChargeWeapon(RE::InventoryEntryData* a_eData, const float a_charge)
        {
            if (a_eData && a_eData->extraLists && !a_eData->extraLists->empty()) {
                float maxCharge = 0.f;
                auto xList = a_eData->extraLists;
                if (a_eData->object && a_eData->object->As<RE::TESObjectWEAP>()) {
                    maxCharge = a_eData->object->As<RE::TESObjectWEAP>()->amountofEnchantment;
                } for (auto xData : *xList) {
                    if (xData) {
                        if (auto xEnch = xData->GetByType<RE::ExtraEnchantment>(); xEnch) {
                            maxCharge = xEnch->charge;
                        }
                        if (auto xCharge = xData->GetByType<RE::ExtraCharge>(); xCharge) {
                            float sum = xCharge->charge + a_charge;
                            if (sum < 0.f) sum = 0.f;
                            xCharge->charge = sum > maxCharge ? maxCharge : sum;
                                break;
                        }
                    }
                }
            }
        }
        
        static void EnchantInventoryWeapon(RE::Actor* a_actor, RE::TESBoundObject* a_weap, RE::EnchantmentItem* a_ench, const float a_charge, const bool a_removeOnUnequip = false)
        {
            if (!a_actor || !a_ench || !a_weap) return;

            auto invChanges = a_actor->GetInventoryChanges();
            auto entries = invChanges ? invChanges->entryList : nullptr;
            RE::BSSimpleList<RE::ExtraDataList *>* xList = nullptr;
            if (entries && !entries->empty())
                for (auto entry : *entries) {
                    if (entry && entry->object && entry->object->IsWeapon() && entry->object == a_weap) {
                        xList = entry->extraLists;
                    }
                } if (xList) return EnchantItem(xList, a_ench, a_charge, a_removeOnUnequip);
        }
        static void EnchantItem(RE::BSSimpleList<RE::ExtraDataList *>* a_xList, RE::EnchantmentItem* a_ench, const float a_charge = 500.f, const bool a_removeOnUnequip = false)
        {
            if (!a_xList || a_xList->empty() || !a_ench) return;

            bool isEnchanted = false;
            bool isCharged = false;
            for (auto xData : *a_xList) {
                if (xData) {
                    if (auto xEnch = xData->GetByType<RE::ExtraEnchantment>(); xEnch) {
                        xEnch->enchantment = a_ench;
                        xEnch->charge = a_charge;
                        xEnch->removeOnUnequip = a_removeOnUnequip;
                        isEnchanted = true;
                    } if (auto xCharge = xData->GetByType<RE::ExtraCharge>(); xCharge) {
                        xCharge->charge = a_charge;
                        isCharged = true;
                    }
                }
            }
            if (!isEnchanted)
                for (auto xData : *a_xList) {
                    auto newEnch = RE::BSExtraData::Create<RE::ExtraEnchantment>();
                    newEnch->enchantment = a_ench;
                    newEnch->charge = a_charge;
                    newEnch->removeOnUnequip = a_removeOnUnequip;
                //    RE::ExtraEnchantment* newEnch = new RE::ExtraEnchantment(a_ench, a_charge, a_removeOnUnequip);
                //    RE::ExtraEnchantment newEnch(a_ench, a_charge, a_removeOnUnequip);    //  causing crashes
                    if (xData) {
                        xData->Add(newEnch);
                        break;
                    }
                }
            if (!isCharged)
                for (auto xData : *a_xList) {
                //    RE::ExtraCharge* newCharge = new RE::ExtraCharge();
                    RE::ExtraCharge* newCharge = RE::BSExtraData::Create<RE::ExtraCharge>();
                    newCharge->charge = a_charge;
                    if (xData) {
                        xData->Add(newCharge);
                        break;
                    }
                }
        }
        static void DisEnchantInventoryWeapon(RE::Actor* a_actor, RE::TESBoundObject* a_boundObj)
        {
            if (a_actor) {
                auto invChanges = a_actor->GetInventoryChanges();
                auto entries = invChanges->entryList;
                RE::BSSimpleList<RE::ExtraDataList *>* xList = nullptr;
                for (auto entry : *entries) {
                    if (entry && entry->object && entry->object->IsWeapon() && entry->object == a_boundObj) {
                        xList = entry->extraLists;
                    }
                } if (xList) return DisEnchantItem(xList);
            }
        }
        static void DisEnchantItem(RE::BSSimpleList<RE::ExtraDataList *>* a_xList)
        {
            if (a_xList) {
                for (auto xData : *a_xList) {
                    if (xData) {
                        if (xData->HasType<RE::ExtraEnchantment>())
                            xData->RemoveByType(RE::ExtraDataType::kEnchantment);
                        if (xData->HasType<RE::ExtraCharge>())
                            xData->RemoveByType(RE::ExtraDataType::kCharge);
                    }
                }
            }
        }
        //  getters
        static RE::ExtraCharge* GetExtraCharge(RE::ExtraDataList* a_xList)
        {
            return a_xList ? a_xList->GetByType<RE::ExtraCharge>() : nullptr;
        }
        static RE::ExtraEnchantment* GetExtraEnchantment(RE::ExtraDataList* a_xList)
        {
            return a_xList ? a_xList->GetByType<RE::ExtraEnchantment>() : nullptr;
        }
        static RE::EnchantmentItem* GetEnchantment(RE::ExtraDataList* a_xList)
        {
            auto xEnch = GetExtraEnchantment(a_xList);
            return xEnch ? xEnch->enchantment : nullptr;
        }
        static float GetEnchantmentCharge(RE::ExtraDataList* a_xList)
        {
            auto xEnch = GetExtraCharge(a_xList);
            return xEnch ? xEnch->charge : 0.f;
        }
        static EnchantmentItem* GetRefItemEnchantment(RE::TESObjectREFR* a_refr)
        {
            return GetEnchantment(a_refr ? &a_refr->extraList : nullptr);
        }
        static RE::EnchantmentItem* GetInventoryItemEnchantment(RE::Actor* a_actor, RE::TESBoundObject* a_boundObj, const bool a_baseEnchPrior = false)
        {
            RE::EnchantmentItem* formEnch = nullptr;
            RE::EnchantmentItem* ench = nullptr;
            auto entry = ExtraDataUtil::GetInventoryEntry(a_actor, a_boundObj);
            if (entry && entry->object && entry->object->IsWeapon()) {
                if (auto eForm = entry->object->As<RE::TESEnchantableForm>())
                    formEnch = eForm->formEnchanting;

                if (auto identityList = ExtraDataUtil::FindExtraListWithUniqueID(a_actor, entry->object))
                    ench = GetEnchantment(identityList);

                if (!ench && entry->extraLists) {
                    for (auto* xList : *entry->extraLists) {
                        if (ench = GetEnchantment(xList); ench)
                            break;
                    }
                }
            }
            if (a_baseEnchPrior) return formEnch ? formEnch : ench;
            else return ench ? ench : formEnch;
        }
        static RE::EnchantmentItem* GetEquippedWeaponEnchantment(RE::Actor* a_actor, const bool a_isLeft = false, const bool a_baseEnchPrior = false)
        {
            auto obj = a_actor ? a_actor->GetEquippedObject(a_isLeft) : nullptr;
            auto boundObj = obj ? obj->As<RE::TESBoundObject>() : nullptr;
            return GetInventoryItemEnchantment(a_actor, boundObj, a_baseEnchPrior);
        }
        static float GetRefItemCharge(RE::TESObjectREFR* a_refr)
        {
            return GetEnchantmentCharge(a_refr ? &a_refr->extraList : nullptr);
        }
        static float GetInventoryItemCharge(RE::Actor* a_actor, RE::TESBoundObject* a_boundObj)
        {
            auto entry = ExtraDataUtil::GetInventoryEntry(a_actor, a_boundObj);
            if (!entry || !entry->extraLists)
                return 0.f;

            if (auto identityList = ExtraDataUtil::FindExtraListWithUniqueID(a_actor, entry->object)) {
                if (const float charge = GetEnchantmentCharge(identityList); charge > 0.f)
                    return charge;
                if (auto enchantment = GetExtraEnchantment(identityList); enchantment && enchantment->charge > 0.f)
                    return enchantment->charge;
            }

            for (auto* xList : *entry->extraLists) {
                if (const float charge = GetEnchantmentCharge(xList); charge > 0.f)
                    return charge;
                if (auto enchantment = GetExtraEnchantment(xList); enchantment && enchantment->charge > 0.f)
                    return enchantment->charge;
            }
            return 0.f;
        }
        static float GetEquippedWeaponCharge(RE::Actor* a_actor, const bool a_isLeft = false)
        {
            float charge = 0.f;
            if (a_actor && a_actor->AsActorValueOwner()) {
                const auto av = a_isLeft ? RE::ActorValue::kLeftItemCharge : RE::ActorValue::kRightItemCharge;
                charge = a_actor->AsActorValueOwner()->GetActorValue(av);
            } return charge;
        }
    };

    struct Sound
    {
        static RE::BSSoundHandle PlaySound(RE::BGSSoundDescriptorForm* a_sound, RE::NiAVObject* a_source, const float a_volume = 1.f, const uint16_t a_fadeInDuration = 0)
        {
            RE::BSSoundHandle handle;
            if (a_sound && a_source) {
                auto audioManager = RE::BSAudioManager::GetSingleton();
                if (audioManager) {
                    audioManager->GetSoundHandle(handle, a_sound->soundDescriptor);
                    handle.SetObjectToFollow(a_source);
                    handle.SetVolume(a_volume);
                }

                if (a_fadeInDuration != 0u)
                    handle.FadeInPlay(a_fadeInDuration);
                else
                    handle.Play();
            }
            return handle;
        }
        static void PlaySound(RE::BGSSoundDescriptorForm* a_sound, RE::BSSoundHandle& a_handle, RE::NiAVObject* a_source, const float a_volume = 1.f, const uint16_t a_fadeInDuration = 0)
        {
            if (a_sound && a_source) {
                if (a_handle.IsValid() && a_handle.IsPlaying()) a_handle.Stop();

                auto audioManager = RE::BSAudioManager::GetSingleton();
                if (audioManager) {
                    audioManager->GetSoundHandle(a_handle, a_sound->soundDescriptor);
                    a_handle.SetObjectToFollow(a_source);
                    a_handle.SetVolume(a_volume);
                }

                if (a_fadeInDuration != 0u)
                    a_handle.FadeInPlay(a_fadeInDuration);
                else
                    a_handle.Play();
            }
        }
    };

    struct Transform
    {
        static void TranslateTo(RE::BSScript::IVirtualMachine *vm, RE::VMStackID stackID, RE::TESObjectREFR *object, float afX, float afY, float afZ, float afAngleX, float afAngleY, float afAngleZ, float afSpeed, float afMaxRotationSpeed)
        {
            using func_t = decltype(TranslateTo);
            REL::Relocation<func_t> func{RELOCATION_ID(55706, 56237)};
            func(vm, stackID, object, afX, afY, afZ, afAngleX, afAngleY, afAngleZ, afSpeed, afMaxRotationSpeed);
        }

        static float InterpAngleTo(float a_current, float a_target, float a_deltaTime, float a_interpSpeed)
        {
            if (a_interpSpeed <= 0.f)
            {
                return a_target;
            }

            const float distance = MathUtil::Angle::NormalRelativeAngle(a_target - a_current);

            if (distance * distance < FLT_EPSILON)
            {
                return a_target;
            }

            const float delta = distance * Clamp(a_deltaTime * a_interpSpeed, 0.f, 1.f);

            return a_current + delta;
        }

        static float Clamp(float value, float min, float max)
        {
            return value < min ? min : value < max ? value
                                                   : max;
        }
    };
}

namespace AnimUtil
{
    struct Idle
    {
            static bool Play(RE::TESIdleForm* idle, RE::Actor* actor, RE::DEFAULT_OBJECT action, RE::Actor* target)
            {
            if (actor && actor->GetActorRuntimeData().currentProcess)
            {
                typedef bool (*func_t)(RE::AIProcess *, RE::Actor *, RE::DEFAULT_OBJECT, RE::TESIdleForm *, bool, bool, RE::Actor *);
                REL::Relocation<func_t> func{RELOCATION_ID(38290, 39256)};
                return func(actor->GetActorRuntimeData().currentProcess, actor, action, idle, true, true, target);
            }
            return false;
            }
    };
}

namespace FormUtil
{
    struct Parse
    {
            static RE::TESForm *GetFormFromMod(uint32_t formid,std::string modname)
            {
            if (!modname.length() || !formid)
                return nullptr;
            RE::TESDataHandler *dh = RE::TESDataHandler::GetSingleton();
            return dh->LookupForm(formid, modname); 

            }

            static RE::TESForm *GetFormFromMod(std::string modname, std::string formIDString)
            {
                if (formIDString.length() == 0) return nullptr; 

                uint32_t formID = std::stoi(formIDString, 0, 16); 
                return GetFormFromMod(formID,modname); 
            } 

        //    static RE::TESForm *GetFormFromConfigString(std::string str, std::string_view delimiter)
        //    {
        //        std::vector<std::string> splitData = Util::String::Split(str, delimiter); 
        //        if (splitData.size() < 2) return nullptr;  
        //        return GetFormFromMod(splitData[1], splitData[0]);
        //    }
        //    static RE::TESForm *GetFormFromConfigString(std::string str)
        //    {
        //        return GetFormFromConfigString(str, "~"sv); 
        //    }
            static RE::FormID GetFormIDFromMod(uint32_t relativeFormID, std::string modName)
            {
                auto *dataHandler = TESDataHandler::GetSingleton();

                if (!dataHandler)
                return -1;

                return dataHandler->LookupFormID(relativeFormID, modName);
            }

            static RE::FormID GetFormIDFromMod(std::string relativeFormIDString, std::string modName)
            {
                if (relativeFormIDString.length() == 0) return -1; 


                uint32_t relativeFormID = std::stoi(relativeFormIDString,  0, 16); 
                return GetFormIDFromMod(relativeFormID, modName); 
            }

        //    static RE::FormID GetFormIDFromConfigString(std::string str, std::string_view delimiter)
        //    {
        //        std::vector<std::string> splitData = Util::String::Split(str, delimiter); 
        //        if (splitData.size() < 2) return -1; 
        //        return GetFormIDFromMod(splitData[0], splitData[1]);
        //    }
        //    static RE::FormID GetFormIDFromConfigString(std::string str)
        //    {
        //        return GetFormIDFromConfigString(str, "~"sv); 
        //    }

    };

    struct Quest 
    {
        public:
            static BGSBaseAlias *FindAliasByName(std::string_view name, TESQuest *owningQuest)
            {
                RE::BSWriteLockGuard AliasLock{owningQuest->aliasAccessLock};
                for (auto *alias : owningQuest->aliases)
                {
                std::string aliasName = alias->aliasName.c_str();
                if (aliasName == name)
                    return alias;
                }
                return nullptr;
            }
    };
}
namespace NifUtil
{
    struct Node
        {
            static NiAVObject* Clone(NiAVObject* original)
            {
                typedef NiAVObject* (*func_t)(NiAVObject* avObj);
                REL::Relocation<func_t> func{ RELOCATION_ID(68835, 70187) };
                return func(original);
            }
            static RE::NiAVObject* GetNiObject(
                RE::NiNode*              a_root,
                const RE::BSFixedString& a_name)
            {
                return a_root->GetObjectByName(a_name);
            }

            static void AttachToNode(
                RE::NiAVObject* a_object,
                RE::NiNode*     a_node)
            {
                if (a_object->parent != a_node)
                {
                    a_node->AttachChild(a_object, true);
                }
            }

            static std::vector<BSGeometry*> GetAllGeometries(RE::NiAVObject* root)
            {
                std::vector<BSGeometry*> geometries; 
                RE::BSVisit::TraverseScenegraphGeometries(root, [&](BSGeometry* geom)-> RE::BSVisit::BSVisitControl 
                {
                    geometries.emplace_back(geom); 
                    return RE::BSVisit::BSVisitControl::kContinue;
                }
                ); 
                return geometries;
            }

        };
    struct Armature
    {
        static RE::NiNode* GetActorNode(RE::Actor* actor, std::string nodeName)
        {
                auto root = actor->Get3D();
                if (!root) return nullptr;

                auto bone = root->GetObjectByName(nodeName);
                if (!bone) return nullptr;

                auto node = bone->AsNode();
                if (!node) return nullptr;

                return node;
        }

        static void AttachToNode(RE::NiAVObject* obj, RE::Actor* actor, std::string nodeName)
        {
            auto* node = GetActorNode(actor, nodeName);
            if (node)
            {
                node->AttachChild(obj, true);
                SKSE::log::info("Object Attached");
            }
        }
    };
}

namespace HookUtil
{
    template <class T, std::size_t VTableSize>
    class InstanceHook
    {
        static_assert(VTableSize > 0, "VTableSize should be bigger than 0");
        static_assert(std::is_polymorphic_v<T>, "T should be polymorphic");

    public:
        T*    target   = nullptr;
        void* userData = nullptr;

        static InstanceHook* Create(T* a_target)
        {
            if (!a_target) return nullptr;
            if (auto* existing = From(a_target)) return existing;

            auto* ctx = new InstanceHook(a_target);
            {
                WriteLocker lock(RegistryMutex());
                Registry().emplace(a_target, ctx);
            }
            return ctx;
        }

        static InstanceHook* GetOrCreate(T* a_target)
        {
            if (auto* existing = From(a_target)) return existing;
            return Create(a_target);
        }

        static InstanceHook* From(T* a_target)
        {
            if (!a_target) return nullptr;

            InstanceHook* ctx = nullptr;
            bool stale = false;
            {
                ReadLocker lock(RegistryMutex());
                auto& reg = Registry();
                auto it = reg.find(a_target);
                if (it == reg.end()) return nullptr;
                ctx = it->second;
                stale = !ctx->IsAlive(a_target);
            }
            if (stale) {
                Destroy(a_target);
                return nullptr;
            }
            return ctx;
        }

        static void Destroy(T* a_target)
        {
            if (!a_target) return;

            InstanceHook* ctx = nullptr;
            {
                WriteLocker lock(RegistryMutex());
                auto& reg = Registry();
                auto it = reg.find(a_target);
                if (it == reg.end()) return;
                ctx = it->second;
                reg.erase(it);
            }
            ctx->Remove();
            delete ctx;
        }

        static void Destroy(InstanceHook* a_ctx)
        {
            if (!a_ctx) return;

            {
                WriteLocker lock(RegistryMutex());
                auto& reg = Registry();
                auto it = reg.find(a_ctx->target);
                if (it != reg.end() && it->second == a_ctx)
                    reg.erase(it);
            }
            a_ctx->Remove();
            delete a_ctx;
        }

        template <std::size_t Slot, class Fn>
        InstanceHook* Hook(Fn a_hook)
        {
            static_assert(Slot < VTableSize, "Slot >= VTableSize");
            vtableCopy[Slot] = reinterpret_cast<void*>(a_hook);
            return this;
        }

        void Apply()
        {
            if (applied || !target) return;
            *reinterpret_cast<void***>(target) = vtableCopy;
            applied = true;
        }

        void Remove()
        {
            if (!applied) return;
            if (*reinterpret_cast<void***>(target) == vtableCopy)
                *reinterpret_cast<void***>(target) = originalVtable;
            applied = false;
        }

        template <class Fn, std::size_t Slot>
        Fn Original() const
        {
            static_assert(Slot < VTableSize, "Slot >= VTableSize");
            return reinterpret_cast<Fn>(originals[Slot]);
        }

        template <class Fn, std::size_t Slot, class... Args>
        decltype(auto) Call(Args&&... args) const
        {
            return Original<Fn, Slot>()(std::forward<Args>(args)...);
        }

    private:
        explicit InstanceHook(T* a_target)
            : target(a_target)
        {
            originalVtable = *reinterpret_cast<void***>(a_target);
            vtableCopy = new void*[VTableSize + 1] + 1;
            std::memcpy(vtableCopy - 1, originalVtable - 1, (VTableSize + 1) * sizeof(void*));
            std::memcpy(originals, originalVtable, VTableSize * sizeof(void*));
        }

        ~InstanceHook()
        {
            Remove();
            delete[] (vtableCopy - 1);
        }

        InstanceHook(const InstanceHook&) = delete;
        InstanceHook& operator=(const InstanceHook&) = delete;

        [[nodiscard]] bool IsAlive(T* a_target) const
        {
            if (target != a_target) return false;
            const auto currentVtable = *reinterpret_cast<void***>(a_target);
            return applied ? currentVtable == vtableCopy : currentVtable == originalVtable;
        }

        static std::unordered_map<T*, InstanceHook*>& Registry()
        {
            static std::unordered_map<T*, InstanceHook*> reg;
            return reg;
        }
        static Lock& RegistryMutex()
        {
            static Lock mutex;
            return mutex;
        }

        void** originalVtable = nullptr;
        void*  originals[VTableSize];
        void** vtableCopy = nullptr;
        bool   applied = false;
    };
}