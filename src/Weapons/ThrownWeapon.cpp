#include "ThrownWeapon.h"
#include "ThrowableRelicWeapon.h"
#include "Actors/BaseActor.h"
#include "Actors/Capabilities/Thrower.h"
#include "Assets.h"
#include "util.h"

using namespace MathUtil;
using namespace GameSettingUtil;
using namespace ObjectUtil::Node;

ThrownWeapon::ThrownWeapon(ThrowableRelicWeapon& a_weapon)
    : weapon(a_weapon),
      weap(a_weapon.weap),
      currentReference(a_weapon.currentReference)
{
    ThrowableWeaponDummyProjectile = weapon.ThrowableWeaponDummyProjectile;
    ThrowableWeaponDummyAmmo = weapon.ThrowableWeaponDummyAmmo;
    if (ThrowableWeaponDummyProjectile)
        currentGravity.store(ThrowableWeaponDummyProjectile->data.gravity);
    throwState = ThrowState::kThrowable;
}

const RE::NiColorA& ThrownWeapon::TrailData::GetColorByIndex(const uint32_t a_index) const noexcept
{
    switch ((TrailColor)a_index) {
    case TrailColor::kWhite:   return WHITE;
    case TrailColor::kIceBlue: return ICEBLUE;
    case TrailColor::kSkyBlue: return SKYBLUE;
    case TrailColor::kBlue:    return BLUE;
    case TrailColor::kYellow:  return YELLOW;
    case TrailColor::kGold:    return GOLD;
    case TrailColor::kSilver:  return SILVER;
    default:                   return WHITE;
    }
}
const std::string& ThrownWeapon::TrailData::GetTrailMeshByEnchantment(const RE::EnchantmentItem* a_ench) const noexcept
{
    const auto enchEffect  = (a_ench && !a_ench->effects.empty()) ? a_ench->effects[0] : nullptr;
    const auto baseEffect  = enchEffect ? enchEffect->baseEffect : nullptr;
    const auto keywords    = baseEffect ? baseEffect->keywords : nullptr;
    const auto keyword     = (keywords && *keywords) ? keywords[0] : nullptr;
    const auto keywordName = keyword ? static_cast<std::string_view>(keyword->formEditorID) : std::string_view{};
    if (keywordName.empty())                                   return Config::TrailModelPathDef;
    if (keywordName.find("Frost"sv) != std::string_view::npos) return Config::TrailModelPathFrost;
    if (keywordName.find("Shock"sv) != std::string_view::npos) return Config::TrailModelPathShock;
    if (keywordName.find("Fire"sv)  != std::string_view::npos) return Config::TrailModelPathFire;
                                                               return Config::TrailModelPathMagic;
}
ThrownWeapon::TrailData::TrailData(const std::string a_meshDirectory, const float a_intensity, const uint32_t a_colorIndex)
{
    trailOverride = TrailOverride(
        Config::TrailLifetimeMult * a_intensity,
        GetColorByIndex(a_colorIndex),
        Config::TrailColorScaleMult * a_intensity,
        a_meshDirectory
    );
}

bool ThrownWeapon::IsEquipped() const noexcept
{
    return weapon.IsEquipped();
}
BaseActor* ThrownWeapon::GetCarrier() const noexcept
{
    return weapon.GetCarrier();
}
SoundManager& ThrownWeapon::GetSoundManager() const noexcept { return weapon.GetSoundManager(); }
RE::Actor* ThrownWeapon::GetThrowerActor() const
{
    return GetThrower() && GetThrower()->GetParent() ? GetThrower()->GetParent()->GetActor() : nullptr;
}
RE::NiTransform ThrownWeapon::GetWorldTransform()
{
    if (currentReference) {
        if (auto droppedModel = currentReference->GetCurrent3D()) {
            transformW = ObjectUtil::Node::GetHavokBHKRigidBodyWorldTransform(droppedModel, true);
            if (transformW == RE::NiTransform()) {
                transformW = droppedModel->world;
                transformW.translate /= 70.f;
            }
            return transformW;
        }
    }
    if (replacedProjectileModel) {
        transformW = ObjectUtil::Node::GetHavokBHKRigidBodyWorldTransform(replacedProjectileModel.get(), true);
        if (transformW == RE::NiTransform()) {
            transformW = replacedProjectileModel->world;
            transformW.translate /= 70.f;
        }
        return transformW;
    }
    return {};
}
RE::NiTransform ThrownWeapon::GetLocalTransform()
{
    RE::NiTransform ret;
    if (replacedProjectileModel) {
        transformL = replacedProjectileModel->local;
        ret = transformL;
    } else ret = transformPL;
    return ret;
}

