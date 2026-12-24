#include "Caller.h"
#include "Weapons/SmartRelicWeapon.h"
#include "RelicManager.h"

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
        } else if (auto weaponToCall = _weaponToCall ? _weaponToCall->As<SmartRelicWeapon>() : nullptr; weaponToCall && !IsStowedForNPC(weaponToCall)) {
            std::optional<float> delay = (weaponToCall && weaponToCall->GetType() == RelicType::kMjolnir) ? Config::MjolnirArrivingDelay : std::nullopt;
            if (auto wielder = weaponToCall->GetWielder()) {
                if (auto wielderActor = wielder->GetActor(); wielderActor && wielderActor != parent->GetActor()) {
                    auto container = weaponToCall->EnsureWeaponContainer(wielderActor);
                    if (!container) {
                        spdlog::error("{} can't be forcefully called from {}: no weapon container", weaponToCall->weap->fullName, wielderActor->GetName());
                    } else if (success = weaponToCall->Call(this, false); success) {
                        const auto weaponForm = weaponToCall->GetWeapon();
                        const auto relicUniqueID = static_cast<std::uint16_t>(weaponToCall->relicIdentity & 0xFFFFu);
                        (void)ExtraDataUtil::StampWornIdentity(wielderActor, weaponForm, relicUniqueID);
                        ObjectUtil::Actor::UnEquipItem(wielderActor, false, false, false, true, true, true);
                        ObjectUtil::Actor::ResetEquipAnimationAfter(100, wielderActor);
                        auto xDataList = ExtraDataUtil::FindBaseExtraList(wielderActor, weaponForm);
                        if (xDataList && relicUniqueID != 0u && !ExtraDataUtil::IsWornList(xDataList)
                            && !ExtraDataUtil::SetRelicIdentity(xDataList, weaponForm->formID, relicUniqueID))
                            spdlog::warn("Caller: {} identity {:04X} could not be stamped onto its inventory list", weaponForm->GetFullName(), relicUniqueID);
                        wielderActor->RemoveItem(weaponForm, 1, RE::ITEM_REMOVE_REASON::kStoreInContainer, xDataList, container);
                        if (relicUniqueID != 0u && ExtraDataUtil::GetInventoryEntry(container, weaponForm)
                            && !ExtraDataUtil::EnsureInventoryIdentity(container, weaponForm, relicUniqueID))
                            spdlog::warn("Caller: {} identity {:04X} could not be verified in its stored-weapon container", weaponForm->GetFullName(), relicUniqueID);

                        wielder->SetRightHandRelic(nullptr);
                        weaponToCall->SetWielder(nullptr);
                        spdlog::info("weapon forcefully called from {}", wielderActor->GetName());
                    } else {
                        spdlog::info("{} has failed to forcefully call {}", parent->GetActor()->GetName(), weaponToCall->weap->fullName);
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
    return !throwableRelic || !throwableRelic->IsOutsideInventory();
}
RelicWeapon* Caller::FindCallableRelic() const noexcept
{
    RelicWeapon* bestOption = nullptr;
    const auto parentAVO = parent->GetActor() ? parent->GetActor()->AsActorValueOwner() : nullptr;
    const float alterationLevel = parentAVO ? parentAVO->GetActorValue(RE::ActorValue::kAlteration) : this->alterationLevel;
    if (const auto& knownRelics = parent->GetKnownRelics(); !knownRelics.empty()) {
        std::vector<CallableOption> options;
        for (uint16_t i = 0u; i < knownRelics.size(); ++i) {
            auto relic = RelicManager::GetSingleton()->GetActiveRelic(knownRelics[i]);
            if (!relic || !relic->HasAbility(RelicAbility::kCallable) || IsStowedForNPC(relic)) continue;
            auto owner = relic->GetOwner();
            if (relic->GetWielder() && relic->currentReference) {
                relic->currentReference = nullptr;
                relic->currentReferenceHandle = RE::ObjectRefHandle();
            }
            const bool isDropped = relic->ValidateCurrentReference();
            const bool wasOwnedByParent = owner == parent || relic->GetLastWielder() == parent || relic->GetWielder() == parent;
            const auto throwableRelic = relic->As<ThrowableRelicWeapon>();
            if (isDropped) {
                if (wasOwnedByParent) {
                    options.emplace_back(relic, CallableOption::State::kDropped, i);
                    spdlog::debug("{} is a dropped callable relic of {} at reference {:08X}", relic->weap->GetFullName(), parent->GetActor()->GetName(), relic->currentReference->formID);
                } else if (owner && alterationLevel > owner->meleeSkill * 3.f) {
                    options.emplace_back(relic, CallableOption::State::kStealing, i);
                } else if (!owner) {
                    options.emplace_back(relic, CallableOption::State::kAbandoned, i);
                }
                continue;
            }
            if (throwableRelic && wasOwnedByParent && throwableRelic->HasStuckedThrownWeapon()) {
                options.emplace_back(relic, CallableOption::State::kStucked, i);
                spdlog::debug("{} is a stuck callable relic of {}", relic->weap->GetFullName(), parent->GetActor()->GetName());
                continue;
            }
            if (owner && owner == parent) {
                if (auto wielder = relic->GetWielder()) {
                    if (wielder == parent) {
                        options.emplace_back(relic, CallableOption::State::kSheathed, i);
                        spdlog::error("WEIRD! Caller {} already equipping {}. This should never happen.", parent->GetActor()->GetName(), relic->weap->GetFullName());
                        continue;
                    } else if (alterationLevel > wielder->meleeSkill * 2.f) {
                        options.emplace_back(relic, CallableOption::State::kStolen, i);
                        continue;   //  break;
                    }
                } else if (const auto thrownRelic = relic->As<ThrowableRelicWeapon>()) {
                    auto carrier = relic->GetCarrier();
                    if (thrownRelic->HasActiveThrownWeapon()) {
                        if (carrier && carrier != parent) {
                            options.emplace_back(relic, CallableOption::State::kStolen, i);
                        } else if (carrier == parent) {
                            options.emplace_back(relic, CallableOption::State::kSheathed, i);
                        } else {
                            options.emplace_back(relic, CallableOption::State::kIdle, i);
                        }
                        continue;
                    }

                    if (carrier && carrier != parent) {
                        options.emplace_back(relic, CallableOption::State::kStolen, i);
                        continue;
                    } else if (carrier == parent) {
                        options.emplace_back(relic, CallableOption::State::kSheathed, i);
                        continue;
                    } else {
                        options.emplace_back(relic, CallableOption::State::kIdle, i);
                        continue;
                    }
                } else {
                    continue;
                }
            } else if (auto wielder = relic->GetWielder()) {
                if (wielder == parent) {
                    options.emplace_back(relic, CallableOption::State::kSheathed, i);
                    spdlog::error("WEIRD! Caller {} already equipping {}. This should never happen.", parent->GetActor()->GetName(), relic->weap->GetFullName());
                    continue;
                } else if (alterationLevel > wielder->meleeSkill * 3.f) {
                    options.emplace_back(relic, CallableOption::State::kStealing, i);
                    continue;   //  break;
                }
            } else if (const auto thrownRelic = relic->As<ThrowableRelicWeapon>()) {
                if (!relic->GetCarrier() && thrownRelic->HasActiveThrownWeapon()) {
                    options.emplace_back(relic, CallableOption::State::kAbandoned, i);
                    continue;   //  break;
                } else if (relic->GetCarrier() != parent) {
                    options.emplace_back(relic, CallableOption::State::kStealing, i);
                    continue;
                } else if (relic->GetCarrier()) {
                    options.emplace_back(relic, CallableOption::State::kSheathed, i);
                    continue;
                }
            } else {
                continue;
            }
        }

        if (!options.empty()) {
            std::stable_sort(options.begin(), options.end(), 
                [&](const auto& a, const auto& b) {
                    if (a.state != b.state) return a.state > b.state;
                    return a.recency > b.recency;
                }
            );
            bestOption = options.front().weapon;
            for (const auto& option : options)
                spdlog::debug("callable option: {} state {} recency {}", option.weapon->weap->GetFullName(), static_cast<std::uint8_t>(option.state), option.recency);
        }
    } return bestOption;
}
RelicWeapon* Caller::GetCallableRelic() noexcept
{
    _weaponToCall = nullptr;
    if (!parent) return nullptr;
    const auto requested = std::exchange(_requestedRelic, 0u);
    if (requested != 0u && !parent->GetRightHandRelic()) {
        if (auto relic = RelicManager::GetSingleton()->GetActiveRelic(requested);
            relic && relic->HasAbility(RelicAbility::kCallable) && !relic->IsEquipped() && !IsStowedForNPC(relic))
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
