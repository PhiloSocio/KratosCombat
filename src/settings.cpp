#include "settings.h"
#include "SKSEMenuFramework.h"
#include "util.h"
#include "events.h"

#ifdef KRATOS_COMBAT_3
    #include "Actors/Kratos.h"
    #include "RelicManager.h"
#else
    #include "MainKratosCombat.h"
#endif

namespace
{
    namespace MF = SKSEMenuFramework;
    namespace Im = ImGuiMCP;

    std::atomic<AsyncUtil::TaskManager::TaskID> menuApplyTaskID = 0;
    std::atomic_bool pendingSettingsWrite = false;
    std::atomic_bool pendingEquipmentChange = false;
    std::atomic_bool pendingRageChange = false;
    std::atomic_bool pendingNPCAIChange = false;
    uint32_t* pendingKeyBinding = nullptr;

    void ApplyQueuedMenuSettings()
    {
        menuApplyTaskID.store(0, std::memory_order_release);

        const bool applyEquipment = pendingEquipmentChange.exchange(false, std::memory_order_acq_rel);
        const bool applyRage = pendingRageChange.exchange(false, std::memory_order_acq_rel);
        const bool applyNPCAI = pendingNPCAIChange.exchange(false, std::memory_order_acq_rel);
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
#ifdef KRATOS_COMBAT_3
        if (applyNPCAI)
            RelicManager::GetSingleton()->OnNPCConfigChanged();
#endif
    }