bool ThrownWeapon::InitiateTransform() noexcept
{
    if (!_transformInitiated) {
        if (weaponParentNode && weaponParentNode->parent && projectileModel) {
            RE::NiUpdateData updateData;
            updateData.flags.set(RE::NiUpdateData::Flag::kNone);
            updateData.time = 0.f;
            if (!_hitTransformApplied) {
                Algebra::SetRotationMatrix(projectileModel->local.rotate, -direction.x, direction.y, direction.z);
                projectileModel->Update(updateData);
            }
            weaponParentNode->Update(updateData);
            startLocalTranslation = weaponParentNode->local.translate;
            startLocalRotation = weaponParentNode->parent->world.rotate.Transpose() * startWorldRotation;

            weaponParentNode->local.rotate = startLocalRotation;
            weaponParentNode->Update(updateData);
            _transformInitiated = true;
        }
    } return _transformInitiated;
}
bool ThrownWeapon::PrepareWeaponModel(RE::NiAVObject* a_sourceModel) noexcept
{
    const auto sourceModel = a_sourceModel ? a_sourceModel : weapon.GetCachedWeaponModel().get();
    if (!sourceModel) {
        spdlog::debug("{} cannot prepare its projectile model: no source or cached weapon model", weap ? weap->GetFullName() : "unknown weapon");
        return false;
    }

    auto copyWeaponModel = sourceModel->Clone();
    auto copyWeaponModelNode = copyWeaponModel ? copyWeaponModel->AsNode() : nullptr;
    if (!copyWeaponModelNode || copyWeaponModelNode->GetChildren().empty()) {
        spdlog::debug("{} cannot prepare its projectile model: clone is invalid or empty (source {:p}, clone {:p})", weap ? weap->GetFullName() : "unknown weapon", static_cast<const void*>(sourceModel), static_cast<const void*>(copyWeaponModel));
        weaponModelSterilizedCopy.reset();
        return false;
    }

    weaponModelSterilizedCopy.reset(copyWeaponModelNode);
    weaponModelSterilizedCopy->local = RE::NiTransform();

    _modelInitiated = false;
    _modelInitWarned = false;
    spdlog::debug("{} prepared its projectile model from {:p}", weap ? weap->GetFullName() : "unknown weapon", static_cast<const void*>(sourceModel));
    return true;
}
void ThrownWeapon::InitiateModel() noexcept
{
    if (_modelInitiated)
        return;

    const auto projectileNode = projectile ? projectile->Get3D2() : nullptr;
    if (!projectileModel || !projectileNode || projectileModel.get() != projectileNode || !weaponModelSterilizedCopy) {
        if (!_modelInitWarned && projectileModel && projectile && projectileNode) {
            spdlog::warn("{} model initialization is waiting: projectile node {}, model copy {}", weap ? weap->GetFullName() : "unknown weapon", static_cast<const void*>(projectileNode), static_cast<const void*>(weaponModelSterilizedCopy.get()));
            _modelInitWarned = true;
        }
        return;
    }

    const auto& children = projectileModel->GetChildren();
    if (children.empty()) {
        if (!_modelInitWarned) {
            spdlog::warn("{} projectile model has no attachment node", weap ? weap->GetFullName() : "unknown weapon");
            _modelInitWarned = true;
        }
        return;
    }

    auto weaponParentBone = children[0];
    weaponParentNode.reset(weaponParentBone ? weaponParentBone->AsNode() : nullptr);
    if (!weaponParentNode) {
        if (!_modelInitWarned) {
            spdlog::warn("{} projectile attachment node is not a NiNode", weap ? weap->GetFullName() : "unknown weapon");
            _modelInitWarned = true;
        }
        return;
    }

    replacedProjectileModel = std::move(weaponModelSterilizedCopy);
    weaponParentNode->GetFlags().reset(RE::NiAVObject::Flag::kHidden);
    weaponParentNode->GetFlags() |= RE::NiAVObject::Flag::kAlwaysDraw;
    if (replacedProjectileModel->parent) {
        replacedProjectileModel->parent->DetachChild(replacedProjectileModel.get());
        replacedProjectileModel->parent = nullptr;
    }

    RE::NiUpdateData updateData;
    updateData.flags.set(RE::NiUpdateData::Flag::kNone);
    updateData.time = 0.f;
    replacedProjectileModel->Update(updateData);

    replacedProjectileModel->local = RE::NiTransform();
    weaponParentNode->local = RE::NiTransform();
    weaponParentNode->AttachChild(replacedProjectileModel.get(), false);
    ObjectUtil::Node::ReplaceRigidBody(projectileModel.get(), ObjectUtil::Node::GetRigidBody(replacedProjectileModel.get()));
    weaponParentNode->Update(updateData);
    projectileModel->GetFlags().reset(RE::NiAVObject::Flag::kHidden);
    projectileModel->GetFlags() |= RE::NiAVObject::Flag::kAlwaysDraw;
    if (replacedProjectileModel->parent != weaponParentNode.get()) {
        if (!_modelInitWarned) {
            spdlog::warn("{} weapon model attachment failed: projectile={}, attachment={}, weaponModel={}",
                weap ? weap->GetFullName() : "unknown weapon",
                static_cast<const void*>(projectileModel.get()),
                static_cast<const void*>(weaponParentNode.get()),
                static_cast<const void*>(replacedProjectileModel.get()));
            _modelInitWarned = true;
        }
        return;
    }

    _modelInitiated = true;
    _modelInitWarned = false;
}

