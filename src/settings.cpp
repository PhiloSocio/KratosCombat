#include "settings.h"
#include "SKSEMenuFramework.h"
#include "util.h"

#ifdef KRATOS_COMBAT_3
    #include "RelicManager.h"
#else
    #include "MainKratosCombat.h"
#endif

namespace
{
    constexpr float kDegreesToRadians = 0.017453292f;
    constexpr float kRadiansToDegrees = 57.2957795f;

    std::atomic_bool menuApplyQueued = false;
    std::atomic_bool pendingSettingsWrite = false;
    std::atomic_bool pendingEquipmentChange = false;
    std::atomic_bool pendingRageChange = false;

    void QueueMenuSettingsApply(const bool a_equipmentChanged, const bool a_rageChanged)
    {
        pendingSettingsWrite.store(true, std::memory_order_release);
        if (a_equipmentChanged)
            pendingEquipmentChange.store(true, std::memory_order_release);
        if (a_rageChanged)
            pendingRageChange.store(true, std::memory_order_release);

        bool expected = false;
        if (!menuApplyQueued.compare_exchange_strong(expected, true, std::memory_order_acq_rel))
            return;

        AsyncUtil::TaskManager::GetSingleton().AddDelayedTask(0.f, []() {
            menuApplyQueued.store(false, std::memory_order_release);

            const bool applyEquipment = pendingEquipmentChange.exchange(false, std::memory_order_acq_rel);
            const bool applyRage = pendingRageChange.exchange(false, std::memory_order_acq_rel);
            const bool saveSettings = pendingSettingsWrite.exchange(false, std::memory_order_acq_rel);

#ifdef KRATOS_COMBAT_3
            if (applyEquipment)
                RelicManager::GetSingleton()->OnConfigClose();
            if (applyRage)
                RelicManager::GetSingleton()->OnRageConfigChanged();
#else
            if (applyEquipment)
                WeaponIdentify::WeaponCheck(true);
#endif
            if (saveSettings)
                Config::CheckConfig(true);
        });
    }

    std::filesystem::path GetGameRoot()
    {
        std::array<wchar_t, 32768> executablePath{};
        const DWORD length = GetModuleFileNameW(nullptr, executablePath.data(), static_cast<DWORD>(executablePath.size()));

        if (length > 0 && length < executablePath.size())
            return std::filesystem::path{ executablePath.data() }.parent_path();

        std::error_code error;
        auto root = std::filesystem::current_path(error);
        return error ? std::filesystem::path{ L"." } : root;
    }

    void ApplyRuntimeSettings()
    {
        if (Config::gRageBarOpen && Config::gRageBarRot && Config::gRageBarPosX && Config::gRageBarPosY
            && Config::gRageBarScaleX && Config::gRageBarScaleY && Config::gRageBarTransparency)
        {
            Config::gRageBarOpen->value         = static_cast<float>(Config::RageBarOpen);
            Config::gRageBarRot->value          = static_cast<float>(Config::RageBarRot);
            Config::gRageBarPosX->value         = static_cast<float>(Config::RageBarPosX);
            Config::gRageBarPosY->value         = static_cast<float>(Config::RageBarPosY);
            Config::gRageBarScaleX->value       = static_cast<float>(Config::RageBarScaleX);
            Config::gRageBarScaleY->value       = static_cast<float>(Config::RageBarScaleY);
            Config::gRageBarTransparency->value = static_cast<float>(Config::RageBarTransparency);
        }

        if (auto player = RE::PlayerCharacter::GetSingleton(); player) {
            if (Config::RetroMoveset) {
                if (Config::RetroMovesetSpell)
                    player->AddSpell(Config::RetroMovesetSpell);
                else
                    spdlog::error("You trying to open Retro Blades of Chaos moveset but don't have the updated esp!");
            } else if (Config::RetroMovesetSpell) {
                player->RemoveSpell(Config::RetroMovesetSpell);
            }
        }

        if (Config::DebugModeOpen) {
            spdlog::set_level(spdlog::level::trace);
            spdlog::debug("Debug mode enabled");
        } else {
            spdlog::set_level(spdlog::level::info);
            spdlog::info("Debug mode closed");
        }
    }

