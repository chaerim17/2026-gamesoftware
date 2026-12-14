#include "stdafx.h"
#include "LevelOne.h"
#include "WildlifeSettings.h"
#include "../Resource/Baked/WildlifeLayout.h"
#include "../Resource/Baked/CaveEntranceLayout.h"
#include <algorithm>
#include <cmath>
#include <random>
#include <utility>

namespace
{
    const char* Species[] = {"숲 사슴", "야생 멧돼지", "영역을 지키는 곰", "굴의 회색 곰"};

    bool InBox(Point point, const WildlifeResources::Box& box, float padding)
    {
        float dx = point.x - box.x, dy = point.y - box.y;
        float x = std::cos(box.angle) * dx - std::sin(box.angle) * dy;
        float y = std::sin(box.angle) * dx + std::cos(box.angle) * dy;
        return std::fabs(x) < box.hx + padding && std::fabs(y) < box.hy + padding;
    }
}

bool LevelOne::WildlifeHomeFits(Point point) const
{
    if (roadsideParcel.placed &&
        (Distance(point, roadsideParcel.clue) < 16 || Distance(point, roadsideParcel.shelter) < 20))
        return false;
    if (NorthwestReserved(point, 8.f))
        return false;
    int cell = map.Index(point);
    if (cell < 0 || map.VillageAt(point) >= 0 || !map.CanOccupy(point) ||
        map.GroundAt(cell) != LevelMap::Tile::Grass || std::fabs(point.x) > LevelMap::Width * .5f - 12 ||
        std::fabs(point.y) > LevelMap::Height * .5f - 12)
    {
        return false;
    }
    for (const auto& village : map.Villages())
    {
        if (Distance(point, village.center) < village.radius + 25)
        {
            return false;
        }
    }
    if ((checkpoint.placed && Distance(point, checkpoint.center) < 26) ||
        (communityScene.placed && Distance(point, communityScene.center) < 30) ||
        (lakeEncounter.placed &&
            (Distance(point, lakeEncounter.camp) < 24 || Distance(point, lakeEncounter.survivor) < 24)) ||
        (warriorCamp.placed && Distance(point, warriorCamp.site) < 24) ||
        (caravan.stage != CaravanStage::Absent && Distance(point, caravan.site) < 24))
    {
        return false;
    }
    for (const auto& cave : bearCaves)
        if (cave.placed && Distance(point, cave.position) < 24)
            return false;
    for (Point site : storySites)
    {
        if (Distance(point, site) < 18)
        {
            return false;
        }
    }
    for (const auto& landmark : landmarks)
    {
        if (landmark.placed && Distance(point, landmark.position) < 18)
        {
            return false;
        }
    }
    for (const auto& plots : settlementSurvey.sites)
    {
        for (const auto& site : plots)
        {
            if (site.placed && Distance(point, site.position) < 14)
            {
                return false;
            }
        }
    }
    auto clear = [&](const auto& sites)
    {
        for (const auto& site : sites)
        {
            if (site.placed && Distance(point, site.position) < 14)
            {
                return false;
            }
        }
        return true;
    };
    if (!clear(departurePreparation.sites) || !clear(settlementCouncil.sites) ||
        !clear(convoyJourney.sites) || !clear(settlementFinale.sites) || !clear(settledLife.sites))
    {
        return false;
    }
    return true;
}