bool ThrownWeapon::InitiateTrail() noexcept
{
    if (!_trailInitiated) {
        auto bone = replacedProjectileModel.get();
        if (bone) {
            const bool isCharged = weapon.IsCharged(*this);
            const float intensity = isCharged ? 1.69f : 1.f;
            const auto meshOverride = isCharged ? trailData.GetTrailMeshByEnchantment(ench) : Config::TrailModelPathDef;

            trailData.trailOverride.meshOverride       = meshOverride;
            trailData.trailOverride.baseColorScaleMult = Config::TrailColorScaleMult * intensity;
            trailData.trailOverride.lifetimeMult       = Config::TrailLifetimeMult * intensity;
            switch (weapon.GetType()) {
            case RelicType::kLeviathanAxe:
                trailData.trailOverride.baseColorOverride = Config::TrailColorLeviathan;
                break;
            case RelicType::kMjolnir:
                trailData.trailOverride.baseColorOverride = Config::TrailColorMjolnir;
                break;
            case RelicType::kDraupnir:
                trailData.trailOverride.baseColorOverride = Config::TrailColorDraupnir;
                break;
            default:
                break;
            }

            if (Config::DrawTrails && (APIs::precision || APIs::Request())) {
                trailData.transformOverride.additionalRotation = RE::NiMatrix3(0.f, 0.f, -NI_HALF_PI);
                trailData.transformOverride.scale = bone->worldBound.radius * 0.01f;
                auto node = RE::NiNode::Create(0);
                trailData.trailParentNode.reset(node);
                if (node) {
                    node->name = "trailParentNode";
                    bone->AttachChild(node, false);
                    APIs::precision->AddTrailEffect(
                        node,
                        projectile->GetParentCell(),
                        trailData.trailOverride,
                        trailData.transformOverride);
                    if (isCharged) {
                        trailData.trailOverride.meshOverride = Config::TrailModelPathDef;
                        APIs::precision->AddTrailEffect(
                            node,
                            projectile->GetParentCell(),
                            trailData.trailOverride,
                            trailData.transformOverride);
                    }
                    _trailInitiated = true;
                }
            }
        }
    } return _trailInitiated;
}
void ThrownWeapon::UpdateRotation(const float a_delta, const float a_livingTime, RE::NiPoint3& a_angles) noexcept
{
    if (weaponParentNode && !_hitTransformApplied) {
        auto& localRotation = weaponParentNode->local.rotate;
        const float blendDuration = std::max(Config::RotationBlendDuration, 1e-6f);
        if (!_rotationBlended && a_livingTime < std::max(blendDuration, a_delta)) {
            const float linearT = std::clamp((a_livingTime + a_delta) / blendDuration, 0.f, 1.f);
            const float t = linearT * linearT * (3.f - 2.f * linearT);
            localRotation = Algebra::InterpolateRotation(const_cast<const RE::NiMatrix3&>(startLocalRotation), targetLocalRotation, t);
            if (rotationType != RotationType::kNone) {
                const float angleZ = -Config::ThrowRotationSpeed * a_livingTime;
                localRotation = localRotation * RE::NiMatrix3(0.f, 0.f, angleZ);
            }
        } else {
            _rotationBlended = true;
            if (rotationType != RotationType::kNone) {
                localRotation = localRotation * RE::NiMatrix3(0.f, 0.f, -Config::ThrowRotationSpeed * a_delta);
            }
        }
        a_angles.x = asin(direction.z);
        a_angles.z = atan2(direction.x, direction.y);
        if (a_angles.z < 0.f) {
            a_angles.z += PI;
        }
        if (direction.x < 0.f) {
            a_angles.z += PI;
        }
        Algebra::SetRotationMatrix(projectileModel->local.rotate, -direction.x, direction.y, direction.z);
    }
}
void ThrownWeapon::UpdateTranslation(const float a_delta, const float a_livingTime) noexcept
{
    if (weaponParentNode) {
        auto& localTranslation = weaponParentNode->local.translate;
        if (!_translationBlended && a_livingTime < std::max(Config::RotationBlendDuration * 2.f, a_delta)) {
            const float t = std::clamp(a_livingTime / Config::RotationBlendDuration / 2.f, 0.f, 1.f);
            localTranslation = Algebra::BlendVectors(const_cast<const RE::NiPoint3&>(startLocalTranslation), targetLocalTranslation, t);

            if (replacedProjectileModel) {
                auto& weaponLocalTranslation = replacedProjectileModel->local.translate;
                auto rotationOriginOffset = targetLocalTranslation.y / Config::HitRotationZcos;
                weaponLocalTranslation += RE::NiPoint3(0.f, rotationOriginOffset * 0.1669f, 0.f) * a_delta * 0.5f / Config::RotationBlendDuration;
            }

            if (_hitTransformApplied) {
                localTranslation = targetLocalTranslation;
                _translationBlended = true;
            }
        } else {
            _translationBlended = true;
        //    if (rotationType != RotationType::kNone) {
        //        localTranslation = localRotation * RE::NiMatrix3(0.f, 0.f, -Config::ThrowRotationSpeed * a_delta);
        //    }
        }
    }
}
void ThrownWeapon::FadeTrail()
{
    if (!trailRemoveUpdate.IsTimeToUpdate()) return;

    if (projectile && projState == ProjectileState::kHavok && replacedProjectileModel) {
        auto velocity = ObjectUtil::Node::GetVelocity(replacedProjectileModel.get(), *g_deltaTime);
        auto speed = velocity.Length();
        if (speed != 0.f && speed < 669.f) {
            RemoveTrail();
            trailRemoveUpdate.Done();
        }
    } else {
        RemoveTrail();
        trailRemoveUpdate.Done();
    }
}
void ThrownWeapon::RemoveTrail()
{
    auto trailParentBone = trailData.trailParentNode.get();
    if (trailParentBone && replacedProjectileModel && trailParentBone->parent == replacedProjectileModel.get()) {
        replacedProjectileModel->DetachChild(trailParentBone);
    }
    trailData.trailParentNode.reset();
    _trailInitiated = false;

    if (IsEquipped() || GetThrowState() == ThrowState::kArrived) {
        if (replacedProjectileModel) {
            if (replacedProjectileModel->parent) {
                replacedProjectileModel->parent->DetachChild(replacedProjectileModel.get());
                replacedProjectileModel->parent = nullptr;
            }
            replacedProjectileModel.reset();
        }
    }
    OnTrailDelete();
    if (IsEquipped() || GetThrowState() == ThrowState::kArrived)
        weaponParentNode.reset();
    spdlog::debug("{} projectile trail deleted", weap->GetFullName());
}