    void __stdcall RenderSettings()
    {
        using namespace ImGuiMCP;

        bool changed = false;
        bool equipmentChanged = false;
        bool rageChanged = false;

        auto floatSlider = [&](const char* a_label, float& a_value, const float a_min, const float a_max, const char* a_format = "%.2f") -> bool {
            PushID(a_label);
            Text("%s", a_label);
            SetNextItemWidth(-1.f);
            const bool valueChanged = SliderFloat("##value", &a_value, a_min, a_max, a_format);
            PopID();
            changed |= valueChanged;
            return valueChanged;
        };
        auto intSlider = [&](const char* a_label, int& a_value, const int a_min, const int a_max) -> bool {
            PushID(a_label);
            Text("%s", a_label);
            SetNextItemWidth(-1.f);
            const bool valueChanged = SliderInt("##value", &a_value, a_min, a_max);
            PopID();
            changed |= valueChanged;
            return valueChanged;
        };
        auto checkbox = [&](const char* a_label, bool& a_value) -> bool {
            PushID(a_label);
            const bool valueChanged = Checkbox(a_label, &a_value);
            PopID();
            changed |= valueChanged;
            return valueChanged;
        };
        auto combo = [&](const char* a_label, int* a_value, const char* const a_items[], const int a_itemCount) -> bool {
            PushID(a_label);
            Text("%s", a_label);
            SetNextItemWidth(-1.f);
            const bool valueChanged = Combo("##value", a_value, a_items, a_itemCount);
            PopID();
            changed |= valueChanged;
            return valueChanged;
        };
        auto keybind = [&](const char* a_label, uint32_t& a_key) {
            PushID(a_label);
            Text("%s", a_label);
            int value = static_cast<int32_t>(a_key);
            SetNextItemWidth(-1.f);
            if (InputInt("##value", &value)) {
                a_key = static_cast<uint32_t>(value);
                changed = true;
            }
            PopID();
        };

        BeginChild("##KratosCombatSettings", ImVec2(0.f, 0.f), ImGuiChildFlags_Border);

        Text("KRATOS COMBAT");
        SameLine();
        TextDisabled("GAMEPLAY CONFIGURATION");
        TextDisabled("Weapon systems, Spartan Rage, visuals and controls");
        Separator();

        if (BeginTabBar("##KratosCombatTabs", ImGuiTabBarFlags_None)) {
            if (BeginTabItem("Combat")) {
                if (BeginTable("##CombatTable", 2, ImGuiTableFlags_BordersInnerV | ImGuiTableFlags_SizingStretchSame | ImGuiTableFlags_PadOuterX)) {
                    TableNextColumn();
                    SeparatorText("Damage");
                    floatSlider("Barehanded damage multiplier", Config::BarehandedDamageMult, 0.f, 10.f, "%.1f");
                    floatSlider("Throwing damage multiplier", Config::ThrowingDamageMult, 0.f, 10.f, "%.1f");

                    SeparatorText("Charge");
                    floatSlider("Enchantment magnitude", Config::ChargeMagnitude, 1.1f, 3.f, "%.1f");
                    int chargeHitCount = static_cast<int>(Config::ChargeHitCount);
                    if (intSlider("Hits before charge reset", chargeHitCount, 1, 9))
                        Config::ChargeHitCount = static_cast<uint32_t>(chargeHitCount);

                    TableNextColumn();
                    SeparatorText("Throwing");
                    floatSlider("Throw speed", Config::ThrowSpeed, 1000.f, 12000.f, "%.0f cm/s");

                    float throwRotationSpeed = Config::ThrowRotationSpeed * kRadiansToDegrees;
                    if (floatSlider("Throw rotation speed", throwRotationSpeed, 0.f, 4096.f, "%.0f deg/s")) {
                        Config::ThrowRotationSpeed = throwRotationSpeed * kDegreesToRadians;
                        changed = true;
                    }

                    float throwRotationSpeedM = Config::ThrowRotationSpeedM * kRadiansToDegrees;
                    if (floatSlider("Power throw rotation speed", throwRotationSpeedM, 0.f, 4096.f, "%.0f deg/s")) {
                        Config::ThrowRotationSpeedM = throwRotationSpeedM * kDegreesToRadians;
                        changed = true;
                    }
                    EndTable();
                }
                EndTabItem();
            }

            if (BeginTabItem("Recall")) {
                if (BeginTable("##RecallTable", 2, ImGuiTableFlags_BordersInnerV | ImGuiTableFlags_SizingStretchSame | ImGuiTableFlags_PadOuterX)) {
                    TableNextColumn();
                    SeparatorText("Arrival behaviour");
                    floatSlider("Arrival time", Config::ArrivalTime, 0.24f, 2.f, "%.2f s");
                    floatSlider("Catching threshold", Config::CatchingTreshold, 3.f, 30.f, "%.0f cm");
                    floatSlider("Arrival angle snap", Config::ArrivalAngleSnap, 0.f, 1.f, "%.2f");
                    float mjolnirDelay = Config::MjolnirArrivingDelay.value_or(0.f);
                    if (floatSlider("Mjolnir arrival delay", mjolnirDelay, 0.f, 1.f, "%.2f s")) {
                        Config::MjolnirArrivingDelay = mjolnirDelay > 0.005f ? std::optional<float>{ mjolnirDelay } : std::nullopt;
                        changed = true;
                    }
                    checkbox("Disable damage while arriving", Config::DontDamageWhileArrive);

                    SeparatorText("Arrival speed");
                    floatSlider("Maximum arrival speed", Config::MaxArrivalSpeed, 1000.f, 12000.f, "%.0f cm/s");
                    floatSlider("Minimum arrival speed", Config::MinArrivalSpeed, 0.f, 2400.f, "%.0f cm/s");

                    TableNextColumn();
                    SeparatorText("Rotation");
                    float arrivalRotationSpeed = Config::ArrivalRotationSpeed * kRadiansToDegrees;
                    if (floatSlider("Arrival rotation speed", arrivalRotationSpeed, 0.f, 2048.f, "%.0f deg/s")) {
                        Config::ArrivalRotationSpeed = arrivalRotationSpeed * kDegreesToRadians;
                        changed = true;
                    }
                    float arrivalRotationSpeedM = Config::ArrivalRotationSpeedM * kRadiansToDegrees;
                    if (floatSlider("Power arrival rotation speed", arrivalRotationSpeedM, 0.f, 2048.f, "%.0f deg/s")) {
                        Config::ArrivalRotationSpeedM = arrivalRotationSpeedM * kDegreesToRadians;
                        changed = true;
                    }
                    float arrivalRoadCurve = std::asin(std::clamp(Config::ArrivalRoadCurveMagnitude, -1.f, 1.f)) * kRadiansToDegrees;
                    if (floatSlider("Arrival road curve", arrivalRoadCurve, 0.f, 90.f, "%.0f deg")) {
                        Config::ArrivalRoadCurveMagnitude = std::sin(arrivalRoadCurve * kDegreesToRadians);
                        changed = true;
                    }

                    SeparatorText("Axe impact angle");
                    float maxAxeStuckAngle = Config::MaxAxeStuckAngle * kRadiansToDegrees;
                    if (floatSlider("Maximum stuck angle", maxAxeStuckAngle, 0.f, 360.f, "%.0f deg")) {
                        Config::MaxAxeStuckAngle = maxAxeStuckAngle * kDegreesToRadians;
                        changed = true;
                    }
                    float minAxeStuckAngle = Config::MinAxeStuckAngle * kRadiansToDegrees;
                    if (floatSlider("Minimum stuck angle", minAxeStuckAngle, 0.f, 360.f, "%.0f deg")) {
                        Config::MinAxeStuckAngle = minAxeStuckAngle * kDegreesToRadians;
                        changed = true;
                    }
                    EndTable();
                }
                EndTabItem();
            }

            if (BeginTabItem("Relics")) {
                if (BeginTable("##RelicsTable", 2, ImGuiTableFlags_BordersInnerV | ImGuiTableFlags_SizingStretchSame | ImGuiTableFlags_PadOuterX)) {
                    TableNextColumn();
                    SeparatorText("Equipment registration");
                    static constexpr const char* relicTypes[] = {
                        "None", "Leviathan Axe", "Blades of Chaos", "Draupnir Spear", "Blade of Olympus", "Mjolnir", "Trident"
                    };
                    if (Config::SpecialWeapon) {
                        int specialWeapon = std::clamp(static_cast<int>(Config::SpecialWeapon->value), 0, static_cast<int>(std::size(relicTypes)) - 1);
                        if (combo("Special weapon", &specialWeapon, relicTypes, static_cast<int>(std::size(relicTypes)))) {
                            Config::SpecialWeapon->value = static_cast<float>(specialWeapon);
                            changed = true;
                            equipmentChanged = true;
                        }
                    }

                    static constexpr const char* shieldTypes[] = {
                        "None", "Guardian Shield", "Dauntless Shield", "Stone Wall Shield", "Shatter Star Shield", "Onslaught Shield"
                    };
                    if (Config::SpecialShield) {
                        int specialShield = std::clamp(static_cast<int>(Config::SpecialShield->value), 0, static_cast<int>(std::size(shieldTypes)) - 1);
                        if (combo("Special shield", &specialShield, shieldTypes, static_cast<int>(std::size(shieldTypes)))) {
                            Config::SpecialShield->value = static_cast<float>(specialShield);
                            changed = true;
                            equipmentChanged = true;
                        }
                    }

                    SeparatorText("Blades of Chaos");
                    checkbox("Retro moveset", Config::RetroMoveset);
                    TextDisabled("Requires the updated Blades of Chaos plugin assets.");

                    TableNextColumn();
                    SeparatorText("Draupnir");
                    floatSlider("Explosion interval", Config::DraupnirExplosionsInterval, 0.1f, 1.6f, "%.2f s");
                    int draupnirSpearCount = static_cast<int>(Config::DraupnirSpearCount + 1u);
                    if (intSlider("Explodable spear count", draupnirSpearCount, 1, 9))
                        Config::DraupnirSpearCount = static_cast<uint32_t>(draupnirSpearCount - 1);
                    TextDisabled("Maximum count: 9 spears.");
                    EndTable();
                }
                EndTabItem();
            }

            if (BeginTabItem("Spartan Rage")) {
                if (BeginTable("##RageTable", 2, ImGuiTableFlags_BordersInnerV | ImGuiTableFlags_SizingStretchSame | ImGuiTableFlags_PadOuterX)) {
                    TableNextColumn();
                    SeparatorText("Rage configuration");
                    static constexpr const char* rageTypes[] = { "Fury", "Valor", "Wrath", "Legacy" };
                    int rageType = std::clamp(static_cast<int>(Config::RageType), 0, 3);
                    if (combo("Rage type", &rageType, rageTypes, static_cast<int>(std::size(rageTypes)))) {
                        Config::RageType = static_cast<uint8_t>(rageType);
                        changed = true;
                        rageChanged = true;
                    }
                    if (Config::RageLimit) {
                        if (floatSlider("Rage limit", Config::RageLimit->value, 60.f, 6000.f, "%.0f")) {
                            changed = true;
                            rageChanged = true;
                        }
                    }
                    if (Config::RageBuffRate) {
                        if (floatSlider("Rage increase rate", Config::RageBuffRate->value, 1.f, 600.f, "%.0f")) {
                            changed = true;
                            rageChanged = true;
                        }
                    }
                    if (Config::RageDamageRate) {
                        if (floatSlider("Rage decrease rate", Config::RageDamageRate->value, 1.f, 600.f, "%.0f")) {
                            changed = true;
                            rageChanged = true;
                        }
                    }
                    if (Config::RageAmount) {
                        if (floatSlider("Current rage", Config::RageAmount->value, 0.f, 6000.f, "%.0f")) {
                            changed = true;
                            rageChanged = true;
                        }
                    }

                    TableNextColumn();
                    SeparatorText("Rage bar");
                    checkbox("Show rage bar", Config::RageBarOpen);
                    int rageBarX = static_cast<int>(Config::RageBarPosX);
                    if (intSlider("Position X", rageBarX, 0, 3840))
                        Config::RageBarPosX = static_cast<uint32_t>(rageBarX);
                    int rageBarY = static_cast<int>(Config::RageBarPosY);
                    if (intSlider("Position Y", rageBarY, 0, 2160))
                        Config::RageBarPosY = static_cast<uint32_t>(rageBarY);
                    int rageBarScaleX = static_cast<int>(Config::RageBarScaleX);
                    if (intSlider("Width", rageBarScaleX, 1, 200))
                        Config::RageBarScaleX = static_cast<uint32_t>(rageBarScaleX);
                    int rageBarScaleY = static_cast<int>(Config::RageBarScaleY);
                    if (intSlider("Height", rageBarScaleY, 1, 200))
                        Config::RageBarScaleY = static_cast<uint32_t>(rageBarScaleY);
                    int rageBarRotation = static_cast<int>(Config::RageBarRot);
                    if (intSlider("Rotation", rageBarRotation, 0, 359))
                        Config::RageBarRot = static_cast<uint32_t>(rageBarRotation);
                    int rageBarTransparency = static_cast<int>(Config::RageBarTransparency);
                    if (intSlider("Transparency", rageBarTransparency, 0, 100))
                        Config::RageBarTransparency = static_cast<uint32_t>(rageBarTransparency);
                    EndTable();
                }
                EndTabItem();
            }

            if (BeginTabItem("Trails & Input")) {
                if (BeginTable("##TrailsInputTable", 2, ImGuiTableFlags_BordersInnerV | ImGuiTableFlags_SizingStretchSame | ImGuiTableFlags_PadOuterX)) {
                    TableNextColumn();
                    SeparatorText("Weapon trails");
                    checkbox("Enable trails", Config::DrawTrails);
                    checkbox("Use Precision trails", Config::UsePrecisionTrails);
                    floatSlider("Trail color intensity", Config::TrailColorScaleMult, 0.f, 2.f, "%.2f");
                    floatSlider("Trail lifetime multiplier", Config::TrailLifetimeMult, 0.2f, 2.f, "%.2f");

                    static constexpr const char* trailColors[] = {
                        "White", "Ice Blue", "Sky Blue", "Blue", "Yellow", "Gold", "Silver"
                    };
                    int leviathanTrailColor = std::clamp(static_cast<int>(Config::TrailColorIndexLeviathan), 0, 6);
                    if (combo("Leviathan trail color", &leviathanTrailColor, trailColors, static_cast<int>(std::size(trailColors)))) {
                        Config::TrailColorIndexLeviathan = static_cast<uint32_t>(leviathanTrailColor);
                        changed = true;
                    }
                    int mjolnirTrailColor = std::clamp(static_cast<int>(Config::TrailColorIndexMjolnir), 0, 6);
                    if (combo("Mjolnir trail color", &mjolnirTrailColor, trailColors, static_cast<int>(std::size(trailColors)))) {
                        Config::TrailColorIndexMjolnir = static_cast<uint32_t>(mjolnirTrailColor);
                        changed = true;
                    }
                    int draupnirTrailColor = std::clamp(static_cast<int>(Config::TrailColorIndexDraupnir), 0, 6);
                    if (combo("Draupnir trail color", &draupnirTrailColor, trailColors, static_cast<int>(std::size(trailColors)))) {
                        Config::TrailColorIndexDraupnir = static_cast<uint32_t>(draupnirTrailColor);
                        changed = true;
                    }

                    TableNextColumn();
                    SeparatorText("Keybindings");
                    keybind("Weapon call", Config::AxeCallKey);
                    keybind("Aim", Config::AimKey);
                    keybind("Runic", Config::RunicKey);
                    keybind("Finisher", Config::FinisherKey);
                    keybind("Medium distance", Config::MediumDistanceKey);
                    keybind("Long distance", Config::LongDistanceKey);
                    keybind("Power attack", Config::PowerAttackKey);
                    TextDisabled("Enter Skyrim input scan codes. Use -1 to unbind.");
                    EndTable();
                }
                EndTabItem();
            }

            if (BeginTabItem("System")) {
                SeparatorText("Runtime status");
                Text("SKSEMenuFramework: %s", SKSEMenuFramework::IsInstalled() ? "installed" : "not detected");
                Text("Advanced Weapon Throwing: %s", Config::IsAdvancedThrowingInstalled ? "installed" : "not installed");
                Text("Precision: %s", Config::IsPrecisionInstalled ? "installed" : "not installed");
                checkbox("Verbose logging", Config::DebugModeOpen);
                SeparatorText("Appearance");
                TextWrapped("Kratos Combat follows the active SKSEMenuFramework theme. Install a theme preset through SKSEMenuFramework Themes to change the menu palette.");
                TextDisabled("Settings are saved to Data/SKSE/Plugins/KratosCombat.ini.");
                EndTabItem();
            }
            EndTabBar();
        }

        EndChild();

        if (changed)
            QueueMenuSettingsApply(equipmentChanged, rageChanged);
    }
}

