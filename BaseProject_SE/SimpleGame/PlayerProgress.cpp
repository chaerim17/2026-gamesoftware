#include "stdafx.h"
#include "PlayerProgress.h"
#include "RewardSettings.h"
#include "GameStorage.h"
#include "../Resource/Baked/AnimationLayout.h"
#include <cstring>
#include <cmath>
#include <algorithm>

namespace
{
    constexpr unsigned WorldSaveVersion = 9;
    constexpr unsigned LegacyWorldSaveVersion = 8;
    constexpr size_t WorldStateLimit = 2 * 1024 * 1024;
    constexpr size_t ExplorationOffset = 37 * sizeof(uint32_t);
    constexpr size_t StoryOffset =
        ExplorationOffset + PlayerProgress::MapColumns * PlayerProgress::MapRows / 8;
    constexpr size_t CommunityOffset = StoryOffset + 48 * sizeof(uint32_t);
    constexpr size_t HometownOffset = CommunityOffset + 128 * sizeof(uint32_t);
    constexpr size_t WorldSaveBytes = HometownOffset + 96 * sizeof(uint32_t);

    struct AttackMotion
    {
        float reach, duration, hitTime;
    };

    // Gameplay timing is independent of the baked clip's slower preview timing.
    constexpr AttackMotion SwordMotion{2.2f, .56f, .16f};
    constexpr AttackMotion SpearMotion{4.2f, .48f, .12f};

    const AttackMotion& Motion(PlayerProgress::Weapon weapon)
    {
        return weapon == PlayerProgress::Weapon::Spear ? SpearMotion : SwordMotion;
    }

    float SmoothMotion(float t)
    {
        t = std::max(0.f, std::min(t, 1.f));
        return t * t * (3.f - 2.f * t);
    }

    struct SpearPose
    {
        float clipPhase, forwardOffset;
    };

    SpearPose SampleSpearPose(float age)
    {
        constexpr float drawEnd = .045f;
        constexpr float holdEnd = .155f;
        constexpr float recoverEnd = .42f;
        if (age <= 0 || age >= SpearMotion.duration)
            return {age <= 0 ? 0.f : 1.f, 0.f};
        if (age < drawEnd)
        {
            float t = SmoothMotion(age / drawEnd);
            return {.22f * t, -.08f * t};
        }
        if (age < SpearMotion.hitTime)
        {
            // Accelerate into the thrust instead of playing the whole clip uniformly.
            float t = (age - drawEnd) / (SpearMotion.hitTime - drawEnd);
            t *= t;
            return {.22f + .28f * t, -.08f + .46f * t};
        }
        if (age < holdEnd)
            return {.5f, .38f};
        if (age < recoverEnd)
        {
            float t = SmoothMotion((age - holdEnd) / (recoverEnd - holdEnd));
            return {.5f + .46f * t, .38f * (1.f - t)};
        }
        float t = SmoothMotion((age - recoverEnd) / (SpearMotion.duration - recoverEnd));
        return {.96f + .04f * t, 0.f};
    }

    int Requirement(int level)
    {
        return 100 + 50 * (level - 1);
    }
}

int PlayerProgress::Level() const
{
    int level = 1;
    int remaining = totalExperience;

    while (level < 50 && remaining >= Requirement(level))
    {
        remaining -= Requirement(level);
        ++level;
    }

    return level;
}

int PlayerProgress::ExperienceInLevel() const
{
    int remaining = totalExperience;

    for (int level = 1; level < Level(); ++level)
    {
        remaining -= Requirement(level);
    }

    return remaining;
}

int PlayerProgress::NextExperience() const
{
    return Requirement(Level());
}

int PlayerProgress::AvailablePoints() const
{
    return (Level() - 1) * 3 - strength - vitality - toughness;
}

int PlayerProgress::MaxHealth() const
{
    return 100 + (Level() - 1) * 20 + vitality * 10 + (townStates[4] == 3 ? 40 : 0);
}

int PlayerProgress::Attack() const
{
    constexpr int BaseSwordAttack = 14, BaseSpearAttack = 22;
    const int baseAttack = equippedWeapon == Weapon::Spear ? BaseSpearAttack : BaseSwordAttack;
    return baseAttack + (Level() - 1) * 4 + strength * 2 +
           (townStates[2] == 3 ? 3 : 0) + EquippedUpgrade() * RewardSettings::WeaponUpgradeAttack;
}

