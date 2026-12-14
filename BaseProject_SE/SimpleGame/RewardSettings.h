#pragma once

namespace RewardSettings
{
    struct Items
    {
        int herbs, hides, salvage;
    };

    // 기존 전용 효과와 경험치에 더해 한 번 지급하는 물품 묶음임.
    constexpr Items Village[] = {{5, 2, 0}, {3, 6, 6}, {3, 4, 4}, {3, 8, 4}, {6, 10, 8}};
    constexpr Items Hometown{5, 4, 4}, Camp{6, 4, 2}, Market{4, 6, 5};
    constexpr Items Settlement{4, 8, 6}, Valley{6, 6, 6}, VillageLinks{8, 10, 8};
    constexpr Items SupplyConvoy{4, 6, 4}, Caravan{5, 4, 3}, Reunion{4, 4, 2};
    constexpr int LegacyHides[] = {3, 3};
    constexpr int LegacyHerbs = 2;
    constexpr int WeaponUpgradeLimit = 3, WeaponUpgradeAttack = 2;
    constexpr int WeaponUpgradeHides = 2, WeaponUpgradeSalvage = 3;
    constexpr int FieldPouchHides = 3, FieldPouchHerbs = 2;
    constexpr int FieldPouchHealing = 80, FieldPouchLimit = 9;
    constexpr int SkinningKitHides = 4, SkinningKitSalvage = 3, SkinningKitBonus = 1;
    constexpr int ShelterRepairHides = 3, ShelterRepairSalvage = 2;
}
