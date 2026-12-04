#pragma once
#include "Renderer.h"
#include <array>
#include <vector>
#include <cstdint>

class LevelMap
{
  public:
    static constexpr int Width = 512;
    static constexpr int Height = 480;
    static constexpr int Count = Width * Height;
    // Fixed world layout v1. Keep stable until an intentional map redesign.
    static constexpr uint32_t LayoutSeed = 20261123u;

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
    };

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
    bool IsStructure(int cell) const;
    Point Workplace(int village, int service = -1) const;
    int RegionAt(Point position) const;
    void LoadFixedWorld();
    void ClearTrailScenery(const std::vector<Point>& trail);
    void PlaceLandmarkObstacle(Point position);
    bool Open(int index) const;
    bool CanOccupy(Point position) const;
    bool ClearLine(Point from, Point to) const;
    int Index(Point position) const;
    Point Center(int index) const;
    std::vector<int> Distances(int start) const;
    std::vector<Point> FindPath(Point from, Point target) const;
    LocalDistanceField LocalDistances(int start, int radius) const;
    Point NextStep(Point from, Point target, const LocalDistanceField& field) const;
    Tile At(int index) const;
    Tile GroundAt(int index) const;
    Point Camp() const;
    const std::vector<int>& OpenCells() const;
    bool IsConnected() const;

  private:
    void BuildVillageLayouts();
    void ConnectVillagePaths();
    std::vector<bool> structures;
    std::array<Tile, Count> cells{};
    std::vector<bool> dirtSurface;
    std::vector<int> openCells;
    std::vector<Village> villages;
    std::vector<Building> buildings;
    std::vector<Prop> props;
};
