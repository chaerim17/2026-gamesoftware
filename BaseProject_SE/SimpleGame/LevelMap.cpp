#include "stdafx.h"
#include "LevelMap.h"
#include <random>
#include <queue>
#include <cmath>
#include <cassert>
#include <algorithm>
#include <functional>
#include <limits>
#include <utility>

void LevelMap::PlaceStaticObstacle(Point center, Point half, float angle)
{
    AddBarrierCollision(center, half, angle);
    float extent = std::max(half.x, half.y) + 2;
    int left = std::max(0, static_cast<int>(center.x - extent + Width * .5f));
    int right = std::min(Width - 1, static_cast<int>(center.x + extent + Width * .5f));
    int top = std::max(0, static_cast<int>(center.y - extent + Height * .5f));
    int bottom = std::min(Height - 1, static_cast<int>(center.y + extent + Height * .5f));
    for (int y = top; y <= bottom; ++y)
    {
        for (int x = left; x <= right; ++x)
        {
            int cell = y * Width + x;
            if (!CanOccupy(Center(cell)))
            {
                encounterBlocked[cell] = true;
            }
        }
    }
}

bool LevelMap::Open(int index) const
{
    return index >= 0 && index < Count && cells[index] != Tile::Water && cells[index] != Tile::Rock &&
           (encounterBlocked.empty() || !encounterBlocked[index]) &&
           (mutableBlocked.empty() || mutableBlocked[index] == 0);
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
    return SettlementCenters[0];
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

std::vector<int> LevelMap::NearbyOpenCells(Point desired, float radius) const
{
    std::vector<std::pair<float, int>> candidates;
    if (radius < 0 || !std::isfinite(radius) || !std::isfinite(desired.x) || !std::isfinite(desired.y))
        return {};
    int left = std::max(0, static_cast<int>(std::floor(desired.x - radius + Width * .5f)));
    int right = std::min(Width - 1, static_cast<int>(std::floor(desired.x + radius + Width * .5f)));
    int top = std::max(0, static_cast<int>(std::floor(desired.y - radius + Height * .5f)));
    int bottom = std::min(Height - 1, static_cast<int>(std::floor(desired.y + radius + Height * .5f)));
    if (left > right || top > bottom)
        return {};
    // openCells는 셀 번호순임. 새 충돌로 막힌 셀을 임의 제외하지 않아 기존 후보·배치 검사를 유지함.
    for (int y = top; y <= bottom; ++y)
    {
        auto cell = std::lower_bound(openCells.begin(), openCells.end(), y * Width + left);
        int last = y * Width + right;
        for (; cell != openCells.end() && *cell <= last; ++cell)
        {
            Point point = Center(*cell);
            float dx = point.x - desired.x, dy = point.y - desired.y;
            float distance = std::sqrt(dx * dx + dy * dy);
            if (distance <= radius)
                candidates.push_back({distance, *cell});
        }
    }
    // 실제 거리 값으로 정렬해 기존의 거리 비교와 동률 선택을 그대로 따름.
    std::sort(candidates.begin(), candidates.end());
    std::vector<int> result;
    result.reserve(candidates.size());
    for (const auto& candidate : candidates)
        result.push_back(candidate.second);
    return result;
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

    int cell = Index(p);
    if (cell >= 0 && cell < static_cast<int>(barrierCells.size()))
        for (int index : barrierCells[cell])
        {
            const auto& barrier = barrierCollisions[index];
            float dx = p.x - barrier.center.x, dy = p.y - barrier.center.y;
            float x = barrier.cosine * dx - barrier.sine * dy;
            float y = barrier.sine * dx + barrier.cosine * dy;
            float outsideX = std::max(0.f, std::fabs(x) - barrier.half.x);
            float outsideY = std::max(0.f, std::fabs(y) - barrier.half.y);
            // 발 위치만 통과시키지 않고 몸체 반경까지 회전된 방벽 외곽에서 띄움.
            constexpr float bodyRadius = .55f;
            if (outsideX * outsideX + outsideY * outsideY < bodyRadius * bodyRadius)
                return false;
        }
    return TerrainFooting(p);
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
    walkSurfaces.clear();
    surfaceCells.clear();
    channels.clear();
    outskirtsProps.clear();
    encounterBlocked.assign(Count, false);
    mutableBlocked.assign(Count, 0);
    mutableObstacles.clear();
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

    // 중심 교역 거점과 멀리 떨어진 고향·계곡, 곁가지 정착지로 비대칭 배치함.
    villages = {{"refugee_camp", "불씨 피난민 캠프", "부족의 불씨·재회·약초소·회복법", Camp(), false, 36},
        {"homeland_ruins",
            "고향 재건 마을",
            "폐허 조사·사냥 부적·고철 수급",
            SettlementCenters[1],
            false,
            37},
        {"road_market", "길목 교역마을 (임시)", "교역·무기 보강·특별 교환", SettlementCenters[2], false, 46},
        {"other_refugees",
            "갈림길 정착지 (임시)",
            "피난민 생활·늑대 토벌·방어구 보강",
            SettlementCenters[3],
            false,
            40},
        {"first_fire_village",
            "첫 불의 계곡 주민 마을",
            "기존 주민의 터전·포식자 토벌·수호 매듭",
            SettlementCenters[4],
            false,
            40}};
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

    // 고향과 갈림길 정착지 사이 황야의 고정 호수. 양쪽 마을에서 충분히 떨어뜨림.
    Point lakeCenter = {(SettlementCenters[1].x + SettlementCenters[3].x) * .5f,
        (SettlementCenters[1].y + SettlementCenters[3].y) * .5f};
    constexpr float lakeRadiusX = 27.f, lakeRadiusY = 42.f;
    for (int cell = 0; cell < Count; ++cell)
    {
        Point point = Center(cell);
        float x = (point.x - lakeCenter.x) / lakeRadiusX;
        float y = (point.y - lakeCenter.y) / lakeRadiusY;
        if (std::fabs(x) > 1.3f || std::fabs(y) > 1.3f)
            continue;
        float angle = std::atan2(y, x);
        float edge = 1.f + .10f * std::sin(angle * 3.f) + .06f * std::cos(angle * 5.f);
        float radius = std::hypot(x, y);
        if (radius > edge + .10f)
            continue;
        bool protectedPlot = false;
        for (const auto& village : villages)
            if (std::hypot(point.x - village.center.x, point.y - village.center.y) < village.radius + 12.f)
                protectedPlot = true;
        if (protectedPlot)
            continue;
        if (radius <= edge)
        {
            cells[cell] = Tile::Water;
            dirtSurface[cell] = false;
        }
        else if (cells[cell] != Tile::Water)
        {
            // 호안은 좁은 잔디 공간으로 남기고 인공적인 순환 도로는 만들지 않음.
            cells[cell] = Tile::Grass;
            dirtSurface[cell] = false;
        }
    }

    for (int y = Index(Camp()) / Width - 4; y <= Index(Camp()) / Width + 4; ++y)
    {
        for (int x = Index(Camp()) % Width - 4; x <= Index(Camp()) % Width + 4; ++x)
        {
            int dx = x - Index(Camp()) % Width, dy = y - Index(Camp()) / Width;
            if (dx * dx + dy * dy <= 16 && cells[y * Width + x] != Tile::Water)
                dirtSurface[y * Width + x] = true;
        }
    }

    const auto waterCount = std::count(cells.begin(), cells.end(), Tile::Water);
    BuildVillageLayouts();
    ConnectVillagePaths();
    BuildVillageDensity();
    const auto& buildingFootprint = structures;
    // 마을 간 도로를 만들지 않음. 고립된 마을이 있을 때만 흙길 없이 최소 보행 연결을 복구함.
    for (const auto& link : SettlementLinks)
    {
        int first = Index(villages[link[0]].center), last = Index(villages[link[1]].center);
        if (Distances(first)[last] >= 0)
            continue;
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
            // 길 표시는 남기지 않고 필요한 장애물 한 칸만 열어 이동 가능성만 유지함.
            if (!buildingFootprint[cell] && cells[cell] == Tile::Rock)
                cells[cell] = Tile::Grass;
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
    BuildVillageOutskirts();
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
        if (ContainsVillage(static_cast<int>(i), position))
            return static_cast<int>(i);
    return -1;
}

std::vector<int> LevelMap::AdjacentVillages(int village) const
{
    std::vector<int> adjacent;
    for (const auto& link : SettlementLinks)
    {
        if (link[0] == village)
            adjacent.push_back(link[1]);
        else if (link[1] == village)
            adjacent.push_back(link[0]);
    }
    return adjacent;
}

std::vector<Point> LevelMap::FindPath(Point from, Point target, bool preferRoad) const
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
                int stepCost = preferRoad && GroundAt(global(next)) != Tile::Dirt ? 3 : 1;
                if (!Open(global(next)) || cost[next] <= cost[cell] + stepCost)
                    continue;
                cost[next] = cost[cell] + stepCost;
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

bool LevelMap::PlacementReachable(Point from, Point target, std::vector<int>& reachable) const
{
    int first = Index(from), last = Index(target);
    if (!Open(first) || !Open(last))
        return false;
    if (reachable.empty())
    {
        // 가까운 첫 후보가 연결되어 있으면 기존 경로 탐색만으로 끝냄.
        if (!FindPath(from, target).empty())
            return true;
        // 고립된 후보가 나오면 같은 지형의 도달 영역을 한 번만 계산함.
        reachable = Distances(first);
    }
    return reachable[last] >= 0;
}

void LevelMap::ClearTrailScenery(const std::vector<Point>& trail)
{
    const auto& protectedCells = structures;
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
    if (!opened.empty())
    {
        auto reachable = Distances(Index(Camp()));
        for (int cell : opened)
        {
            if (reachable[cell] < 0)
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

void LevelMap::AddBarrierCollision(Point center, Point half, float angle)
{
    float cosine = std::cos(angle), sine = std::sin(angle);
    int id = static_cast<int>(barrierCollisions.size());
    barrierCollisions.push_back({center, half, cosine, sine});
    float width = std::fabs(cosine) * half.x + std::fabs(sine) * half.y + .55f;
    float depth = std::fabs(sine) * half.x + std::fabs(cosine) * half.y + .55f;
    int left = std::max(0, static_cast<int>(std::floor(center.x - width + Width * .5f)));
    int right = std::min(Width - 1, static_cast<int>(std::floor(center.x + width + Width * .5f)));
    int top = std::max(0, static_cast<int>(std::floor(center.y - depth + Height * .5f)));
    int bottom = std::min(Height - 1, static_cast<int>(std::floor(center.y + depth + Height * .5f)));
    for (int y = top; y <= bottom; ++y)
        for (int x = left; x <= right; ++x)
            barrierCells[y * Width + x].push_back(id);
}

int LevelMap::CreateMutableObstacle()
{
    mutableObstacles.emplace_back();
    return static_cast<int>(mutableObstacles.size()) - 1;
}

void LevelMap::SetMutableObstacle(int id, const std::vector<MutableBox>& boxes)
{
    if (id < 0 || id >= static_cast<int>(mutableObstacles.size()))
        return;
    std::vector<int> next;
    for (const auto& box : boxes)
    {
        float co = std::cos(box.angle), si = std::sin(box.angle);
        float extent = std::hypot(box.half.x, box.half.y) + 1;
        int first = Index({box.center.x - extent, box.center.y - extent});
        int last = Index({box.center.x + extent, box.center.y + extent});
        if (first < 0 || last < 0)
            continue;
        for (int y = first / Width; y <= last / Width; ++y)
            for (int x = first % Width; x <= last % Width; ++x)
            {
                int cell = y * Width + x;
                Point p = Center(cell);
                float dx = p.x - box.center.x, dy = p.y - box.center.y;
                // 셀과 회전 상자가 겹치는 범위까지 포함해 얇은 물체를 지나치지 않게 함.
                float margin = .5f * (std::fabs(co) + std::fabs(si));
                if (std::fabs(co * dx - si * dy) <= box.half.x + margin &&
                    std::fabs(si * dx + co * dy) <= box.half.y + margin)
                    next.push_back(cell);
            }
    }
    std::sort(next.begin(), next.end());
    next.erase(std::unique(next.begin(), next.end()), next.end());
    for (int cell : mutableObstacles[id])
        if (mutableBlocked[cell])
            --mutableBlocked[cell];
    for (int cell : next)
        ++mutableBlocked[cell];
    mutableObstacles[id] = std::move(next);
}