void LevelOne::BeginWildlife()
{
    wildlife.clear();
    wildlifeProps.clear();
    bearCave = BearCave{};
    bearCaves.clear();
    activeBearCave = -1;
    std::mt19937 ecology(LevelMap::LayoutSeed ^ 0xB3A412u);
    auto placeProp = [&](Point point, int asset)
    {
        if (asset != 0)
        {
            const auto& footprint = WildlifeResources::PropBounds[asset];
            for (float y = footprint.top - .3f; y <= footprint.bottom + .3f; y += .5f)
                for (float x = footprint.left - .3f; x <= footprint.right + .3f; x += .5f)
                {
                    Point sample = {point.x + x, point.y + y};
                    if (!map.CanOccupy(sample) || map.VillageAt(sample) >= 0 ||
                        map.GroundAt(map.Index(sample)) != LevelMap::Tile::Grass)
                        return;
                }
        }
        wildlifeProps.push_back({point, asset, 0});
        auto span = WildlifeResources::Spans[asset];
        for (unsigned i = 0; i < span.count; ++i)
        {
            auto box = WildlifeResources::Collisions[span.first + i];
            float scale = asset == 0 ? WildlifeSettings::CaveEntranceScale : 1.f;
            map.PlaceStaticObstacle({point.x + box.x * scale, point.y + box.y * scale},
                {box.hx * scale, box.hy * scale},
                box.angle);
        }
        if (asset == 0)
            for (const auto& box : CaveEntranceResources::RockBoxes)
                map.PlaceStaticObstacle({point.x + box.x * WildlifeSettings::CaveEntranceScale,
                                            point.y + box.y * WildlifeSettings::CaveEntranceScale},
                    {box.hx * WildlifeSettings::CaveEntranceScale,
                        box.hy * WildlifeSettings::CaveEntranceScale},
                    0);
    };
    // 첫 굴은 교역마을과 계곡 사이, 나머지는 다른 마을 사이 야외로 분산함.
    const int links[][2] = {{2, 4}, {0, 3}, {1, 0}, {2, 3}};
    for (int slot = 0; slot < WildlifeSettings::CaveCount; ++slot)
    {
        const auto& link = links[slot % 4];
        Point a = map.Villages()[link[0]].center, b = map.Villages()[link[1]].center;
        Point direction = Normalize({b.x - a.x, b.y - a.y});
        float offset = slot % 2 == 0 ? 75.f : -75.f;
        Point desired = {(a.x + b.x) * .5f - direction.y * offset, (a.y + b.y) * .5f + direction.x * offset};
        // 두 번째 굴은 산성 건물 자리와 떨어진 북서쪽 숲에 둠.
        if (slot == 1)
            desired = northwestRegion.placed
                          ? Point{northwestRegion.center.x - 75, northwestRegion.center.y + 5}
                          : Point{-315.f, -175.f};
        BearCave cave;
        cave.slot = slot;
        float best = WildlifeSettings::CaveSearchRadius;
        WildlifeResources::Bounds bounds = {CaveEntranceResources::MinX,
            CaveEntranceResources::MinY,
            CaveEntranceResources::MaxX,
            CaveEntranceResources::MaxY};
        bounds.left *= WildlifeSettings::CaveEntranceScale;
        bounds.right *= WildlifeSettings::CaveEntranceScale;
        bounds.top *= WildlifeSettings::CaveEntranceScale;
        bounds.bottom *= WildlifeSettings::CaveEntranceScale;
        std::vector<int> reachable;
        for (int cell : map.NearbyOpenCells(desired, WildlifeSettings::CaveSearchRadius))
        {
            Point point = map.Center(cell);
            float distance = Distance(point, desired);
            if (slot == 1 && (point.x > -150 || point.y > -65))
                continue;
            if (distance >= best || !WildlifeHomeFits(point))
            {
                continue;
            }
            bool separated = true;
            for (const auto& other : bearCaves)
                if (Distance(point, other.position) < WildlifeSettings::CaveSpacing)
                    separated = false;
            if (!separated)
                continue;
            bool free = true;
            for (float y = bounds.top - 2; free && y <= bounds.bottom + 2; y += .75f)
            {
                for (float x = bounds.left - 2; x <= bounds.right + 2; x += .75f)
                {
                    Point sample = {point.x + x, point.y + y};
                    int index = map.Index(sample);
                    if (index < 0 || map.IsStructure(index) || map.At(index) == LevelMap::Tile::Water ||
                        map.GroundAt(index) == LevelMap::Tile::Dirt ||
                        (!map.CanOccupy(sample) && map.At(index) != LevelMap::Tile::Rock))
                    {
                        free = false;
                        break;
                    }
                }
            }
            if (free)
            {
                Point inspect = {point.x, point.y + 2 * WildlifeSettings::CaveEntranceScale};
                if (!map.CanOccupy(inspect) || !map.PlacementReachable(map.Camp(), inspect, reachable))
                    continue;
                best = distance;
                cave.position = point;
                cave.placed = true;
                break;
            }
        }
        if (cave.placed)
        {
            std::vector<Point> clearing;
            for (float y = bounds.top - 2; y <= bounds.bottom + 2; y += 2)
            {
                for (float x = bounds.left - 2; x <= bounds.right + 2; x += 2)
                {
                    clearing.push_back({cave.position.x + x, cave.position.y + y});
                }
            }
            map.ClearTrailScenery(clearing);
            placeProp(cave.position, 0);
            cave.inspect = {cave.position.x, cave.position.y + 2 * WildlifeSettings::CaveEntranceScale};
            if (!map.CanOccupy(cave.inspect) || map.FindPath(map.Camp(), cave.inspect).empty())
            {
                cave.placed = false;
            }
            else
            {
                Point warning = {cave.position.x + 7, cave.position.y + 4};
                if (map.CanOccupy(warning))
                {
                    placeProp(warning, 3);
                }
            }
        }
        cave.boss.species = 3;
        cave.boss.health = WildlifeSettings::Health[3];
        cave.boss.position =
            cave.boss.home = {WildlifeResources::Boss_Spawn.x, WildlifeResources::Boss_Spawn.y};
        if (cave.placed)
            bearCaves.push_back(std::move(cave));
    }
    // 같은 구역에는 한 순회에 같은 종을 한 마리만 배치함.
    constexpr int columns = WildlifeSettings::DistributionColumns, rows = WildlifeSettings::DistributionRows;
    constexpr int regionCount = columns * rows;
    std::array<std::vector<Point>, regionCount> candidates;
    for (int cell : map.OpenCells())
    {
        Point point = map.Center(cell);
        if (map.GroundAt(cell) != LevelMap::Tile::Grass)
            continue;
        int x = std::clamp(
            static_cast<int>((point.x + LevelMap::Width * .5f) * columns / LevelMap::Width), 0, columns - 1);
        int y = std::clamp(
            static_cast<int>((point.y + LevelMap::Height * .5f) * rows / LevelMap::Height), 0, rows - 1);
        candidates[y * columns + x].push_back(point);
    }
    for (auto& region : candidates)
        std::shuffle(region.begin(), region.end(), ecology);

    std::array<int, 2> population{};
    std::array<std::array<size_t, regionCount>, 2> nextCandidate{};
    std::array<bool, regionCount> placedTrace{};
    bool placedAnimal = true;
    while (placedAnimal)
    {
        placedAnimal = false;
        int firstRegion = ecology() % regionCount;
        for (int offset = 0; offset < regionCount; ++offset)
        {
            int region = (firstRegion + offset) % regionCount;
            for (int species = 1; species >= 0; --species)
            {
                if (population[species] >= WildlifeSettings::Population[species])
                    continue;
                const auto& points = candidates[region];
                auto& next = nextCandidate[species][region];
                while (next < points.size())
                {
                    Point home = points[next++];
                    if (!WildlifeHomeFits(home))
                        continue;
                    const bool nearEnemy = std::any_of(enemies.begin(), enemies.end(), [&](const Enemy& enemy)
                    {
                        return !enemy.dead && Distance(home, enemy.home) < WildlifeSettings::MixedHomeSpacing;
                    });
                    if (nearEnemy)
                        continue;
                    bool separated = std::none_of(wildlife.begin(), wildlife.end(),
                        [&](const WildAnimal& other)
                        {
                            float gap = other.species == species ? WildlifeSettings::HomeSpacing[species]
                                                                 : WildlifeSettings::MixedHomeSpacing;
                            float dx = home.x - other.home.x, dy = home.y - other.home.y;
                            return dx * dx + dy * dy < gap * gap;
                        });
                    if (!separated)
                        continue;

                    WildAnimal animal;
                    animal.species = species;
                    animal.health = WildlifeSettings::Health[species];
                    animal.home = animal.position = animal.target = home;
                    animal.spawnAnchor = home;
                    animal.cooldown = 2.f + ecology() % 5;
                    wildlife.push_back(animal);
                    ++population[species];
                    placedAnimal = true;
                    if (species > 0 && !placedTrace[region])
                    {
                        Point trace = {home.x + 4, home.y};
                        if (WildlifeHomeFits(trace))
                        {
                            size_t propCount = wildlifeProps.size();
                            placeProp(trace, species);
                            placedTrace[region] = wildlifeProps.size() != propCount;
                        }
                    }
                    break;
                }
            }
        }
    }
    // 굴마다 입구를 지키는 곰과 바깥 영역에 흩어져 사는 곰을 배치함.
    auto addBear = [&](Point point, int den)
    {
        WildAnimal bear;
        bear.species = 2;
        bear.health = WildlifeSettings::Health[2];
        bear.home = bear.position = bear.target = point;
        bear.spawnAnchor = point;
        bear.denCave = den;
        bear.cooldown = 3;
        wildlife.push_back(bear);
    };
    for (size_t caveIndex = 0; caveIndex < bearCaves.size(); ++caveIndex)
    {
        const auto& cave = bearCaves[caveIndex];
        Point desired = {cave.inspect.x, cave.inspect.y + 7};
        for (int cell : map.NearbyOpenCells(desired, 5))
        {
            Point point = map.Center(cell);
            if (!map.CanOccupy(point) || map.VillageAt(point) >= 0 || map.IsStructure(cell) ||
                Distance(point, cave.inspect) < 4 || !map.ClearLine(cave.inspect, point) ||
                !WildlifeCanOccupy(point, false) || map.FindPath(cave.inspect, point).empty())
                continue;
            addBear(point, static_cast<int>(caveIndex));
            map.ClearTrailScenery({point});
            break;
        }

        auto habitat = map.NearbyOpenCells(cave.position, WildlifeSettings::BearHabitatRadius);
        std::shuffle(habitat.begin(), habitat.end(), ecology);
        int placed = 0;
        for (int cell : habitat)
        {
            Point point = map.Center(cell);
            if (!WildlifeHomeFits(point))
                continue;
            const bool crowded = std::any_of(wildlife.begin(), wildlife.end(), [&](const WildAnimal& other)
            {
                float gap = other.species == 2 ? WildlifeSettings::BearHomeSpacing
                                               : WildlifeSettings::MixedHomeSpacing;
                return Distance(point, other.home) < gap;
            });
            if (crowded)
                continue;
            addBear(point, -1);
            placeProp({point.x + 4, point.y}, 2);
            if (++placed == WildlifeSettings::BearsPerHabitat)
                break;
        }
    }
}

