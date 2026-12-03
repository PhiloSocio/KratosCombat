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
        if (a_weaponToCall && a_weaponToCall->Call(this, false); success) {
            return;
        } else if (auto weaponToCall = _weaponToCall ? _weaponToCall->As<SmartRelicWeapon>() : nullptr) {
            std::optional<float> delay = (weaponToCall && weaponToCall->GetType() == RelicType::kMjolnir) ? Config::MjolnirArrivingDelay : std::nullopt;
            if (auto wielder = weaponToCall->GetWielder(); wielder && wielder->GetActor() != parent->GetActor()) {
            //    if (success = weaponToCall->Call(this, false, 1.618f); success) {
            //        weaponToCall->currentReference = wielder->GetActor()->DropObject(weaponToCall->GetWeapon(), nullptr, 1, nullptr, nullptr).get().get();
                    spdlog::info("weapon forcefully called from {}", wielder->GetActor()->GetName());
            //    }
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
RelicWeapon* Caller::FindCallableRelic() const noexcept
{
    RelicWeapon* bestOption = nullptr;
    if (const auto& knownRelics = parent->GetKnownRelics(); !knownRelics.empty()) {
        std::vector<CallableOption> options;
        for (const auto& relicID : knownRelics) {
            auto relic = RelicManager::GetSingleton()->GetActiveRelic(relicID);
            spdlog::debug("0");
            if (!relic || !relic->HasAbility(RelicAbility::kCallable)) continue;
            spdlog::debug("1");
            auto owner = relic->GetOwner();
            if (owner && owner == parent) {
                if (auto wielder = relic->GetWielder()) {
                    if (wielder == parent) {
                        options.emplace_back(relic, CallableOption::State::kSheathed);
                        spdlog::error("WEIRD! Caller {} already equipping {}. This should never happen.", parent->GetActor()->GetName(), relic->weap->GetFullName());
                        continue;
                    } else if (alterationLevel > wielder->meleeSkill * 2.f) {
                        spdlog::debug("2");
                        options.emplace_back(relic, CallableOption::State::kStolen);
                        continue;   //  break;
                    }
                } else if (const auto thrownRelic = relic->As<ThrowableRelicWeapon>()) {
                    auto carrier = relic->GetCarrier();
                    if (thrownRelic->HasActiveThrownWeapon()) {
                        if (carrier && carrier != parent) {
                            spdlog::debug("3a");
                            options.emplace_back(relic, CallableOption::State::kStolen);
                        } else {
                            spdlog::debug("3b");
                            options.emplace_back(relic, CallableOption::State::kIdle);
                        }
                        continue;
                    }

                    if (carrier && carrier != parent) {
                        spdlog::debug("3c");
                        options.emplace_back(relic, CallableOption::State::kStolen);
                        continue;
                    } else if (carrier == parent) {
                        spdlog::debug("3d");
                        options.emplace_back(relic, CallableOption::State::kSheathed);
                        continue;
                    } else {
                        spdlog::debug("3e");
                        options.emplace_back(relic, CallableOption::State::kIdle);
                        continue;
                    }
                } else {
                    continue;
                }
            } else if (auto wielder = relic->GetWielder()) {
                if (wielder == parent) {
                    options.emplace_back(relic, CallableOption::State::kSheathed);
                    spdlog::error("WEIRD! Caller {} already equipping {}. This should never happen.", parent->GetActor()->GetName(), relic->weap->GetFullName());
                    continue;
                } else if (alterationLevel > wielder->meleeSkill * 3.f) {
                    spdlog::debug("4");
                    options.emplace_back(relic, CallableOption::State::kStealing);
                    continue;   //  break;
                }
            } else if (const auto thrownRelic = relic->As<ThrowableRelicWeapon>()) {
                spdlog::debug("5");
                if (!relic->GetCarrier() && thrownRelic->HasActiveThrownWeapon()) {
                    options.emplace_back(relic, CallableOption::State::kAbandoned);
                    continue;   //  break;
                } else if (relic->GetCarrier() != parent) {
                    options.emplace_back(relic, CallableOption::State::kStealing);
                    continue;
                } else if (relic->GetCarrier()) {
                    options.emplace_back(relic, CallableOption::State::kSheathed);
                    continue;
                }
            } else {
                spdlog::debug("6");
                continue;
            }
        }

        if (!options.empty()) {
            std::sort(options.begin(), options.end(), 
                [&](const auto& a, const auto& b) {
                    return a.state > b.state;
                }
            );
            bestOption = options.front().weapon;
        }
    } return bestOption;
}
RelicWeapon* Caller::GetCallableRelic() noexcept
{
    _weaponToCall = nullptr;
    if (!parent) return nullptr;
    if (!parent->GetRightHandRelic()) {
        if (auto lastRelic = parent->GetLastRightHandRelic();
            lastRelic && !lastRelic->IsEquipped() &&
            lastRelic->GetCarrier() != parent &&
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
