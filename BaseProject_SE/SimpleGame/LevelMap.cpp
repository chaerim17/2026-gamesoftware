#include "stdafx.h"
#include "LevelMap.h"
#include <random>
#include <queue>
#include <cmath>
#include <cassert>
#include <algorithm>
#include <functional>
#include <limits>

bool LevelMap::Open(int index) const
{
    return index >= 0 && index < Count && cells[index] != Tile::Water && cells[index] != Tile::Rock;
}

int LevelMap::Index(Point p) const
{
    int x = static_cast<int>(std::floor(p.x + Width * .5f));
    int y = static_cast<int>(std::floor(p.y + Height * .5f));

    if (x < 0 || x >= Width || y < 0 || y >= Height)
    {
        return -1;
    }

    return y * Width + x;
}

Point LevelMap::Center(int index) const
{
    return {index % Width - Width * .5f + .5f, index / Width - Height * .5f + .5f};
}

Point LevelMap::Camp() const
{
    return {-170.5f, 56.5f};
}

LevelMap::Tile LevelMap::At(int index) const
{
    return cells[index];
}

LevelMap::Tile LevelMap::GroundAt(int index) const
{
    if (cells[index] == Tile::Water)
        return Tile::Water;

    return dirtSurface[index] ? Tile::Dirt : Tile::Grass;
}

const std::vector<int>& LevelMap::OpenCells() const
{
    return openCells;
}

bool LevelMap::CanOccupy(Point p) const
{
    // A 0.44-unit actor fits every one-cell-wide, four-connected corridor.
    for (float dx : {-.22f, .22f})
    {
        for (float dy : {-.22f, .22f})
        {
            if (!Open(Index({p.x + dx, p.y + dy})))
            {
                return false;
            }
        }
    }

    return true;
}

bool LevelMap::ClearLine(Point from, Point to) const
{
    float dx = to.x - from.x;
    float dy = to.y - from.y;
    int steps = static_cast<int>(std::sqrt(dx * dx + dy * dy) * 10) + 1;

    for (int i = 0; i <= steps; ++i)
    {
        float t = static_cast<float>(i) / steps;

        if (!CanOccupy({from.x + dx * t, from.y + dy * t}))
        {
            return false;
        }
    }

    return true;
}

std::vector<int> LevelMap::Distances(int start) const
{
    std::vector<int> result(Count, -1);

    if (!Open(start))
    {
        return result;
    }

    std::queue<int> queue;
    result[start] = 0;
    queue.push(start);

    while (!queue.empty())
    {
        int current = queue.front();
        queue.pop();
        int x = current % Width;
        int y = current / Width;

        for (int offset : {-1, 1, -Width, Width})
        {
            if ((offset == -1 && x == 0) || (offset == 1 && x == Width - 1) || (offset == -Width && y == 0) ||
                (offset == Width && y == Height - 1))
            {
                continue;
            }

            int next = current + offset;

            if (Open(next) && result[next] == -1)
            {
                result[next] = result[current] + 1;
                queue.push(next);
            }
        }
    }

    return result;
}

int LevelMap::LocalDistanceField::At(int worldIndex) const
{
    if (worldIndex < 0 || worldIndex >= LevelMap::Count)
    {
        return -1;
    }

    int x = worldIndex % LevelMap::Width - left;
    int y = worldIndex / LevelMap::Width - top;
    if (x < 0 || x >= width || y < 0 || y >= height)
    {
        return -1;
    }

    return distances[y * width + x];
}

LevelMap::LocalDistanceField LevelMap::LocalDistances(int start, int radius) const
{
    LocalDistanceField result;
    if (!Open(start) || radius < 0)
    {
        return result;
    }

    radius = std::min(radius, std::max(Width, Height));
    int centerX = start % Width, centerY = start / Width;
    result.left = std::max(0, centerX - radius);
    result.top = std::max(0, centerY - radius);
    result.width = std::min(Width - 1, centerX + radius) - result.left + 1;
    result.height = std::min(Height - 1, centerY + radius) - result.top + 1;
    result.distances.assign(result.width * result.height, -1);

    auto localIndex = [&](int cell)
    {
        return (cell / Width - result.top) * result.width + cell % Width - result.left;
    };
    std::queue<int> pending;
    result.distances[localIndex(start)] = 0;
    pending.push(start);
    while (!pending.empty())
    {
        int current = pending.front();
        pending.pop();
        int x = current % Width, y = current / Width;
        for (int offset : {-1, 1, -Width, Width})
        {
            int nextX = x + (offset == -1 ? -1 : offset == 1 ? 1 : 0);
            int nextY = y + (offset == -Width ? -1 : offset == Width ? 1 : 0);
            if (nextX < result.left || nextX >= result.left + result.width || nextY < result.top ||
                nextY >= result.top + result.height)
            {
                continue;
            }

            int next = nextY * Width + nextX;
            if (Open(next) && result.At(next) < 0)
            {
                result.distances[localIndex(next)] = result.At(current) + 1;
                pending.push(next);
            }
        }
    }

    return result;
}