bool LevelOne::WildlifeCanOccupy(Point point, bool ignoreAnimals) const
{
    if (ignoreAnimals)
    {
        return true;
    }
    for (const auto& animal : wildlife)
    {
        if (animal.health <= 0 || Distance(point, animal.position) > 2)
        {
            continue;
        }
        auto box = WildlifeResources::Bodies[animal.species];
        float angle = animal.facing * 1.57079632679f;
        float dx = point.x - animal.position.x, dy = point.y - animal.position.y;
        Point local = {
            std::cos(angle) * dx - std::sin(angle) * dy, std::sin(angle) * dx + std::cos(angle) * dy};
        if (InBox(local, box, .22f))
        {
            return false;
        }
    }
    return true;
}

bool LevelOne::WildlifeThreatNear(Point point) const
{
    for (const auto& animal : wildlife)
    {
        if (animal.species > 0 && animal.health > 0 && Distance(point, animal.position) < 10)
        {
            return true;
        }
    }
    return false;
}

void LevelOne::SetWildState(WildAnimal& animal, WildState state, int clip)
{
    animal.state = state;
    animal.clip = clip;
    animal.age = 0;
    animal.route.clear();
    animal.step = 0;
    animal.repath = 0;
}

float LevelOne::MoveWildAnimal(WildAnimal& animal, Point target, float speed, float dt)
{
    if (animal.species != 3)
    {
        animal.repath -= dt;
        if (animal.repath <= 0)
        {
            animal.route = map.FindPath(animal.position, target);
            animal.step = 0;
            animal.repath = .9f;
        }
        while (
            animal.step < animal.route.size() && Distance(animal.position, animal.route[animal.step]) < .15f)
        {
            ++animal.step;
        }
        if (animal.step < animal.route.size())
        {
            target = animal.route[animal.step];
        }
    }
    Point old = animal.position;
    Point direction = Normalize({target.x - old.x, target.y - old.y});
    float remaining = std::min(Distance(old, target), speed * dt);
    while (remaining > .0001f)
    {
        float amount = std::min(remaining, .1f);
        Point next = {animal.position.x + direction.x * amount, animal.position.y + direction.y * amount};
        bool free = animal.species == 3
                        ? CaveCanOccupy(next, false) && std::fabs(next.x) < 5 && std::fabs(next.y) < 5.2f
                        : map.CanOccupy(next) && map.VillageAt(next) < 0;
        if (!free)
        {
            break;
        }
        animal.position = next;
        remaining -= amount;
    }
    float distance = Distance(old, animal.position);
    animal.gait += distance;
    if (distance > .0001f)
    {
        animal.facing =
            (static_cast<int>(std::round(std::atan2(direction.x, direction.y) / 1.57079632679f)) + 4) % 4;
    }
    return distance;
}

