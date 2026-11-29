#include "BladesOfChaos.h"

BladesOfChaos::BladesOfChaos(RE::TESBoundObject* a_object)
    : RelicWeapon(a_object)
{
    Initialize();
}

bool BladesOfChaos::Initialize()
{
    auto dataHandler = RE::TESDataHandler::GetSingleton();
    if (!dataHandler) return false;

    Config::RetroMovesetSpell = dataHandler->LookupForm<RE::SpellItem>(0x811, Config::BladesOfChaosModESP);
    if (!Config::RetroMovesetSpell) {
        spdlog::warn("can't find Blades of Chaos moveset spell");
        return true;
    }

    if (Config::RetroMoveset) {
        if (auto player = RE::PlayerCharacter::GetSingleton())
            player->AddSpell(Config::RetroMovesetSpell);
    }

    return true;
}
