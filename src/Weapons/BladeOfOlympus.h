#pragma once

#include "Weapons/RelicWeapon.h"

class BladeOfOlympus : public RelicWeapon
{
public:
    explicit BladeOfOlympus(RE::TESBoundObject* a_object)
        : RelicWeapon(a_object)
    {
        Initialize();
    }

    bool Initialize() override { return weap != nullptr; }
    void Update() override {}
    bool Charge(const uint8_t = 1u, const float = 1.5f, const uint8_t = 3u, const uint8_t = 15u) override { return false; }
    bool ResetCharge(float*, const float, const bool = false, const bool = false) override { return false; }
    void OnMenuOpenCloseEvent(const bool) override {}

    RelicType GetType() const override { return RelicType::kBladeOfOlympus; }
};