void LevelOne::TickWildAnimal(WildAnimal& animal, float dt)
{
    animal.age += dt;
    animal.flash = std::max(0.f, animal.flash - dt);
    animal.cooldown = std::max(0.f, animal.cooldown - dt);
    if (animal.health <= 0)
    {
        return;
    }
    int kind = animal.species;
    float distance = Distance(animal.position, player);
    if (kind != 3 && distance > 55)
    {
        return;
    }
    auto clear = [&](Point a, Point b)
    {
        return kind == 3 ? CaveClearLine(a, b) : CombatClearLine(a, b);
    };
    if (kind == 0)
    {
        Point danger = player;
        float nearest = distance;
        for (const auto& other : wildlife)
        {
            float d = Distance(animal.position, other.position);
            if (other.species > 0 && other.health > 0 && d < nearest)
            {
                danger = other.position;
                nearest = d;
            }
        }
        if (animal.state == WildState::Hit && animal.age < .6f)
        {
            return;
        }
        if (nearest < 8 || animal.provoked)
        {
            if (animal.state != WildState::Escape || animal.age > 2)
            {
                Point away = Normalize({animal.position.x - danger.x, animal.position.y - danger.y});
                Point target = {animal.position.x + away.x * 12, animal.position.y + away.y * 12};
                if (!map.CanOccupy(target) || map.VillageAt(target) >= 0)
                {
                    target = animal.home;
                }
                SetWildState(animal, WildState::Escape, 2);
                animal.target = target;
                animal.provoked = false;
            }
            MoveWildAnimal(animal, animal.target, WildlifeResources::Clips[0][2].speed, dt);
            return;
        }
        if (animal.state == WildState::Escape && animal.age < 3 &&
            Distance(animal.position, animal.target) > 1)
        {
            MoveWildAnimal(animal, animal.target, WildlifeResources::Clips[0][2].speed, dt);
            return;
        }
        if (animal.state != WildState::Walk && animal.state != WildState::Idle)
        {
            SetWildState(animal, WildState::Idle, 6);
        }
    }
    else
    {
        bool room = kind != 3 || (std::fabs(player.x) < 5.8f && std::fabs(player.y) < 5.8f);
        bool territory = kind == 3 || (map.VillageAt(player) < 0 && !PlayerOnLookout() &&
                                          Distance(player, animal.home) <
                                              (animal.denCave >= 0 ? WildlifeSettings::DenBearTerritory
                                                                   : WildlifeSettings::Territory[kind]));
        if (!room || !territory)
        {
            if (Distance(animal.position, animal.home) > .6f)
            {
                if (animal.state != WildState::Return)
                    SetWildState(animal, WildState::Return, 1);
                MoveWildAnimal(animal, animal.home, .7692f, dt);
            }
            else if (animal.state != WildState::Idle)
            {
                SetWildState(animal, WildState::Idle, 0);
            }
            animal.provoked = false;
            return;
        }
        if (animal.state == WildState::Hit)
        {
            if (animal.age < .6f)
            {
                return;
            }
            SetWildState(animal, WildState::Warning, 3);
        }
        if (animal.state == WildState::Windup)
        {
            float seconds = animal.attackKind == 0 ? .8f : animal.attackKind == 1 ? 1.f : 1.2f;
            if (animal.age >= seconds)
            {
                int clip = kind == 1 ? 7 : animal.attackKind == 0 ? 7 : animal.attackKind == 1 ? 11 : 14;
                SetWildState(animal, WildState::Strike, clip);
                animal.hit = false;
            }
            return;
        }
        if (animal.state == WildState::Strike)
        {
            bool charge = animal.attackKind == 1;
            float seconds = charge ? WildlifeSettings::ChargeSeconds : animal.attackKind == 2 ? .8f : .6f;
            if (charge)
            {
                Point target = {
                    animal.position.x + animal.attackAim.x * 2, animal.position.y + animal.attackAim.y * 2};
                // 돌진은 준비 때 정한 방향을 유지하며 새 길찾기로 플레이어를 추적하지 않음.
                Point before = animal.position;
                if (kind == 3)
                {
                    MoveWildAnimal(animal, target, 4.881f, dt);
                }
                else
                {
                    float remaining = 4.881f * dt;
                    while (remaining > .0001f)
                    {
                        float amount = std::min(.1f, remaining);
                        Point next = {animal.position.x + animal.attackAim.x * amount,
                            animal.position.y + animal.attackAim.y * amount};
                        if (!map.CanOccupy(next) || map.VillageAt(next) >= 0)
                        {
                            break;
                        }
                        animal.position = next;
                        remaining -= amount;
                    }
                    animal.gait += Distance(before, animal.position);
                }
                if (Distance(before, animal.position) < .0001f)
                {
                    animal.age = seconds;
                }
            }
            float range = charge                   ? 1.3f
                          : animal.attackKind == 2 ? WildlifeSettings::SlamReach
                                                   : WildlifeSettings::SwipeReach;
            Point delta = {player.x - animal.position.x, player.y - animal.position.y};
            float d = Distance(player, animal.position);
            bool window = charge || (animal.age >= 4.f / 30 &&
                                        animal.age <= (animal.attackKind == 2 ? 20.f / 30 : 14.f / 30));
            bool front = d < .4f || delta.x * animal.attackAim.x + delta.y * animal.attackAim.y > d * .1f;
            if (!animal.hit && window && d < range && front && clear(animal.position, player))
            {
                animal.hit = true;
                if (immunity == 0 && dodgeTime <= 0)
                {
                    int base = kind == 3 ? (animal.attackKind == 2 ? WildlifeSettings::BossSlamDamage
                                               : charge            ? WildlifeSettings::BossChargeDamage
                                                                   : WildlifeSettings::Damage[3])
                                         : WildlifeSettings::Damage[kind];
                    int damage = std::max(1, base - progress.Defense());
                    health = std::max(0, health - damage);
                    immunity = .6f;
                    ShowPopup(player, "-" + std::to_string(damage), {1, .3f, .2f});
                }
            }
            if (animal.age >= seconds)
            {
                int clip = kind == 1 ? 8 : animal.attackKind == 0 ? 8 : animal.attackKind == 1 ? 12 : 15;
                SetWildState(animal, WildState::Recovery, clip);
            }
            return;
        }
        if (animal.state == WildState::Recovery)
        {
            float duration = animal.attackKind == 2 ? 1.2f : 1.f;
            if (animal.age >= duration)
            {
                SetWildState(animal, WildState::Chase, 2);
                animal.cooldown = kind == 3 ? .7f : 1.4f;
            }
            return;
        }
        if (animal.state == WildState::Warning)
        {
            animal.attackAim = Normalize({player.x - animal.position.x, player.y - animal.position.y});
            animal.facing = (static_cast<int>(std::round(
                                 std::atan2(animal.attackAim.x, animal.attackAim.y) / 1.57079632679f)) +
                                4) %
                            4;
            if (animal.age >= (kind == 3 ? 2.f : 1.2f))
            {
                SetWildState(animal, WildState::Chase, 2);
            }
            return;
        }
        if (animal.state == WildState::Chase)
        {
            float reach = kind == 1                  ? 6.f
                          : kind == 2                ? 2.1f
                          : animal.sequence % 3 == 1 ? 6.f
                          : animal.sequence % 3 == 0 ? 2.2f
                                                     : 2.6f;
            if (distance < reach && animal.cooldown == 0 && clear(animal.position, player))
            {
                animal.attackKind = kind == 1 ? 1 : kind == 2 ? 0 : (animal.sequence++ % 3);
                animal.attackAim = Normalize({player.x - animal.position.x, player.y - animal.position.y});
                animal.facing = (static_cast<int>(std::round(
                                     std::atan2(animal.attackAim.x, animal.attackAim.y) / 1.57079632679f)) +
                                    4) %
                                4;
                int clip = kind == 1 ? 6 : animal.attackKind == 0 ? 6 : animal.attackKind == 1 ? 10 : 13;
                SetWildState(animal, WildState::Windup, clip);
            }
            else
            {
                MoveWildAnimal(animal,
                    player,
                    kind == 3   ? 1.8f
                    : kind == 2 ? WildlifeSettings::BearChaseSpeed
                                : 2.1f,
                    dt);
            }
            return;
        }
        if ((distance < WildlifeSettings::WarningRange[kind] || animal.provoked) &&
            clear(animal.position, player))
        {
            SetWildState(animal, WildState::Warning, kind == 3 ? 9 : 3);
            return;
        }
    }
    if (kind == 3)
        return;
    if (animal.state == WildState::Walk)
    {
        MoveWildAnimal(animal, animal.target, WildlifeResources::Clips[kind][1].speed, dt);
        if (Distance(animal.position, animal.target) < .6f || animal.age > 12)
        {
            SetWildState(animal, WildState::Idle, kind == 0 ? 6 : kind == 1 ? 9 : 10);
            animal.cooldown = 3 + static_cast<float>(random() % 5);
        }
    }
    else if (animal.cooldown == 0)
    {
        float wander = animal.denCave >= 0 ? WildlifeSettings::DenBearWander : WildlifeSettings::HomeWander;
        Point target = {animal.home.x + (static_cast<int>(random() % 17) - 8) * wander / 8.f,
            animal.home.y + (static_cast<int>(random() % 17) - 8) * wander / 8.f};
        if (map.CanOccupy(target) && map.VillageAt(target) < 0)
        {
            SetWildState(animal, WildState::Walk, 1);
            animal.target = target;
        }
        else
        {
            animal.cooldown = 3;
        }
    }
}