Point LevelMap::NextStep(Point from, Point target, const LocalDistanceField& field) const
{
    int index = Index(from);

    if (!Open(index) || field.At(index) < 0)
    {
        return from;
    }

    if (index == Index(target))
    {
        return target;
    }

    // Visit a tile's center before turning into the next corridor.
    Point center = Center(index);

    if (!ClearLine(from, center))
    {
        return from;
    }

    int best = index;

    for (int offset : {-1, 1, -Width, Width})
    {
        int next = index + offset;

        if ((offset == -1 && index % Width == 0) || (offset == 1 && index % Width == Width - 1))
        {
            continue;
        }

        if (Open(next) && field.At(next) >= 0 && field.At(next) < field.At(best))
        {
            best = next;
        }
    }

    Point destination = Center(best);
    return ClearLine(from, destination) ? destination : center;
}

bool LevelMap::IsConnected() const
{
    auto distances = Distances(Index(Camp()));

    for (int i = 0; i < Count; ++i)
    {
        if (Open(i) && distances[i] < 0)
        {
            return false;
        }
    }

    return true;
}

void LevelMap::LoadFixedWorld()
{
    std::mt19937 random(LayoutSeed);
    cells.fill(Tile::Grass);
    dirtSurface.assign(Count, false);

    for (int y = 0; y < Height; ++y)
    {
        for (int x = 0; x < Width; ++x)
        {
            int roll = static_cast<int>(random() % 100);
            cells[y * Width + x] = x == 0 || y == 0 || x == Width - 1 || y == Height - 1 ? Tile::Rock
                                   : roll < 14                                           ? Tile::Tree
                                   : roll < 19                                           ? Tile::Rock
                                                                                         : Tile::Grass;
        }
    }

    // Five settlements follow a roughly 180-unit-radius pentagon around the world center.
    villages = {{"refugee_camp", "불씨 피난민 캠프", "부족의 불씨·재회·약초소·회복법", Camp(), false, 17},
        {"homeland_ruins", "고향 재건 마을", "폐허 조사·사냥 부적·고철 수급", {.5f, 180.5f}, false, 17},
        {"road_market", "길목 교역마을 (임시)", "교역·무기 보강·특별 교환", {-105.5f, -145.5f}, false},
        {"other_refugees",
            "갈림길 정착지 (임시)",
            "피난민 생활·늑대 토벌·방어구 보강",
            {106.5f, -145.5f},
            false},
        {"first_fire_village",
            "첫 불의 계곡 주민 마을",
            "기존 주민의 터전·포식자 토벌·수호 매듭",
            {171.5f, 56.5f},
            false}};
    // Water may not occupy a settlement plot. Roads are planned against the water below.
    auto settlementsReachable = [&]()
    {
        std::vector<unsigned char> visited(Count, 0);
        std::queue<int> pending;
        int start = Index(Camp());
        pending.push(start);
        visited[start] = 1;
        while (!pending.empty())
        {
            int cell = pending.front();
            pending.pop();
            for (int next : {cell - 1, cell + 1, cell - Width, cell + Width})
            {
                if (next < 0 || next >= Count || visited[next] || cells[next] == Tile::Water)
                    continue;
                int x = next % Width, y = next / Width;
                if (x < 1 || x >= Width - 1 || y < 1 || y >= Height - 1)
                    continue;
                if (std::abs(next % Width - cell % Width) + std::abs(next / Width - cell / Width) != 1)
                    continue;
                visited[next] = 1;
                pending.push(next);
            }
        }
        for (const auto& village : villages)
            if (!visited[Index(village.center)])
                return false;
        return true;
    };
    for (int pond = 0; pond < 24; ++pond)
    {
        int cx = 7 + random() % (Width - 14);
        int cy = 7 + random() % (Height - 14);
        float rx = 3.f + random() % 8;
        float ry = 3.f + random() % 8;
        std::vector<std::pair<int, Tile>> previous;

        for (int y = std::max(1, cy - 11); y < std::min(Height - 1, cy + 12); ++y)
        {
            for (int x = std::max(1, cx - 11); x < std::min(Width - 1, cx + 12); ++x)
            {
                float dx = (x - cx) / rx;
                float dy = (y - cy) / ry;

                if (dx * dx + dy * dy < 1)
                {
                    int cell = y * Width + x;
                    Point point = Center(cell);
                    if (VillageAt(point) >= 0)
                        continue;
                    previous.push_back({cell, cells[cell]});
                    cells[cell] = Tile::Water;
                }
            }
        }
        if (!settlementsReachable())
            for (const auto& entry : previous)
                cells[entry.first] = entry.second;
    }

    for (int y = Index(Camp()) / Width - 4; y <= Index(Camp()) / Width + 4; ++y)
    {
        for (int x = Index(Camp()) % Width - 4; x <= Index(Camp()) % Width + 4; ++x)
        {
            if (cells[y * Width + x] != Tile::Water)
                dirtSurface[y * Width + x] = true;
        }
    }

    const auto waterCount = std::count(cells.begin(), cells.end(), Tile::Water);
    buildings.clear();
    auto paint = [&](int x, int y)
    {
        if (x > 0 && x < Width - 1 && y > 0 && y < Height - 1 && cells[y * Width + x] != Tile::Water)
            dirtSurface[y * Width + x] = true;
    };
    // All settlements have clear plazas and three-cell-wide land routes.
    for (const auto& village : villages)
    {
        int cx = Index(village.center) % Width, cy = Index(village.center) / Width;
        int radius = village.radius - 1;
        for (int y = cy - radius; y <= cy + radius; ++y)
            for (int x = cx - radius; x <= cx + radius; ++x)
            {
                int dx = std::abs(x - cx), dy = std::abs(y - cy);
                if (village.radius > 8 && dx > 2 && dy > 2 && (dx > 5 || dy > 5))
                    cells[y * Width + x] = Tile::Grass;

                paint(x, y);
            }
    }
    for (size_t i = 0; i < villages.size(); ++i)
    {
        const auto& village = villages[i];
        std::vector<Point> plots = {{-5.f, -5.f}, {4.f, -5.f}, {-5.f, 4.f}, {4.f, 4.f}};
        if (village.radius > 8)
        {
            plots = {{-12.f, -12.f},
                {-6.f, -12.f},
                {5.f, -12.f},
                {11.f, -12.f},
                {-12.f, 10.f},
                {-6.f, 10.f},
                {5.f, 10.f},
                {11.f, 10.f}};
        }
        for (Point offset : plots)
        {
            Point position = {village.center.x + offset.x, village.center.y + offset.y};
            int cell = Index(position);
            buildings.push_back({position, static_cast<int>(i)});
            // Visual cabins occupy the same two-by-two base in collision data.
            cells[cell] = cells[cell + 1] = cells[cell + Width] = cells[cell + Width + 1] = Tile::Rock;
            if (i == 1 && offset.x == -12.f && offset.y == -12.f)
                buildings.back().ruined = true;
        }
    }

    props.clear();
    for (const auto& village : villages)
    {
        const ModelKind kinds[] = {ModelKind::Table, ModelKind::Stool, ModelKind::Supply};
        for (int i = 0; i < 3; ++i)
        {
            Point position = {village.center.x - 2 + i * 2, village.center.y - 3};
            ModelKind kind = village.ruined ? ModelKind::Rock : kinds[i];
            if (VillageAt(village.center) == 1 && i == 2)
            {
                kind = ModelKind::StoryFenceCart;
            }
            props.push_back({position, kind, i == 1 ? .9f : 1.f});
            cells[Index(position)] = Tile::Rock;
        }
    }
    std::vector<bool> buildingFootprint(Count, false);
    for (const auto& building : buildings)
    {
        int cell = Index(building.position);
        buildingFootprint[cell] = buildingFootprint[cell + 1] = buildingFootprint[cell + Width] =
            buildingFootprint[cell + Width + 1] = true;
    }
    for (const auto& prop : props)
        buildingFootprint[Index(prop.position)] = true;
    // The story roads form a loop between the five settlements. Never cut water or buildings.
    const int journey[] = {1, 0, 2, 3, 4, 1};
    for (size_t link = 0; link + 1 < sizeof(journey) / sizeof(journey[0]); ++link)
    {
        int first = Index(villages[journey[link]].center), last = Index(villages[journey[link + 1]].center);
        std::vector<int> cost(Count, std::numeric_limits<int>::max()), parent(Count, -1);
        auto heuristic = [&](int cell)
        {
            return (std::abs(cell % Width - last % Width) + std::abs(cell / Width - last / Width)) * 10;
        };
        using Entry = std::pair<int, int>;
        std::priority_queue<Entry, std::vector<Entry>, std::greater<Entry>> pending;
        cost[first] = 0;
        parent[first] = first;
        pending.push({heuristic(first), first});
        while (!pending.empty())
        {
            Entry entry = pending.top();
            pending.pop();
            int cell = entry.second;
            if (entry.first != cost[cell] + heuristic(cell))
                continue;
            if (cell == last)
                break;
            for (int next : {cell - 1, cell + 1, cell - Width, cell + Width})
            {
                if (next < 0 || next >= Count || buildingFootprint[next] || cells[next] == Tile::Water)
                    continue;
                int x = next % Width, y = next / Width;
                if (x < 1 || x >= Width - 1 || y < 1 || y >= Height - 1)
                    continue;
                if (std::abs(x - cell % Width) + std::abs(y - cell / Width) != 1)
                    continue;
                int price = dirtSurface[next] ? 10 : cells[next] == Tile::Rock ? 16 : 13;
                // Prefer fewer turns instead of weaving around every scenery tile.
                if (parent[cell] != cell && next - cell != cell - parent[cell])
                    price += 4;
                if (cost[next] <= cost[cell] + price)
                    continue;
                cost[next] = cost[cell] + price;
                parent[next] = cell;
                pending.push({cost[next] + heuristic(next), next});
            }
        }
        assert(parent[last] >= 0);
        if (parent[last] < 0)
            continue;
        for (int cell = last;; cell = parent[cell])
        {
            for (int dy = -2; dy <= 2; ++dy)
                for (int dx = -2; dx <= 2; ++dx)
                {
                    int x = cell % Width + dx, y = cell / Width + dy;
                    if (x <= 0 || x >= Width - 1 || y <= 0 || y >= Height - 1)
                        continue;

                    int index = y * Width + x;
                    if (buildingFootprint[index] || cells[index] == Tile::Water)
                        continue;

                    paint(x, y);
                    if (cells[index] == Tile::Rock)
                        cells[index] = Tile::Grass;
                }
            if (cell == first)
                break;
        }
    }
    // Block isolated walkable pockets instead of carving long artificial roads to the camp.
    auto reached = Distances(Index(Camp()));
    for (int i = 0; i < Count; ++i)
        if (Open(i) && reached[i] < 0)
            cells[i] = Tile::Rock;

    assert(std::count(cells.begin(), cells.end(), Tile::Water) == waterCount);
    assert(IsConnected());
    openCells.clear();

    for (int i = 0; i < Count; ++i)
    {
        if (Open(i))
        {
            openCells.push_back(i);
        }
    }
}