bool ThrownWeapon::Throw(Thrower* a_thrower, const RotationType a_rotationType, std::optional<ProjectileRot> a_pRot, std::optional<RE::NiPoint3> a_origin, const ThrowType a_throwType, const float a_chargeDuration)
{
    bool result = false;
    throwingChargeDuration = a_chargeDuration;
    isPenetrating = false;
    isDestroyed.store(false);
    destructionHandled = false;
    gravityFrozen.store(false);
    isAuxiliary = false;
    isThrown = false;

    thrower = a_thrower;
    throwerParent = thrower ? thrower->GetParent() : nullptr;
    if (!thrower || !throwerParent || !throwerParent->IsValid()) {
        spdlog::debug("thrower is invalid");
        return result;
    }

    auto throwerActor = GetThrowerActor();
    if (!throwerActor) {
        spdlog::debug("thrower actor is invalid");
        return result;
    }

    auto& rHandBone = throwerParent->GetRHandBone();
    auto& weaponBone = throwerParent->GetWeaponBone();
    auto& animObjectRBone = throwerParent->GetAnimObjectRBone();
    if (!rHandBone ||
        !weaponBone ||
        !animObjectRBone ||
        !weap ||
        !ThrowableWeaponDummyAmmo ||
        !ThrowableWeaponDummyProjectile)
    {
        spdlog::debug("thrower bones are invalid");
        return result;
    }

    const auto& throwSnapshot = thrower->GetThrowSnapshot();
    const bool useSnapshot = throwSnapshot.has_value();

    rotationType = a_rotationType;
    throwingType = a_throwType;
    startWorldRotation = useSnapshot ? throwSnapshot->weaponRotation : weaponBone->world.rotate;

    auto weaponDamage = (float)weap->attackDamage;
    if (throwerActor->IsPlayerRef()) {
        const auto difficulty = RE::PlayerCharacter::GetSingleton()->GetGameStatsData().difficulty;
        weaponDamage *= PlayerAttackDamageMultByDifficulty(difficulty);
    }

    const auto handPosition = useSnapshot ? throwSnapshot->handPosition : rHandBone->world.translate;
    const auto handPreviousPosition = useSnapshot ? throwSnapshot->handPreviousPosition : rHandBone->previousWorld.translate;
    const auto handVelocity = (handPosition - handPreviousPosition) / *g_deltaTime;    // g_deltaTimeRealTime?
    auto origin = handPosition;

    if (a_pRot.has_value()) {
        projectileRotation = a_pRot.value();
    } else if (a_throwType == ThrowType::kMelee) {
        throwerActor->Unk_A0(weaponBone, projectileRotation.x, projectileRotation.z, origin);
    } else {
        projectileRotation = useSnapshot
            ? RE::Projectile::ProjectileRot(throwSnapshot->aimAngle, throwSnapshot->aimHeading)
            : RE::Projectile::ProjectileRot(throwerActor->GetAimAngle(), throwerActor->GetAimHeading());
        if (!throwerActor->IsPlayerRef()) {
            const auto accuracyCoefficient = std::max(thrower->GetAccuracyFactor(), 1.f);
            projectileRotation.x += MathUtil::Angle::DegreeToRadian((1.69f / accuracyCoefficient) * MathUtil::Algebra::GenerateRandomFloat(-1.69f, 1.69f));
            projectileRotation.z += MathUtil::Angle::DegreeToRadian((1.69f / accuracyCoefficient) * MathUtil::Algebra::GenerateRandomFloat(-1.69f, 1.69f));
        }
    }
    auto throwDir = Algebra::PitchYawToVector(projectileRotation);
    throwDir.Unitize();

    if (a_throwType == ThrowType::kMelee) {
        origin -= throwDir * length * 0.5f;
    } else {
        origin += throwDir * handVelocity.Length() * *g_deltaTime;
    }

    if (a_origin.has_value()) origin = a_origin.value();

    RE::Projectile::LaunchData lData(ThrowableWeaponDummyProjectile, throwerActor, origin, projectileRotation);
//    RE::Projectile::LaunchData lData(throwerActor, origin, projectileRotation, ThrowableWeaponDummyAmmo, weap);
    lData.poison = ObjectUtil::Poison::GetEquippedObjPoison(throwerActor, false);

    ench = nullptr;
    if (ObjectUtil::Enchantment::GetEquippedWeaponCharge(throwerActor) > 0.f)
        lData.enchantItem = ObjectUtil::Enchantment::GetEquippedWeaponEnchantment(throwerActor);

    ench = lData.enchantItem;

    const float impulse = thrower->GetImpulsePower(weap->weight);    // [mN.s]

    RE::NiPoint3 throwerVelocity;
    if (useSnapshot) throwerVelocity = throwSnapshot->actorVelocity;
    else throwerActor->GetLinearVelocity(throwerVelocity);
    RE::NiPoint3 throwVelocity = throwerVelocity + throwDir * impulse / weap->weight;

    length = useSnapshot ? throwSnapshot->weaponRadius : weaponBone->worldBound.radius;
    targetLocalRotation = RotationAngle(a_rotationType);
    targetLocalTranslation = TranslationOffset(a_rotationType, length, Config::HitRotationZcos);

    float collisionRadius = a_rotationType == RotationType::kNone ? 6.9f : length * 0.36f;

    auto& projBaseData = ThrowableWeaponDummyProjectile->data;
    projBaseData.collisionRadius = collisionRadius;
//    projBaseData.light = light;
    projBaseData.speed = throwVelocity.Length();
    projBaseData.force = impulse / 1000.f;   // [N.s]
    projBaseData.range = 69696.9f;
    if (a_throwType == ThrowType::kMelee)
        projBaseData.range = length > 69.f ? length * 2.1f : 137.f + 6.9f;

    if (!weapon.PreThrow(*this, lData)) return false;

    GetSoundManager().PlayThrowingSounds(reinterpret_cast<RE::NiAVObject**>(&rHandBone));

    RE::ProjectileHandle pHandle;
    if (auto pHandlePtr = RE::Projectile::Launch(&pHandle, lData); pHandlePtr && pHandlePtr->get().get()) {
        projectileHandle = *pHandlePtr;
        launchTime = AsyncUtil::GameTime::GetEngineTime();
        projectile = pHandlePtr->get().get();
        projectile->inGameFormFlags.set(RE::TESForm::InGameFormFlag::kForcedPersistent);
        projState = ProjectileState::kLaunched;
        currentGravity.store(projBaseData.gravity);
        gravityFrozen.store(false);

        auto& rtData = projectile->GetProjectileRuntimeData();
        rtData.weaponDamage = weaponDamage * thrower->GetChargeMultiplier();
        rtData.weaponDamage *= thrower->IsThrowing(ThrowType::kPowerThrow) ? 1.5f : 1.f;
        throwableDamage = rtData.weaponDamage;

        _rotationBlended = false;
        _translationBlended = false;
        _transformInitiated = false;
        _hitTransformApplied = false;
        _collisionInitiated = false;
        _trailInitiated = false;

        if (weapon.isCountless || (!weaponModelSterilizedCopy && !replacedProjectileModel)) {
            _modelInitiated = false;
        //    RE::NiObjectPtr weaponCopy;
        //    weaponBone->CreateDeepCopy(weaponCopy);
        //    if (auto weaponCopyNode = weaponCopy ? weaponCopy->AsNode() : nullptr) {
        //        weaponModelCopy = RE::NiPointer<RE::NiNode>(weaponCopyNode);
        //    }
            if (!PrepareWeaponModel(weaponBone))
                spdlog::error("{} weapon model could not be cloned for throwing", weap->GetFullName());
            else
                (void)weapon.CacheWeaponModel(weaponBone);
        } else if (replacedProjectileModel) {
            weaponModelSterilizedCopy = std::move(replacedProjectileModel);
            if (weaponModelSterilizedCopy->parent) {
                weaponModelSterilizedCopy->parent->DetachChild(weaponModelSterilizedCopy.get());
                weaponModelSterilizedCopy->parent = nullptr;
            }
            _modelInitiated = false;
        }

        if (weapon.isCountless) {

            spdlog::info("{} throwed by {}, raw damage is: {}", weap->GetFullName(), throwerActor->GetName(), throwableDamage);
            return true;
        }
        if (GetThrowState() != ThrowState::kThrowable) return true;

        SetThrowState(ThrowState::kThrown);

        TransferToWeaponContainer(throwerActor);

        result = true;
    } else {
        spdlog::error("can't create the projectile for the weapon! try with other weapons, then reinstall the mod if you can't throw any weapon.");
    }
    if (result) {

        spdlog::info("{} throwed by {}, raw damage is: {}", weap->GetFullName(), throwerActor->GetName(), throwableDamage);
    }

    return result;
}

