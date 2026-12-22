#pragma once

#include "Types.h"

using RelicIdentity = std::uint64_t;

class BaseActor;

class RelicWeapon
{
public:
    virtual ~RelicWeapon();
    explicit RelicWeapon(RE::TESBoundObject* a_object);

    RelicIdentity        relicIdentity  = 0u;
    RE::TESObjectWEAP*   weap           = nullptr;
    RE::EnchantmentItem* ench           = nullptr;
    RE::EnchantmentItem* defaultEnch    = nullptr;
    RE::AlchemyItem*     poison         = nullptr;
    RE::ExtraHotkey*     favoriteData   = nullptr;
    float*               enchMag        = nullptr;
    float                defaultEnchMag = 0.f;
    float                damage         = 0.f;
    float                length         = 0.f;

    BaseActor* owner = nullptr;
    BaseActor* wielder = nullptr;
    BaseActor* lastWielder = nullptr;

    RE::TESObjectREFR* currentReference = nullptr;
    RE::ObjectRefHandle currentReferenceHandle;
    bool isEquipped = false;

    void SetCurrentReference(RE::TESObjectREFR* a_reference)
    {
        currentReference = a_reference;
        currentReferenceHandle = a_reference ? a_reference->CreateRefHandle() : RE::ObjectRefHandle();
    }
    [[nodiscard]] bool ValidateCurrentReference()
    {
        if (!currentReference)
            return false;
        if (currentReferenceHandle.get().get() == currentReference)
            return true;
        spdlog::warn("{} dropped reference is stale, cleared", weap ? weap->GetFullName() : "relic");
        currentReference = nullptr;
        currentReferenceHandle = RE::ObjectRefHandle();
        return false;
    }

    virtual bool Initialize() = 0;
    virtual void Update() = 0;
    virtual bool IsCharged() const {return _isCharged;}
    virtual bool Charge(const uint8_t a_chargeHitCount = 1u, const float a_magnitude = 1.5f, const uint8_t a_stage = 3u, const uint8_t a_coolDown = 15u) = 0;
    virtual bool ResetCharge(float* a_magnitude, const float a_defMagnitude, const bool a_justCheck = false, const bool a_justReset = false) = 0;
    void SetWielder(BaseActor* a_actor);
    void RestoreWielderState(BaseActor* a_wielder, BaseActor* a_lastWielder);
    void SetOwner(BaseActor* a_actor);

    virtual void OnEquip(BaseActor* a_actor);
    virtual void OnMenuOpenCloseEvent(const bool a_opening) = 0;

    [[nodiscard]] virtual RelicType GetType() const = 0;
    [[nodiscard]] bool HasAbility(const RelicAbility a_ability) const { return abilities.all(a_ability); }
    [[nodiscard]] REX::EnumSet<RelicAbility, std::uint32_t> GetAbility() const { return abilities; }
    [[nodiscard]] RE::TESObjectWEAP* GetWeapon() const {return weap;}
    [[nodiscard]] BaseActor* GetOwner() const {return owner;}
    [[nodiscard]] BaseActor* GetWielder() const {return wielder;}
    [[nodiscard]] BaseActor* GetCarrier() const;
    [[nodiscard]] BaseActor* GetLastWielder() const {return lastWielder;}
    [[nodiscard]] bool IsEquipped() const {return isEquipped;}

    template <typename T>
    [[nodiscard]] T* As() noexcept
    {
        return const_cast<T*>(static_cast<const RelicWeapon*>(this)->As<T>());
    }
    template <typename T>
    [[nodiscard]] const T* As() const noexcept
    {
        static_assert(std::is_base_of_v<RelicWeapon, T>);
        static_assert(requires { T::kRequiredAbility; });
        return HasAbility(T::kRequiredAbility) ? static_cast<const T*>(this) : nullptr;
    }

    RE::SpellItem* SpellChargeCD    = nullptr;
    RE::EnchantmentItem* EnchCharge = nullptr;

    bool _isCharged = false;
    uint8_t chargeHitCount = 1;
protected:
    REX::EnumSet<RelicAbility, std::uint32_t> abilities;

};