int PlayerProgress::Defense() const
{
    return 3 + (Level() - 1) + toughness + (townStates[3] == 3 ? 3 : 0);
}

int PlayerProgress::AddExperience(int amount)
{
    int before = Level();

    if (amount > 0 && amount <= 10000)
    {
        totalExperience = totalExperience > 10000000 - amount ? 10000000 : totalExperience + amount;
    }

    return Level() - before;
}

bool PlayerProgress::SpendPoint(int attribute)
{
    if (AvailablePoints() <= 0 || attribute < 0 || attribute > 2)
    {
        return false;
    }

    if (attribute == 0)
    {
        ++strength;
    }
    else if (attribute == 1)
    {
        ++vitality;
    }
    else
    {
        ++toughness;
    }

    return true;
}

bool PlayerProgress::Save() const
{
    if (!PersistenceEnabled)
    {
        return true;
    }

    uint32_t values[] = {static_cast<uint32_t>(totalExperience),
        static_cast<uint32_t>(strength),
        static_cast<uint32_t>(vitality),
        static_cast<uint32_t>(toughness),
        static_cast<uint32_t>(herbs),
        static_cast<uint32_t>(hides),
        static_cast<uint32_t>(kills),
        static_cast<uint32_t>(collected),
        static_cast<uint32_t>(equippedWeapon),
        ownsSpear ? 1u : 0u,
        warriorCampCleared ? 1u : 0u,
        caravanRewarded ? 1u : 0u,
        reunionRewarded ? 1u : 0u,
        static_cast<uint32_t>(savedJourneyStage),
        static_cast<uint32_t>(savedRouteChoice + 1),
        static_cast<uint32_t>(savedClueMask),
        savedRouteInvestigated ? 1u : 0u,
        0u,
        0u,
        hasWorldSnapshot ? 1u : 0u,
        static_cast<uint32_t>(savedHealth),
        static_cast<uint32_t>(townStates[0]),
        static_cast<uint32_t>(townStates[1]),
        static_cast<uint32_t>(townStates[2]),
        static_cast<uint32_t>(townStates[3]),
        static_cast<uint32_t>(townStates[4]),
        static_cast<uint32_t>(townKills[0]),
        static_cast<uint32_t>(townKills[1]),
        static_cast<uint32_t>(townKills[2]),
        static_cast<uint32_t>(townKills[3]),
        static_cast<uint32_t>(townKills[4]),
        static_cast<uint32_t>(salvage),
        discoveredLandmarks,
        towerGuardMask,
        lookoutShortcut ? 1u : 0u,
        restCampEnabled ? 1u : 0u,
        herbCacheHarvested ? 1u : 0u};
    static_assert(sizeof(values) == ExplorationOffset, "Progress save layout changed.");
    static_assert(ExplorationOffset + sizeof(exploredMap) == StoryOffset, "Exploration save layout changed.");
    static_assert(StoryOffset + sizeof(npcStoryData) == CommunityOffset, "NPC story save layout changed.");
    static_assert(
        CommunityOffset + sizeof(communityData) == HometownOffset, "Community save layout changed.");
    static_assert(HometownOffset + sizeof(hometownData) == WorldSaveBytes, "Hometown save layout changed.");
    static_assert(sizeof(float) == sizeof(uint32_t), "Position storage requires 32-bit floats.");
    std::memcpy(&values[17], &savedX, sizeof(savedX));
    std::memcpy(&values[18], &savedY, sizeof(savedY));
    std::vector<unsigned char> bytes(WorldSaveBytes);
    std::memcpy(bytes.data(), values, sizeof(values));
    std::memcpy(bytes.data() + sizeof(values), exploredMap.data(), exploredMap.size());
    std::memcpy(
        bytes.data() + sizeof(values) + exploredMap.size(), npcStoryData.data(), sizeof(npcStoryData));
    std::memcpy(bytes.data() + CommunityOffset, communityData.data(), sizeof(communityData));
    std::memcpy(bytes.data() + HometownOffset, hometownData.data(), sizeof(hometownData));
    if (worldState.size() > WorldStateLimit)
        return false;
    bytes.insert(bytes.end(), worldState.begin(), worldState.end());
    return GameStorage::Write(L"progress.save", WorldSaveVersion, bytes);
}

bool PlayerProgress::ResetSave()
{
    // 빈 최신 버전은 명시적으로 초기화한 상태임. 이전 저장으로 되돌리지 않음.
    return GameStorage::Write(L"progress.save", WorldSaveVersion, {});
}