void ThrownWeapon::TransferToWeaponContainer(RE::Actor* a_actor)
{
    if (!a_actor || !weap || !throwerParent || !throwerParent->IsValid())
        return;

    auto container = weapon.EnsureWeaponContainer(a_actor);
    if (!container)
        return;

    const auto uniqueID = static_cast<std::uint16_t>(weapon.relicIdentity & 0xFFFFu);
    if (!ExtraDataUtil::StampWornIdentity(a_actor, weap, uniqueID))
        spdlog::debug("{} has no worn extra list to stamp for {}", weap->GetFullName(), a_actor->GetName());
    ObjectUtil::Actor::UnEquipItem(a_actor, false, false, false, true, true, true);
    ObjectUtil::Actor::ResetEquipAnimationAfter(100, a_actor);
    auto transferList = ExtraDataUtil::FindTransferExtraList(a_actor, weap, uniqueID);
    if (transferList && ExtraDataUtil::GetUniqueIDFromExtraList(transferList, std::nullopt) != uniqueID)
        transferList = nullptr;
    if (!transferList && uniqueID != 0u && ExtraDataUtil::EnsureInventoryIdentity(a_actor, weap, uniqueID))
        transferList = ExtraDataUtil::FindTransferExtraList(a_actor, weap, uniqueID);
    if (!transferList || uniqueID == 0u || ExtraDataUtil::GetUniqueIDFromExtraList(transferList, std::nullopt) != uniqueID) {
        spdlog::error("{} throw inventory transfer aborted: instance {:04X} has no exact source extra list in {}'s inventory", weap->GetFullName(), uniqueID, a_actor->GetName());
        return;
    }
    spdlog::debug("{} is entering its stored-weapon container with instance {:04X} from extra list {:p}", weap->GetFullName(), uniqueID, static_cast<void*>(transferList));
    a_actor->RemoveItem(weap, 1, RE::ITEM_REMOVE_REASON::kStoreInContainer, transferList, container);

    auto containerEntry = ExtraDataUtil::GetInventoryEntry(container, weap);
    if (!containerEntry) {
        spdlog::error("{} could not be moved to its stored-weapon container after throwing", weap->GetFullName());
        return;
    }

    if (!ExtraDataUtil::EnsureTransferInventoryIdentity(container, weap, uniqueID)) {
        spdlog::error("{} identity {:04X} could not be repaired in the stored-weapon container", weap->GetFullName(), uniqueID);
        return;
    }
    auto storedList = ExtraDataUtil::FindTransferExtraList(container, weap, uniqueID);
    if (!storedList || ExtraDataUtil::GetUniqueIDFromExtraList(storedList, std::nullopt) != uniqueID) {
        spdlog::error("{} throw inventory transfer failed: instance {:04X} was not preserved in its stored-weapon container", weap->GetFullName(), uniqueID);
        return;
    }

    throwerParent->SetRightHandRelic(nullptr);
    weapon.SetCurrentReference(nullptr);
    weapon.SetWielder(nullptr);
}