void LevelOne::UpdateWildlife(float dt)
{
    if (bearCave.inside)
    {
        TickWildAnimal(bearCave.boss, dt);
        return;
    }
    for (size_t i = 0; i < bearCaves.size(); ++i)
    {
        auto& cave = bearCaves[i];
        if (cave.placed && !cave.discovered && Distance(player, cave.inspect) < 12 &&
            map.ClearLine(player, cave.inspect))
        {
            cave.discovered = true;
            journal.push_back("곰의 굴 " + std::to_string(i + 1) +
                              " 발견 · 메인 여정과 별개로 탐험하며 입구로 철수할 수 있다.");
            Notice("곰의 굴 발견 · 입구에서 E로 진입 · 강한 적 주의");
        }
    }
    for (auto& animal : wildlife)
    {
        if (animal.health <= 0)
        {
            animal.age += dt;
            if (animal.harvestedAge < 0)
                continue;
            animal.harvestedAge += dt;
            if (animal.denCave >= 0 || animal.harvestedAge < WildlifeSettings::HarvestedCorpseSeconds)
                continue;
            animal.respawn -= dt;
            if (animal.respawn > 0 || Distance(player, animal.home) <= 28)
                continue;

            auto cells = map.NearbyOpenCells(animal.spawnAnchor, WildlifeSettings::RespawnSearchRadius);
            std::shuffle(cells.begin(), cells.end(), random);
            for (int cell : cells)
            {
                Point point = map.Center(cell);
                if (Distance(point, animal.home) < 10 || Distance(point, player) <= 28 ||
                    !WildlifeHomeFits(point) || !WildlifeCanOccupy(point, false))
                    continue;
                if (animal.species == 2 && std::none_of(bearCaves.begin(), bearCaves.end(), [&](const BearCave& cave)
                    { return Distance(point, cave.position) <= WildlifeSettings::BearHabitatRadius; }))
                    continue;
                const bool crowded = std::any_of(wildlife.begin(), wildlife.end(), [&](const WildAnimal& other)
                {
                    return &other != &animal && Distance(point, other.home) < WildlifeSettings::MixedHomeSpacing;
                });
                if (crowded)
                    continue;
                animal.position = animal.home = animal.target = point;
                animal.health = WildlifeSettings::Health[animal.species];
                animal.provoked = false;
                animal.cooldown = 3;
                animal.harvestedAge = -1.f;
                SetWildState(animal, WildState::Idle, 0);
                break;
            }
            if (animal.health <= 0)
                animal.respawn = 5.f;
            continue;
        }
        TickWildAnimal(animal, dt);
        if (health <= 0)
        {
            break;
        }
    }
}

