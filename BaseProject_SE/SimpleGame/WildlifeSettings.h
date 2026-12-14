#pragma once

namespace WildlifeSettings
{
    constexpr int Population[] = {840, 420};
    constexpr float HomeSpacing[] = {15.f, 19.f};
    constexpr float MixedHomeSpacing = 11.f, HomeWander = 4.f;
    constexpr int DistributionColumns = 10, DistributionRows = 10;
    constexpr int Health[] = {28, 84, 160, 460};
    constexpr int Experience[] = {18, 45, 85, 300};
    constexpr int Hides[] = {2, 3, 5, 10};
    constexpr float RespawnSeconds[] = {60.f, 90.f, 120.f};
    constexpr float HarvestedCorpseSeconds = 8.f, RespawnSearchRadius = 24.f;
    constexpr float WarningRange[] = {8.f, 6.f, 18.f, 12.f};
    constexpr float Territory[] = {20.f, 18.f, 32.f, 9.f};
    constexpr int Damage[] = {0, 18, 25, 28};
    constexpr float BearChaseSpeed = 3.4f;
    constexpr int BossChargeDamage = 32, BossSlamDamage = 38;
    constexpr float ChargeSeconds = 1.2f, SwipeReach = 2.3f, SlamReach = 2.8f;
    constexpr int CacheHerbs = 6, CacheSalvage = 10;
    constexpr int CaveCount = 4;
    constexpr int BearsPerHabitat = 2;
    constexpr float BearHabitatRadius = 55.f, BearHomeSpacing = 30.f;
    constexpr float CaveEntranceScale = .75f, DenBearTerritory = 28.f, DenBearWander = 3.f;
    constexpr float CaveSpacing = 100.f, CaveSearchRadius = 85.f;
}