std::filesystem::path Config::GetConfigPath()
{
    return GetGameRoot() / L"Data" / L"SKSE" / L"Plugins" / L"KratosCombat.ini";
}
std::filesystem::path Config::GetLegacyDefaultConfigPath()
{
    return GetGameRoot() / L"Data" / L"MCM" / L"Config" / L"KratosCombat" / L"Settings.ini";
}
std::filesystem::path Config::GetLegacyUserConfigPath()
{
    return GetGameRoot() / L"Data" / L"MCM" / L"Settings" / L"KratosCombat.ini";
}

void Config::ReadStringSetting(CSimpleIniA& a_ini, const char* a_sectionName, const char* a_settingName, std::string& a_setting)
{
    if (const char* value = a_ini.GetValue(a_sectionName, a_settingName))
        a_setting = value;
    // else spdlog::warn("string setting {} can't found for reading!", a_settingName);
}
void Config::ReadFloatSetting(CSimpleIniA& a_ini, const char* a_sectionName, const char* a_settingName, float& a_setting)
{
    if (a_ini.GetValue(a_sectionName, a_settingName))
        a_setting = static_cast<float>(a_ini.GetDoubleValue(a_sectionName, a_settingName));
}
void Config::ReadIntSetting(CSimpleIniA& a_ini, const char* a_sectionName, const char* a_settingName, uint32_t& a_setting)
{
    if (const char* value = a_ini.GetValue(a_sectionName, a_settingName)) {
        if (std::strncmp(value, "0x", 2) == 0) {
            a_setting = static_cast<uint32_t>(std::strtoul(value, nullptr, 16));
        } else {
            const double parsed = a_ini.GetDoubleValue(a_sectionName, a_settingName);
            a_setting = parsed < 0.0
                ? static_cast<uint32_t>(static_cast<int32_t>(parsed))
                : static_cast<uint32_t>(parsed);
        }
    }
}
void Config::ReadBoolSetting(CSimpleIniA& a_ini, const char* a_sectionName, const char* a_settingName, bool& a_setting)
{
    if (a_ini.GetValue(a_sectionName, a_settingName))
        a_setting = a_ini.GetBoolValue(a_sectionName, a_settingName);
}
void Config::WriteStringSetting(CSimpleIniA& a_ini, const char* a_sectionName, const char* a_settingName, const std::string& a_setting)
{
    a_ini.SetValue(a_sectionName, a_settingName, a_setting.c_str(), nullptr, true);
//    const char* bFound = nullptr;
//    bFound = a_ini.GetValue(a_sectionName, a_settingName);
//    if (bFound) {
//        spdlog::debug("string setting {} is writed as {}", a_settingName, bFound);
//    } else spdlog::warn("string setting {} can't be found for writing!", a_settingName);
}
void Config::WriteFloatSetting(CSimpleIniA& a_ini, const char* a_sectionName, const char* a_settingName, const float a_setting)
{
    a_ini.SetDoubleValue(a_sectionName, a_settingName, a_setting, nullptr, true);
}
void Config::WriteIntSetting(CSimpleIniA& a_ini, const char* a_sectionName, const char* a_settingName, const uint32_t a_setting, const bool a_isHex)
{
    if (a_isHex) {
        char hexString[16];
        snprintf(hexString, sizeof(hexString), "0x%X", a_setting);
        a_ini.SetValue(a_sectionName, a_settingName, hexString, nullptr, true);
    } else {
        a_ini.SetDoubleValue(a_sectionName, a_settingName, a_setting, nullptr, true);
    }
//    const char* bFound = nullptr;
//    bFound = a_ini.GetValue(a_sectionName, a_settingName);
//    if (bFound) {
//        spdlog::debug("int setting {} is writed as {}", a_settingName, bFound);
//    } else spdlog::warn("int setting {} can't be found for writing!", a_settingName);
}
void Config::WriteBoolSetting(CSimpleIniA& a_ini, const char* a_sectionName, const char* a_settingName, const bool a_setting)
{
    a_ini.SetBoolValue(a_sectionName, a_settingName, a_setting, nullptr, true);
}