bool PlayerProgress::Load()
{
    if (!PersistenceEnabled)
    {
        return false;
    }

    std::vector<unsigned char> bytes;
    const bool current =
        GameStorage::Read(L"progress.save", WorldSaveVersion, WorldSaveBytes + WorldStateLimit, bytes);
    if (!current && !GameStorage::Read(L"progress.save", LegacyWorldSaveVersion, WorldSaveBytes, bytes))
        return false;
    if (bytes.size() < WorldSaveBytes || (!current && bytes.size() != WorldSaveBytes))
        return false;
    uint32_t values[37] = {};
    std::memcpy(values, bytes.data(), std::min(bytes.size(), sizeof(values)));
    if (values[0] > 10000000 || values[1] > 147 || values[2] > 147 || values[3] > 147 || values[4] > 999 ||
        values[5] > 999999 || values[6] > 999999 || values[7] > 999999 || values[8] > 1 || values[9] > 1 ||
        values[10] > 1 || values[11] > 1 || values[12] > 1 || values[13] > 26 || values[14] > 2 ||
        values[15] > 7 || values[16] > 1 || values[19] > 1)
    {
        return false;
    }
    PlayerProgress candidate;
    candidate.totalExperience = values[0];
    candidate.strength = values[1];
    candidate.vitality = values[2];
    candidate.toughness = values[3];
    candidate.herbs = values[4];
    candidate.hides = values[5];
    candidate.kills = values[6];
    candidate.collected = values[7];
    const uint32_t goals[] = {0, 3, 0, 3, 1};
    for (int i = 0; i < 5; ++i)
    {
        if (values[21 + i] > 3 || values[26 + i] > goals[i])
        {
            return false;
        }
        candidate.townStates[i] = values[21 + i];
        candidate.townKills[i] = values[26 + i];
    }
    if (values[31] > 999)
    {
        return false;
    }
    candidate.salvage = values[31];
    if (values[32] > 7 || values[33] > 3 || values[34] > 1 || values[35] > 1 || values[36] > 1)
    {
        return false;
    }
    candidate.discoveredLandmarks = values[32];
    candidate.towerGuardMask = values[33];
    candidate.lookoutShortcut = values[34] != 0;
    candidate.restCampEnabled = values[35] != 0;
    candidate.herbCacheHarvested = values[36] != 0;
    std::memcpy(candidate.exploredMap.data(), bytes.data() + ExplorationOffset, candidate.exploredMap.size());
    std::memcpy(candidate.npcStoryData.data(), bytes.data() + StoryOffset, sizeof(candidate.npcStoryData));
    std::memcpy(
        candidate.communityData.data(), bytes.data() + CommunityOffset, sizeof(candidate.communityData));
    std::memcpy(candidate.hometownData.data(), bytes.data() + HometownOffset, sizeof(candidate.hometownData));
    candidate.equippedWeapon = static_cast<Weapon>(values[8]);
    candidate.ownsSpear = values[9] != 0;
    candidate.warriorCampCleared = values[10] != 0;
    candidate.caravanRewarded = values[11] != 0;
    candidate.reunionRewarded = values[12] != 0;
    candidate.savedJourneyStage = values[13];
    candidate.savedRouteChoice = static_cast<int>(values[14]) - 1;
    candidate.savedClueMask = values[15];
    candidate.savedRouteInvestigated = values[16] != 0;
    candidate.hasWorldSnapshot = values[19] != 0;
    candidate.savedHealth = values[20];
    std::memcpy(&candidate.savedX, &values[17], sizeof(candidate.savedX));
    std::memcpy(&candidate.savedY, &values[18], sizeof(candidate.savedY));
    if (candidate.savedHealth <= 0 || candidate.savedHealth > candidate.MaxHealth() ||
        !std::isfinite(candidate.savedX) || !std::isfinite(candidate.savedY) ||
        std::fabs(candidate.savedX) >= WorldSettings::Width * .5f ||
        std::fabs(candidate.savedY) >= WorldSettings::Height * .5f ||
        (candidate.savedJourneyStage >= 3 && candidate.savedRouteChoice < 0) ||
        (candidate.savedJourneyStage >= 4 && !candidate.savedRouteInvestigated))
    {
        return false;
    }
    if (candidate.AvailablePoints() < 0 || !candidate.OwnsWeapon(candidate.equippedWeapon) ||
        (candidate.ownsSpear && !candidate.warriorCampCleared))
    {
        return false;
    }
    candidate.worldState.assign(bytes.begin() + WorldSaveBytes, bytes.end());
    *this = std::move(candidate);
    return true;
}

