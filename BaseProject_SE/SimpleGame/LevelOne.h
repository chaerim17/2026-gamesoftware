#pragma once
#include "LevelMap.h"
#include "PlayerProgress.h"
#include <array>
#include <random>
#include <string>
#include <vector>
#include <map>
#include <deque>

class LevelOne
{
  public:
    LevelOne();
    ~LevelOne();
    void Update(float dt);
    void Render(Renderer& renderer);
    void KeyDown(unsigned char key);
    void KeyUp(unsigned char key);
    void ClearInput();
    std::string MonitorJson() const;
    void AttackAt(Point canvas);
    bool WantsQuit() const;

  private:
    struct Npc
    {
        Point home = {}, position = {}, target = {};
        std::string name;
        const char* role;
        const char* personality;
        const char* goal;
        const char* line;
        std::string action = "대기";
        std::string reason;
        std::string memory;
        std::string memoryType;
        std::string knowledgeSource;
        int knownEvent = 0;
        std::deque<int> knownEvents;
        float knowledgeTime = 0;
        float knowledgeTravel = 0;
        int knowledgeVillage = -1;
        int rumorsDelivered = 0;
        float courierStay = 0;
        int health = 100, supplies = 5, coins = 20;
        float cooldown = 0, hunger = 0;
        int targetNpc = -2, targetEnemy = -1;
        std::map<int, int> relations;
        int service = 0, direction = 0;
        int village = -1;
        int travelVillage = -1, journeyStep = 0;
        float gait = 0, timer = 0;
        bool walking = false;
        std::vector<Point> route;
        size_t routeIndex = 0;
    };

    struct WorldEvent
    {
        int id, actor, target;
        float time;
        std::string type, text;
        Point position;
    };

    struct MoodEvent
    {
        float time;
        int village;
        std::string type;
    };

    std::deque<MoodEvent> moodEvents;
    std::vector<WorldEvent> worldEvents;
    int nextWorldEvent = 1;
    void NpcEvent(const char* type, int actor, int target, Point position, const std::string& text);
    void HurtNpc(int target, int actor, int damage);
    void SetNpcTarget(Npc& npc, Point target);
    struct Enemy;

    struct RumorDelivery
    {
        int eventId, carrier, receiver, sourceVillage, destinationVillage;
        float time, distance;
    };

    std::vector<RumorDelivery> rumorDeliveries;
    void ShareRumor(int carrier, int receiver);
    std::vector<Point> monsterSpawns;
    bool RespawnEnemy(Enemy& enemy);
    void PlaceNpcs();
    void UpdateNpcs(float dt);
    int NearestNpc() const;

    struct Enemy
    {
        Point home, position;
        int kind = 0;
        int health = 42;
        float cooldown = 0;
        float respawn = 0;
        float flash = 0;
        float gait = 0;
        int facing = 1;
        bool dead = false;
    };

    struct Loot
    {
        Point position;
        int kind = 0;
        int quantity = 1;
    };

    struct Popup
    {
        Point position;
        std::string text;
        Color color;
        float life = 1.3f;
    };

    enum class Panel
    {
        None,
        Help,
        Stats,
        Inventory,
        Pause,
        Complete,
        Journal,
        Story
    };

    enum class JourneyStage
    {
        Ruins,
        Witness,
        Crossing,
        Camp,
        Arrival,
        Reunited
    };

    JourneyStage journeyStage = JourneyStage::Ruins;
    std::array<Point, 6> storySites{};
    std::array<bool, 3> clues{};
    std::array<Point, 2> crossingSites{};
    std::vector<Point> journeyRoute;
    std::vector<std::string> journal;
    std::string storyTitle, storyText;
    int routeChoice = -1;
    bool choosingRoute = false;
    bool routeInvestigated = false;
    void BeginJourney();
    void ChooseJourneyRoute(int choice);
    bool InteractJourney();
    int NearbyStorySite() const;
    bool StorySiteActive(int site) const;
    Point JourneyTarget() const;
    std::string JourneyObjective() const;
    void OpenStory(const std::string& title, const std::string& text);
    void DrawJourney(Renderer& renderer);
    void NewMap();
    void StartAttack();
    void ResolveAttack();
    void UpdateEnemies(float dt);
    void Defeat(Enemy& enemy);
    void Interact();
    void Heal();
    void Save();
    void Respawn();
    void Notice(const std::string& text);
    void ShowPopup(Point position, const std::string& text, Color color);
    Point Project(Point world, float height = 0) const;
    Point World(Point canvas) const;
    bool Visible(Point world, float margin = 150) const;
    bool GoalReady() const;
    static float Distance(Point a, Point b);
    static Point Normalize(Point value);
    void DrawWorld(Renderer& renderer);
    void DrawHud(Renderer& renderer);
    void DrawMap(Renderer& renderer);
    void DrawPanels(Renderer& renderer);

    LevelMap map;
    PlayerProgress progress;
    Point player = {}, camera = {}, aim = {1, 1}, attackAim = {1, 1};
    std::vector<Enemy> enemies;
    std::vector<Npc> npcs;
    std::vector<Loot> loot;
    std::vector<Popup> popups;
    LevelMap::LocalDistanceField flow;
    std::array<bool, 256> keys{};
    std::mt19937 random;
    Panel panel = Panel::None;
    uint32_t seed = 0;
    int health = 100;
    int facing = 0;
    float clock = 0;
    float steps = 0;
    float attackAge = 1;
    float attackCooldown = 0;
    float immunity = 0;
    float pathTimer = 0;
    int flowTarget = -1;
    float noticeTimer = 0;
    std::string notice;
    bool moving = false;
    bool hitPending = false;
    bool showMap = true;
    bool effects = true;
    bool quit = false;
    bool saveFailed = false;
};
