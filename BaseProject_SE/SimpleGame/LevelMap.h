#pragma once
#include "Renderer.h"
#include "WorldSettings.h"
#include <array>
#include <vector>
#include <cstdint>
#include <unordered_map>

class LevelMap
{
  public:
    static constexpr int Width = WorldSettings::Width;
    static constexpr int Height = WorldSettings::Height;
    static constexpr int Count = Width * Height;
    // 내부 배율은 유지하고 넓어진 월드에 비대칭 거점을 고정 배치함. 지형 시드는 유지함.
    static constexpr uint32_t LayoutSeed = 20261123u;
    static constexpr std::array<Point, 5> SettlementCenters = {Point{-154.5f, 81.5f},
        Point{-253.5f, 257.5f},
        Point{13.5f, -24.5f},
        Point{211.5f, 178.5f},
        Point{178.5f, -222.5f}};
    static constexpr std::array<std::array<int, 2>, 5> SettlementLinks = {std::array<int, 2>{1, 0},
        std::array<int, 2>{0, 2},
        std::array<int, 2>{2, 3},
        std::array<int, 2>{2, 4},
        std::array<int, 2>{0, 3}};

    static constexpr std::array<float, 5> SettlementScale = {1.35f, 1.35f, 1.4f, 1.35f, 1.3f};

    struct GateSite
    {
        Point position;
        int village, facing;
    };

    const std::vector<GateSite>& Gates() const
    {
        return gates;
    }

    enum class Tile
    {
        Grass,
        Dirt,
        Water,
        Tree,
        Rock
    };

    struct Village
    {
        const char* id;
        const char* name;
        const char* purpose;
        Point center;
        bool ruined;
        int radius = 8;
    };

    struct Building
    {
        Point position;
        int village;
        bool ruined = false;
        ModelKind kind = ModelKind::Cabin;
        Point halfSize = {1, 1};
        float scale = .9f;
        int facing = 0;
        bool openFront = false;
    };

    struct Prop
    {
        Point position;
        ModelKind kind;
        float scale;
        int facing = 0;
        bool solid = false;
        bool layoutOnly = false;
        float elevation = 0;
    };

    struct DensityProp
    {
        Point position, halfSize;
        int asset, facing, village;
    };

    const std::vector<DensityProp>& DensityProps() const
    {
        return densityProps;
    }

    struct OutskirtsProp
    {
        Point position;
        int asset, facing, village;
        bool ground;
    };

    const std::vector<OutskirtsProp>& OutskirtsProps() const
    {
        return outskirtsProps;
    }

    float WalkHeightAt(Point point) const;
    float GroundHeightAt(Point point) const;
    bool TerrainFooting(Point point) const;

    struct LifeSpot
    {
        Point position;
        int village, service;
        const char* activity;
    };

    const std::vector<LifeSpot>& LifeSpots() const
    {
        return lifeSpots;
    }

    struct LocalDistanceField
    {
        int left = 0, top = 0, width = 0, height = 0;
        std::vector<int> distances;
        int At(int worldIndex) const;
    };

    const std::vector<Prop>& Props() const;
    const std::vector<Village>& Villages() const;
    const std::vector<Building>& Buildings() const;
    int VillageAt(Point position) const;
    bool ContainsVillage(int village, Point position) const;
    std::vector<int> AdjacentVillages(int village) const;
    bool IsStructure(int cell) const;
    Point Workplace(int village, int service = -1) const;
    int HometownRepairSteps() const;
    Point HometownRepairSite() const;
    bool RepairHometownHouse();
    int RegionAt(Point position) const;
    void LoadFixedWorld();
    void ClearTrailScenery(const std::vector<Point>& trail);
    void PlaceLandmarkObstacle(Point position);
    void PlaceStaticObstacle(Point center, Point half, float angle);

    struct MutableBox
    {
        Point center, half;
        float angle = 0;
    };

    int CreateMutableObstacle();
    void SetMutableObstacle(int id, const std::vector<MutableBox>& boxes);
    bool Open(int index) const;
    bool CanOccupy(Point position) const;
    bool ClearLine(Point from, Point to) const;
    int Index(Point position) const;
    Point Center(int index) const;
    std::vector<int> Distances(int start) const;
    std::vector<Point> FindPath(Point from, Point target, bool preferRoad = false) const;
    // 한 배치 후보 탐색에서만 재사용함. 출발점이나 맵 충돌이 바뀌면 reachable을 비워야 함.
    bool PlacementReachable(Point from, Point target, std::vector<int>& reachable) const;
    LocalDistanceField LocalDistances(int start, int radius) const;
    Point NextStep(Point from, Point target, const LocalDistanceField& field) const;
    Tile At(int index) const;
    Tile GroundAt(int index) const;
    Point Camp() const;
    const std::vector<int>& OpenCells() const;
    // 기존 후보 집합에서 반경 안의 셀만 거리순으로 반환함. 같은 거리면 기존 셀 순서를 유지함.
    std::vector<int> NearbyOpenCells(Point desired, float radius) const;
    bool IsConnected() const;

  private:
    struct BarrierCollision
    {
        Point center, half;
        float cosine, sine;
    };

    void AddBarrierCollision(Point center, Point half, float angle);
    std::vector<BarrierCollision> barrierCollisions;
    std::vector<std::vector<int>> barrierCells;
    void BuildVillageLayouts();
    void ConnectVillagePaths();
    void BuildVillageDensity();
    void BuildVillageOutskirts();

    struct SurfaceTriangle
    {
        Point a, b, c;
        float za, zb, zc;
        bool stepping = false;
    };

    struct Channel
    {
        Point center;
        float halfX, halfY;
    };

    std::vector<OutskirtsProp> outskirtsProps;
    std::vector<SurfaceTriangle> walkSurfaces;
    std::unordered_map<int, std::vector<int>> surfaceCells;
    std::vector<Channel> channels;
    float SurfaceHeightAt(Point point, bool& found) const;
    std::vector<DensityProp> densityProps;
    std::vector<bool> structures;
    std::vector<bool> encounterBlocked;
    std::vector<unsigned short> mutableBlocked;
    std::vector<std::vector<int>> mutableObstacles;
    std::array<Tile, Count> cells{};
    std::vector<bool> dirtSurface;
    std::vector<int> openCells;
    std::vector<Village> villages;
    std::vector<Building> buildings;
    std::vector<Prop> props;
    std::vector<GateSite> gates;
    std::vector<LifeSpot> lifeSpots;
};