bool PlayerProgress::OwnsWeapon(Weapon weapon) const
{
    return weapon == Weapon::Sword || (weapon == Weapon::Spear && ownsSpear);
}

const char* PlayerProgress::WeaponName() const
{
    return equippedWeapon == Weapon::Sword ? "한손검" : "양손창";
}

float PlayerProgress::AttackReach() const
{
    return Motion(equippedWeapon).reach;
}

float PlayerProgress::AttackDuration() const
{
    return Motion(equippedWeapon).duration;
}

float PlayerProgress::AttackHitTime() const
{
    return Motion(equippedWeapon).hitTime;
}

float PlayerProgress::AttackAnimationAge(float age) const
{
    if (equippedWeapon == Weapon::Spear)
        return SampleSpearPose(age).clipPhase * ResourceAnimation::CombatAttackSeconds[1];
    const auto& motion = Motion(equippedWeapon);
    int weapon = static_cast<int>(equippedWeapon);
    float clipHit = ResourceAnimation::CombatHitSeconds[weapon];
    float clipEnd = ResourceAnimation::CombatAttackSeconds[weapon];
    age = std::max(0.f, std::min(age, motion.duration));
    // Sword_Attack: chamber -> shoulder release -> impact -> follow-through -> recover.
    // The manifest's Hit_Peak maps to the gameplay hit instead of scaling the clip uniformly.
    constexpr float release = .09f, follow = .23f, recover = .28f;
    float releaseClip = clipHit * (2.f / 3.f);
    float followClip = clipHit + (clipEnd - clipHit) / 6.f;
    float recoverClip = clipHit + (clipEnd - clipHit) * (5.f / 12.f);
    if (age < release)
        return SmoothMotion(age / release) * releaseClip;
    if (age < motion.hitTime)
    {
        float t = (age - release) / (motion.hitTime - release);
        return releaseClip + (clipHit - releaseClip) * t * t;
    }
    if (age < follow)
    {
        float t = (age - motion.hitTime) / (follow - motion.hitTime);
        return clipHit + (followClip - clipHit) * (1.f - (1.f - t) * (1.f - t));
    }
    if (age < recover)
        return followClip + (recoverClip - followClip) * SmoothMotion((age - follow) / (recover - follow));
    return recoverClip +
           (clipEnd - recoverClip) * SmoothMotion((age - recover) / (motion.duration - recover));
}

float PlayerProgress::AttackVisualOffset(float age) const
{
    return equippedWeapon == Weapon::Spear ? SampleSpearPose(age).forwardOffset : 0.f;
}

int PlayerProgress::HerbHealing() const
{
    return townStates[0] == 3 ? 50 : 35;
}

int PlayerProgress::WildlifeBonus() const
{
    return townStates[1] == 3 ? 2 : 0;
}

bool PlayerProgress::MapCellExplored(int x, int y) const
{
    if (x < 0 || x >= MapColumns || y < 0 || y >= MapRows)
    {
        return false;
    }
    int bit = y * MapColumns + x;
    return (exploredMap[bit / 8] & (1u << (bit % 8))) != 0;
}

bool PlayerProgress::RevealMap(float x, float y, float radius)
{
    constexpr float size = static_cast<float>(WorldSettings::ExplorationCellSize);
    constexpr float halfWidth = WorldSettings::Width * .5f, halfHeight = WorldSettings::Height * .5f;
    bool changed = false;
    int left = std::max(0, static_cast<int>(std::floor((x + halfWidth - radius) / size)));
    int right = std::min(MapColumns - 1, static_cast<int>(std::floor((x + halfWidth + radius) / size)));
    int top = std::max(0, static_cast<int>(std::floor((y + halfHeight - radius) / size)));
    int bottom = std::min(MapRows - 1, static_cast<int>(std::floor((y + halfHeight + radius) / size)));
    for (int row = top; row <= bottom; ++row)
    {
        for (int col = left; col <= right; ++col)
        {
            float dx = (col + .5f) * size - halfWidth - x;
            float dy = (row + .5f) * size - halfHeight - y;
            if (dx * dx + dy * dy > radius * radius)
            {
                continue;
            }
            int bit = row * MapColumns + col;
            if (!MapCellExplored(col, row))
            {
                exploredMap[bit / 8] |= static_cast<unsigned char>(1u << (bit % 8));
                changed = true;
            }
        }
    }
    return changed;
}