void LevelOne::DefeatWildlife(WildAnimal& animal)
{
    if (animal.state == WildState::Death)
    {
        return;
    }
    SetWildState(animal, WildState::Death, 5);
    animal.health = 0;
    int amount = WildlifeSettings::Experience[animal.species];
    int maximum = progress.MaxHealth();
    progress.AddExperience(amount);
    health += progress.MaxHealth() - maximum;
    progress.kills = std::min(999999, progress.kills + 1);
    if (animal.species == 3)
    {
        bearCave.cleared = true;
        journal.push_back("선택 탐험 완료 · 곰의 굴 " + std::to_string(activeBearCave + 1) +
                          "의 보스를 쓰러뜨렸다. 보관함을 확인할 수 있다.");
        Notice("곰 보스 처치 · 입구로 철수하거나 보관함을 확인하세요.");
        progress.hides = std::min(999999, progress.hides + WildlifeSettings::Hides[3]);
    }
    else
    {
        animal.respawn = WildlifeSettings::RespawnSeconds[animal.species];
        DropHuntingLoot(animal.position, 1, WildlifeSettings::Hides[animal.species],
            static_cast<int>(&animal - wildlife.data()));
    }
    ShowPopup(animal.position, "+" + std::to_string(amount) + " 경험치", {.95f, .75f, .32f});
    Save();
}

void LevelOne::HurtWildlife()
{
    auto hurt = [&](WildAnimal& animal)
    {
        if (animal.health <= 0)
        {
            return;
        }
        auto box = WildlifeResources::Bodies[animal.species];
        float angle = animal.facing * 1.57079632679f;
        float dx = player.x - animal.position.x, dy = player.y - animal.position.y;
        const float extent = std::hypot(std::fabs(box.x) + box.hx, std::fabs(box.y) + box.hy);
        const float reach = progress.AttackReach() + extent;
        if (dx * dx + dy * dy > reach * reach)
            return;
        const float cosine = std::cos(angle), sine = std::sin(angle);
        float x = cosine * dx - sine * dy;
        float y = sine * dx + cosine * dy;
        x = std::max(box.x - box.hx, std::min(box.x + box.hx, x));
        y = std::max(box.y - box.hy, std::min(box.y + box.hy, y));
        Point nearest = {
            animal.position.x + cosine * x + sine * y, animal.position.y - sine * x + cosine * y};
        if ((!WeaponHits(animal.position) && !WeaponHits(nearest)) || !CombatClearLine(player, nearest))
        {
            return;
        }
        int damage =
            std::max(1, progress.Attack() + progress.WildlifeBonus() - (animal.species >= 2 ? 4 : 1));
        if (animal.state == WildState::Recovery)
        {
            damage += damage / 2;
        }
        animal.health -= damage;
        animal.flash = .18f;
        animal.provoked = true;
        ShowPopup(animal.position, std::to_string(damage), {1, .88f, .66f});
        if (animal.health <= 0)
        {
            DefeatWildlife(animal);
        }
        else if (animal.species != 3)
        {
            SetWildState(animal, WildState::Hit, 4);
        }
    };
    if (bearCave.inside)
    {
        hurt(bearCave.boss);
    }
    else
    {
        for (auto& animal : wildlife)
        {
            hurt(animal);
        }
    }
}

