#pragma once
#include <array>
#include <cstdint>
#include "WorldSettings.h"

class PlayerProgress
{
  public:
    // 개발 중에는 이전 실행의 진행을 읽거나 파일로 기록하지 않음.
    static constexpr bool PersistenceEnabled = false;
    enum class Weapon
    {
        Sword,
        Spear
    };
    Weapon equippedWeapon = Weapon::Sword;
    bool ownsSpear = false;
    bool warriorCampCleared = false;
    bool caravanRewarded = false;
    bool reunionRewarded = false;
    int savedJourneyStage = 0, savedRouteChoice = -1, savedClueMask = 0;
    bool savedRouteInvestigated = false, hasWorldSnapshot = false;
    float savedX = 0, savedY = 0;
    int savedHealth = 100;
    std::array<int, 5> townStates{};
    std::array<int, 5> townKills{};
    int salvage = 0;
    std::array<int, 2> weaponUpgrades{};
    int fieldPouches = 0;
    bool ownsSkinningKit = false;
    int EquippedUpgrade() const { return weaponUpgrades[equippedWeapon == Weapon::Spear ? 1 : 0]; }
    static constexpr int MapColumns = WorldSettings::Width / WorldSettings::ExplorationCellSize;
    static constexpr int MapRows = WorldSettings::Height / WorldSettings::ExplorationCellSize;
    std::array<unsigned char, MapColumns * MapRows / 8> exploredMap{};
    unsigned discoveredLandmarks = 0, towerGuardMask = 0;
    bool lookoutShortcut = false, restCampEnabled = false, herbCacheHarvested = false;
    std::array<uint32_t, 48> npcStoryData{};
    std::array<uint32_t, 128> communityData{};
    std::array<uint32_t, 96> hometownData{};
    bool MapCellExplored(int x, int y) const;
    bool RevealMap(float x, float y, float radius);
    int HerbHealing() const;
    int WildlifeBonus() const;
    bool OwnsWeapon(Weapon weapon) const;
    const char* WeaponName() const;
    float AttackReach() const;
    float AttackDuration() const;
    float AttackHitTime() const;
    float AttackAnimationAge(float age) const;
    float AttackVisualOffset(float age) const;
    bool Load();
    bool Save() const;
    int AddExperience(int amount);
    bool SpendPoint(int attribute);
    int Level() const;
    int ExperienceInLevel() const;
    int NextExperience() const;
    int AvailablePoints() const;
    int MaxHealth() const;
    int Attack() const;
    int Defense() const;

    int totalExperience = 0;
    int strength = 0;
    int vitality = 0;
    int toughness = 0;
    int herbs = 3;
    int hides = 0;
    int kills = 0;
    int collected = 0;
};