const std::vector<LevelMap::Village>& LevelMap::Villages() const
{
    return villages;
}

const std::vector<LevelMap::Building>& LevelMap::Buildings() const
{
    return buildings;
}

int LevelMap::VillageAt(Point position) const
{
    for (size_t i = 0; i < villages.size(); ++i)
    {
        const auto& village = villages[i];
        if (std::fabs(position.x - village.center.x) <= village.radius &&
            std::fabs(position.y - village.center.y) <= village.radius)
            return static_cast<int>(i);
    }
    return -1;
}

std::vector<Point> LevelMap::FindPath(Point from, Point target) const
{
    int first = Index(from), last = Index(target);
    if (!Open(first) || !Open(last))
        return {};
    auto search = [&](int margin) -> std::vector<Point>
    {
        int x0 = std::max(0, std::min(first % Width, last % Width) - margin);
        int y0 = std::max(0, std::min(first / Width, last / Width) - margin);
        int x1 = std::min(Width - 1, std::max(first % Width, last % Width) + margin);
        int y1 = std::min(Height - 1, std::max(first / Width, last / Width) + margin);
        int width = x1 - x0 + 1, count = width * (y1 - y0 + 1);
        auto local = [&](int cell)
        {
            return (cell / Width - y0) * width + cell % Width - x0;
        };
        auto global = [&](int cell)
        {
            return (cell / width + y0) * Width + cell % width + x0;
        };
        auto heuristic = [&](int cell)
        {
            int world = global(cell);
            return std::abs(world % Width - last % Width) + std::abs(world / Width - last / Width);
        };
        std::vector<int> cost(count, std::numeric_limits<int>::max()), parent(count, -1);
        using Entry = std::pair<int, int>;
        std::priority_queue<Entry, std::vector<Entry>, std::greater<Entry>> queue;
        int start = local(first), goal = local(last);
        cost[start] = 0;
        parent[start] = start;
        queue.push({heuristic(start), start});
        while (!queue.empty())
        {
            Entry entry = queue.top();
            queue.pop();
            int cell = entry.second;
            if (entry.first != cost[cell] + heuristic(cell))
                continue;
            if (cell == goal)
                break;
            for (int next : {cell - 1, cell + 1, cell - width, cell + width})
            {
                if (next < 0 || next >= count ||
                    std::abs(next % width - cell % width) + std::abs(next / width - cell / width) != 1)
                    continue;
                if (!Open(global(next)) || cost[next] <= cost[cell] + 1)
                    continue;
                cost[next] = cost[cell] + 1;
                parent[next] = cell;
                queue.push({cost[next] + heuristic(next), next});
            }
        }
        if (parent[goal] < 0)
            return {};
        std::vector<Point> result;
        for (int cell = goal; cell != start; cell = parent[cell])
            result.push_back(Center(global(cell)));
        result.push_back(Center(first));
        std::reverse(result.begin(), result.end());
        result.push_back(target);
        return result;
    };
    auto result = search(12);
    return result.empty() ? search(std::max(Width, Height)) : result;
}