void LevelOne::DrawWildlife(Renderer& r, int index)
{
    if (index < 0 || index >= static_cast<int>(wildlife.size()))
    {
        return;
    }
    const auto& animal = wildlife[index];
    if (animal.health <= 0 && animal.harvestedAge >= WildlifeSettings::HarvestedCorpseSeconds)
        return;
    Point feet = Project(animal.position);
    const float flash = animal.health <= 0 ? (animal.harvestedAge >= 0 ? 1.f : 0.f) : animal.flash;
    r.WildAnimal(feet, animal.species, animal.clip, animal.facing, animal.age, animal.gait, flash);
    if (animal.health > 0 && Distance(player, animal.position) < 10)
    {
        r.Text(feet.x - 40, feet.y - 70, Species[animal.species], {.91f, .86f, .72f}, .85f);
        if (animal.state == WildState::Warning || animal.state == WildState::Windup)
        {
            r.Text(feet.x - 35,
                feet.y - 92,
                animal.state == WildState::Warning ? "경계 · 물러날 수 있음" : "공격 준비!",
                {1, .5f, .25f},
                .9f);
        }
        if (animal.provoked || animal.flash > 0)
        {
            r.Rect(feet.x - 20, feet.y - 49, 40, 4, {.1f, .13f, .12f});
            r.Rect(feet.x - 20,
                feet.y - 49,
                40.f * animal.health / WildlifeSettings::Health[animal.species],
                4,
                {.8f, .25f, .2f});
        }
    }
}

void LevelOne::DrawWildlifeProp(Renderer& r, int index)
{
    if (index < 0 || index >= static_cast<int>(wildlifeProps.size()))
    {
        return;
    }
    const auto& prop = wildlifeProps[index];
    r.WildProp(
        Project(prop.position), prop.asset, prop.asset == 0 ? WildlifeSettings::CaveEntranceScale : 1.f);
    if (prop.asset == 0)
        for (size_t i = 0; i < bearCaves.size(); ++i)
        {
            const auto& cave = bearCaves[i];
            if (Distance(prop.position, cave.position) > .1f || Distance(player, cave.inspect) >= 12)
                continue;
            Point p = Project(cave.inspect);
            r.Text(p.x - 70,
                p.y - 30,
                (Distance(player, cave.inspect) < 2.2f && map.ClearLine(player, cave.inspect)
                        ? "[E] 굴 안으로 진입 "
                        : "곰의 굴 ") +
                    std::to_string(i + 1) + (cave.cleared ? " · 곰 처치" : " · 내부에 곰 서식"),
                {.94f, .69f, .34f},
                1.f);
        }
}

bool LevelOne::CaveCanOccupy(Point point, bool avoidBoss) const
{
    bool floor = false;
    for (const auto& box : WildlifeResources::Floors)
        if (InBox(point, box, -.24f))
            floor = true;
    // 방과 통로가 맞닿는 부분은 바닥 안쪽 여백 때문에 끊기지 않도록 이어 줌.
    if (std::fabs(point.x) < 1.85f && point.y > 5.5f && point.y < 6.5f)
        floor = true;
    if (!floor)
        return false;
    for (const auto& box : WildlifeResources::Walls)
        if (InBox(point, box, .24f))
            return false;
    Point cache = {WildlifeResources::Reward_Position.x, WildlifeResources::Reward_Position.y};
    if (std::fabs(point.x - cache.x) < .75f && std::fabs(point.y - cache.y) < .56f)
        return false;
    if (avoidBoss && bearCave.boss.health > 0)
    {
        const auto& boss = bearCave.boss;
        float angle = boss.facing * 1.57079632679f;
        float dx = point.x - boss.position.x, dy = point.y - boss.position.y;
        if (InBox({std::cos(angle) * dx - std::sin(angle) * dy, std::sin(angle) * dx + std::cos(angle) * dy},
                WildlifeResources::Bodies[3],
                .22f))
            return false;
    }
    return true;
}

bool LevelOne::CaveClearLine(Point from, Point to) const
{
    int samples = std::max(1, static_cast<int>(Distance(from, to) / .12f) + 1);
    for (int i = 0; i <= samples; ++i)
    {
        float t = static_cast<float>(i) / samples;
        Point p = {from.x + (to.x - from.x) * t, from.y + (to.y - from.y) * t};
        for (const auto& box : WildlifeResources::Walls)
            if (InBox(p, box, 0))
                return false;
    }
    return true;
}

bool LevelOne::InteractBearCave()
{
    if (bearCave.inside)
    {
        Point exit = {WildlifeResources::Transition_Inside.x, WildlifeResources::Transition_Inside.y};
        Point cache = {WildlifeResources::Reward_Position.x, WildlifeResources::Reward_Position.y};
        if (Distance(player, exit) < 2.2f)
            ExitBearCave();
        else if (Distance(player, cache) < 2.2f && CaveClearLine(player, cache))
        {
            if (!bearCave.cleared)
                Notice("곰이 지키고 있습니다. 처치 후 보관함을 열 수 있습니다.");
            else if (bearCave.claimed)
                Notice("이미 확인한 보관함입니다.");
            else
            {
                bearCave.claimed = true;
                std::string items =
                    GrantQuestItems({WildlifeSettings::CacheHerbs, 0, WildlifeSettings::CacheSalvage});
                journal.push_back(
                    "곰의 굴 " + std::to_string(activeBearCave + 1) + " 보관함에서 약초와 고철을 회수했다.");
                Notice("보관함 회수 · " + items);
                Save();
            }
        }
        else
            Notice("[E] 입구에서 철수 · 보스 처치 후 보관함 확인");
        return true;
    }
    for (size_t i = 0; i < bearCaves.size(); ++i)
    {
        const auto& cave = bearCaves[i];
        if (!cave.placed || Distance(player, cave.inspect) > 2.2f || !map.ClearLine(player, cave.inspect))
            continue;
        if (lakeEncounter.following)
        {
            Notice("동행 중인 생존자를 먼저 안전한 곳까지 안내하세요.");
            return true;
        }
        activeBearCave = static_cast<int>(i);
        bearCave = cave;
        EnterBearCave();
        return true;
    }
    return false;
}