    void QueueMenuSettingsApply(const bool a_equipmentChanged, const bool a_rageChanged, const bool a_immediate = false, const bool a_npcAIChanged = false)
    {
        pendingSettingsWrite.store(true, std::memory_order_release);
        if (a_equipmentChanged)
            pendingEquipmentChange.store(true, std::memory_order_release);
        if (a_rageChanged)
            pendingRageChange.store(true, std::memory_order_release);
        if (a_npcAIChanged)
            pendingNPCAIChange.store(true, std::memory_order_release);

        auto& taskManager = AsyncUtil::TaskManager::GetSingleton();
        if (const auto previousTask = menuApplyTaskID.exchange(0, std::memory_order_acq_rel))
            taskManager.CancelTask(previousTask);
        menuApplyTaskID.store(taskManager.AddDelayedTask(a_immediate ? 0.f : 0.35f, ApplyQueuedMenuSettings), std::memory_order_release);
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

    constexpr auto kHoverTip = ImGuiMCP::ImGuiHoveredFlags_ForTooltip | ImGuiMCP::ImGuiHoveredFlags_AllowWhenDisabled;

    struct MenuChanges
    {
        bool changed = false;
        bool equipmentChanged = false;
        bool rageChanged = false;
        bool npcAIChanged = false;
    };

    struct RowLabel
    {
        bool hovered = false;
        float top = 0.f;
        float bottom = 0.f;
    };

    RowLabel hoveredLabel;

    struct CompactMenu
    {
        CompactMenu()
        {
            Im::SetWindowFontScale(0.95f);
            Im::PushStyleVar(ImGuiMCP::ImGuiStyleVar_ItemSpacing, Im::ImVec2(6.f, 3.f));
            Im::PushStyleVar(ImGuiMCP::ImGuiStyleVar_FramePadding, Im::ImVec2(4.f, 2.f));
            Im::PushStyleVar(ImGuiMCP::ImGuiStyleVar_CellPadding, Im::ImVec2(6.f, 2.f));
        }

        ~CompactMenu()
        {
            Im::PopStyleVar(3);
            Im::SetWindowFontScale(1.f);
        }

        CompactMenu(const CompactMenu&) = delete;
        CompactMenu(CompactMenu&&) = delete;
        CompactMenu& operator=(const CompactMenu&) = delete;
        CompactMenu& operator=(CompactMenu&&) = delete;
    };

    uint32_t ThemeColour(const ImGuiMCP::ImGuiCol a_slot)
    {
        return Im::GetColorU32(a_slot, 1.f);
    }

    void Icon(const unsigned a_codepoint)
    {
        static std::unordered_map<unsigned, std::string> glyphs;
        auto it = glyphs.find(a_codepoint);
        if (it == glyphs.end())
            it = glyphs.emplace(a_codepoint, FontAwesome::UnicodeToUtf8(a_codepoint)).first;

        FontAwesome::PushSolid();
        const float width = Im::CalcTextSize(it->second.c_str()).x;
        Im::PushStyleColor(ImGuiMCP::ImGuiCol_Text, ThemeColour(ImGuiMCP::ImGuiCol_HeaderHovered));
        Im::TextUnformatted(it->second.c_str());
        Im::PopStyleColor();
        FontAwesome::Pop();
        Im::SameLine(0.f, std::max(Im::GetFontSize() * 1.35f - width, 0.f) + Im::GetStyle()->ItemSpacing.x);
    }

    struct FrameMark
    {
        Im::ImVec2 start{};
        float width = 0.f;
    };

    std::vector<FrameMark> frameMarks;

    void BeginFrame()
    {
        Im::Dummy(Im::ImVec2(0.f, 3.f));
        FrameMark mark;
        mark.start = Im::GetCursorScreenPos();
        mark.width = Im::GetContentRegionAvail().x;
        frameMarks.push_back(mark);
        Im::Dummy(Im::ImVec2(0.f, 7.f));
        Im::Indent(8.f);
    }

    void EndFrame()
    {
        Im::Unindent(8.f);
        Im::Dummy(Im::ImVec2(0.f, 4.f));
        if (frameMarks.empty()) return;

        const auto mark = frameMarks.back();
        frameMarks.pop_back();
        auto* draw = Im::GetWindowDrawList();
        ImGuiMCP::ImDrawListManager::AddRect(
            draw,
            mark.start,
            Im::ImVec2(mark.start.x + mark.width, Im::GetCursorScreenPos().y),
            ThemeColour(ImGuiMCP::ImGuiCol_Border),
            4.f,
            0,
            1.f);
    }

    void PageHeader(const unsigned a_icon, const char* a_title, const char* a_note)
    {
        Icon(a_icon);
        Im::PushStyleColor(ImGuiMCP::ImGuiCol_Text, ThemeColour(ImGuiMCP::ImGuiCol_HeaderHovered));
        Im::TextUnformatted(a_title);
        Im::PopStyleColor();
        if (a_note && *a_note) {
            Im::SameLine();
            Im::TextDisabled("%s", a_note);
        }
        Im::PushStyleColor(ImGuiMCP::ImGuiCol_Separator, ThemeColour(ImGuiMCP::ImGuiCol_Separator));
        Im::Separator();
        Im::PopStyleColor();
        Im::Spacing();
    }

    bool Group(const unsigned a_icon, const char* a_title, const char* a_id, const bool a_open = true)
    {
        Icon(a_icon);
        const auto label = std::format("{}###{}", a_title, a_id);
        const auto* header = Im::GetStyleColorVec4(ImGuiMCP::ImGuiCol_Header);
        const auto* hovered = Im::GetStyleColorVec4(ImGuiMCP::ImGuiCol_HeaderHovered);
        const auto* active = Im::GetStyleColorVec4(ImGuiMCP::ImGuiCol_HeaderActive);
        if (header) Im::PushStyleColor(ImGuiMCP::ImGuiCol_Header, *header);
        if (hovered) Im::PushStyleColor(ImGuiMCP::ImGuiCol_HeaderHovered, *hovered);
        if (active) Im::PushStyleColor(ImGuiMCP::ImGuiCol_HeaderActive, *active);
        const bool open = Im::CollapsingHeader(label.c_str(), a_open ? ImGuiMCP::ImGuiTreeNodeFlags_DefaultOpen : 0);
        Im::PopStyleColor(static_cast<int>(header != nullptr) + static_cast<int>(hovered != nullptr) + static_cast<int>(active != nullptr));
        return open;
    }

    bool BeginRows(const char* a_id)
    {
        BeginFrame();
        constexpr auto flags = ImGuiMCP::ImGuiTableFlags_SizingStretchProp |
                               ImGuiMCP::ImGuiTableFlags_NoSavedSettings |
                               ImGuiMCP::ImGuiTableFlags_PadOuterX;
        if (!Im::BeginTable(a_id, 2, flags)) {
            EndFrame();
            return false;
        }
        Im::TableSetupColumn("Setting", ImGuiMCP::ImGuiTableColumnFlags_WidthStretch, 0.42f, 1);
        Im::TableSetupColumn("Value", ImGuiMCP::ImGuiTableColumnFlags_WidthStretch, 0.58f, 2);
        return true;
    }

    void EndRows()
    {
        Im::EndTable();
        EndFrame();
        Im::Spacing();
        hoveredLabel = {};
    }

    void Row(const char* a_label, const bool a_stretch = true)
    {
        Im::TableNextRow();
        Im::TableNextColumn();
        Im::AlignTextToFramePadding();
        Im::TextUnformatted(a_label);
        hoveredLabel.hovered = Im::IsItemHovered(kHoverTip);
        hoveredLabel.top = Im::GetItemRectMin().y;
        hoveredLabel.bottom = Im::GetItemRectMax().y;
        Im::TableNextColumn();
        if (a_stretch)
            Im::SetNextItemWidth(Im::GetContentRegionAvail().x);
    }

    void ShowHelpTip(const char* a_text)
    {
        Im::BeginTooltip();
        Im::PushTextWrapPos(Im::GetFontSize() * 30.f);
        Im::TextUnformatted(a_text);
        Im::PopTextWrapPos();
        Im::EndTooltip();
    }

    void Help(const char* a_text, const bool a_onControl = true)
    {
        if (!a_text || !*a_text)
            return;
        const bool controlHovered = a_onControl && Im::IsItemHovered(kHoverTip) && !Im::IsItemActive();
        Im::SameLine();
        Im::TextDisabled("(?)");
        const bool markerHovered = Im::IsItemHovered(ImGuiMCP::ImGuiHoveredFlags_AllowWhenDisabled);
        const float top = Im::GetItemRectMin().y;
        const float bottom = Im::GetItemRectMax().y;
        const bool labelHovered = hoveredLabel.hovered && hoveredLabel.top < bottom && hoveredLabel.bottom > top;
        if (controlHovered || markerHovered || labelHovered)
            ShowHelpTip(a_text);
    }

    bool FloatRow(const char* a_id, const char* a_label, float& a_value, const float a_min, const float a_max,
        const char* a_format = "%.2f", const char* a_help = nullptr)
    {
        Row(a_label);
        Im::PushID(a_id);
        const bool changed = Im::SliderFloat("###value", &a_value, a_min, a_max, a_format, ImGuiMCP::ImGuiSliderFlags_AlwaysClamp);
        Im::PopID();
        Help(a_help);
        return changed;
    }

    bool IntRow(const char* a_id, const char* a_label, int& a_value, const int a_min, const int a_max,
        const char* a_format = "%d", const char* a_help = nullptr)
    {
        Row(a_label);
        Im::PushID(a_id);
        const bool changed = Im::SliderInt("###value", &a_value, a_min, a_max, a_format, ImGuiMCP::ImGuiSliderFlags_AlwaysClamp);
        Im::PopID();
        Help(a_help);
        return changed;
    }

    bool CheckboxRow(const char* a_id, const char* a_label, bool& a_value, const char* a_help = nullptr)
    {
        Row(a_label, false);
        Im::PushID(a_id);
        const bool changed = Im::Checkbox("###value", &a_value);
        Im::PopID();
        Help(a_help);
        return changed;
    }

    bool ComboRow(const char* a_id, const char* a_label, int& a_value, const char* const a_items[], const int a_count,
        const char* a_help = nullptr)
    {
        Row(a_label);
        Im::PushID(a_id);
        const bool changed = Im::Combo("###value", &a_value, a_items, a_count);
        Im::PopID();
        Help(a_help);
        return changed;
    }

    bool ColorRow(const char* a_id, const char* a_label, RE::NiColorA& a_value, const RE::NiColorA& a_default, const char* a_help = nullptr)
    {
        Row(a_label, false);
        float color[3]{ a_value.red, a_value.green, a_value.blue };
        Im::PushID(a_id);
        Im::SetNextItemWidth(68.f);
        const bool changed = Im::ColorEdit3("###swatch", color, ImGuiMCP::ImGuiColorEditFlags_NoInputs);
        if (changed) {
            a_value.red = color[0];
            a_value.green = color[1];
            a_value.blue = color[2];
        }
        Im::SameLine();
        const bool reset = a_value.red != a_default.red || a_value.green != a_default.green || a_value.blue != a_default.blue;
        Im::BeginDisabled(!reset);
        const bool resetClicked = Im::SmallButton("Reset###reset");
        Im::EndDisabled();
        if (resetClicked) {
            a_value = a_default;
        }
        Im::PopID();
        Help(a_help ? a_help : "Click the colour swatch to open the full RGB picker. Reset restores the default colour.", false);
        return changed || resetClicked;
    }

    std::string KeyName(const uint32_t a_code)
    {
        static const std::unordered_map<uint32_t, const char*> names{
            { 0x01, "Esc" }, { 0x0E, "Backspace" }, { 0x0F, "Tab" }, { 0x1C, "Enter" }, { 0x1D, "Left Ctrl" },
            { 0x2A, "Left Shift" }, { 0x36, "Right Shift" }, { 0x38, "Left Alt" }, { 0x39, "Space" },
            { 0x3A, "Caps Lock" }, { 0x3B, "F1" }, { 0x3C, "F2" }, { 0x3D, "F3" }, { 0x3E, "F4" },
            { 0x3F, "F5" }, { 0x40, "F6" }, { 0x41, "F7" }, { 0x42, "F8" }, { 0x43, "F9" }, { 0x44, "F10" },
            { 0x57, "F11" }, { 0x58, "F12" }, { 0xC5, "Pause" }, { 0xC7, "Home" }, { 0xC8, "Up" },
            { 0xC9, "Page Up" }, { 0xCB, "Left" }, { 0xCD, "Right" }, { 0xCF, "End" }, { 0xD0, "Down" },
            { 0xD1, "Page Down" }, { 0xD2, "Insert" }, { 0xD3, "Delete" },
            { 0x02, "1" }, { 0x03, "2" }, { 0x04, "3" }, { 0x05, "4" }, { 0x06, "5" }, { 0x07, "6" },
            { 0x08, "7" }, { 0x09, "8" }, { 0x0A, "9" }, { 0x0B, "0" }, { 0x0C, "-" }, { 0x0D, "=" },
            { 0x10, "Q" }, { 0x11, "W" }, { 0x12, "E" }, { 0x13, "R" }, { 0x14, "T" }, { 0x15, "Y" },
            { 0x16, "U" }, { 0x17, "I" }, { 0x18, "O" }, { 0x19, "P" }, { 0x1E, "A" }, { 0x1F, "S" },
            { 0x20, "D" }, { 0x21, "F" }, { 0x22, "G" }, { 0x23, "H" }, { 0x24, "J" }, { 0x25, "K" },
            { 0x26, "L" }, { 0x2C, "Z" }, { 0x2D, "X" }, { 0x2E, "C" }, { 0x2F, "V" }, { 0x30, "B" },
            { 0x31, "N" }, { 0x32, "M" }
        };
        if (a_code == static_cast<uint32_t>(-1))
            return "Unbound";
        if (a_code >= 266u && a_code < 282u) {
            static constexpr const char* gamepadNames[]{ "D-pad Up", "D-pad Down", "D-pad Left", "D-pad Right", "Start", "Back", "Left Stick", "Right Stick", "Left Bumper", "Right Bumper", "A", "B", "X", "Y", "Left Trigger", "Right Trigger" };
            return std::format("Gamepad {}", gamepadNames[a_code - 266u]);
        }
        if (a_code >= 256u && a_code < 266u) {
            static constexpr const char* mouseNames[]{ "Left Mouse", "Right Mouse", "Middle Mouse", "Mouse 4", "Mouse 5", "Mouse Wheel Up", "Mouse Wheel Down", "Mouse 8", "Mouse 9", "Mouse 10" };
            return mouseNames[a_code - 256u];
        }
        if (auto it = names.find(a_code); it != names.end())
            return it->second;
        return std::format("Input 0x{:X}", a_code);
    }

    bool KeyBindingRow(const char* a_id, const char* a_label, uint32_t& a_value, const char* a_help = nullptr)
    {
        Row(a_label, false);
        Im::PushID(a_id);
        const bool waiting = pendingKeyBinding == &a_value;
        const auto buttonLabel = waiting ? "Press a key..." : KeyName(a_value);
        const bool pressed = Im::Button(buttonLabel.c_str(), Im::ImVec2(154.f, 0.f));
        if (pressed)
            pendingKeyBinding = &a_value;
        Help(waiting ? "Press a keyboard, mouse or controller input. Escape cancels." : a_help, false);
        Im::SameLine();
        const bool cleared = Im::SmallButton("Clear");
        if (cleared) {
            a_value = static_cast<uint32_t>(-1);
            pendingKeyBinding = nullptr;
        }
        Im::PopID();
        return cleared;
    }

    void FinishPage(const MenuChanges& a_changes)
    {
        if (a_changes.changed)
            QueueMenuSettingsApply(a_changes.equipmentChanged, a_changes.rageChanged, false, a_changes.npcAIChanged);
    }

    void __stdcall RenderCombat()
    {
        CompactMenu compact;
        MenuChanges changes;
        PageHeader(0xf0e7u, "COMBAT", "Damage, charging and weapon handling");

        if (Group(0xf0e7u, "Damage and charge", "combat-damage")) {
            if (BeginRows("combat-damage-rows")) {
                changes.changed |= FloatRow("barehanded-damage", "Barehanded damage multiplier", Config::BarehandedDamageMult, 0.f, 10.f, "%.1f");
                changes.changed |= FloatRow("throwing-damage", "Throwing damage multiplier", Config::ThrowingDamageMult, 0.f, 10.f, "%.1f");
                changes.changed |= FloatRow("charge-magnitude", "Enchantment magnitude", Config::ChargeMagnitude, 1.1f, 3.f, "%.1f");
                int chargeHitCount = static_cast<int>(Config::ChargeHitCount);
                if (IntRow("charge-hit-count", "Hits before charge reset", chargeHitCount, 1, 9)) {
                    Config::ChargeHitCount = static_cast<uint32_t>(chargeHitCount);
                    changes.changed = true;
                }
                EndRows();
            }
        }

        if (Group(0xf135u, "Throwing", "combat-throwing")) {
            if (BeginRows("combat-throwing-rows")) {
                changes.changed |= FloatRow("throw-speed", "Throw speed", Config::ThrowSpeed, 1000.f, 12000.f, "%.0f cm/s");
                float rotationSpeed = MathUtil::Angle::RadianToDegree(Config::ThrowRotationSpeed);
                if (FloatRow("throw-rotation", "Throw rotation speed", rotationSpeed, 0.f, 4096.f, "%.0f deg/s")) {
                    Config::ThrowRotationSpeed = MathUtil::Angle::DegreeToRadian(rotationSpeed);
                    changes.changed = true;
                }
                float powerRotationSpeed = MathUtil::Angle::RadianToDegree(Config::ThrowRotationSpeedM);
                if (FloatRow("power-throw-rotation", "Power throw rotation speed", powerRotationSpeed, 0.f, 4096.f, "%.0f deg/s")) {
                    Config::ThrowRotationSpeedM = MathUtil::Angle::DegreeToRadian(powerRotationSpeed);
                    changes.changed = true;
                }
                EndRows();
            }
        }

        if (Group(0xf1a1u, "Aim state", "combat-aim")) {
            if (BeginRows("combat-aim-rows")) {
                changes.changed |= FloatRow("aim-movement-speed", "Movement speed while aiming", Config::AimMovementSpeed, 0.f, 100.f, "%.0f");
                changes.changed |= CheckboxRow("aim-draw-crosshair", "Draw aim crosshair", Config::DrawCrosshair,
                    "Draws a distance-scaled crosshair point while the player is aiming.");
                changes.changed |= FloatRow("aim-crosshair-min-size", "Crosshair size (far)", Config::CrosshairMinDistSize, 1.f, 32.f, "%.1f");
                changes.changed |= FloatRow("aim-crosshair-max-size", "Crosshair size (near)", Config::CrosshairMaxDistSize, 1.f, 32.f, "%.1f");
                EndRows();
            }
        }
        FinishPage(changes);
    }

    void __stdcall RenderCalling()
    {
        CompactMenu compact;
        MenuChanges changes;
        PageHeader(0xf021u, "WEAPON CALLING", "Recall speed, timing, trajectory and impact behaviour");

        if (Group(0xf022u, "Incoming hostile weapons", "calling-incoming")) {
            if (BeginRows("calling-incoming-rows")) {
                changes.changed |= FloatRow("hostile-relic-impact-time", "Incoming projectile reaction window", Config::HostileRelicImpactTime, 0.1f, 3.f, "%.2f s");
                changes.changed |= FloatRow("near-hostile-relic-range", "Nearby hostile relic range", Config::NearHostileRelicRange, 50.f, 1000.f, "%.0f cm");
                changes.changed |= FloatRow("npc-incoming-catch-chance", "NPC incoming catch chance multiplier", Config::NPCIncomingCatchChanceMultiplier, 0.f, 3.f, "%.2f x");
                EndRows();
            }
        }

        if (Group(0xf021u, "Arrival behaviour", "calling-arrival")) {
            if (BeginRows("calling-arrival-rows")) {
                changes.changed |= FloatRow("arrival-time", "Arrival time", Config::ArrivalTime, 0.24f, 2.f, "%.2f s");
                changes.changed |= FloatRow("catch-threshold", "Catching threshold", Config::CatchingTreshold, 3.f, 30.f, "%.0f cm");
                changes.changed |= FloatRow("arrival-angle-snap", "Arrival angle snap", Config::ArrivalAngleSnap, 0.f, 1.f, "%.2f");
                float mjolnirDelay = Config::MjolnirArrivingDelay.value_or(0.f);
                if (FloatRow("mjolnir-delay", "Mjolnir arrival delay", mjolnirDelay, 0.f, 1.f, "%.2f s")) {
                    Config::MjolnirArrivingDelay = mjolnirDelay > 0.005f ? std::optional<float>{ mjolnirDelay } : std::nullopt;
                    changes.changed = true;
                }
                changes.changed |= CheckboxRow("no-arrive-damage", "Disable damage while arriving", Config::DontDamageWhileArrive);
                EndRows();
            }
        }

        if (Group(0xf1deu, "Arrival speed and rotation", "calling-speed")) {
            if (BeginRows("calling-speed-rows")) {
                changes.changed |= FloatRow("max-arrival-speed", "Maximum arrival speed", Config::MaxArrivalSpeed, 1000.f, 12000.f, "%.0f cm/s");
                changes.changed |= FloatRow("min-arrival-speed", "Minimum arrival speed", Config::MinArrivalSpeed, 0.f, 2400.f, "%.0f cm/s");
                float arrivalRotationSpeed = MathUtil::Angle::RadianToDegree(Config::ArrivalRotationSpeed);
                if (FloatRow("arrival-rotation-speed", "Arrival rotation speed", arrivalRotationSpeed, 0.f, 2048.f, "%.0f deg/s")) {
                    Config::ArrivalRotationSpeed = MathUtil::Angle::DegreeToRadian(arrivalRotationSpeed);
                    changes.changed = true;
                }
                float powerArrivalRotationSpeed = MathUtil::Angle::RadianToDegree(Config::ArrivalRotationSpeedM);
                if (FloatRow("power-arrival-rotation-speed", "Power arrival rotation speed", powerArrivalRotationSpeed, 0.f, 2048.f, "%.0f deg/s")) {
                    Config::ArrivalRotationSpeedM = MathUtil::Angle::DegreeToRadian(powerArrivalRotationSpeed);
                    changes.changed = true;
                }
                float arrivalRoadCurve = MathUtil::Angle::RadianToDegree(std::asin(std::clamp(Config::ArrivalRoadCurveMagnitude, -1.f, 1.f)));
                if (FloatRow("arrival-road-curve", "Arrival road curve", arrivalRoadCurve, 0.f, 90.f, "%.0f deg")) {
                    Config::ArrivalRoadCurveMagnitude = std::sin(MathUtil::Angle::DegreeToRadian(arrivalRoadCurve));
                    changes.changed = true;
                }
                EndRows();
            }
        }

        if (Group(0xf0adu, "Axe impact angles", "calling-impact")) {
            if (BeginRows("calling-impact-rows")) {
                float maxAxeStuckAngle = MathUtil::Angle::RadianToDegree(Config::MaxAxeStuckAngle);
                if (FloatRow("max-stuck-angle", "Maximum stuck angle", maxAxeStuckAngle, 0.f, 360.f, "%.0f deg")) {
                    Config::MaxAxeStuckAngle = MathUtil::Angle::DegreeToRadian(maxAxeStuckAngle);
                    changes.changed = true;
                }
                float minAxeStuckAngle = MathUtil::Angle::RadianToDegree(Config::MinAxeStuckAngle);
                if (FloatRow("min-stuck-angle", "Minimum stuck angle", minAxeStuckAngle, 0.f, 360.f, "%.0f deg")) {
                    Config::MinAxeStuckAngle = MathUtil::Angle::DegreeToRadian(minAxeStuckAngle);
                    changes.changed = true;
                }
                EndRows();
            }
        }
        FinishPage(changes);
    }

    constexpr const char* kRelicTypes[]{ "None", "Leviathan Axe", "Blades of Chaos", "Draupnir Spear", "Blade of Olympus", "Mjolnir", "Trident" };
    constexpr const char* kShieldTypes[]{ "None", "Guardian Shield", "Dauntless Shield", "Stone Wall Shield", "Shatter Star Shield", "Onslaught Shield" };

    void RenderWeaponInventory(RE::Actor* a_actor, const char* a_tableID, MenuChanges& a_changes)
    {
        if (!a_actor)
            return;

        const auto inventory = a_actor->GetInventory([](RE::TESBoundObject& a_object) { return a_object.IsWeapon(); });
        if (inventory.empty()) {
            Im::TextDisabled("No weapons in this inventory.");
            return;
        }

        constexpr auto flags = ImGuiMCP::ImGuiTableFlags_SizingStretchProp |
                               ImGuiMCP::ImGuiTableFlags_NoSavedSettings |
                               ImGuiMCP::ImGuiTableFlags_RowBg |
                               ImGuiMCP::ImGuiTableFlags_BordersInnerV |
                               ImGuiMCP::ImGuiTableFlags_PadOuterX;
        if (Im::BeginTable(a_tableID, 2, flags)) {
            Im::TableSetupColumn("Weapon", ImGuiMCP::ImGuiTableColumnFlags_WidthStretch, 0.58f);
            Im::TableSetupColumn("Relic type", ImGuiMCP::ImGuiTableColumnFlags_WidthStretch, 0.42f);
            Im::TableHeadersRow();
            for (const auto& [object, entry] : inventory) {
                if (!object || entry.first <= 0)
                    continue;
                Im::TableNextRow();
                Im::TableNextColumn();
                Im::TextUnformatted(object->GetName());
                Im::TableNextColumn();
                Im::PushID(static_cast<int>(a_actor->formID));
                Im::PushID(static_cast<int>(object->formID));
                const auto assignment = Config::GetWeaponAssignment(a_actor->formID, object->formID);
                auto selected = assignment ? static_cast<int>(*assignment) : static_cast<int>(RelicType::kNone);
                if (!assignment || selected == static_cast<int>(RelicType::kNone)) {
                    const auto currentType = RelicManager::GetSingleton()->GetRelicType(a_actor, object);
                    selected = static_cast<int>(currentType);
                    if (a_actor->IsPlayerRef() && a_actor->GetEquippedObject(false) == object && Config::SpecialWeapon)
                        selected = static_cast<int>(currentType);
                }
                selected = std::clamp(selected, 0, static_cast<int>(std::size(kRelicTypes)) - 1);
                if (Im::Combo("##relic-type", &selected, kRelicTypes, static_cast<int>(std::size(kRelicTypes)))) {
                    Config::SetWeaponAssignment(a_actor->formID, object->formID, static_cast<std::uint8_t>(selected));
                    if (a_actor->IsPlayerRef() && a_actor->GetEquippedObject(false) == object && Config::SpecialWeapon)
                        Config::SpecialWeapon->value = static_cast<float>(selected);
                    a_changes.changed = true;
                    a_changes.equipmentChanged = true;
                }
                Im::PopID();
                Im::PopID();
            }
            Im::EndTable();
        }
    }

    void RenderShieldInventory(RE::Actor* a_actor, const char* a_tableID, MenuChanges& a_changes)
    {
        if (!a_actor)
            return;

        const auto inventory = a_actor->GetInventory();
        const auto equippedObject = a_actor->GetEquippedObject(true);
        auto equippedShield = equippedObject ? equippedObject->As<RE::TESObjectARMO>() : nullptr;
        const auto isShield = [](const RE::TESObjectARMO* a_armor) {
            return a_armor && (a_armor->IsShield() || (a_armor->GetFormFlags() & RE::TESObjectARMO::RecordFlags::kShield) != 0u);
        };
        if (!isShield(equippedShield))
            equippedShield = a_actor->GetWornArmor(RE::BGSBipedObjectForm::BipedObjectSlot::kShield);
        std::vector<RE::TESObjectARMO*> shields;
        for (const auto& [object, entry] : inventory) {
            const auto armor = object ? object->As<RE::TESObjectARMO>() : nullptr;
            if (isShield(armor) && (entry.first > 0 || armor == equippedShield))
                shields.push_back(armor);
        }
        if (isShield(equippedShield) && std::find(shields.begin(), shields.end(), equippedShield) == shields.end())
            shields.push_back(equippedShield);
        if (shields.empty()) {
            Im::TextDisabled("No shields in this inventory.");
            return;
        }

        constexpr auto flags = ImGuiMCP::ImGuiTableFlags_SizingStretchProp |
                               ImGuiMCP::ImGuiTableFlags_NoSavedSettings |
                               ImGuiMCP::ImGuiTableFlags_RowBg |
                               ImGuiMCP::ImGuiTableFlags_BordersInnerV |
                               ImGuiMCP::ImGuiTableFlags_PadOuterX;
        if (Im::BeginTable(a_tableID, 2, flags)) {
            Im::TableSetupColumn("Shield", ImGuiMCP::ImGuiTableColumnFlags_WidthStretch, 0.58f);
            Im::TableSetupColumn("Shield type", ImGuiMCP::ImGuiTableColumnFlags_WidthStretch, 0.42f);
            Im::TableHeadersRow();
            for (const auto armor : shields) {
                Im::TableNextRow();
                Im::TableNextColumn();
                Im::TextUnformatted(armor->GetName());
                Im::TableNextColumn();
                Im::PushID(static_cast<int>(a_actor->formID));
                Im::PushID(static_cast<int>(armor->formID));
                const auto assignment = Config::GetShieldAssignment(a_actor->formID, armor->formID);
                auto selected = assignment ? static_cast<int>(*assignment) : static_cast<int>(ShieldType::kNone);
                selected = std::clamp(selected, 0, static_cast<int>(std::size(kShieldTypes)) - 1);
                if (Im::Combo("##shield-type", &selected, kShieldTypes, static_cast<int>(std::size(kShieldTypes)))) {
                    Config::SetShieldAssignment(a_actor->formID, armor->formID, static_cast<std::uint8_t>(selected));
                    if (a_actor->GetEquippedObject(true) == armor && Config::SpecialShield)
                        Config::SpecialShield->value = static_cast<float>(selected);
                    a_changes.changed = true;
                    a_changes.equipmentChanged = true;
                }
                Im::PopID();
                Im::PopID();
            }
            Im::EndTable();
        }
    }

    void RenderRelicsInventory(RE::Actor* a_actor, const bool a_shields, const char* a_tableID, MenuChanges& a_changes)
    {
        if (a_shields)
            RenderShieldInventory(a_actor, a_tableID, a_changes);
        else
            RenderWeaponInventory(a_actor, a_tableID, a_changes);
    }

    void __stdcall RenderRelics()
    {
        CompactMenu compact;
        MenuChanges changes;
        PageHeader(0xf0d0u, "RELICS", "Equipment registration and relic-specific options");

        if (auto player = RE::PlayerCharacter::GetSingleton(); player) {
            if (Group(0xf0c0u, "Player weapons", "relic-player-weapons"))
                RenderWeaponInventory(player, "player-weapon-inventory", changes);
            if (Group(0xf0c1u, "Player shields", "relic-player-shields"))
                RenderShieldInventory(player, "player-shield-inventory", changes);
        }
        Im::TextDisabled("Blades of Chaos is a paired relic. Assign it to the right-hand weapon; the left-hand weapon is registered automatically.");
        Im::TextDisabled("Shield types are saved per actor and item. Runtime shield mechanics are not part of the current v3 shield implementation.");

        if (Group(0xf06du, "Blades of Chaos", "relic-blades")) {
            if (BeginRows("relic-blades-rows")) {
                changes.changed |= CheckboxRow("retro-moveset", "Retro moveset", Config::RetroMoveset,
                    "Requires the updated Blades of Chaos plugin assets.");
                EndRows();
            }
        }

        if (Group(0xf0d0u, "Draupnir", "relic-draupnir")) {
            if (BeginRows("relic-draupnir-rows")) {
                changes.changed |= FloatRow("draupnir-explosion-interval", "Explosion interval", Config::DraupnirExplosionsInterval, 0.1f, 1.6f, "%.2f s");
                int spearCount = static_cast<int>(Config::DraupnirSpearCount + 1u);
                if (IntRow("draupnir-spear-count", "Explodable spear count", spearCount, 1, 9)) {
                    Config::DraupnirSpearCount = static_cast<uint32_t>(spearCount - 1);
                    changes.changed = true;
                }
                EndRows();
            }
        }
        FinishPage(changes);
    }

    void __stdcall RenderRage()
    {
        CompactMenu compact;
        MenuChanges changes;
        PageHeader(0xf004u, "SPARTAN RAGE", "Rage type, resource tuning and HUD layout");

        if (Group(0xf004u, "Rage configuration", "rage-config")) {
            if (BeginRows("rage-config-rows")) {
                static constexpr const char* rageTypes[]{ "Fury", "Valor", "Wrath", "Legacy" };
                int rageType = std::clamp(static_cast<int>(Config::RageType), 0, 3);
                if (ComboRow("rage-type", "Rage type", rageType, rageTypes, static_cast<int>(std::size(rageTypes)))) {
                    Config::RageType = static_cast<uint8_t>(rageType);
                    changes.changed = true;
                    changes.rageChanged = true;
                }
                if (Config::RageLimit)
                    if (FloatRow("rage-limit", "Rage limit", Config::RageLimit->value, 60.f, 6000.f, "%.0f")) changes.changed = changes.rageChanged = true;
                if (Config::RageBuffRate)
                    if (FloatRow("rage-increase-rate", "Rage increase rate", Config::RageBuffRate->value, 1.f, 600.f, "%.0f")) changes.changed = changes.rageChanged = true;
                if (Config::RageDamageRate)
                    if (FloatRow("rage-decrease-rate", "Rage decrease rate", Config::RageDamageRate->value, 1.f, 600.f, "%.0f")) changes.changed = changes.rageChanged = true;
                if (Config::RageAmount)
                    if (FloatRow("rage-current", "Current rage", Config::RageAmount->value, 0.f, 6000.f, "%.0f")) changes.changed = changes.rageChanged = true;
                EndRows();
            }
        }

        if (Group(0xf080u, "Rage bar", "rage-bar")) {
            if (BeginRows("rage-bar-rows")) {
                changes.changed |= CheckboxRow("rage-bar-visible", "Show rage bar", Config::RageBarOpen);
                int posX = static_cast<int>(Config::RageBarPosX);
                if (IntRow("rage-bar-x", "Position X", posX, 0, 3840)) { Config::RageBarPosX = static_cast<uint32_t>(posX); changes.changed = true; }
                int posY = static_cast<int>(Config::RageBarPosY);
                if (IntRow("rage-bar-y", "Position Y", posY, 0, 2160)) { Config::RageBarPosY = static_cast<uint32_t>(posY); changes.changed = true; }
                int scaleX = static_cast<int>(Config::RageBarScaleX);
                if (IntRow("rage-bar-width", "Width", scaleX, 1, 200)) { Config::RageBarScaleX = static_cast<uint32_t>(scaleX); changes.changed = true; }
                int scaleY = static_cast<int>(Config::RageBarScaleY);
                if (IntRow("rage-bar-height", "Height", scaleY, 1, 200)) { Config::RageBarScaleY = static_cast<uint32_t>(scaleY); changes.changed = true; }
                int rotation = static_cast<int>(Config::RageBarRot);
                if (IntRow("rage-bar-rotation", "Rotation", rotation, 0, 359)) { Config::RageBarRot = static_cast<uint32_t>(rotation); changes.changed = true; }
                int transparency = static_cast<int>(Config::RageBarTransparency);
                if (IntRow("rage-bar-transparency", "Transparency", transparency, 0, 100)) { Config::RageBarTransparency = static_cast<uint32_t>(transparency); changes.changed = true; }
                EndRows();
            }
        }
        FinishPage(changes);
    }

    void __stdcall RenderTrails()
    {
        CompactMenu compact;
        MenuChanges changes;
        PageHeader(0xf0e7u, "WEAPON TRAILS", "Visual effects and fully customizable trail colours");

        if (Group(0xf0e7u, "Trail behaviour", "trails-behaviour")) {
            if (BeginRows("trails-behaviour-rows")) {
                changes.changed |= CheckboxRow("draw-trails", "Enable trails", Config::DrawTrails);
                changes.changed |= CheckboxRow("precision-trails", "Use Precision trails", Config::UsePrecisionTrails);
                changes.changed |= FloatRow("trail-intensity", "Trail color intensity", Config::TrailColorScaleMult, 0.f, 2.f, "%.2f");
                changes.changed |= FloatRow("trail-lifetime", "Trail lifetime multiplier", Config::TrailLifetimeMult, 0.2f, 2.f, "%.2f");
                EndRows();
            }
        }

        if (Group(0xf1fbu, "Weapon colours", "trails-colours")) {
            Im::TextDisabled("Click a colour swatch to open the full RGB picker. These values are not limited to a preset palette.");
            if (BeginRows("trails-colour-rows")) {
                changes.changed |= ColorRow("leviathan-trail-colour", "Leviathan Axe", Config::TrailColorLeviathan, RE::NiColorA{ 0.6f, 0.9f, 1.f, 1.f });
                changes.changed |= ColorRow("mjolnir-trail-colour", "Mjolnir", Config::TrailColorMjolnir, RE::NiColorA{ 0.35f, 0.75f, 1.f, 1.f });
                changes.changed |= ColorRow("draupnir-trail-colour", "Draupnir Spear", Config::TrailColorDraupnir, RE::NiColorA{ 1.f, 0.843f, 0.f, 1.f });
                EndRows();
            }
        }
        FinishPage(changes);
    }

    bool __stdcall OnMenuInput(RE::InputEvent* a_event)
    {
        if (!pendingKeyBinding || !a_event)
            return false;
        for (auto event = a_event; event; event = event->next) {
            if (!event->HasIDCode() || event->GetEventType() != RE::INPUT_EVENT_TYPE::kButton)
                continue;
            auto button = event->AsButtonEvent();
            if (!button || !button->IsDown())
                continue;
            const auto device = event->device.get();
            const auto rawCode = event->AsIDEvent()->GetIDCode();
            if (device == RE::INPUT_DEVICE::kKeyboard && rawCode == 0x01) {
                pendingKeyBinding = nullptr;
                return true;
            }
            const auto code = InputEventTracker::GetOffsettedKeyCode(rawCode, device);
            if (code == static_cast<uint32_t>(-1))
                continue;
            *pendingKeyBinding = code;
            pendingKeyBinding = nullptr;
            QueueMenuSettingsApply(false, false);
            return true;
        }
        return false;
    }

    void __stdcall OnMenuEvent(MF::Model::EventType a_type)
    {
        if (a_type == MF::Model::kCloseMenu) {
            pendingKeyBinding = nullptr;
            QueueMenuSettingsApply(false, false, true);
        }
    }

    void __stdcall RenderNPC()
    {
#ifdef KRATOS_COMBAT_3
        CompactMenu compact;
        MenuChanges changes;
        PageHeader(0xf0c0u, "NPC AI", "Register nearby NPCs and configure their combat behaviour");

        if (Group(0xf0c0u, "Basic settings", "npc-ai-basic")) {
            if (BeginRows("npc-ai-basic-rows")) {
                if (CheckboxRow("npc-ai-enabled", "Enable NPC AI", Config::NPC_AI_Enabled,
                    "Enables the throw and call behaviour for NPCs registered with both abilities. Charger behaviour can run independently when assigned.")) {
                    changes.changed = true;
                    changes.npcAIChanged = true;
                }
                if (CheckboxRow("npc-ai-mayhem", "Mayhem Mode", Config::NPCMayhemMode,
                    "Temporarily grants all selectable combat abilities to targets around the player. These registrations are not saved.")) {
                    changes.changed = true;
                    changes.npcAIChanged = true;
                }
                changes.changed |= FloatRow("npc-registration-radius", "NPC scan radius", Config::NPCRegistrationRadius, 5.f, 200.f, "%.0f m",
                    "Scans loaded and active NPC actor references around the player. The list is sorted by distance.");
                if (FloatRow("npc-aim-min-distance", "Minimum throw distance", Config::NPCMinAimDistance, 100.f, 1500.f, "%.0f units")) {
                    Config::NPCMaxAimDistance = std::max(Config::NPCMaxAimDistance, Config::NPCMinAimDistance);
                    Config::NPCMaxTargetDistance = std::max(Config::NPCMaxTargetDistance, Config::NPCMaxAimDistance);
                    changes.changed = true;
                }
                if (FloatRow("npc-aim-max-distance", "Maximum throw distance", Config::NPCMaxAimDistance, Config::NPCMinAimDistance, 6000.f, "%.0f units")) {
                    Config::NPCMaxTargetDistance = std::max(Config::NPCMaxTargetDistance, Config::NPCMaxAimDistance);
                    changes.changed = true;
                }
                changes.changed |= FloatRow("npc-target-max-distance", "Maximum target distance", Config::NPCMaxTargetDistance, Config::NPCMaxAimDistance, 12000.f, "%.0f units");
                EndRows();
            }
            if (Config::NPCMayhemMode)
                Im::TextDisabled("Mayhem Mode temporarily overrides these distances with its 300-3000 aim window and 6000-unit target range.");
        }

        const auto nearbyNPCs = RelicManager::GetSingleton()->GetNearbyNPCs(Config::NPCRegistrationRadius * 100.f);
        if (Group(0xf2bdU, "Nearby NPC registration", "npc-ai-registration")) {
            Im::TextDisabled("Assign abilities to individual NPCs. Thrower includes its required aiming capability; NPC AI runs when both Thrower and Caller are assigned.");
            Im::TextDisabled("Charger can charge supported relics. Rager provides the rage capability; NPC AI behaviour requires its relevant combat abilities.");
            Im::Text("NPCs found: %zu", nearbyNPCs.size());
            Im::TextDisabled("Mayhem Mode temporarily grants the full selectable ability set. It does not overwrite manual ability checkboxes.");
            BeginFrame();
            constexpr auto flags = ImGuiMCP::ImGuiTableFlags_SizingStretchProp |
                                   ImGuiMCP::ImGuiTableFlags_NoSavedSettings |
                                   ImGuiMCP::ImGuiTableFlags_RowBg |
                                   ImGuiMCP::ImGuiTableFlags_BordersInnerV |
                                   ImGuiMCP::ImGuiTableFlags_PadOuterX;
            if (Im::BeginTable("npc-ai-registration-table", 6, flags)) {
                Im::TableSetupColumn("NPC", ImGuiMCP::ImGuiTableColumnFlags_WidthStretch, 0.38f);
                Im::TableSetupColumn("Distance", ImGuiMCP::ImGuiTableColumnFlags_WidthFixed, 74.f);
                Im::TableSetupColumn("Thrower", ImGuiMCP::ImGuiTableColumnFlags_WidthFixed, 62.f);
                Im::TableSetupColumn("Caller", ImGuiMCP::ImGuiTableColumnFlags_WidthFixed, 58.f);
                Im::TableSetupColumn("Charger", ImGuiMCP::ImGuiTableColumnFlags_WidthFixed, 64.f);
                Im::TableSetupColumn("Rager", ImGuiMCP::ImGuiTableColumnFlags_WidthFixed, 55.f);
                Im::TableHeadersRow();
                for (const auto& nearby : nearbyNPCs) {
                    const auto actor = nearby.handle ? nearby.handle.get().get() : nullptr;
                    if (!actor)
                        continue;
                    auto abilities = RelicManager::GetSingleton()->GetNPCAbilities(nearby.handle);
                    Im::TableNextRow();
                    Im::TableNextColumn();
                    Im::TextUnformatted(actor->GetName());
                    Im::TableNextColumn();
                    Im::Text("%.1f m", nearby.distance / 100.f);
                    const auto abilityRow = [&](const char* a_name, const std::uint32_t a_ability) {
                        Im::TableNextColumn();
                        Im::PushID(static_cast<int>(actor->formID));
                        bool enabled = (abilities & a_ability) != 0u;
                        if (Im::Checkbox(a_name, &enabled)) {
                            abilities = enabled ? abilities | a_ability : abilities & ~a_ability;
                            RelicManager::GetSingleton()->SetNPCAbilities(nearby.handle, abilities);
                        }
                        Im::PopID();
                    };
                    abilityRow("##thrower", Kratos::kThrowerAbility);
                    abilityRow("##caller", Kratos::kCallerAbility);
                    abilityRow("##charger", Kratos::kChargerAbility);
                    abilityRow("##rager", Kratos::kRagerAbility);
                }
                Im::EndTable();
            }
            EndFrame();
        }

        if (Group(0xf007u, "Registered NPC equipment", "npc-ai-equipment", false)) {
            Im::Indent(12.f);
            std::size_t registeredCount = 0u;
            for (const auto& nearby : nearbyNPCs) {
                const auto actor = nearby.handle ? nearby.handle.get().get() : nullptr;
                if (!actor || RelicManager::GetSingleton()->GetNPCAbilities(nearby.handle) == 0u)
                    continue;
                ++registeredCount;
                const auto actorID = std::format("npc-equipment-{:08X}", static_cast<RE::FormID>(actor->formID));
                if (Group(0xf0c0u, actor->GetName(), actorID.c_str(), false)) {
                    Im::Indent(12.f);
                    const auto weaponTableID = std::format("npc-weapons-{:08X}", static_cast<RE::FormID>(actor->formID));
                    const auto shieldTableID = std::format("npc-shields-{:08X}", static_cast<RE::FormID>(actor->formID));
                    if (Group(0xf0d0u, "Weapons", (actorID + "-weapons").c_str(), false)) {
                        Im::Indent(12.f);
                        RenderWeaponInventory(actor, weaponTableID.c_str(), changes);
                        Im::Unindent(12.f);
                    }
                    if (Group(0xf0c1u, "Shields", (actorID + "-shields").c_str(), false)) {
                        Im::Indent(12.f);
                        RenderShieldInventory(actor, shieldTableID.c_str(), changes);
                        Im::Unindent(12.f);
                    }
                    Im::Unindent(12.f);
                }
            }
            if (registeredCount == 0u)
                Im::TextDisabled("No registered NPCs are currently nearby.");
            Im::Unindent(12.f);
        }

        if (Group(0xf013u, "Advanced settings", "npc-ai-advanced", false)) {
            if (Config::NPCMayhemMode)
                Im::TextDisabled("Mayhem Mode uses the former test profile for target distances and core think timings. Other advanced timings remain configurable.");
            if (Group(0xf0e7u, "Think and targeting", "npc-ai-advanced-think", false)) {
                if (BeginRows("npc-ai-advanced-think-rows")) {
                    changes.changed |= FloatRow("npc-think-idle", "Idle think interval", Config::NPCThinkIntervalIdle, 0.05f, 2.f, "%.2f s");
                    changes.changed |= FloatRow("npc-think-aiming", "Aiming think interval", Config::NPCThinkIntervalAiming, 0.02f, 1.f, "%.2f s");
                    changes.changed |= FloatRow("npc-think-thrown", "Thrown think interval", Config::NPCThinkIntervalThrown, 0.02f, 1.f, "%.2f s");
                    changes.changed |= FloatRow("npc-think-calling", "Calling think interval", Config::NPCThinkIntervalCalling, 0.02f, 1.f, "%.2f s");
                    changes.changed |= FloatRow("npc-think-jitter", "Think interval jitter", Config::NPCThinkJitter, 0.f, 0.5f, "%.2f s");
                    EndRows();
                }
            }
            if (Group(0xf2f1u, "Throwing", "npc-ai-advanced-throwing", false)) {
                if (BeginRows("npc-ai-advanced-throwing-rows")) {
                    changes.changed |= FloatRow("npc-aim-min", "Aim duration minimum", Config::NPCAimDurationMin, 0.1f, 5.f, "%.2f s");
                    changes.changed |= FloatRow("npc-aim-max", "Aim duration maximum", Config::NPCAimDurationMax, Config::NPCAimDurationMin, 8.f, "%.2f s");
                    changes.changed |= FloatRow("npc-reaim-delay", "Re-aim delay", Config::NPCReaimDelay, 0.f, 5.f, "%.2f s");
                    changes.changed |= FloatRow("npc-throw-timeout", "Throw state timeout", Config::NPCThrowTimeout, 0.5f, 15.f, "%.2f s");
                    changes.changed |= FloatRow("npc-throw-hold", "Throw button hold duration", Config::NPCThrowHoldDuration, 0.05f, 1.f, "%.2f s");
                    changes.changed |= FloatRow("npc-throw-retry", "Throw trigger retry delay", Config::NPCThrowRetryDelay, 0.05f, 3.f, "%.2f s");
                    changes.changed |= FloatRow("npc-throw-fail", "Throw failure delay", Config::NPCThrowFailDelay, 0.1f, 10.f, "%.2f s");
                    changes.changed |= FloatRow("npc-attack-wait", "Attack animation wait timeout", Config::NPCAttackWaitTimeout, 0.1f, 5.f, "%.2f s");
                    changes.changed |= FloatRow("npc-power-chance", "Power throw chance", Config::NPCPowerThrowChance, 0.f, 1.f, "%.2f");
                    EndRows();
                }
            }
            if (Group(0xf0c1u, "Calling and recovery", "npc-ai-advanced-calling", false)) {
                if (BeginRows("npc-ai-advanced-calling-rows")) {
                    changes.changed |= FloatRow("npc-alternative-delay", "Alternative call delay", Config::NPCAlternativeDelay, 0.f, 5.f, "%.2f s");
                    changes.changed |= FloatRow("npc-unequip-delay", "Unequip delay", Config::NPCUnequipDelay, 0.f, 2.f, "%.2f s");
                    changes.changed |= FloatRow("npc-recall-hit", "Recall delay after hit", Config::NPCRecallDelayOnHit, 0.f, 5.f, "%.2f s");
                    changes.changed |= FloatRow("npc-recall-miss", "Recall delay after miss", Config::NPCRecallDelayOnMiss, 0.f, 5.f, "%.2f s");
                    changes.changed |= FloatRow("npc-call-response", "Call response timeout", Config::NPCCallResponseTimeout, 0.1f, 10.f, "%.2f s");
                    changes.changed |= FloatRow("npc-arrival-timeout", "Arrival timeout", Config::NPCArrivalTimeout, 1.f, 30.f, "%.2f s");
                    changes.changed |= FloatRow("npc-catch-grace", "Catch grace period", Config::NPCCatchGrace, 0.f, 5.f, "%.2f s");
                    changes.changed |= FloatRow("npc-catch-settle", "Catch settle duration", Config::NPCCatchSettle, 0.f, 5.f, "%.2f s");
                    int recallAttempts = static_cast<int>(Config::NPCMaxRecallAttempts);
                    if (IntRow("npc-max-recall-attempts", "Maximum recall attempts", recallAttempts, 1, 10)) {
                        Config::NPCMaxRecallAttempts = static_cast<std::uint32_t>(recallAttempts);
                        changes.changed = true;
                    }
                    int unequipAttempts = static_cast<int>(Config::NPCMaxUnequipAttempts);
                    if (IntRow("npc-max-unequip-attempts", "Maximum unequip attempts", unequipAttempts, 1, 10)) {
                        Config::NPCMaxUnequipAttempts = static_cast<std::uint32_t>(unequipAttempts);
                        changes.changed = true;
                    }
                    changes.changed |= FloatRow("npc-relic-block", "Relic block duration", Config::NPCRelicBlockDuration, 1.f, 120.f, "%.1f s");
                    changes.changed |= FloatRow("npc-search-delay", "Search start delay", Config::NPCSearchDelay, 0.f, 5.f, "%.2f s");
                    changes.changed |= FloatRow("npc-search-interval", "Search interval", Config::NPCSearchInterval, 0.5f, 30.f, "%.1f s");
                    changes.changed |= FloatRow("npc-sweep-interval", "Equipped weapon sweep interval", Config::NPCSweepInterval, 1.f, 60.f, "%.1f s");
                    EndRows();
                }
            }
        }
        FinishPage(changes);
#endif
    }

    void __stdcall RenderControls()
    {
        CompactMenu compact;
        MenuChanges changes;
        PageHeader(0xf11cu, "CONTROLS", "Bind keyboard, mouse and controller inputs");
        if (Group(0xf11cu, "Keybindings", "control-keybindings")) {
            Im::TextDisabled("Select a binding, then press a key or controller button. Escape cancels; Clear removes the binding.");
            if (BeginRows("control-keybinding-rows")) {
                changes.changed |= KeyBindingRow("weapon-call", "Weapon call", Config::AxeCallKey);
                changes.changed |= KeyBindingRow("aim", "Aim", Config::AimKey);
                changes.changed |= KeyBindingRow("runic", "Runic", Config::RunicKey);
                changes.changed |= KeyBindingRow("finisher", "Finisher", Config::FinisherKey);
                changes.changed |= KeyBindingRow("medium-distance", "Medium distance", Config::MediumDistanceKey);
                changes.changed |= KeyBindingRow("long-distance", "Long distance", Config::LongDistanceKey);
                changes.changed |= KeyBindingRow("power-attack", "Power attack", Config::PowerAttackKey);
                EndRows();
            }
        }
        FinishPage(changes);
    }

    void __stdcall RenderSystem()
    {
        CompactMenu compact;
        MenuChanges changes;
        PageHeader(0xf05au, "SYSTEM", "Runtime status, diagnostics and configuration");
        if (Group(0xf05au, "Runtime status", "system-status")) {
            Im::Text("SKSE Menu Framework: %s", SKSEMenuFramework::IsInstalled() ? "Installed" : "Not detected");
            Im::Text("Advanced Weapon Throwing: %s", Config::IsAdvancedThrowingInstalled ? "Installed" : "Not installed");
            Im::Text("Precision: %s", Config::IsPrecisionInstalled ? "Installed" : "Not installed");
        }
        if (Group(0xf188u, "Diagnostics", "system-diagnostics")) {
            if (BeginRows("system-diagnostics-rows")) {
                changes.changed |= CheckboxRow("verbose-logging", "Verbose logging", Config::DebugModeOpen,
                    "Enables debug and trace logging. Disable this for normal play.");
                EndRows();
            }
        }
        if (Group(0xf013u, "Configuration", "system-configuration")) {
            Im::TextWrapped("Settings are saved to Data/SKSE/Plugins/KratosCombat.ini. The active SKSE Menu Framework theme controls the menu appearance.");
        }
        FinishPage(changes);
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

namespace
{
    template <class T>
    void ReadEquipmentAssignments(CSimpleIniA& a_ini, const char* a_section, T& a_assignments)
    {
        CSimpleIniA::TNamesDepend keys;
        if (!a_ini.GetAllKeys(a_section, keys))
            return;
        for (const auto& key : keys) {
            RE::FormID actorFormID = 0u;
            RE::FormID itemFormID = 0u;
            if (!key.pItem || std::sscanf(key.pItem, "%8X_%8X", &actorFormID, &itemFormID) != 2)
                continue;
            const auto value = a_ini.GetValue(a_section, key.pItem, nullptr);
            if (!value)
                continue;
            char* end = nullptr;
            const auto type = std::strtoul(value, &end, 10);
            if (end == value || *end != '\0' || type > 255u)
                continue;
            a_assignments.insert_or_assign(Config::MakeEquipmentKey(actorFormID, itemFormID), static_cast<std::uint8_t>(type));
        }
    }

    template <class T>
    void WriteEquipmentAssignments(CSimpleIniA& a_ini, const char* a_section, const T& a_assignments)
    {
        a_ini.Delete(a_section, nullptr);
        for (const auto& [key, type] : a_assignments) {
            const auto name = std::format("{:08X}_{:08X}", static_cast<RE::FormID>(key >> 32), static_cast<RE::FormID>(key));
            const auto value = std::to_string(type);
            a_ini.SetValue(a_section, name.c_str(), value.c_str(), nullptr, true);
        }
    }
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

    ReadFloatSetting(ini, "Aim", "fAimMovementSpeed", AimMovementSpeed);
    ReadBoolSetting(ini, "Aim", "bDrawCrosshair", DrawCrosshair);
    ReadFloatSetting(ini, "Aim", "fCrosshairMinDistSize", CrosshairMinDistSize);
    ReadFloatSetting(ini, "Aim", "fCrosshairMaxDistSize", CrosshairMaxDistSize);

    ReadBoolSetting(ini, "Trails", "bDrawTrails", DrawTrails);
    ReadBoolSetting(ini, "Trails", "bUsePrecisionTrails", UsePrecisionTrails);
    ReadFloatSetting(ini, "Trails", "fTrailColorMult", TrailColorScaleMult);
    ReadFloatSetting(ini, "Trails", "fTrailLifetimeMult", TrailLifetimeMult);
    ReadIntSetting(ini, "Trails", "uTrailColorIndexLeviathan", TrailColorIndexLeviathan);
    ReadIntSetting(ini, "Trails", "uTrailColorIndexMjolnir", TrailColorIndexMjolnir);
    ReadIntSetting(ini, "Trails", "uTrailColorIndexDraupnir", TrailColorIndexDraupnir);
    const auto readTrailColor = [&ini](const char* a_prefix, RE::NiColorA& a_color, const uint32_t a_legacyIndex) {
        const auto redKey = std::format("fTrailColor{}R", a_prefix);
        const auto greenKey = std::format("fTrailColor{}G", a_prefix);
        const auto blueKey = std::format("fTrailColor{}B", a_prefix);
        if (ini.GetValue("Trails", redKey.c_str())) {
            a_color.red = static_cast<float>(ini.GetDoubleValue("Trails", redKey.c_str(), a_color.red));
            a_color.green = static_cast<float>(ini.GetDoubleValue("Trails", greenKey.c_str(), a_color.green));
            a_color.blue = static_cast<float>(ini.GetDoubleValue("Trails", blueKey.c_str(), a_color.blue));
            a_color.alpha = 1.f;
            return;
        }
        switch (a_legacyIndex) {
        case 0: a_color = WHITE; break;
        case 1: a_color = ICEBLUE; break;
        case 2: a_color = SKYBLUE; break;
        case 3: a_color = BLUE; break;
        case 4: a_color = YELLOW; break;
        case 5: a_color = GOLD; break;
        case 6: a_color = SILVER; break;
        default: a_color = WHITE; break;
        }
    };
    readTrailColor("Leviathan", TrailColorLeviathan, TrailColorIndexLeviathan);
    readTrailColor("Mjolnir", TrailColorMjolnir, TrailColorIndexMjolnir);
    readTrailColor("Draupnir", TrailColorDraupnir, TrailColorIndexDraupnir);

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

    ReadBoolSetting(ini, "NPC AI", "bEnabled", NPC_AI_Enabled);
    ReadBoolSetting(ini, "NPC AI", "bMayhemMode", NPCMayhemMode);
    ReadFloatSetting(ini, "NPC AI", "fRegistrationRadius", NPCRegistrationRadius);
    ReadFloatSetting(ini, "NPC AI", "fMinAimDistance", NPCMinAimDistance);
    ReadFloatSetting(ini, "NPC AI", "fMaxAimDistance", NPCMaxAimDistance);
    ReadFloatSetting(ini, "NPC AI", "fMaxTargetDistance", NPCMaxTargetDistance);
    ReadFloatSetting(ini, "NPC AI", "fThinkIntervalIdle", NPCThinkIntervalIdle);
    ReadFloatSetting(ini, "NPC AI", "fThinkIntervalAiming", NPCThinkIntervalAiming);
    ReadFloatSetting(ini, "NPC AI", "fThinkIntervalThrown", NPCThinkIntervalThrown);
    ReadFloatSetting(ini, "NPC AI", "fThinkIntervalCalling", NPCThinkIntervalCalling);
    ReadFloatSetting(ini, "NPC AI", "fThinkJitter", NPCThinkJitter);
    ReadFloatSetting(ini, "NPC AI", "fAimDurationMin", NPCAimDurationMin);
    ReadFloatSetting(ini, "NPC AI", "fAimDurationMax", NPCAimDurationMax);
    ReadFloatSetting(ini, "NPC AI", "fReaimDelay", NPCReaimDelay);
    ReadFloatSetting(ini, "NPC AI", "fThrowTimeout", NPCThrowTimeout);
    ReadFloatSetting(ini, "NPC AI", "fThrowHoldDuration", NPCThrowHoldDuration);
    ReadFloatSetting(ini, "NPC AI", "fThrowRetryDelay", NPCThrowRetryDelay);
    ReadFloatSetting(ini, "NPC AI", "fThrowFailDelay", NPCThrowFailDelay);
    ReadFloatSetting(ini, "NPC AI", "fAttackWaitTimeout", NPCAttackWaitTimeout);
    ReadFloatSetting(ini, "NPC AI", "fPowerThrowChance", NPCPowerThrowChance);
    ReadFloatSetting(ini, "NPC AI", "fAlternativeDelay", NPCAlternativeDelay);
    ReadFloatSetting(ini, "NPC AI", "fUnequipDelay", NPCUnequipDelay);
    ReadFloatSetting(ini, "NPC AI", "fRecallDelayOnHit", NPCRecallDelayOnHit);
    ReadFloatSetting(ini, "NPC AI", "fRecallDelayOnMiss", NPCRecallDelayOnMiss);
    ReadFloatSetting(ini, "NPC AI", "fCallResponseTimeout", NPCCallResponseTimeout);
    ReadFloatSetting(ini, "NPC AI", "fArrivalTimeout", NPCArrivalTimeout);
    ReadFloatSetting(ini, "NPC AI", "fCatchGrace", NPCCatchGrace);
    ReadFloatSetting(ini, "NPC AI", "fCatchSettle", NPCCatchSettle);
    ReadIntSetting(ini, "NPC AI", "uMaxRecallAttempts", NPCMaxRecallAttempts);
    ReadIntSetting(ini, "NPC AI", "uMaxUnequipAttempts", NPCMaxUnequipAttempts);
    ReadFloatSetting(ini, "NPC AI", "fRelicBlockDuration", NPCRelicBlockDuration);
    ReadFloatSetting(ini, "NPC AI", "fSearchDelay", NPCSearchDelay);
    ReadFloatSetting(ini, "NPC AI", "fSearchInterval", NPCSearchInterval);
    ReadFloatSetting(ini, "NPC AI", "fSweepInterval", NPCSweepInterval);

    ReadFloatSetting(ini, "Weapon Calling", "fHostileRelicImpactTime", HostileRelicImpactTime);
    ReadFloatSetting(ini, "Weapon Calling", "fNearHostileRelicRange", NearHostileRelicRange);
    ReadFloatSetting(ini, "Weapon Calling", "fNPCIncomingCatchChanceMultiplier", NPCIncomingCatchChanceMultiplier);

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
    ReadEquipmentAssignments(ini, "WeaponAssignments", WeaponAssignments);
    ReadEquipmentAssignments(ini, "ShieldAssignments", ShieldAssignments);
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
    WriteFloatSetting(ini, "Main", "fThrowRotationSpeed", MathUtil::Angle::RadianToDegree(ThrowRotationSpeed));
    WriteFloatSetting(ini, "Main", "fThrowRotationSpeedM", MathUtil::Angle::RadianToDegree(ThrowRotationSpeedM));
    WriteFloatSetting(ini, "Main", "fArrivalTime", ArrivalTime);
    WriteFloatSetting(ini, "Main", "fArrivalRotationSpeed", MathUtil::Angle::RadianToDegree(ArrivalRotationSpeed));
    WriteFloatSetting(ini, "Main", "fArrivalRotationSpeedM", MathUtil::Angle::RadianToDegree(ArrivalRotationSpeedM));
    WriteFloatSetting(ini, "Main", "fArrivalRotationX", MathUtil::Angle::RadianToDegree(ArrivalRotationX));
    WriteFloatSetting(ini, "Main", "fArrivalRotationY", MathUtil::Angle::RadianToDegree(ArrivalRotationY));
    WriteFloatSetting(ini, "Main", "fArrivalRotationZ", MathUtil::Angle::RadianToDegree(ArrivalRotationZ));
    WriteFloatSetting(ini, "Main", "fArrivalRoadCurveMagnitude", MathUtil::Angle::RadianToDegree(std::asin(std::clamp(ArrivalRoadCurveMagnitude, -1.f, 1.f))));
    WriteFloatSetting(ini, "Main", "fCatchingTreshold", CatchingTreshold);
    WriteFloatSetting(ini, "Main", "fArrivalAngleSnap", ArrivalAngleSnap);
    WriteFloatSetting(ini, "Main", "fMjolnirArrivingDelay", MjolnirArrivingDelay.value_or(0.f));
    WriteFloatSetting(ini, "Main", "fMaxArrivalSpeed", MaxArrivalSpeed);
    WriteFloatSetting(ini, "Main", "fMinArrivalSpeed", MinArrivalSpeed);
    WriteFloatSetting(ini, "Main", "fMaxAxeStuckAngle", MathUtil::Angle::RadianToDegree(MaxAxeStuckAngle));
    WriteFloatSetting(ini, "Main", "fMinAxeStuckAngle", MathUtil::Angle::RadianToDegree(MinAxeStuckAngle));
    WriteBoolSetting(ini, "Main", "bReturnHProjectileAfterLoops", ReturnHProjectileAfterLoops);
    WriteBoolSetting(ini, "Main", "bDontHitWhileArriving", DontDamageWhileArrive);
    WriteBoolSetting(ini, "Main", "bRetroMoveset", RetroMoveset);
    WriteIntSetting(ini, "Main", "iChargeHitCount", ChargeHitCount);
    WriteFloatSetting(ini, "Main", "fChargeMagnitude", ChargeMagnitude);
    WriteIntSetting(ini, "Main", "iDraupnirExplodableCount", DraupnirSpearCount + 1u);
    WriteFloatSetting(ini, "Main", "fDraupnirExplosionsInterval", DraupnirExplosionsInterval);

    WriteFloatSetting(ini, "Aim", "fAimMovementSpeed", AimMovementSpeed);
    WriteBoolSetting(ini, "Aim", "bDrawCrosshair", DrawCrosshair);
    WriteFloatSetting(ini, "Aim", "fCrosshairMinDistSize", CrosshairMinDistSize);
    WriteFloatSetting(ini, "Aim", "fCrosshairMaxDistSize", CrosshairMaxDistSize);

    WriteBoolSetting(ini, "Trails", "bDrawTrails", DrawTrails);
    WriteBoolSetting(ini, "Trails", "bUsePrecisionTrails", UsePrecisionTrails);
    WriteFloatSetting(ini, "Trails", "fTrailColorMult", TrailColorScaleMult);
    WriteFloatSetting(ini, "Trails", "fTrailLifetimeMult", TrailLifetimeMult);
    WriteIntSetting(ini, "Trails", "uTrailColorIndexLeviathan", TrailColorIndexLeviathan);
    WriteIntSetting(ini, "Trails", "uTrailColorIndexMjolnir", TrailColorIndexMjolnir);
    WriteIntSetting(ini, "Trails", "uTrailColorIndexDraupnir", TrailColorIndexDraupnir);
    WriteFloatSetting(ini, "Trails", "fTrailColorLeviathanR", TrailColorLeviathan.red);
    WriteFloatSetting(ini, "Trails", "fTrailColorLeviathanG", TrailColorLeviathan.green);
    WriteFloatSetting(ini, "Trails", "fTrailColorLeviathanB", TrailColorLeviathan.blue);
    WriteFloatSetting(ini, "Trails", "fTrailColorMjolnirR", TrailColorMjolnir.red);
    WriteFloatSetting(ini, "Trails", "fTrailColorMjolnirG", TrailColorMjolnir.green);
    WriteFloatSetting(ini, "Trails", "fTrailColorMjolnirB", TrailColorMjolnir.blue);
    WriteFloatSetting(ini, "Trails", "fTrailColorDraupnirR", TrailColorDraupnir.red);
    WriteFloatSetting(ini, "Trails", "fTrailColorDraupnirG", TrailColorDraupnir.green);
    WriteFloatSetting(ini, "Trails", "fTrailColorDraupnirB", TrailColorDraupnir.blue);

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
    WriteEquipmentAssignments(ini, "WeaponAssignments", WeaponAssignments);
    WriteEquipmentAssignments(ini, "ShieldAssignments", ShieldAssignments);

    WriteBoolSetting(ini, "NPC AI", "bEnabled", NPC_AI_Enabled);
    WriteBoolSetting(ini, "NPC AI", "bMayhemMode", NPCMayhemMode);
    WriteFloatSetting(ini, "NPC AI", "fRegistrationRadius", NPCRegistrationRadius);
    WriteFloatSetting(ini, "NPC AI", "fMinAimDistance", NPCMinAimDistance);
    WriteFloatSetting(ini, "NPC AI", "fMaxAimDistance", NPCMaxAimDistance);
    WriteFloatSetting(ini, "NPC AI", "fMaxTargetDistance", NPCMaxTargetDistance);
    WriteFloatSetting(ini, "NPC AI", "fThinkIntervalIdle", NPCThinkIntervalIdle);
    WriteFloatSetting(ini, "NPC AI", "fThinkIntervalAiming", NPCThinkIntervalAiming);
    WriteFloatSetting(ini, "NPC AI", "fThinkIntervalThrown", NPCThinkIntervalThrown);
    WriteFloatSetting(ini, "NPC AI", "fThinkIntervalCalling", NPCThinkIntervalCalling);
    WriteFloatSetting(ini, "NPC AI", "fThinkJitter", NPCThinkJitter);
    WriteFloatSetting(ini, "NPC AI", "fAimDurationMin", NPCAimDurationMin);
    WriteFloatSetting(ini, "NPC AI", "fAimDurationMax", NPCAimDurationMax);
    WriteFloatSetting(ini, "NPC AI", "fReaimDelay", NPCReaimDelay);
    WriteFloatSetting(ini, "NPC AI", "fThrowTimeout", NPCThrowTimeout);
    WriteFloatSetting(ini, "NPC AI", "fThrowHoldDuration", NPCThrowHoldDuration);
    WriteFloatSetting(ini, "NPC AI", "fThrowRetryDelay", NPCThrowRetryDelay);
    WriteFloatSetting(ini, "NPC AI", "fThrowFailDelay", NPCThrowFailDelay);
    WriteFloatSetting(ini, "NPC AI", "fAttackWaitTimeout", NPCAttackWaitTimeout);
    WriteFloatSetting(ini, "NPC AI", "fPowerThrowChance", NPCPowerThrowChance);
    WriteFloatSetting(ini, "NPC AI", "fAlternativeDelay", NPCAlternativeDelay);
    WriteFloatSetting(ini, "NPC AI", "fUnequipDelay", NPCUnequipDelay);
    WriteFloatSetting(ini, "NPC AI", "fRecallDelayOnHit", NPCRecallDelayOnHit);
    WriteFloatSetting(ini, "NPC AI", "fRecallDelayOnMiss", NPCRecallDelayOnMiss);
    WriteFloatSetting(ini, "NPC AI", "fCallResponseTimeout", NPCCallResponseTimeout);
    WriteFloatSetting(ini, "NPC AI", "fArrivalTimeout", NPCArrivalTimeout);
    WriteFloatSetting(ini, "NPC AI", "fCatchGrace", NPCCatchGrace);
    WriteFloatSetting(ini, "NPC AI", "fCatchSettle", NPCCatchSettle);
    WriteIntSetting(ini, "NPC AI", "uMaxRecallAttempts", NPCMaxRecallAttempts);
    WriteIntSetting(ini, "NPC AI", "uMaxUnequipAttempts", NPCMaxUnequipAttempts);
    WriteFloatSetting(ini, "NPC AI", "fRelicBlockDuration", NPCRelicBlockDuration);
    WriteFloatSetting(ini, "NPC AI", "fSearchDelay", NPCSearchDelay);
    WriteFloatSetting(ini, "NPC AI", "fSearchInterval", NPCSearchInterval);
    WriteFloatSetting(ini, "NPC AI", "fSweepInterval", NPCSweepInterval);

    WriteFloatSetting(ini, "Weapon Calling", "fHostileRelicImpactTime", HostileRelicImpactTime);
    WriteFloatSetting(ini, "Weapon Calling", "fNearHostileRelicRange", NearHostileRelicRange);
    WriteFloatSetting(ini, "Weapon Calling", "fNPCIncomingCatchChanceMultiplier", NPCIncomingCatchChanceMultiplier);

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

    Config::ThrowRotationSpeed = MathUtil::Angle::DegreeToRadian(Config::ThrowRotationSpeed);
    Config::ThrowRotationSpeedM = MathUtil::Angle::DegreeToRadian(Config::ThrowRotationSpeedM);
    Config::ArrivalRoadCurveMagnitude = std::sin(MathUtil::Angle::DegreeToRadian(Config::ArrivalRoadCurveMagnitude));
    Config::ArrivalRotationSpeed = MathUtil::Angle::DegreeToRadian(Config::ArrivalRotationSpeed);
    Config::ArrivalRotationSpeedM = MathUtil::Angle::DegreeToRadian(Config::ArrivalRotationSpeedM);
    Config::ArrivalRotationX = MathUtil::Angle::DegreeToRadian(Config::ArrivalRotationX);
    Config::ArrivalRotationY = MathUtil::Angle::DegreeToRadian(Config::ArrivalRotationY);
    Config::ArrivalRotationZ = MathUtil::Angle::DegreeToRadian(Config::ArrivalRotationZ);
    Config::MinAxeStuckAngle = MathUtil::Angle::DegreeToRadian(Config::MinAxeStuckAngle);
    Config::MaxAxeStuckAngle = MathUtil::Angle::DegreeToRadian(Config::MaxAxeStuckAngle);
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
    NPCRegistrationRadius = std::clamp(NPCRegistrationRadius, 5.f, 200.f);
    NPCMinAimDistance = std::clamp(NPCMinAimDistance, 100.f, 1500.f);
    NPCMaxAimDistance = std::clamp(NPCMaxAimDistance, NPCMinAimDistance, 6000.f);
    NPCMaxTargetDistance = std::clamp(NPCMaxTargetDistance, NPCMaxAimDistance, 12000.f);
    NPCThinkIntervalIdle = std::clamp(NPCThinkIntervalIdle, 0.05f, 2.f);
    NPCThinkIntervalAiming = std::clamp(NPCThinkIntervalAiming, 0.02f, 1.f);
    NPCThinkIntervalThrown = std::clamp(NPCThinkIntervalThrown, 0.02f, 1.f);
    NPCThinkIntervalCalling = std::clamp(NPCThinkIntervalCalling, 0.02f, 1.f);
    NPCThinkJitter = std::clamp(NPCThinkJitter, 0.f, 0.5f);
    NPCAimDurationMin = std::clamp(NPCAimDurationMin, 0.1f, 5.f);
    NPCAimDurationMax = std::clamp(NPCAimDurationMax, NPCAimDurationMin, 8.f);
    NPCReaimDelay = std::clamp(NPCReaimDelay, 0.f, 5.f);
    NPCThrowTimeout = std::clamp(NPCThrowTimeout, 0.5f, 15.f);
    NPCThrowHoldDuration = std::clamp(NPCThrowHoldDuration, 0.05f, 1.f);
    NPCThrowRetryDelay = std::clamp(NPCThrowRetryDelay, 0.05f, 3.f);
    NPCThrowFailDelay = std::clamp(NPCThrowFailDelay, 0.1f, 10.f);
    NPCAttackWaitTimeout = std::clamp(NPCAttackWaitTimeout, 0.1f, 5.f);
    NPCPowerThrowChance = std::clamp(NPCPowerThrowChance, 0.f, 1.f);
    NPCAlternativeDelay = std::clamp(NPCAlternativeDelay, 0.f, 5.f);
    NPCUnequipDelay = std::clamp(NPCUnequipDelay, 0.f, 2.f);
    NPCRecallDelayOnHit = std::clamp(NPCRecallDelayOnHit, 0.f, 5.f);
    NPCRecallDelayOnMiss = std::clamp(NPCRecallDelayOnMiss, 0.f, 5.f);
    NPCCallResponseTimeout = std::clamp(NPCCallResponseTimeout, 0.1f, 10.f);
    NPCArrivalTimeout = std::clamp(NPCArrivalTimeout, 1.f, 30.f);
    NPCCatchGrace = std::clamp(NPCCatchGrace, 0.f, 5.f);
    NPCCatchSettle = std::clamp(NPCCatchSettle, 0.f, 5.f);
    NPCMaxRecallAttempts = std::clamp(NPCMaxRecallAttempts, 1u, 10u);
    NPCMaxUnequipAttempts = std::clamp(NPCMaxUnequipAttempts, 1u, 10u);
    NPCRelicBlockDuration = std::clamp(NPCRelicBlockDuration, 1.f, 120.f);
    NPCSearchDelay = std::clamp(NPCSearchDelay, 0.f, 5.f);
    NPCSearchInterval = std::clamp(NPCSearchInterval, 0.5f, 30.f);
    NPCSweepInterval = std::clamp(NPCSweepInterval, 1.f, 60.f);
    HostileRelicImpactTime = std::clamp(HostileRelicImpactTime, 0.1f, 3.f);
    NearHostileRelicRange = std::clamp(NearHostileRelicRange, 50.f, 1000.f);
    NPCIncomingCatchChanceMultiplier = std::clamp(NPCIncomingCatchChanceMultiplier, 0.f, 3.f);
    TrailColorIndexLeviathan = std::min<uint32_t>(TrailColorIndexLeviathan, 6u);
    TrailColorIndexMjolnir = std::min<uint32_t>(TrailColorIndexMjolnir, 6u);
    TrailColorIndexDraupnir = std::min<uint32_t>(TrailColorIndexDraupnir, 6u);
    const auto clampTrailColor = [](RE::NiColorA& a_color) {
        a_color.red = std::clamp(a_color.red, 0.f, 1.f);
        a_color.green = std::clamp(a_color.green, 0.f, 1.f);
        a_color.blue = std::clamp(a_color.blue, 0.f, 1.f);
        a_color.alpha = 1.f;
    };
    clampTrailColor(TrailColorLeviathan);
    clampTrailColor(TrailColorMjolnir);
    clampTrailColor(TrailColorDraupnir);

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

    SKSEMenuFramework::SetSection("AnArchosCombat");
    static auto* menuInput = SKSEMenuFramework::AddInputEvent(OnMenuInput);
    static auto* menuEvents = SKSEMenuFramework::AddEvent(OnMenuEvent, 0.f);
    static_cast<void>(menuInput);
    static_cast<void>(menuEvents);
    SKSEMenuFramework::AddSectionItem("Combat", RenderCombat);
    SKSEMenuFramework::AddSectionItem("Weapon Calling", RenderCalling);
    SKSEMenuFramework::AddSectionItem("Relics", RenderRelics);
    SKSEMenuFramework::AddSectionItem("Spartan Rage", RenderRage);
    SKSEMenuFramework::AddSectionItem("NPC AI", RenderNPC);
    SKSEMenuFramework::AddSectionItem("Weapon Trails", RenderTrails);
    SKSEMenuFramework::AddSectionItem("Controls", RenderControls);
    SKSEMenuFramework::AddSectionItem("System", RenderSystem);
    spdlog::info("Registered AnArchosCombat settings pages with SKSE Menu Framework");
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
    if (!tdm) {
        tdm = reinterpret_cast<TDM_API::IVTDM2*>(TDM_API::RequestPluginAPI(TDM_API::InterfaceVersion::V2));
        if (tdm) {
            spdlog::info("Requesting TDM API ok");
            Config::IsTrueDirectionalMovementInstalled = true;
        } else {
            spdlog::warn("Requesting TDM API not ok");
        }
    } else {
        spdlog::debug("TDM API is already loaded");
    }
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