void ThrownWeapon::UpdateProjectile(RE::Projectile* a_this, float a_delta)
{
    if (!a_this) return;

    auto& runtimeData = a_this->GetProjectileRuntimeData();
    const auto& projectileLivingTime = runtimeData.livingTime;
    auto& pos   = a_this->data.location;
    auto& angle = a_this->data.angle;
    auto& vel = runtimeData.linearVelocity;
    auto dir = vel; dir.Unitize();

    livingTime = GetLivingTime();
    position   = pos;
    velocity   = vel;

    if (_hitTransformApplied) {
        angle = angles;
    } else {
        direction = dir;
        angles = angle;
    }

    auto projectileNode = a_this->Get3D2();
    if (!projectileNode) {
        if (_projectile3DLoadRetry <= 0.f) {
            _projectile3DLoadRetry = 0.1f;
            a_this->Load3D(false);
            projectileNode = a_this->Get3D2();
        }
        if (!projectileNode) {
            if (!_projectile3DWarned) {
                spdlog::debug("{} projectile 3D is not streamed yet; recall simulation will continue", weap ? weap->GetFullName() : "unknown weapon");
                _projectile3DWarned = true;
            }
            _projectile3DLoadRetry = std::max(0.f, _projectile3DLoadRetry - a_delta);
            return;
        }
    }

    auto projectileFadeNode = projectileNode->AsFadeNode();
    if (!projectileFadeNode) {
        if (!_projectile3DWarned) {
            spdlog::warn("{} projectile 3D node is not a fade node", weap ? weap->GetFullName() : "unknown weapon");
            _projectile3DWarned = true;
        }
        return;
    }

    _projectile3DLoadRetry = 0.f;
    _projectile3DWarned = false;
    if (projectileModel.get() != projectileNode) {
        projectileModel.reset(projectileFadeNode);
        if (GetThrowState() == ThrowState::kThrown)
            GetSoundManager().PlayThrowingLoopSounds(reinterpret_cast<RE::NiAVObject**>(&projectileModel));
        launchTime = AsyncUtil::GameTime::GetEngineTime();
        livingTime = 0.f;
    }
    InitiateModel();

    livingTime = GetLivingTime();
    if (projState == ProjectileState::kTransition) return;

    if (projectileLivingTime > 0.3f && GetThrowState() == ThrowState::kThrown) SetThrowState(ThrowState::kCanArrive);
    if (projectileLivingTime > a_delta * 2.f && !InitiateTrail()) {}

    if (GetThrowState() == ThrowState::kArriving) return;

    if (!InitiateTransform()) {}

    const float speed = velocity.Length();
    vel -= direction * a_delta * (aeroDragCoeff * speed * speed);

    if (!gravityFrozen.load(std::memory_order_relaxed)) {
        auto current = currentGravity.load(std::memory_order_relaxed);
        if (livingTime < Config::NoGravityDurationLeviathan) {
            currentGravity.store(0.f, std::memory_order_relaxed);
        } else if (current < gravity) {
            currentGravity.store(std::min(gravity, current + a_delta * gravity), std::memory_order_relaxed);
        }
    }

    UpdateRotation(a_delta, livingTime, angle);
    UpdateTranslation(a_delta, livingTime);
}