void Config::ReadConfig(std::filesystem::path a_path)
{
    CSimpleIniA ini;
    ini.SetUnicode();
    if (ini.LoadFile(a_path.string().c_str()) < 0)
        return;

    ReadFloatSetting(ini, "Main", "fBarehandedDamageMult", BarehandedDamageMult);
    ReadFloatSetting(ini, "Main", "fThrowingDamageMult", ThrowingDamageMult);
    ReadFloatSetting(ini, "Main", "fThrowSpeed", ThrowSpeed);
    ReadFloatSetting(ini, "Main", "fThrowRotationSpeed", ThrowRotationSpeed);
    ReadFloatSetting(ini, "Main", "fThrowRotationSpeedM", ThrowRotationSpeedM);
    ReadFloatSetting(ini, "Main", "fArrivalTime", ArrivalTime);
    ReadFloatSetting(ini, "Main", "fArrivalRotationSpeed", ArrivalRotationSpeed);
    ReadFloatSetting(ini, "Main", "fArrivalRotationSpeedM", ArrivalRotationSpeedM);
    ReadFloatSetting(ini, "Main", "fArrivalRotationX", ArrivalRotationX);
    ReadFloatSetting(ini, "Main", "fArrivalRotationY", ArrivalRotationY);
    ReadFloatSetting(ini, "Main", "fArrivalRotationZ", ArrivalRotationZ);
    ReadFloatSetting(ini, "Main", "fArrivalRoadCurveMagnitude", ArrivalRoadCurveMagnitude);
    ReadFloatSetting(ini, "Main", "fCatchingTreshold", CatchingTreshold);
    ReadFloatSetting(ini, "Main", "fArrivalAngleSnap", ArrivalAngleSnap);
    float mjolnirArrivingDelay = 0.f;
    ReadFloatSetting(ini, "Main", "fMjolnirArrivingDelay", mjolnirArrivingDelay);
    MjolnirArrivingDelay = mjolnirArrivingDelay > 0.005f ? std::optional<float>{ std::min(mjolnirArrivingDelay, 3.f) } : std::nullopt;
    ReadFloatSetting(ini, "Main", "fMaxArrivalSpeed", MaxArrivalSpeed);
    ReadFloatSetting(ini, "Main", "fMinArrivalSpeed", MinArrivalSpeed);
    ReadFloatSetting(ini, "Main", "fMaxAxeStuckAngle", MaxAxeStuckAngle);
    ReadFloatSetting(ini, "Main", "fMinAxeStuckAngle", MinAxeStuckAngle);
    ReadBoolSetting(ini, "Main", "bReturnHProjectileAfterLoops", ReturnHProjectileAfterLoops);
    ReadBoolSetting(ini, "Main", "bDontHitWhileArriving", DontDamageWhileArrive);
    ReadBoolSetting(ini, "Main", "bRetroMoveset", RetroMoveset);
    ReadIntSetting(ini, "Main", "iChargeHitCount", ChargeHitCount);
    ReadFloatSetting(ini, "Main", "fChargeMagnitude", ChargeMagnitude);
    ReadIntSetting(ini, "Main", "iDraupnirExplodableCount", DraupnirSpearCount);
    ReadFloatSetting(ini, "Main", "fDraupnirExplosionsInterval", DraupnirExplosionsInterval);

    ReadBoolSetting(ini, "Trails", "bDrawTrails", DrawTrails);
    ReadBoolSetting(ini, "Trails", "bUsePrecisionTrails", UsePrecisionTrails);
    ReadFloatSetting(ini, "Trails", "fTrailColorMult", TrailColorScaleMult);
    ReadFloatSetting(ini, "Trails", "fTrailLifetimeMult", TrailLifetimeMult);
    ReadIntSetting(ini, "Trails", "uTrailColorIndexLeviathan", TrailColorIndexLeviathan);
    ReadIntSetting(ini, "Trails", "uTrailColorIndexMjolnir", TrailColorIndexMjolnir);
    ReadIntSetting(ini, "Trails", "uTrailColorIndexDraupnir", TrailColorIndexDraupnir);

    uint32_t rageType = RageType;
    ReadIntSetting(ini, "Rage", "uRageType", rageType);
    RageType = static_cast<uint8_t>(rageType);
    ReadBoolSetting(ini, "Rage", "bRageBarOpen", RageBarOpen);
    ReadIntSetting(ini, "Rage", "uRageBarRot", RageBarRot);
    ReadIntSetting(ini, "Rage", "uRageBarPosX", RageBarPosX);
    ReadIntSetting(ini, "Rage", "uRageBarPosY", RageBarPosY);
    ReadIntSetting(ini, "Rage", "uRageBarScaleX", RageBarScaleX);
    ReadIntSetting(ini, "Rage", "uRageBarScaleY", RageBarScaleY);
    ReadIntSetting(ini, "Rage", "uRageBarTransparency", RageBarTransparency);

    ReadIntSetting(ini, "Keybindings", "iAxeCallKey", AxeCallKey);
    ReadIntSetting(ini, "Keybindings", "iAimKey", AimKey);
    ReadIntSetting(ini, "Keybindings", "iRunicKey", RunicKey);
    ReadIntSetting(ini, "Keybindings", "iFinisherKey", FinisherKey);
    ReadIntSetting(ini, "Keybindings", "iMediumDistanceKey", MediumDistanceKey);
    ReadIntSetting(ini, "Keybindings", "iLongDistanceKey", LongDistanceKey);
    ReadIntSetting(ini, "Keybindings", "iPowerAttackKey", PowerAttackKey);

    ReadBoolSetting(ini, "Misc", "bDebugModeOpen", DebugModeOpen);

    ReadIntSetting(ini, "Registration", "uRegisteredLeviathanID", registeredLeviathanID);
    ReadIntSetting(ini, "Registration", "uRegisteredBladeOfChaosID", registeredBladeOfChaosID);
    ReadIntSetting(ini, "Registration", "uRegisteredLBladeOfChaosID", registeredLBladeOfChaosID);
    ReadIntSetting(ini, "Registration", "uRegisteredDraupnirID", registeredDraupnirID);
    ReadIntSetting(ini, "Registration", "uRegisteredBladeOfOlympusID", registeredBladeOfOlympusID);
    ReadIntSetting(ini, "Registration", "uRegisteredMjolnirID", registeredMjolnirID);
    ReadIntSetting(ini, "Registration", "uRegisteredTridentID", registeredTridentID);
    ReadIntSetting(ini, "Registration", "uRegisteredGuardianShieldID", registeredGuardianShieldID);
    ReadStringSetting(ini, "Registration", "sRegisteredLeviathanFileName", registeredLeviathanFileName);
    ReadStringSetting(ini, "Registration", "sRegisteredBladeOfChaosFileName", registeredBladeOfChaosFileName);
    ReadStringSetting(ini, "Registration", "sRegisteredLBladeOfChaosFileName", registeredLBladeOfChaosFileName);
    ReadStringSetting(ini, "Registration", "sRegisteredDraupnirFileName", registeredDraupnirFileName);
    ReadStringSetting(ini, "Registration", "sRegisteredBladeOfOlympusFileName", registeredBladeOfOlympusFileName);
    ReadStringSetting(ini, "Registration", "sRegisteredMjolnirFileName", registeredMjolnirFileName);
    ReadStringSetting(ini, "Registration", "sRegisteredTridentFileName", registeredTridentFileName);
    ReadStringSetting(ini, "Registration", "sRegisteredGuardianShieldFileName", registeredGuardianShieldFileName);
}