void LevelOne::EnterBearCave()
{
    if (!bearCave.discovered)
    {
        bearCave.discovered = true;
        journal.push_back("곰의 굴 발견 · 메인 여정과 별개로 탐험하고 입구에서 철수할 수 있다.");
    }
    bearCave.returnPoint = player;
    bearCave.inside = true;
    bearCave.elapsed = 0;
    player = {WildlifeResources::Transition_Inside.x, WildlifeResources::Transition_Inside.y};
    camera = player;
    keys.fill(false);
    moving = false;
    hitPending = false;
    attackAge = progress.AttackDuration();
    dodgeTime = 0;
    lookoutElevation = 0;
    lookoutDirection = 0;
    flowTarget = -1;
    popups.clear();
    immunity = 1;
    Notice("곰의 굴 · 공격 준비를 보고 회피하세요. 입구에서 E로 언제든 철수할 수 있습니다.");
}

void LevelOne::ExitBearCave()
{
    clock -= bearCave.elapsed;
    bearCave.elapsed = 0;
    bearCave.inside = false;
    player = bearCave.returnPoint;
    camera = player;
    keys.fill(false);
    moving = false;
    hitPending = false;
    attackAge = progress.AttackDuration();
    dodgeTime = 0;
    flowTarget = -1;
    popups.clear();
    immunity = 1;
    if (!bearCave.cleared)
    {
        bearCave.boss = {};
        bearCave.boss.species = 3;
        bearCave.boss.health = WildlifeSettings::Health[3];
        bearCave.boss.home = {WildlifeResources::Boss_Spawn.x, WildlifeResources::Boss_Spawn.y};
        bearCave.boss.position = bearCave.boss.home;
    }
    if (activeBearCave >= 0 && activeBearCave < static_cast<int>(bearCaves.size()))
        bearCaves[activeBearCave] = bearCave;
    activeBearCave = -1;
    Notice("곰의 굴에서 나왔습니다.");
    Save();
}

void LevelOne::DrawBearCave(Renderer& r)
{
    r.Rect(0, 0, Renderer::Width, Renderer::Height, {.055f, .065f, .065f});
    r.WildCave(Project({0, 0}));
    Point cache = {WildlifeResources::Reward_Position.x, WildlifeResources::Reward_Position.y};
    r.WildProp(Project(cache), bearCave.claimed ? 6 : 5);
    auto drawBoss = [&]()
    {
        const auto& boss = bearCave.boss;
        r.WildAnimal(Project(boss.position), 3, boss.clip, boss.facing, boss.age, boss.gait, boss.flash);
    };
    if (player.x + player.y < bearCave.boss.position.x + bearCave.boss.position.y)
    {
        DrawPlayer(r);
        drawBoss();
    }
    else
    {
        drawBoss();
        DrawPlayer(r);
    }
    Point exit = Project({WildlifeResources::Transition_Inside.x, WildlifeResources::Transition_Inside.y});
    r.Text(exit.x - 55, exit.y - 30, "[E] 바깥으로 철수", {.85f, .85f, .65f}, 1.f);
    if (bearCave.cleared && !bearCave.claimed)
    {
        Point p = Project(cache);
        r.Text(p.x - 45, p.y - 45, "[E] 보관함", {.95f, .8f, .4f}, 1.f);
    }
}

void LevelOne::DrawBearCaveHud(Renderer& r)
{
    r.Text(25, 22, "선택 탐험 · 곰의 굴 " + std::to_string(activeBearCave + 1), {1, .85f, .6f}, 1.5f);
    r.Text(25,
        58,
        "체력 " + std::to_string(health) + " / " + std::to_string(progress.MaxHealth()) + "   F 약초 회복",
        {.9f, .9f, .85f},
        1.2f);
    r.Text(25, 88, "WASD 이동 · Space 공격 · V 회피 · 입구 E 철수", {.8f, .85f, .85f}, 1.f);
    if (health <= 0)
        r.Text(440, 360, "쓰러졌습니다 · R로 부활", {1, .6f, .4f}, 2.f);
    const auto& boss = bearCave.boss;
    if (boss.health > 0)
    {
        r.Rect(390, 24, 500, 10, {.2f, .15f, .15f});
        r.Rect(390, 24, 500.f * boss.health / WildlifeSettings::Health[3], 10, {.8f, .28f, .18f});
        r.Text(390, 43, "동굴의 곰 · " + std::to_string(boss.health), {1, .8f, .6f}, 1.2f);
        if (boss.state == WildState::Windup)
            r.Text(460,
                80,
                boss.attackKind == 1   ? "돌진 준비!"
                : boss.attackKind == 2 ? "내려찍기 준비!"
                                       : "앞발 공격 준비!",
                {1, .5f, .25f},
                1.2f);
        else if (boss.state == WildState::Recovery)
            r.Text(460, 80, "공격 후 빈틈", {.6f, 1, .6f}, 1.2f);
    }
    else
        r.Text(390,
            24,
            bearCave.claimed ? "탐험 완료 · 입구로 돌아가세요" : "보스 처치 · 보관함을 확인하세요",
            {.9f, .85f, .5f},
            1.2f);
    if (noticeTimer > 0)
        r.Text(25, Renderer::Height - 60, notice, {1, .9f, .65f}, 1.f);
    for (const auto& popup : popups)
    {
        Point p = Project(popup.position);
        r.Text(p.x, p.y - 50, popup.text, popup.color, 1.f);
    }
}
