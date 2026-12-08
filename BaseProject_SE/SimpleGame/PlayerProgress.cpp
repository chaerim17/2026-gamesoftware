#include "stdafx.h"
#include "PlayerProgress.h"
#include "GameStorage.h"
#include "../Resource/Baked/AnimationLayout.h"
#include <cstring>
#include <cmath>
#include <algorithm>

namespace
{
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
    return 18 + (Level() - 1) * 4 + strength * 2 + (equippedWeapon == Weapon::Spear ? 4 : 0) +
           (townStates[2] == 3 ? 3 : 0);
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
    static_assert(sizeof(values) == 148, "Progress save layout changed.");
    static_assert(sizeof(values) + sizeof(exploredMap) == 628, "Exploration save layout changed.");
    static_assert(
        sizeof(values) + sizeof(exploredMap) + sizeof(npcStoryData) == 820, "NPC story save layout changed.");
    static_assert(sizeof(float) == sizeof(uint32_t), "Position storage requires 32-bit floats.");
    std::memcpy(&values[17], &savedX, sizeof(savedX));
    std::memcpy(&values[18], &savedY, sizeof(savedY));
    static_assert(820 + sizeof(communityData) == 1332, "Community save layout changed.");
    static_assert(1332 + sizeof(hometownData) == 1716, "Hometown save layout changed.");
    std::vector<unsigned char> bytes(1332 + sizeof(hometownData));
    std::memcpy(bytes.data(), values, sizeof(values));
    std::memcpy(bytes.data() + sizeof(values), exploredMap.data(), exploredMap.size());
    std::memcpy(
        bytes.data() + sizeof(values) + exploredMap.size(), npcStoryData.data(), sizeof(npcStoryData));
    std::memcpy(bytes.data() + 820, communityData.data(), sizeof(communityData));
    std::memcpy(bytes.data() + 1332, hometownData.data(), sizeof(hometownData));
    return GameStorage::Write(L"progress.save", 7, bytes);
}

bool PlayerProgress::Load()
{
    if (!PersistenceEnabled)
    {
        return false;
    }

    std::vector<unsigned char> bytes;
    bool legacy = false;
    if (!GameStorage::Read(L"progress.save", 7, 1716, bytes) || bytes.size() != 1716)
    {
        bytes.clear();
        if (!GameStorage::Read(L"progress.save", 6, 1332, bytes) || bytes.size() != 1332)
        {
            bytes.clear();
            if (!GameStorage::Read(L"progress.save", 5, 820, bytes) || bytes.size() != 820)
            {
                bytes.clear();
                if (!GameStorage::Read(L"progress.save", 4, 628, bytes) || bytes.size() != 628)
                {
                    bytes.clear();
                    if (!GameStorage::Read(L"progress.save", 3, 128, bytes) || bytes.size() != 128)
                    {
                        bytes.clear();
                        if (!GameStorage::Read(L"progress.save", 2, 84, bytes) || bytes.size() != 84)
                        {
                            bytes.clear();
                            if (!GameStorage::Read(L"progress.save", 1, 32, bytes) || bytes.size() != 32)
                            {
                                return false;
                            }
                            legacy = true;
                        }
                    }
                }
            }
        }
    }
    uint32_t values[37] = {};
    std::memcpy(values, bytes.data(), std::min(bytes.size(), sizeof(values)));
    if (values[0] > 10000000 || values[1] > 147 || values[2] > 147 || values[3] > 147 || values[4] > 999 ||
        values[5] > 999999 || values[6] > 999999 || values[7] > 999999 || values[8] > 1 || values[9] > 1 ||
        values[10] > 1 || values[11] > 1 || values[12] > 1 || values[13] > 15 || values[14] > 2 ||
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
    if (bytes.size() >= 628)
    {
        std::memcpy(
            candidate.exploredMap.data(), bytes.data() + sizeof(values), candidate.exploredMap.size());
    }
    if (bytes.size() >= 820)
    {
        std::memcpy(candidate.npcStoryData.data(), bytes.data() + 628, sizeof(candidate.npcStoryData));
    }
    if (bytes.size() >= 1332)
    {
        std::memcpy(candidate.communityData.data(), bytes.data() + 820, sizeof(candidate.communityData));
    }
    if (bytes.size() == 1716)
    {
        std::memcpy(candidate.hometownData.data(), bytes.data() + 1332, sizeof(candidate.hometownData));
    }
    if (!legacy)
    {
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
            std::fabs(candidate.savedX) >= 256 || std::fabs(candidate.savedY) >= 240 ||
            (candidate.savedJourneyStage >= 3 && candidate.savedRouteChoice < 0) ||
            (candidate.savedJourneyStage >= 4 && !candidate.savedRouteInvestigated))
        {
            return false;
        }
    }
    if (candidate.AvailablePoints() < 0 || !candidate.OwnsWeapon(candidate.equippedWeapon) ||
        (candidate.ownsSpear && !candidate.warriorCampCleared))
    {
        return false;
    }
    *this = candidate;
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
    return equippedWeapon == Weapon::Sword ? 2.2f : 3.5f;
}

float PlayerProgress::AttackDuration() const
{
    return ResourceAnimation::CombatAttackSeconds[static_cast<int>(equippedWeapon)];
}

float PlayerProgress::AttackHitTime() const
{
    return ResourceAnimation::CombatHitSeconds[static_cast<int>(equippedWeapon)];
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
    bool changed = false;
    int left = std::max(0, static_cast<int>((x + 256 - radius) / 8));
    int right = std::min(MapColumns - 1, static_cast<int>((x + 256 + radius) / 8));
    int top = std::max(0, static_cast<int>((y + 240 - radius) / 8));
    int bottom = std::min(MapRows - 1, static_cast<int>((y + 240 + radius) / 8));
    for (int row = top; row <= bottom; ++row)
    {
        for (int col = left; col <= right; ++col)
        {
            float dx = col * 8 - 252.f - x, dy = row * 8 - 236.f - y;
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