const std::vector<LevelMap::Prop>& LevelMap::Props() const
{
    return props;
}

void LevelMap::ClearTrailScenery(const std::vector<Point>& trail)
{
    std::vector<bool> protectedCells(Count, false);
    for (const auto& building : buildings)
    {
        int cell = Index(building.position);
        for (int offset : {0, 1, Width, Width + 1})
        {
            if (cell >= 0 && cell + offset < Count)
            {
                protectedCells[cell + offset] = true;
            }
        }
    }
    for (const auto& prop : props)
    {
        int cell = Index(prop.position);
        if (cell >= 0)
        {
            protectedCells[cell] = true;
        }
    }

    std::vector<int> opened;
    for (Point point : trail)
    {
        int center = Index(point);
        if (center < 0)
        {
            continue;
        }
        int cx = center % Width, cy = center / Width;
        // Keep a compact clearing; overlay markers handle distant foreground occlusion.
        for (int y = std::max(1, cy - 3); y <= std::min(Height - 2, cy + 3); ++y)
        {
            for (int x = std::max(1, cx - 3); x <= std::min(Width - 2, cx + 3); ++x)
            {
                int cell = y * Width + x;
                int dx = x - cx, dy = y - cy;
                if (dx * dx + dy * dy > 9 || protectedCells[cell])
                {
                    continue;
                }
                if (cells[cell] == Tile::Tree || cells[cell] == Tile::Rock)
                {
                    if (cells[cell] == Tile::Rock)
                    {
                        opened.push_back(cell);
                    }
                    cells[cell] = Tile::Grass;
                }
            }
        }
    }
    auto reachable = Distances(Index(Camp()));
    for (int cell : opened)
    {
        if (reachable[cell] < 0)
        {
            cells[cell] = Tile::Rock;
        }
    }
    openCells.clear();
    for (int cell = 0; cell < Count; ++cell)
    {
        if (Open(cell))
        {
            openCells.push_back(cell);
        }
    }
}

int LevelMap::RegionAt(Point position) const
{
    int region = 0;
    float best = 100000000;
    for (size_t i = 0; i < villages.size(); ++i)
    {
        float dx = position.x - villages[i].center.x, dy = position.y - villages[i].center.y;
        float distance = dx * dx + dy * dy;
        if (distance < best)
        {
            best = distance;
            region = static_cast<int>(i);
        }
    }
    return region;
}

void LevelMap::PlaceLandmarkObstacle(Point position)
{
    int cell = Index(position);
    if (cell < 0 || cells[cell] == Tile::Water)
    {
        return;
    }
    cells[cell] = Tile::Rock;
    openCells.erase(std::remove(openCells.begin(), openCells.end(), cell), openCells.end());
}