bool ThrownWeapon::OnHit(RE::ArrowProjectile* a_projectile, RE::hkpAllCdPointCollector* a_collector)
{
    return weapon.OnHit(*this, a_projectile, a_collector);
}
void ThrownWeapon::PostImpact(RE::ArrowProjectile* a_projectile, RE::Projectile::ImpactData* a_impactData, RE::TESObjectREFR* a_target, RE::NiPoint3* a_targetLoc, RE::NiPoint3* a_velocity, RE::hkpCollidable* a_collidable)
{
    weapon.PostImpact(*this, a_projectile, a_impactData, a_target, a_targetLoc, a_velocity, a_collidable);
}
void ThrownWeapon::ResetProjectile()
{
    if (projectile) {
        auto current = projectile;
        weapon.UnhookProjectile(current);
        if (projectileHandle.get().get() == current)
            current->Kill();
    }
    projectileModel.reset();
    projectileHandle.reset();
    projectile = nullptr;
    isDestroyed.store(true, std::memory_order_release);
    destructionHandled = true;
}
void ThrownWeapon::Update(float a_delta)
{
    GetSoundManager().Update();
    if (isDestroyed.load(std::memory_order_acquire)) {
        if (!destructionHandled) {
            projectileModel.reset();
            projectileHandle.reset();
            projectile = nullptr;
            destructionHandled = true;
        }
        FadeTrail();
        return;
    }
    FadeTrail();
}