void Config::SaveConfig()
{
    const auto path = GetConfigPath();
    std::error_code error;
    std::filesystem::create_directories(path.parent_path(), error);
    if (error) {
        spdlog::error("could not create Kratos Combat configuration directory: {}", error.message());
        return;
    }

    CSimpleIniA ini;
    ini.SetUnicode();
    ini.LoadFile(path.string().c_str());

    WriteFloatSetting(ini, "Main", "fBarehandedDamageMult", BarehandedDamageMult);
    WriteFloatSetting(ini, "Main", "fThrowingDamageMult", ThrowingDamageMult);
    WriteFloatSetting(ini, "Main", "fThrowSpeed", ThrowSpeed);
    WriteFloatSetting(ini, "Main", "fThrowRotationSpeed", ThrowRotationSpeed / kDegreesToRadians);
    WriteFloatSetting(ini, "Main", "fThrowRotationSpeedM", ThrowRotationSpeedM / kDegreesToRadians);
    WriteFloatSetting(ini, "Main", "fArrivalTime", ArrivalTime);
    WriteFloatSetting(ini, "Main", "fArrivalRotationSpeed", ArrivalRotationSpeed / kDegreesToRadians);
    WriteFloatSetting(ini, "Main", "fArrivalRotationSpeedM", ArrivalRotationSpeedM / kDegreesToRadians);
    WriteFloatSetting(ini, "Main", "fArrivalRotationX", ArrivalRotationX / kDegreesToRadians);
    WriteFloatSetting(ini, "Main", "fArrivalRotationY", ArrivalRotationY / kDegreesToRadians);
    WriteFloatSetting(ini, "Main", "fArrivalRotationZ", ArrivalRotationZ / kDegreesToRadians);
    WriteFloatSetting(ini, "Main", "fArrivalRoadCurveMagnitude", std::asin(std::clamp(ArrivalRoadCurveMagnitude, -1.f, 1.f)) / kDegreesToRadians);
    WriteFloatSetting(ini, "Main", "fCatchingTreshold", CatchingTreshold);
    WriteFloatSetting(ini, "Main", "fArrivalAngleSnap", ArrivalAngleSnap);
    WriteFloatSetting(ini, "Main", "fMjolnirArrivingDelay", MjolnirArrivingDelay.value_or(0.f));
    WriteFloatSetting(ini, "Main", "fMaxArrivalSpeed", MaxArrivalSpeed);
    WriteFloatSetting(ini, "Main", "fMinArrivalSpeed", MinArrivalSpeed);
    WriteFloatSetting(ini, "Main", "fMaxAxeStuckAngle", MaxAxeStuckAngle / kDegreesToRadians);
    WriteFloatSetting(ini, "Main", "fMinAxeStuckAngle", MinAxeStuckAngle / kDegreesToRadians);
    WriteBoolSetting(ini, "Main", "bReturnHProjectileAfterLoops", ReturnHProjectileAfterLoops);
    WriteBoolSetting(ini, "Main", "bDontHitWhileArriving", DontDamageWhileArrive);
    WriteBoolSetting(ini, "Main", "bRetroMoveset", RetroMoveset);
    WriteIntSetting(ini, "Main", "iChargeHitCount", ChargeHitCount);
    WriteFloatSetting(ini, "Main", "fChargeMagnitude", ChargeMagnitude);
    WriteIntSetting(ini, "Main", "iDraupnirExplodableCount", DraupnirSpearCount + 1u);
    WriteFloatSetting(ini, "Main", "fDraupnirExplosionsInterval", DraupnirExplosionsInterval);

    WriteBoolSetting(ini, "Trails", "bDrawTrails", DrawTrails);
    WriteBoolSetting(ini, "Trails", "bUsePrecisionTrails", UsePrecisionTrails);
    WriteFloatSetting(ini, "Trails", "fTrailColorMult", TrailColorScaleMult);
    WriteFloatSetting(ini, "Trails", "fTrailLifetimeMult", TrailLifetimeMult);
    WriteIntSetting(ini, "Trails", "uTrailColorIndexLeviathan", TrailColorIndexLeviathan);
    WriteIntSetting(ini, "Trails", "uTrailColorIndexMjolnir", TrailColorIndexMjolnir);
    WriteIntSetting(ini, "Trails", "uTrailColorIndexDraupnir", TrailColorIndexDraupnir);

    WriteIntSetting(ini, "Rage", "uRageType", RageType);
    WriteBoolSetting(ini, "Rage", "bRageBarOpen", RageBarOpen);
    WriteIntSetting(ini, "Rage", "uRageBarRot", RageBarRot);
    WriteIntSetting(ini, "Rage", "uRageBarPosX", RageBarPosX);
    WriteIntSetting(ini, "Rage", "uRageBarPosY", RageBarPosY);
    WriteIntSetting(ini, "Rage", "uRageBarScaleX", RageBarScaleX);
    WriteIntSetting(ini, "Rage", "uRageBarScaleY", RageBarScaleY);
    WriteIntSetting(ini, "Rage", "uRageBarTransparency", RageBarTransparency);

    WriteIntSetting(ini, "Keybindings", "iAxeCallKey", AxeCallKey);
    WriteIntSetting(ini, "Keybindings", "iAimKey", AimKey);
    WriteIntSetting(ini, "Keybindings", "iRunicKey", RunicKey);
    WriteIntSetting(ini, "Keybindings", "iFinisherKey", FinisherKey);
    WriteIntSetting(ini, "Keybindings", "iMediumDistanceKey", MediumDistanceKey);
    WriteIntSetting(ini, "Keybindings", "iLongDistanceKey", LongDistanceKey);
    WriteIntSetting(ini, "Keybindings", "iPowerAttackKey", PowerAttackKey);
    WriteBoolSetting(ini, "Misc", "bDebugModeOpen", DebugModeOpen);

    WriteIntSetting(ini, "Registration", "uRegisteredLeviathanID", registeredLeviathanID, true);
    WriteIntSetting(ini, "Registration", "uRegisteredBladeOfChaosID", registeredBladeOfChaosID, true);
    WriteIntSetting(ini, "Registration", "uRegisteredLBladeOfChaosID", registeredLBladeOfChaosID, true);
    WriteIntSetting(ini, "Registration", "uRegisteredDraupnirID", registeredDraupnirID, true);
    WriteIntSetting(ini, "Registration", "uRegisteredBladeOfOlympusID", registeredBladeOfOlympusID, true);
    WriteIntSetting(ini, "Registration", "uRegisteredMjolnirID", registeredMjolnirID, true);
    WriteIntSetting(ini, "Registration", "uRegisteredTridentID", registeredTridentID, true);
    WriteIntSetting(ini, "Registration", "uRegisteredGuardianShieldID", registeredGuardianShieldID, true);
    WriteStringSetting(ini, "Registration", "sRegisteredLeviathanFileName", registeredLeviathanFileName);
    WriteStringSetting(ini, "Registration", "sRegisteredBladeOfChaosFileName", registeredBladeOfChaosFileName);
    WriteStringSetting(ini, "Registration", "sRegisteredLBladeOfChaosFileName", registeredLBladeOfChaosFileName);
    WriteStringSetting(ini, "Registration", "sRegisteredDraupnirFileName", registeredDraupnirFileName);
    WriteStringSetting(ini, "Registration", "sRegisteredBladeOfOlympusFileName", registeredBladeOfOlympusFileName);
    WriteStringSetting(ini, "Registration", "sRegisteredMjolnirFileName", registeredMjolnirFileName);
    WriteStringSetting(ini, "Registration", "sRegisteredTridentFileName", registeredTridentFileName);
    WriteStringSetting(ini, "Registration", "sRegisteredGuardianShieldFileName", registeredGuardianShieldFileName);

    auto temporaryPath = path;
    temporaryPath += L".tmp";
    if (ini.SaveFile(temporaryPath.string().c_str()) < 0) {
        spdlog::error("could not write Kratos Combat configuration");
        return;
    }

    if (!MoveFileExW(temporaryPath.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        std::filesystem::remove(temporaryPath, error);
        spdlog::error("could not replace Kratos Combat configuration");
    }
}

inline void PrepareValues()
{
    Config::HitRotationZcos = std::cos(Config::HitRotationZ);
    if (Config::HitRotationZcos <= 0.001f && Config::HitRotationZcos >= -0.001f) Config::HitRotationZcos = 0.001f;

    Config::ThrowRotationSpeed *= kDegreesToRadians;
    Config::ThrowRotationSpeedM *= kDegreesToRadians;
    Config::ArrivalRoadCurveMagnitude = std::sin(Config::ArrivalRoadCurveMagnitude * kDegreesToRadians);
    Config::ArrivalRotationSpeed *= kDegreesToRadians;
    Config::ArrivalRotationSpeedM *= kDegreesToRadians;
    Config::ArrivalRotationX *= kDegreesToRadians;
    Config::ArrivalRotationY *= kDegreesToRadians;
    Config::ArrivalRotationZ *= kDegreesToRadians;
    Config::MinAxeStuckAngle *= kDegreesToRadians;
    Config::MaxAxeStuckAngle *= kDegreesToRadians;
}

void Config::CheckConfig(const bool a_writeChanges)
{
    if (a_writeChanges) {
        SaveConfig();
        ApplyRuntimeSettings();
        return;
    }

    const auto path = GetConfigPath();
    const bool migrateLegacyConfig = !std::filesystem::exists(path);
    if (!migrateLegacyConfig) {
        ReadConfig(path);
    } else {
        ReadConfig(GetLegacyDefaultConfigPath());
        ReadConfig(GetLegacyUserConfigPath());
    }

    if (BarehandedDamageMult < 0.f) BarehandedDamageMult = 0.f;
    if (ThrowingDamageMult < 0.f) ThrowingDamageMult = 0.f;
    ThrowSpeed = std::clamp(ThrowSpeed, 1000.f, 12000.f);
    ArrivalTime = std::clamp(ArrivalTime, 0.24f, 2.f);
    DraupnirSpearCount = std::clamp(DraupnirSpearCount, 1u, 9u) - 1u;
    ArrivalRoadCurveMagnitude = std::clamp(ArrivalRoadCurveMagnitude, 0.f, 90.f);
    RageType = std::min<uint8_t>(RageType, 3u);
    TrailColorIndexLeviathan = std::min<uint32_t>(TrailColorIndexLeviathan, 6u);
    TrailColorIndexMjolnir = std::min<uint32_t>(TrailColorIndexMjolnir, 6u);
    TrailColorIndexDraupnir = std::min<uint32_t>(TrailColorIndexDraupnir, 6u);

#ifdef KRATOS_COMBAT_3
#else
    for (int i = static_cast<int>(DraupnirSpearCount); i <= 9; i++) {
        if (Draupnir::DraupnirSpearProjectiles[i] != nullptr)
            Draupnir::DraupnirSpearProjectiles[i] = nullptr;
        if (Draupnir::DraupnirSpearHitBones[i] != nullptr)
            Draupnir::DraupnirSpearHitBones[i] = nullptr;
        //  spdlog::debug("Draupnir spear {} is nullptr", i);
    }
#endif

    HMODULE hMod = GetModuleHandleA("WeaponThrowing.dll");
    IsAdvancedThrowingInstalled = hMod != nullptr;
    spdlog::debug("Advanced Weapon Throwing is {}!", IsAdvancedThrowingInstalled ? "installed" : "not installed");

    PrepareValues();
    if (migrateLegacyConfig)
        SaveConfig();
    ApplyRuntimeSettings();
    spdlog::info("Kratos Combat's configurations checked.");
}

void Config::RegisterMenu()
{
    if (!SKSEMenuFramework::IsInstalled()) {
        spdlog::info("SKSEMenuFramework not found; settings remain available through KratosCombat.ini");
        return;
    }

    SKSEMenuFramework::SetSection("KratosCombat");
    SKSEMenuFramework::AddSectionItem("Settings", RenderSettings);
    spdlog::info("Registered Kratos Combat settings menu");
}

bool Config::CheckForms()
{
    bool found = true;
    auto dataHandler = RE::TESDataHandler::GetSingleton();
    if (!dataHandler) {spdlog::error("can't get data handler!!"); return false;}

    RetroMovesetSpell = dataHandler->LookupForm<RE::SpellItem>(0x811, Config::BladesOfChaosModESP);

    //  Globals
    SpecialWeapon = dataHandler->LookupForm<RE::TESGlobal>(0x82B, Config::KratosCombatESP);
    SpecialShield = dataHandler->LookupForm<RE::TESGlobal>(0x82C, Config::KratosCombatESP);
    if (!SpecialWeapon || !SpecialShield) {spdlog::error("Can't find Special Equipment globals"); found = false;}

    RageLimit       = dataHandler->LookupForm<RE::TESGlobal>(0x831, Config::KratosCombatESP);
    RageAmount      = dataHandler->LookupForm<RE::TESGlobal>(0x82E, Config::KratosCombatESP);
    RageBuffRate    = dataHandler->LookupForm<RE::TESGlobal>(0x82F, Config::KratosCombatESP);
    RageDamageRate  = dataHandler->LookupForm<RE::TESGlobal>(0x830, Config::KratosCombatESP);
    if (!RageLimit || !RageAmount || !RageBuffRate || !RageDamageRate) {spdlog::error("Can't find Rage related globals"); found = false;}

    gRageBarOpen         = dataHandler->LookupForm<RE::TESGlobal>(0x838, Config::KratosCombatESP);
    gRageBarRot          = dataHandler->LookupForm<RE::TESGlobal>(0x836, Config::KratosCombatESP);
    gRageBarPosX         = dataHandler->LookupForm<RE::TESGlobal>(0x834, Config::KratosCombatESP);
    gRageBarPosY         = dataHandler->LookupForm<RE::TESGlobal>(0x835, Config::KratosCombatESP);
    gRageBarScaleX       = dataHandler->LookupForm<RE::TESGlobal>(0x832, Config::KratosCombatESP);
    gRageBarScaleY       = dataHandler->LookupForm<RE::TESGlobal>(0x833, Config::KratosCombatESP);
    gRageBarTransparency = dataHandler->LookupForm<RE::TESGlobal>(0x837, Config::KratosCombatESP);
    if (!gRageBarOpen || !gRageBarRot || !gRageBarPosX || !gRageBarPosY || !gRageBarScaleX || !gRageBarScaleY || !gRageBarTransparency)
        {spdlog::error("Can't find RageBar related globals"); found = false;}

#ifdef KRATOS_COMBAT_3
#else
    //  The Leviathan Axe's stuff
    auto Levi = LeviathanAxe::GetSingleton();
    found = Levi->Initialize();
    //  The Blades of Chaos' stuff
    auto BoC = BladeOfChaos::GetSingleton();
    found = BoC->Initialize();
    //  The Draupnir Spear's stuff
    auto draupnir = Draupnir::GetSingleton();
    found = draupnir->Initialize();
    //  The Mjolnir's stuff
    auto mjolnir = Mjolnir::GetSingleton();
    found = mjolnir->Initialize();

#ifdef TRIDENT
    //  The Trident's stuff
    auto trident = Trident::GetSingleton();
    found = trident->Initialize();
#endif

    auto kratos = Kratos::GetSingleton();
    found = kratos->Initialize();

    LeviathanAxeKWD     = dataHandler->LookupForm<RE::BGSKeyword>(0x817, Config::KratosCombatESP);
    BladeOfChaosKWD     = dataHandler->LookupForm<RE::BGSKeyword>(0x818, Config::KratosCombatESP);
    DraupnirSpearKWD    = dataHandler->LookupForm<RE::BGSKeyword>(0x819, Config::KratosCombatESP);
    BladeOfOlympusKWD   = dataHandler->LookupForm<RE::BGSKeyword>(0x81A, Config::KratosCombatESP);
    MjolnirKWD          = dataHandler->LookupForm<RE::BGSKeyword>(0x83F, Config::KratosCombatESP);
    TridentKWD          = dataHandler->LookupForm<RE::BGSKeyword>(0x808, Config::TridentModESP);
    GuardianShieldKWD   = dataHandler->LookupForm<RE::BGSKeyword>(0x82D, Config::KratosCombatESP);
    if (LeviathanAxeKWD && BladeOfChaosKWD && DraupnirSpearKWD && BladeOfOlympusKWD && GuardianShieldKWD)
        SpecialKWDs = {Config::LeviathanAxeKWD, Config::BladeOfChaosKWD, Config::DraupnirSpearKWD, Config::BladeOfOlympusKWD, Config::MjolnirKWD, Config::TridentKWD, Config::GuardianShieldKWD};
    else {spdlog::error("Check Kratos's keyword addresses"); found = false;}
#endif

    return found;
}

std::optional<bool> APIs::Request()
{
    std::optional<bool> result;
//  if (!tdm) {
//      tdm = reinterpret_cast<TDM_API::IVTDM1*>(TDM_API::RequestPluginAPI(TDM_API::InterfaceVersion::V1));
//      if (tdm) spdlog::debug("TDM API loaded");
//      else spdlog::error("TDM API failed to load");
//  }
    if (!precision) {
        precision = reinterpret_cast<PRECISION_API::IVPrecision5*>(PRECISION_API::RequestPluginAPI(PRECISION_API::InterfaceVersion::V5));
        if (precision) {
            result = true;
            spdlog::info("Requesting Precision API ok");
        } else {
            spdlog::warn("Requesting Precision API not ok");
        }
    } else {
        result = true;
        spdlog::debug("Precision API already loaded");
    }
    return result;
}
