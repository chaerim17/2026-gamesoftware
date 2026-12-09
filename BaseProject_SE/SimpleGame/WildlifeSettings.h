#pragma once

namespace WildlifeSettings
{
    constexpr int Population[] = {64, 40, 16};
    constexpr int Health[] = {28, 84, 160, 460};
    constexpr int Experience[] = {18, 45, 85, 300};
    constexpr int Hides[] = {1, 1, 2, 4};
    constexpr float RespawnSeconds[] = {60.f, 90.f, 120.f};
    constexpr float WarningRange[] = {8.f, 6.f, 8.f, 9.f};
    constexpr float Territory[] = {20.f, 18.f, 16.f, 9.f};
    constexpr int Damage[] = {0, 18, 25, 28};
    constexpr int BossChargeDamage = 32, BossSlamDamage = 38;
    constexpr float ChargeSeconds = 1.2f, SwipeReach = 2.3f, SlamReach = 2.8f;
    constexpr int CacheHerbs = 3, CacheSalvage = 5;
    constexpr int CaveCount = 4;
    constexpr float CaveSpacing = 100.f, CaveSearchRadius = 85.f;
}
