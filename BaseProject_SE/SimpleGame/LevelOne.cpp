#include "stdafx.h"
#include "LevelOne.h"
#include "StoryTrailSettings.h"
#include <algorithm>
#include <cmath>
#include <cctype>
#include <utility>
#include <cstring>
#include <type_traits>

namespace
{
    class JourneyArchive
    {
      public:
        enum class Mode
        {
            Write,
            Validate,
            Read
        };

        JourneyArchive(std::vector<unsigned char>& data, Mode mode) : data(data), mode(mode)
        {
        }

        template <class... T> void operator()(T&... values)
        {
            (Value(values), ...);
        }

        bool Complete() const
        {
            return valid && (mode == Mode::Write || offset == data.size());
        }

        bool Applying() const
        {
            return mode == Mode::Read;
        }

        bool Count(uint32_t& count, uint32_t limit)
        {
            Number(count);
            if (count > limit)
                valid = false;
            return valid;
        }

      private:
        template <class T> void Value(T& value)
        {
            static_assert(std::is_arithmetic_v<T> || std::is_enum_v<T>);
            using Scalar = std::conditional_t<std::is_floating_point_v<T>, float, uint32_t>;
            Scalar encoded{};
            if (mode == Mode::Write)
            {
                if constexpr (std::is_same_v<T, int>)
                    std::memcpy(&encoded, &value, sizeof(encoded));
                else
                    encoded = static_cast<Scalar>(value);
                auto bytes = reinterpret_cast<const unsigned char*>(&encoded);
                data.insert(data.end(), bytes, bytes + sizeof(encoded));
                return;
            }
            if (!Take(&encoded, sizeof(encoded)))
                return;
            if constexpr (std::is_same_v<T, bool>)
            {
                if (encoded > 1)
                    valid = false;
            }
            if constexpr (std::is_floating_point_v<T>)
            {
                if (!std::isfinite(encoded))
                    valid = false;
            }
            if (mode == Mode::Read && valid)
            {
                if constexpr (std::is_same_v<T, int>)
                    std::memcpy(&value, &encoded, sizeof(encoded));
                else
                    value = static_cast<T>(encoded);
            }
        }

        template <class T, size_t N> void Value(std::array<T, N>& values)
        {
            for (auto& value : values)
                Value(value);
        }

        void Value(Point& point)
        {
            (*this)(point.x, point.y);
        }

        void Value(std::string& value)
        {
            uint32_t length = mode == Mode::Write ? static_cast<uint32_t>(value.size()) : 0;
            Number(length);
            if (mode == Mode::Write)
                data.insert(data.end(), value.begin(), value.end());
            else if (valid && length <= 65536 && length <= data.size() - offset)
            {
                if (mode == Mode::Read)
                    value.assign(data.begin() + offset, data.begin() + offset + length);
                offset += length;
            }
            else
                valid = false;
        }

        void Value(std::vector<std::string>& values)
        {
            uint32_t count =
                mode == Mode::Write ? static_cast<uint32_t>(std::min<size_t>(values.size(), 1024)) : 0;
            Number(count);
            if (!valid || count > 1024)
            {
                valid = false;
                return;
            }
            if (mode == Mode::Write)
            {
                for (size_t i = values.size() - count; i < values.size(); ++i)
                    Value(values[i]);
                return;
            }
            if (mode == Mode::Read)
                values.resize(count);
            std::string ignored;
            for (uint32_t i = 0; i < count && valid; ++i)
                Value(mode == Mode::Read ? values[i] : ignored);
        }

        void Number(uint32_t& value)
        {
            if (mode == Mode::Write)
                Value(value);
            else
                Take(&value, sizeof(value));
        }

        bool Take(void* value, size_t size)
        {
            if (!valid || size > data.size() - offset)
            {
                valid = false;
                return false;
            }
            std::memcpy(value, data.data() + offset, size);
            offset += size;
            return true;
        }

        std::vector<unsigned char>& data;
        Mode mode;
        size_t offset = 0;
        bool valid = true;
    };

    // Wolves acquire targets within 10 units; leave room for short obstacle detours.
    constexpr int EnemyPathRadius = 24;

    // Stage completion, not a time estimate. Each report begins the next unit of work.
    enum class LoadingStep
    {
        Profile,
        Terrain,
        OutdoorActors,
        Journey,
        Caravan,
        WarriorCamp,
        VillageActivities,
        Landmarks,
        VillageRelations,
        DailyRoutines,
        LakeEncounter,
        LakeScenery,
        CommunityScene,
        SettlementSurvey,
        DeparturePreparation,
        SettlementCouncil,
        ConvoyJourney,
        SettlementFinale,
        SettledLife,
        NorthwestRegion,
        NorthwestOutpost,
        BanditCamp,
        Fortress,
        BanditRoutes,
        BanditLeader,
        Wildlife,
        RestoreJourney,
        Count
    };

    float LoadingFraction(LoadingStep step)
    {
        return static_cast<float>(step) / static_cast<int>(LoadingStep::Count);
    }

    constexpr float GroundScreenX = 28.f, GroundScreenY = 15.f;
    constexpr float PlayerScreenSpeed = 140.f;
    // One full left/right walking cycle, in projected ground pixels.
    constexpr float PlayerWalkStridePixels = 128.f;

    float GroundScreenDistance(Point delta)
    {
        float x = (delta.x - delta.y) * GroundScreenX;
        float y = (delta.x + delta.y) * GroundScreenY;
        return std::sqrt(x * x + y * y);
    }

}

LevelOne::LevelOne(const std::function<void(const char*, float)>& loading)
{
    if (loading)
        loading("성장과 장비 준비", LoadingFraction(LoadingStep::Profile));
    progress.Load();
    RestartWorld(loading);
    if (loading)
        loading("여정 기록 정리", LoadingFraction(LoadingStep::RestoreJourney));
    RestoreJourney();
    Notice(progress.hasWorldSnapshot ? "저장한 장비와 여정 진행을 불러왔습니다. J에서 목표를 확인하세요."
                                     : "J로 여정 기록을 열 수 있습니다. 금빛 표식에 다가가 E로 조사하세요.");
}

LevelOne::~LevelOne()
{
    if (!fullRestartRequested)
        Save();
}

bool LevelOne::WantsQuit() const
{
    return quit;
}

void LevelOne::Save()
{
    if (fullRestartRequested)
        return;
    progress.savedJourneyStage = static_cast<int>(journeyStage);
    progress.savedRouteChoice = routeChoice;
    progress.savedClueMask = 0;
    for (int i = 0; i < 3; ++i)
    {
        progress.savedClueMask |= clues[i] ? 1 << i : 0;
    }
    progress.savedRouteInvestigated = routeInvestigated;
    Point checkpoint = health > 0 ? (bearCave.inside ? bearCave.returnPoint : player) : RespawnPoint();
    progress.savedX = checkpoint.x;
    progress.savedY = checkpoint.y;
    progress.savedHealth = health > 0 ? health : progress.MaxHealth();
    progress.hasWorldSnapshot = true;
    SnapshotNpcStory();
    SnapshotCommunity();
    SnapshotHometown();
    CaptureWorldState();
    saveFailed = !progress.Save();
    if (!saveFailed)
    {
        explorationDirty = false;
        explorationSaveTimer = 0;
        storySaveTimer = 0;
    }
}

void LevelOne::Notice(const std::string& text)
{
    notice = text;
    noticeTimer = 5;
}

void LevelOne::ShowPopup(Point p, const std::string& text, Color color)
{
    if (popups.size() >= 24)
    {
        popups.erase(popups.begin());
    }

    popups.push_back({p, text, color, 1.3f});
}

float LevelOne::Distance(Point a, Point b)
{
    float x = a.x - b.x;
    float y = a.y - b.y;
    return std::sqrt(x * x + y * y);
}

Point LevelOne::Normalize(Point value)
{
    float length = Distance(value, {0, 0});
    return length > .001f ? Point{value.x / length, value.y / length} : Point{.7071f, .7071f};
}

Point LevelOne::Project(Point p, float height) const
{
    float x = p.x - camera.x;
    float y = p.y - camera.y;
    return {640 + (x - y) * GroundScreenX,
        420 + (x + y) * GroundScreenY - height - (bearCave.inside ? 0.f : map.WalkHeightAt(p) * 40.f)};
}

Point LevelOne::World(Point p) const
{
    float x = (p.x - 640) / GroundScreenX;
    float y = (p.y - 420) / GroundScreenY;
    Point result = {camera.x + (x + y) * .5f, camera.y + (y - x) * .5f};
    if (!bearCave.inside)
        for (int step = 0; step < 4; ++step)
        {
            float raised = (p.y - 420 + map.WalkHeightAt(result) * 40.f) / GroundScreenY;
            result = {camera.x + (x + raised) * .5f, camera.y + (raised - x) * .5f};
        }
    return result;
}

bool LevelOne::Visible(Point p, float margin) const
{
    Point screen = Project(p);
    return screen.x > -margin && screen.x < 1280 + margin && screen.y > -margin && screen.y < 800 + margin;
}

void LevelOne::RestartWorld(const std::function<void(const char*, float)>& loading)
{
    uiRecords.clear();
    uiSpeech.clear();
    residentTalks = {};
    residentTalkTurn = 0;
    residentTalkLastSpoken.clear();
    villageGuardAlerts = {};
    uiHits.clear();
    uiSignature.clear();
    uiQuestList = {};
    uiRecordList = {};
    uiItemList = {};
    uiChoiceList = {};
    uiTrackedQuest = -1;
    uiPage = 0;
    uiPages = 1;
    uiDetailLine = 0;
    uiRecordReturn = Panel::None;
    uiLastPanel = Panel::None;
    uiSpokenStory = false;
    auto report = [&](LoadingStep step, const char* stage)
    {
        if (loading)
            loading(stage, LoadingFraction(step));
    };
    report(LoadingStep::Terrain, "지형과 마을 생성");
    wildlife.clear();
    wildlifeProps.clear();
    bearCave = BearCave{};
    bearCaves.clear();
    activeBearCave = -1;
    northwestRegion = NorthwestRegion{};
    banditCamp = BanditCamp{};
    fortress = FortressState{};
    banditLeader = BanditLeader{};
    fortressRewards = FortressRewards{};
    random.seed(LevelMap::LayoutSeed);
    checkpoint = Checkpoint{};
    communityScene = CommunityScene{};
    settlementSurvey = SettlementInvestigation{};
    departurePreparation = DeparturePreparation{};
    settlementCouncil = SettlementCouncil{};
    convoyJourney = ConvoyJourney{};
    settlementFinale = SettlementFinale{};
    settledLife = SettledLife{};
    lakeScenery.clear();
    map.LoadFixedWorld();
    warriorCamp = WarriorCamp{};
    landmarks = {};
    lookoutElevation = 0;
    lookoutDirection = 0;
    clock = walkPhase = 0;
    aim = attackAim = {1, 1};
    facing = 0;
    walkDiagonal = -1;
    player = map.Villages()[1].center;
    player.y += 2;
    camera = player;
    health = progress.MaxHealth();
    attackAge = progress.AttackDuration();
    attackCooldown = immunity = pathTimer = 0;
    hitPending = false;
    enemies.clear();
    loot.clear();
    popups.clear();
    panel = Panel::None;
    ClearInput();
    flowTarget = map.Index(player);
    flow = map.LocalDistances(flowTarget, EnemyPathRadius);

    report(LoadingStep::OutdoorActors, "야외 적과 주민 배치");
    monsterSpawns.clear();
    constexpr int spawnColumns = 10, spawnRows = 10;
    std::array<std::vector<Point>, spawnColumns * spawnRows> outdoorSpawns;
    for (int sample = 0; sample < 2400; ++sample)
    {
        int cell = static_cast<int>(random() % LevelMap::Count);
        Point point = map.Center(cell);
        if (map.VillageAt(point) >= 0 || !map.CanOccupy(point) ||
            map.GroundAt(cell) != LevelMap::Tile::Grass)
            continue;
        bool clear = std::none_of(map.Villages().begin(), map.Villages().end(), [&](const auto& village)
        {
            return Distance(point, village.center) <= village.radius + 6;
        });
        if (!clear)
            continue;
        int column = (cell % LevelMap::Width) * spawnColumns / LevelMap::Width;
        int row = (cell / LevelMap::Width) * spawnRows / LevelMap::Height;
        outdoorSpawns[row * spawnColumns + column].push_back(point);
    }
    std::shuffle(outdoorSpawns.begin(), outdoorSpawns.end(), random);
    // 첫 순회에서는 구역마다 한 곳씩 뽑음.
    for (size_t pass = 0; ; ++pass)
    {
        bool added = false;
        for (const auto& region : outdoorSpawns)
            if (pass < region.size())
            {
                monsterSpawns.push_back(region[pass]);
                added = true;
            }
        if (!added)
            break;
    }
    for (Point position : monsterSpawns)
    {
        bool occupied = false;
        for (const auto& enemy : enemies)
            if (Distance(position, enemy.position) < 15.f)
                occupied = true;
        if (occupied)
            continue;
        Enemy enemy;
        enemy.home = enemy.position = position;
        enemy.kind = enemies.size() % 3 == 0 ? 1 : 0;
        enemy.health = enemy.kind ? 56 : 42;
        enemies.push_back(enemy);
        if (enemies.size() == 100)
            break;
    }
    rumorDeliveries.clear();
    moodEvents.clear();
    worldEvents.clear();
    nextWorldEvent = 1;
    PlaceNpcs();

    loot.push_back({{map.Camp().x + 2, map.Camp().y}, 0, 2});
    loot.push_back({{map.Camp().x - 2, map.Camp().y}, 1, 1});
    report(LoadingStep::Journey, "초반 여정과 경로 준비");
    BeginJourney();
    report(LoadingStep::Caravan, "상인 조난 사건 배치");
    BeginCaravan();
    report(LoadingStep::WarriorCamp, "전사 야영지 배치");
    BeginWarriorCamp();
    report(LoadingStep::VillageActivities, "마을 활동과 사냥터 배치");
    BeginVillageActivities();
    report(LoadingStep::Landmarks, "탐험 랜드마크 배치");
    BeginExploration();
    report(LoadingStep::VillageRelations, "잔병 길목과 마을 관계 준비");
    BeginCheckpoint();
    BeginNpcStory();
    BeginCommunity();
    npcAftermath = NpcAftermath{};
    npcRelationshipPanel = false;
    BeginHometown();
    report(LoadingStep::DailyRoutines, "주민 생활 동선 준비");
    InitializeNpcDaily();
    BeginCampStory();
    BeginCampGarden();
    BeginMarketStory();
    BeginSettlementStory();
    BeginValleyStory();
    BeginVillageLinks();
    report(LoadingStep::LakeEncounter, "호숫가 사건 배치");
    BeginLakeEncounter();
    report(LoadingStep::LakeScenery, "호숫가 소품 배치");
    BeginLakeScenery();
    report(LoadingStep::CommunityScene, "피난민 본대 배치");
    BeginCommunityScene();
    report(LoadingStep::SettlementSurvey, "정착 후보 조사 장소 배치");
    BeginSettlementSurvey();
    report(LoadingStep::DeparturePreparation, "출발 준비 장소 배치");
    BeginDeparturePreparation();
    report(LoadingStep::SettlementCouncil, "행선지 협의 장소 배치");
    BeginSettlementCouncil();
    report(LoadingStep::ConvoyJourney, "행렬 도착 장소 배치");
    BeginConvoyJourney();
    report(LoadingStep::SettlementFinale, "새 불과 정착 장소 배치");
    BeginSettlementFinale();
    report(LoadingStep::SettledLife, "정착 후 생활 장소 배치");
    BeginSettledLife();
    report(LoadingStep::NorthwestRegion, "북서쪽 초소·야영지·산성 공간 확보");
    BeginNorthwestRegion();
    report(LoadingStep::NorthwestOutpost, "북서쪽 버려진 초소와 진입 흔적 배치");
    BeginNorthwestOutpost();
    report(LoadingStep::BanditCamp, "북서쪽 산적 야영지와 경비 배치");
    BeginBanditCamp();
    report(LoadingStep::Fortress, "북서쪽 폐허 산성과 성문 통행 연결");
    BeginFortress();
    report(LoadingStep::BanditRoutes, "북서쪽 순찰과 숲 가장자리 우회길 연결");
    BeginBanditRoutes();
    LinkFortressRoutes();
    report(LoadingStep::BanditLeader, "산성 대장 전투 준비");
    BeginBanditLeader();
    report(LoadingStep::Wildlife, "야생 동물과 곰의 굴 배치");
    roadsideParcel = {};
    BeginRoadsideParcel();
    BeginWildlife();
    BeginVillageWork();
    BeginNorthwestTrade();
    BeginVillageBoards();
    BeginJourneyStops();
    BuildJourneyTrails();
    questApproachPath.clear();
    questApproachId = -1;
    questApproachRefresh = 0;
    dodgeTime = dodgeCooldown = 0;
}

void LevelOne::ClearInput()
{
    keys.fill(false);
    attackInputBuffer = 0;
    moving = false;
}

void LevelOne::KeyUp(unsigned char key)
{
    keys[static_cast<unsigned char>(std::tolower(key))] = false;
}

void LevelOne::KeyDown(unsigned char raw)
{
    unsigned char key = static_cast<unsigned char>(std::tolower(raw));

    if (keys[key])
    {
        return;
    }

    keys[key] = true;

    if (HandleUiKey(key))
        return;

    if (bearCave.inside && key == 'm')
    {
        Notice("동굴 안에서는 입구로 돌아가 E로 나갈 수 있습니다.");
        return;
    }

    if (panel == Panel::WorldMap)
    {
        if (key == 'm' || key == 27)
        {
            panel = mapReturnPanel;
            ClearInput();
        }
        return;
    }
    if (key == 'm')
    {
        mapReturnPanel = panel;
        panel = Panel::WorldMap;
        ClearInput();
        return;
    }

    if (panel == Panel::Checkpoint)
    {
        if (key >= '1' && key <= '4')
        {
            CheckpointAction(key - '0');
        }
        else if (key == 27 || key == 'e')
        {
            panel = Panel::None;
            ClearInput();
        }
        return;
    }

    if (panel == Panel::LakeSurvivor)
    {
        if (key == '1')
            LakeSurvivorAction(1);
        else if (key == 27 || key == 'e')
        {
            panel = Panel::None;
            ClearInput();
        }
        return;
    }
    if (panel == Panel::VillageLinks)
    {
        if (key >= '1' && key <= '3')
            VillageLinkAction(key - '0');
        else if (key == 27 || key == 'e')
        {
            panel = Panel::None;
            ClearInput();
        }
        return;
    }
    if (panel == Panel::ValleyStory)
    {
        if (key >= '1' && key <= '6')
            ValleyStoryAction(key - '0');
        else if (key == 27 || key == 'e')
        {
            panel = Panel::None;
            ClearInput();
        }
        return;
    }
    if (panel == Panel::SettlementStory)
    {
        if (key == '7')
            AcceptVillageWork(2);
        else if (key >= '1' && key <= '6')
            SettlementStoryAction(key - '0');
        else if (key == 27 || key == 'e')
        {
            panel = Panel::None;
            ClearInput();
        }
        return;
    }
    if (panel == Panel::MarketStory)
    {
        if (key == '7')
            AcceptVillageWork(1);
        else if (key >= '1' && key <= '6')
            MarketStoryAction(key - '0');
        else if (key == 27 || key == 'e')
        {
            panel = Panel::None;
            ClearInput();
        }
        return;
    }
    if (panel == Panel::CampStory)
    {
        if (key == '7')
            CampMealAction();
        else if (key >= '1' && key <= '6')
            CampStoryAction(key - '0');
        else if (key == 27 || key == 'e')
        {
            panel = Panel::None;
            ClearInput();
        }
        return;
    }
    if (panel == Panel::Hometown)
    {
        if (key == '7')
            AcceptVillageWork(0);
        else if (key >= '1' && key <= '6')
        {
            HometownAction(key - '0');
        }
        else if (key == 27 || key == 'e')
        {
            panel = Panel::None;
            ClearInput();
        }
        return;
    }

    if (panel == Panel::NpcPlan)
    {
        if (key >= '1' && key <= '4')
        {
            NpcStoryAction(key - '0');
        }
        else if (key == 27 || key == 'e')
        {
            panel = Panel::None;
            ClearInput();
        }
        return;
    }

    if (panel == Panel::VillageBoard)
    {
        if (key == 27)
        {
            panel = Panel::None;
            ClearInput();
        }
        else if (key >= '1' && key <= '3')
            VillageBoardAction(key - '0');
        return;
    }

    if (panel == Panel::Village)
    {
        if (key >= '1' && key <= '4')
        {
            VillageAction(key - '0');
        }
        else if (key == 27 || key == 'e')
        {
            panel = Panel::None;
            ClearInput();
        }
        return;
    }

    if (panel == Panel::Story)
    {
        if (settledLife.menu > 0 && (key == '1' || key == '2'))
        {
            ChooseSettledEpilogue(key - '0');
        }
        else if (settlementFinale.menu > 0 && key >= '1' && key <= '4')
        {
            ChooseSettlementFinale(key - '0');
        }
        else if (convoyJourney.menu > 0 && key >= '1' && key <= '4')
        {
            ChooseConvoyJourney(key - '0');
        }
        else if (settlementCouncil.menu > 0 && key >= '1' && key <= '5')
        {
            ChooseSettlementCouncil(key - '0');
        }
        else if (departurePreparation.choosing >= 0 && (key == '1' || key == '2'))
        {
            ChooseDeparturePreparation(key - '0');
        }
        else if (choosingCouncil && (key == '1' || key == '2'))
        {
            ChooseCommunitySurvey(key - '0');
        }
        else if (choosingRoute && (key == '1' || key == '2'))
        {
            ChooseJourneyRoute(key - '1');
        }
        else if (key == 27 || key == 'e')
        {
            settledLife.menu = 0;
            settlementFinale.menu = 0;
            convoyJourney.menu = 0;
            settlementCouncil.menu = 0;
            departurePreparation.choosing = -1;
            choosingRoute = false;
            choosingCouncil = false;
            npcRelationshipPanel = false;
            panel = Panel::None;
            ClearInput();
        }
        return;
    }

    if (key == 27)
    {
        confirmFullRestart = false;
        panel = panel == Panel::None ? Panel::Pause : Panel::None;
        ClearInput();
        Save();
        return;
    }

    if (key == 'p')
    {
        effects = !effects;
        return;
    }

    if (key == '\t')
    {
        showMap = !showMap;
        return;
    }

    if (panel == Panel::Pause || panel == Panel::Complete)
    {
        if (key == 'q')
        {
            Save();
            quit = true;
        }
        else if (key == 'n' && health > 0)
        {
            if (!confirmFullRestart)
            {
                confirmFullRestart = true;
                return;
            }
            if (PlayerProgress::ResetSave())
                fullRestartRequested = true;
            else
            {
                confirmFullRestart = false;
                panel = Panel::None;
                Notice("진행 초기화에 실패했습니다. 기존 기록을 유지합니다.");
            }
        }

        return;
    }

    if (health <= 0)
    {
        if (key == 'r')
        {
            Respawn();
        }

        return;
    }

    if (key == 'c' || key == 'i' || key == 'h' || key == 'j')
    {
        Panel target = key == 'j'   ? Panel::Journal
                       : key == 'c' ? Panel::Stats
                       : key == 'i' ? Panel::Inventory
                                    : Panel::Help;
        panel = panel == target ? Panel::None : target;
        ClearInput();
        return;
    }

    if (panel == Panel::Stats && key >= '1' && key <= '3')
    {
        int maximum = progress.MaxHealth();

        if (progress.SpendPoint(key - '1'))
        {
            health += progress.MaxHealth() - maximum;
            Save();
            Notice("능력치가 상승했습니다.");
        }

        return;
    }

    if ((panel == Panel::None || panel == Panel::Inventory) && (key == '1' || key == '2'))
    {
        EquipWeapon(key - '1');
        return;
    }

    if (panel == Panel::Inventory && key == 'f')
    {
        Heal();
        return;
    }

    if (panel != Panel::None)
    {
        return;
    }

    if (key == ' ')
    {
        StartAttack();
    }
    else if (key == 'e')
    {
        Interact();
    }
    else if (key == 'f')
    {
        Heal();
    }
    else if (key == 'v')
    {
        StartDodge();
    }
}

void LevelOne::AttackAt(Point canvas)
{
    if (panel != Panel::None || health <= 0 || canvas.y < 180 || canvas.y > 742 ||
        (showMap && canvas.x >= 1040 && canvas.y <= 238))
    {
        return;
    }

    Point target = World(canvas);
    aim = Normalize({target.x - player.x, target.y - player.y});
    float dx = aim.x - aim.y;
    float dy = aim.x + aim.y;
    facing = std::fabs(dx) > std::fabs(dy) ? (dx < 0 ? 1 : 2) : (dy < 0 ? 3 : 0);
    StartAttack();
}

void LevelOne::StartAttack()
{
    if (health <= 0 || panel != Panel::None || dodgeTime > 0 || lookoutElevation > 0 || lookoutDirection != 0)
    {
        return;
    }

    // Accept a press just before recovery ends, including a short tap or click.
    if (attackCooldown > 0)
    {
        if (attackCooldown <= .12f)
            attackInputBuffer = .12f;
        return;
    }

    attackInputBuffer = 0;
    attackAim = Normalize(aim);
    attackFacing = facing;
    attackAge = 0;
    attackCooldown = progress.AttackDuration();
    hitPending = true;
}

// 근처 드롭은 합치고, 미회수 항목이 많으면 같은 종류의 기존 묶음을 늘림.
void LevelOne::DropHuntingLoot(Point position, int kind, int quantity, int wildlifeIndex)
{
    if (kind == 1 && quantity > 0 && progress.ownsSkinningKit)
        quantity += RewardSettings::SkinningKitBonus;
    if (quantity <= 0)
        return;
    auto nearest = loot.end();
    float best = 1000000000.f;
    for (auto it = loot.begin(); it != loot.end(); ++it)
    {
        if (it->kind != kind || it->wildlifeIndex != wildlifeIndex)
            continue;
        float distance = Distance(position, it->position);
        if (distance < best)
        {
            best = distance;
            nearest = it;
        }
    }
    if (nearest != loot.end() && (best < 3.f || loot.size() >= 100))
        nearest->quantity = std::min(999999, nearest->quantity + quantity);
    else
        loot.push_back({position, kind, quantity, wildlifeIndex});
}

void LevelOne::Defeat(Enemy& enemy)
{
    if (enemy.settlementWolf)
        settlementStory.helped = true;

    if (enemy.dead)
    {
        return;
    }

    enemy.dead = true;
    if (enemy.towerGuard >= 0)
    {
        progress.towerGuardMask |= 1u << enemy.towerGuard;
    }
    enemy.respawn = 2;
    int amount = enemy.villageThreat == 4 ? 150 : enemy.kind ? 55 : 35;
    int previousMaximum = progress.MaxHealth();
    int gainedLevels = progress.AddExperience(amount);
    health += progress.MaxHealth() - previousMaximum;
    progress.kills = std::min(999999, progress.kills + 1);

    int species = std::max(0, std::min(enemy.kind, 1));
    DropHuntingLoot(enemy.position, 1, RewardSettings::LegacyHides[species]);
    if (random() % 3 == 0)
        DropHuntingLoot(enemy.position, 0, RewardSettings::LegacyHerbs);
    ShowPopup(enemy.position, "+" + std::to_string(amount) + " 경험치", {.95f, .75f, .32f});

    if (gainedLevels > 0)
    {
        Notice("레벨 " + std::to_string(progress.Level()) +
               " 달성! 기본 능력치 상승, C에서 성장 포인트를 배분하세요.");
    }

    Save();
}

void LevelOne::ResolveAttack()
{
    hitPending = false;
    HurtWildlife();
    if (bearCave.inside)
        return;
    HurtBandits();
    HurtBanditLeader();
    HurtCampGuard();
    HurtCheckpoint();
    HurtCommunityScene();
    HurtSurveyGuides();
    HurtLakeSurvivor();
    HurtRoadsideOwner();

    for (Enemy& enemy : enemies)
    {
        if (enemy.dead || !WeaponHits(enemy.position) || !CombatClearLine(player, enemy.position))
        {
            continue;
        }

        int damage = std::max(1, progress.Attack() + progress.WildlifeBonus() - (enemy.kind ? 2 : 1));
        if (enemy.caravanWolf)
        {
            caravan.helped = true;
            if (enemy.attack == WolfAttack::Recovery)
            {
                damage += damage / 2;
            }
        }
        enemy.health -= damage;
        enemy.flash = .18f;
        ShowPopup(enemy.position, std::to_string(damage), {1, .88f, .66f});

        if (enemy.health <= 0)
        {
            Defeat(enemy);
        }
    }
    for (size_t i = 0; i < npcs.size(); ++i)
    {
        const auto& npc = npcs[i];
        if (npc.health <= 0 || !WeaponHitsPerson(npc.position))
            continue;
        HurtNpc(static_cast<int>(i), -1, progress.Attack());
    }
}

void LevelOne::UpdateEnemies(float dt)
{
    bool campSafe = Distance(player, map.Camp()) < 4;

    for (Enemy& enemy : enemies)
    {
        enemy.flash = std::max(0.f, enemy.flash - dt);
        enemy.cooldown = std::max(0.f, enemy.cooldown - dt);

        if (enemy.dead)
        {
            if (enemy.caravanWolf || enemy.lakeWolf || enemy.settlementWolf || enemy.villageThreat >= 0 ||
                enemy.towerGuard >= 0)
            {
                continue;
            }
            enemy.respawn -= dt;

            if (enemy.respawn <= 0)
            {
                if (!RespawnEnemy(enemy))
                    enemy.respawn = .5f;
            }

            continue;
        }

        if (PlayerOnLookout())
        {
            continue;
        }
        if (enemy.caravanWolf || enemy.lakeWolf || enemy.settlementWolf || enemy.villageThreat == 3 ||
            enemy.villageThreat == 4 || enemy.towerGuard >= 0)
        {
            UpdateCaravanWolf(enemy, dt);
            if (health <= 0)
            {
                return;
            }
            continue;
        }

        float distance = Distance(player, enemy.position);

        if (campSafe || distance > (enemy.kind ? 10.f : 8.f))
        {
            continue;
        }

        if (distance <= 1.3f && map.ClearLine(enemy.position, player))
        {
            if (enemy.cooldown == 0)
            {
                enemy.cooldown = enemy.kind ? 1.f : 1.2f;

                if (immunity == 0)
                {
                    int damage = std::max(1, (enemy.kind ? 15 : 11) - progress.Defense());
                    health = std::max(0, health - damage);
                    immunity = .5f;
                    ShowPopup(player, "-" + std::to_string(damage), {1, .35f, .25f});

                    if (health == 0)
                    {
                        hitPending = false;
                        ClearInput();
                        Save();
                        return;
                    }
                }
            }
        }
        else
        {
            Point target = map.NextStep(enemy.position, player, flow);
            Point difference = {target.x - enemy.position.x, target.y - enemy.position.y};
            float remaining = Distance(target, enemy.position);
            Point direction = Normalize(difference);
            float amount = std::min(remaining, (enemy.kind ? 2.1f : 1.65f) * dt);
            Point old = enemy.position;
            Point next = {enemy.position.x + direction.x * amount, enemy.position.y};

            if (map.CanOccupy(next))
            {
                enemy.position = next;
            }

            next = {enemy.position.x, enemy.position.y + direction.y * amount};

            if (map.CanOccupy(next))
            {
                enemy.position = next;
            }

            enemy.gait += Distance(old, enemy.position);
            enemy.facing = direction.x - direction.y < 0 ? -1 : 1;
        }
    }
}

void LevelOne::Interact()
{
    if (InteractBearCave())
        return;
    if (InteractNorthwestTrade())
        return;
    if (InteractFortressRewards())
        return;
    if (InteractNorthwestOutpost())
        return;
    if (InteractSettledLife())
    {
        return;
    }
    if (InteractSettlementFinale())
    {
        return;
    }
    if (InteractConvoyJourney())
    {
        return;
    }
    if (InteractSettlementCouncil())
    {
        return;
    }
    if (InteractDeparturePreparation())
    {
        return;
    }
    if (InteractCommunityScene())
    {
        return;
    }
    if (InteractSettlementSurvey())
    {
        return;
    }
    if (InteractLakeEncounter())
        return;
    if (InteractExploration())
    {
        return;
    }
    if (InteractWarriorCamp())
    {
        return;
    }

    if (InteractVillageWork())
        return;
    if (InteractCampGarden())
        return;
    if (InteractRoadsideParcel())
        return;
    if (InteractJourneyAid())
        return;
    if (InteractVillageBoard())
        return;
    if (InteractVillageFacility())
    {
        return;
    }
    if (InteractCheckpoint())
    {
        return;
    }
    if (InteractJourney())
    {
        return;
    }

    bool collected = false;

    for (auto item = loot.begin(); item != loot.end();)
    {
        if (Distance(player, item->position) > 1.6f || !map.ClearLine(player, item->position))
        {
            ++item;
            continue;
        }

        int& inventory = item->kind == 0 ? progress.herbs : progress.hides;
        int limit = item->kind == 0 ? 999 : 999999;

        if (inventory >= limit)
        {
            ++item;
            continue;
        }

        int quantity = std::min(item->quantity, limit - inventory);
        inventory += quantity;
        item->quantity -= quantity;
        progress.collected = std::min(999999, progress.collected + quantity);
        Notice(std::string(item->kind == 0 ? "약초" : "가죽") + " " + std::to_string(quantity) + "개 획득");
        collected = true;

        if (item->quantity == 0)
        {
            if (item->wildlifeIndex >= 0 && static_cast<size_t>(item->wildlifeIndex) < wildlife.size())
                wildlife[item->wildlifeIndex].harvestedAge = 0.f;
            item = loot.erase(item);
        }
        else
        {
            ++item;
        }
    }

    if (collected)
    {
        Save();
        return;
    }

    int nearNpc = NearestNpc();
    if (nearNpc >= 0)
    {
        if (InteractVillageLink(nearNpc) || InteractValleyStory(nearNpc) ||
            InteractSettlementStory(nearNpc) || InteractMarketStory(nearNpc) || InteractCampStory(nearNpc) ||
            InteractHometown(nearNpc) || InteractNpcStory(nearNpc))
        {
            return;
        }
        if (InteractNpcAftermath(nearNpc))
        {
            return;
        }
        auto& npc = npcs[nearNpc];
        auto relation = npc.relations.find(-1);
        if (relation != npc.relations.end() && relation->second < -10)
        {
            Notice(npc.name + ": " + NpcSpokenLine(nearNpc));
            return;
        }
        if (nearNpc == caravan.merchant && caravan.stage != CaravanStage::Arrived)
        {
            OpenDialogue(npc.name, NpcConversationText(nearNpc) + "\n\n“" + npc.line + "”");
            return;
        }
        if (npc.service == 0)
        {
            if (progress.hides >= 2 && progress.herbs < 999 && npc.supplies > 0)
            {
                progress.hides -= 2;
                ++progress.herbs;
                --npc.supplies;
                Save();
                NpcEvent(
                    "trade", nearNpc, -1, npc.position, std::string(npc.name) + "이 플레이어와 물자 교환");
                Notice(npc.name + ": " + NpcSpokenLine(nearNpc) + " [가죽 2개 → 약초 1개 교환 완료]");
            }
            else
            {
                Notice(npc.name + ": " + NpcSpokenLine(nearNpc) +
                       " [가죽 2개 → 약초 1개 · 재고와 소지 여유 필요]");
            }
        }
        else if (npc.service == 1)
        {
            if (npc.supplies <= 0)
            {
                Notice(
                    npc.name + ": 빈 약초 주머니로는 상처를 돌볼 수가 없네요. 지금은 치료해 드릴 수 없어요.");
                return;
            }
            if (health >= progress.MaxHealth())
            {
                Notice(npc.name + ": 다친 곳은 안 보이네요. 괜찮은 몸까지 붙잡아 놓을 순 없죠.");
                return;
            }
            --npc.supplies;
            health = progress.MaxHealth();
            Save();
            NpcEvent("heal", nearNpc, -1, npc.position, std::string(npc.name) + "이 플레이어 치료");
            Notice(npc.name + ": 됐어요. 바로 뛰어가지 말고 숨부터 고르세요. [생명력 회복]");
        }
        else if (npc.service == 4)
        {
            panel = Panel::Stats;
            ClearInput();
            Notice(npc.name + ": " + NpcSpokenLine(nearNpc) + " [성장 포인트 배분]");
        }
        else
        {
            OpenDialogue(npc.name, NpcConversationText(nearNpc));
        }
        return;
    }

    if (Distance(player, map.Camp()) < 2)
    {
        health = progress.MaxHealth();
        Save();

        Notice("캠프에서 회복했습니다. J에서 현재 여정과 단서를 확인하세요.");
    }
}

void LevelOne::UseFieldPouch()
{
    if (panel != Panel::Inventory || health <= 0 || progress.fieldPouches <= 0)
        return;
    if (health >= progress.MaxHealth())
    {
        Notice("이미 생명력이 가득합니다.");
        return;
    }
    int recovered = std::min(RewardSettings::FieldPouchHealing, progress.MaxHealth() - health);
    --progress.fieldPouches;
    health += recovered;
    Notice("야전 응급주머니 · 생명력 +" + std::to_string(recovered));
    Save();
}

void LevelOne::Heal()
{
    if (progress.herbs <= 0 || health >= progress.MaxHealth())
    {
        Notice(progress.herbs <= 0 ? "약초가 없습니다. 전리품과 캠프 보급품을 확인하세요."
                                   : "이미 생명력이 가득합니다.");
        return;
    }

    --progress.herbs;
    int recovered = std::min(progress.HerbHealing(), progress.MaxHealth() - health);
    health += recovered;
    ShowPopup(player, "+" + std::to_string(recovered) + " 회복", {.48f, .95f, .54f});
    Save();
}

void LevelOne::Respawn()
{
    if (bearCave.inside)
        ExitBearCave();
    lakeEncounter.following = false;
    lakeEncounter.route.clear();
    player = RespawnPoint();
    lookoutElevation = 0;
    lookoutDirection = 0;
    camera = player;
    health = progress.MaxHealth();
    dodgeTime = dodgeCooldown = 0;
    immunity = 2;
    hitPending = false;
    attackCooldown = 0;
    attackAge = progress.AttackDuration();
    pathTimer = 0;
    flowTarget = -1;
    panel = Panel::None;
    ClearInput();
    Notice("안전한 거점으로 돌아왔습니다. 여정 기록과 경험치, 아이템은 유지됩니다.");
}

void LevelOne::Update(float dt)
{
    if (panel != Panel::None || health <= 0)
    {
        return;
    }

    dt = std::max(0.f, std::min(dt, .05f));
    clock += dt;
    noticeTimer = std::max(0.f, noticeTimer - dt);
    immunity = std::max(0.f, immunity - dt);
    attackCooldown = std::max(0.f, attackCooldown - dt);
    attackAge += dt;
    dodgeCooldown = std::max(0.f, dodgeCooldown - dt);
    moving = false;

    float sx = (keys['d'] ? 1.f : 0.f) - (keys['a'] ? 1.f : 0.f);
    float sy = (keys['s'] ? 1.f : 0.f) - (keys['w'] ? 1.f : 0.f);
    walkDiagonal = -1;

    if (UpdateLookoutMovement(dt))
    {
        moving = false;
    }
    else if (dodgeTime > 0)
    {
        float duration = std::min(dt, dodgeTime);
        Point old = player;
        player = MoveCombatActor(player, dodgeDirection, duration * 15.f);
        dodgeTime = std::max(0.f, dodgeTime - dt);
        moving = Distance(old, player) > .001f;
    }
    else if (sx != 0 || sy != 0)
    {
        Point direction =
            Normalize({sx / GroundScreenX + sy / GroundScreenY, sy / GroundScreenY - sx / GroundScreenX});
        aim = direction;
        facing = std::fabs(sx) > std::fabs(sy) ? (sx < 0 ? 1 : 2) : (sy < 0 ? 3 : 0);
        if (sx != 0 && sy != 0)
            walkDiagonal = sy > 0 ? (sx < 0 ? 0 : 1) : (sx > 0 ? 2 : 3);
        // Normalize after projection, so vertical/horizontal/diagonal travel looks equally fast.
        float speed = PlayerScreenSpeed / GroundScreenDistance(direction);
        if (attackAge < progress.AttackDuration())
            speed *= .6f;
        Point old = player;
        float travelledPixels = 0;
        // 보행도 짧게 나눠 검사해 프레임 간격이 커져도 얇은 방벽을 넘지 않음.
        float remaining = speed * dt;
        while (remaining > .0001f)
        {
            Point beforeStep = player;
            float amount = std::min(remaining, .12f);
            Point delta = {direction.x * amount, direction.y * amount};
            Point next = {player.x + delta.x, player.y + delta.y};
            if (CanMoveActor(next))
                player = next;
            else
            {
                Point horizontal = {player.x + delta.x, player.y};
                if (CanMoveActor(horizontal))
                    player = horizontal;
                Point vertical = {player.x, player.y + delta.y};
                if (CanMoveActor(vertical))
                    player = vertical;
            }
            travelledPixels += GroundScreenDistance({player.x - beforeStep.x, player.y - beforeStep.y});
            remaining -= amount;
        }

        moving = Distance(old, player) > .001f;
        // Collisions, wall sliding and attack slowdown advance the feet by actual travel only.
        walkPhase = std::fmod(walkPhase + travelledPixels / PlayerWalkStridePixels, 1.f);
    }

    if ((keys[' '] || attackInputBuffer > 0) && attackCooldown == 0)
    {
        StartAttack();
    }
    attackInputBuffer = std::max(0.f, attackInputBuffer - dt);

    if (hitPending && attackAge >= progress.AttackHitTime())
    {
        ResolveAttack();
    }

    if (bearCave.inside)
    {
        bearCave.elapsed += dt;
        UpdateWildlife(dt);
        float blend = 1 - std::exp(-dt * 6);
        camera.x += (player.x - camera.x) * blend;
        camera.y += (player.y - camera.y) * blend;
        for (auto& popup : popups)
            popup.life -= dt;
        popups.erase(std::remove_if(popups.begin(),
                         popups.end(),
                         [](const Popup& p)
                         {
                             return p.life <= 0;
                         }),
            popups.end());
        return;
    }
    UpdateWildlife(dt);
    UpdateBanditCamp(dt);
    if (health > 0)
        UpdateBanditLeader(dt);
    if (health <= 0)
        return;
    pathTimer -= dt;

    if (pathTimer <= 0)
    {
        int target = map.Index(player);
        if (target != flowTarget)
        {
            flow = map.LocalDistances(target, EnemyPathRadius);
            flowTarget = target;
        }
        pathTimer = .2f;
    }

    UpdateEnemies(dt);
    UpdateNpcs(dt);
    UpdateResidentTalks();
    UpdateHometown(dt);
    UpdateNpcStory(dt);
    UpdateCaravan(dt);
    UpdateCommunity();
    UpdateNpcAftermath(dt);
    UpdateCampStory(dt);
    UpdateMarketStory(dt);
    UpdateSettlementStory(dt);
    UpdateValleyStory(dt);
    UpdateVillageLinks(dt);
    SeparateNpcs(dt);
    UpdateWarriorCamp(dt);
    UpdateCheckpoint(dt);
    UpdateCommunityScene(dt);
    UpdateConvoyJourney(dt);
    UpdateSettlementFinale(dt);
    UpdateSettledLife(dt);
    UpdateSettlementSurvey(dt);
    UpdateDeparturePreparation(dt);
    UpdateVillageActivities();
    UpdateExploration(dt);
    UpdateNorthwestOutpost();
    UpdateNorthwestTrade(dt);
    UpdateFortress();
    UpdateLakeEncounter(dt);
    UpdateBypassTrail();
    UpdateJourneyStops(dt);
    UpdateJourneyTrails(dt);
    UpdateQuestApproach(dt);
    float blend = 1 - std::exp(-dt * 6);
    camera.x += (player.x - camera.x) * blend;
    camera.y += (player.y - camera.y) * blend;

    for (Popup& popup : popups)
    {
        popup.life -= dt;
    }

    popups.erase(std::remove_if(popups.begin(),
                     popups.end(),
                     [](const Popup& popup)
                     {
                         return popup.life <= 0;
                     }),
        popups.end());
}

bool LevelOne::RespawnEnemy(Enemy& enemy)
{
    if (enemy.settlementWolf)
        return false;

    if (monsterSpawns.empty())
        return false;
    size_t start = random() % monsterSpawns.size();
    for (size_t i = 0; i < monsterSpawns.size(); ++i)
    {
        Point point = monsterSpawns[(start + i) % monsterSpawns.size()];
        if (NorthwestReserved(point, 2.f) || !map.CanOccupy(point))
            continue;
        if (checkpoint.placed && Distance(point, checkpoint.center) < 19)
        {
            continue;
        }
        if (communityScene.placed && Distance(point, communityScene.center) < 17)
        {
            continue;
        }
        bool surveyArea = false;
        for (const auto& sites : settlementSurvey.sites)
        {
            for (const auto& site : sites)
            {
                surveyArea = surveyArea || (site.placed && Distance(point, site.position) < 7);
            }
        }
        for (const auto& site : departurePreparation.sites)
        {
            surveyArea = surveyArea || (site.placed && Distance(point, site.position) < 7);
        }
        for (const auto& site : settlementCouncil.sites)
        {
            surveyArea = surveyArea || (site.placed && Distance(point, site.position) < 7);
        }
        for (const auto& site : convoyJourney.sites)
        {
            surveyArea = surveyArea || (site.placed && Distance(point, site.position) < 7);
        }
        if (journeyStage >= JourneyStage::ConvoyGathering)
        {
            for (int actor = 0; actor < 8; ++actor)
            {
                surveyArea = surveyArea ||
                             (ConvoyMember(actor) && Distance(point, communityScene.positions[actor]) < 12);
            }
        }
        for (const auto& site : settlementFinale.sites)
        {
            surveyArea = surveyArea || (site.placed && Distance(point, site.position) < 7);
        }
        for (const auto& site : settledLife.sites)
        {
            surveyArea = surveyArea || (site.placed && (site.asset != 4 || settledLife.memorialActive) &&
                                           Distance(point, site.position) < 7);
        }
        if (surveyArea)
        {
            continue;
        }
        if (caravan.stage != CaravanStage::Absent && Distance(point, caravan.site) < 18)
            continue;
        if (warriorCamp.placed && Distance(point, warriorCamp.site) < 14)
            continue;
        if ((landmarks[0].placed && Distance(point, landmarks[0].position) < 12) ||
            (landmarks[1].placed && Distance(point, landmarks[1].position) < 6))
            continue;
        if (Distance(point, enemy.position) < 12 || Distance(point, player) < 10)
            continue;
        bool occupied = false;
        for (const auto& other : enemies)
            if (!other.dead && Distance(point, other.home) < 15.f)
                occupied = true;
        for (const auto& npc : npcs)
            if (npc.health > 0 && Distance(point, npc.position) < 4)
                occupied = true;
        if (occupied)
            continue;
        enemy.home = enemy.position = point;
        enemy.health = enemy.kind ? 56 : 42;
        enemy.dead = false;
        enemy.cooldown = 1;
        enemy.respawn = 0;
        enemy.flash = 0;
        enemy.gait = 0;
        return true;
    }
    return false;
}

void LevelOne::OpenStory(const std::string& title, const std::string& text)
{
    uiSpokenStory = false;
    surveyReportPanel = false;
    settledLife.menu = 0;
    settlementFinale.menu = 0;
    convoyJourney.menu = 0;
    settlementCouncil.menu = 0;
    departurePreparation.choosing = -1;
    choosingCouncil = false;
    storyTitle = title;
    storyText = text;
    panel = Panel::Story;
    hitPending = false;
    attackAge = progress.AttackDuration();
    ClearInput();
}

void LevelOne::BeginJourney()
{
    journeyStage = JourneyStage::Ruins;
    surveyReportPanel = false;
    choosingCouncil = false;
    marketRecordRead = false;
    marketEvidence = 0;
    clues.fill(false);
    routeChoice = -1;
    choosingRoute = routeInvestigated = false;
    journal = {"귀환: 부족의 사람들이 어디로 떠났는지 알아내자."};
    Point home = map.Villages()[1].center;
    const auto reachable = map.Distances(map.Index(player));
    std::vector<Point> reserved;
    auto nearest = [&](Point desired)
    {
        Point best = player;
        float score = 1000000;
        for (int cell : map.OpenCells())
        {
            Point candidate = map.Center(cell);
            if (reachable[cell] < 0 || !map.CanOccupy(candidate))
            {
                continue;
            }
            bool occupied = false;
            for (Point previous : reserved)
            {
                occupied = occupied || Distance(candidate, previous) < 3;
            }
            if (occupied)
            {
                continue;
            }
            float distance = Distance(candidate, desired);
            if (distance < score)
            {
                best = candidate;
                score = distance;
            }
        }
        reserved.push_back(best);
        return best;
    };
    storySites[0] = nearest({home.x - 3, home.y + 2});
    storySites[1] = nearest({home.x + 3, home.y + 2});
    storySites[2] = nearest({home.x, home.y - 3});
    auto path = map.FindPath(player, map.Camp(), true);
    storySites[3] = path.empty() ? storySites[2] : path[path.size() / 4];
    Point middle = path.empty() ? map.Camp() : path[path.size() / 2];
    Point direction = Normalize({map.Camp().x - home.x, map.Camp().y - home.y});
    crossingSites[0] = middle;
    crossingSites[1] = nearest({middle.x - direction.y * StoryTrailSettings::BypassWidth,
        middle.y + direction.x * StoryTrailSettings::BypassWidth});
    storySites[4] = crossingSites[0];
    storySites[5] = nearest({map.Camp().x, map.Camp().y + 2});
    Point market = map.Villages()[2].center;
    storySites[6] = nearest({market.x, market.y - 5});
    storySites[7] = nearest({market.x + 8, market.y + 4});
    Point gateRecord = {market.x - 8, market.y + 5};
    for (const auto& gate : map.Gates())
    {
        if (gate.village == 2)
        {
            Point inward = Normalize({market.x - gate.position.x, market.y - gate.position.y});
            gateRecord = {gate.position.x + inward.x * 4, gate.position.y + inward.y * 4};
            break;
        }
    }
    storySites[8] = nearest(gateRecord);
    Point settlement = map.Villages()[3].center;
    Point approach = Normalize({market.x - settlement.x, market.y - settlement.y});
    float outskirts = map.Villages()[3].radius + 12.f;
    storySites[9] = nearest({settlement.x + approach.x * outskirts, settlement.y + approach.y * outskirts});
    journeyRoute.clear();
    bypassTrail.clear();
    bypassTrailDirections.clear();
    bypassRoutes.clear();
    bypassTrailSeen.clear();
    BuildBypassTrail();
}

bool LevelOne::StorySiteActive(int site) const
{
    if (site < 0 || site >= static_cast<int>(storySites.size()))
    {
        return false;
    }

    if (site < 3)
    {
        // Optional clues remain available after the main journey moves on.
        return !clues[site];
    }
    if (site == 3)
    {
        return journeyStage == JourneyStage::Crossing;
    }
    if (site == 4)
    {
        return journeyStage == JourneyStage::Camp && routeChoice == 0;
    }
    if (site == 5)
    {
        return journeyStage == JourneyStage::Reunited || journeyStage == JourneyStage::Arrival ||
               journeyStage == JourneyStage::Camp;
    }

    if (site == 6)
    {
        return !marketRecordRead || journeyStage == JourneyStage::MarketInquiry;
    }
    if (site == 7 || site == 8)
    {
        unsigned evidence = site == 7 ? 1u : 2u;
        return !(marketEvidence & evidence) || journeyStage == JourneyStage::MarketInquiry;
    }

    return journeyStage == JourneyStage::RouteLead;
}

int LevelOne::NearbyStorySite() const
{
    int best = -1;
    float distance = 2.2f;
    for (int i = 0; i < static_cast<int>(storySites.size()); ++i)
    {
        float current = Distance(player, storySites[i]);
        if (StorySiteActive(i) && current < distance && map.ClearLine(player, storySites[i]))
        {
            best = i;
            distance = current;
        }
    }
    return best;
}

Point LevelOne::JourneyDestination() const
{
    if (journeyStage == JourneyStage::JourneyComplete)
    {
        return SettledLifeTarget();
    }
    if (journeyStage >= JourneyStage::TemporaryStayReady)
    {
        return SettlementFinaleTarget();
    }
    if (journeyStage >= JourneyStage::SettlementPlanReady)
    {
        return ConvoyJourneyTarget();
    }
    if (journeyStage >= JourneyStage::DepartureReady)
    {
        return SettlementCouncilTarget();
    }
    if (journeyStage >= JourneyStage::JourneyPreparation)
    {
        return DeparturePreparationTarget();
    }
    if (journeyStage == JourneyStage::SettlementSurvey)
    {
        return SettlementSurveyTarget();
    }
    if (journeyStage == JourneyStage::SurveyReturn || journeyStage == JourneyStage::JourneyPreparation)
    {
        return communityScene.placed ? communityScene.entrance : storySites[9];
    }
    if (journeyStage == JourneyStage::CaravanReunion || journeyStage == JourneyStage::CommunityCouncil)
    {
        if (communityScene.placed)
        {
            if (journeyStage == JourneyStage::CaravanReunion)
            {
                for (unsigned i = 0; i < 3; ++i)
                {
                    if (!(communityScene.heardStories & (1u << i)) && communityScene.health[i] > 0 &&
                        !communityScene.afraid[i])
                    {
                        return communityScene.positions[i];
                    }
                }
            }
            return communityScene.entrance;
        }
        return storySites[9];
    }
    if (journeyStage == JourneyStage::PassageReady)
    {
        if (communityScene.placed)
        {
            return communityScene.entrance;
        }
        return checkpoint.placed ? checkpoint.exit : storySites[9];
    }
    if (journeyStage == JourneyStage::RouteLead)
    {
        return storySites[9];
    }
    if (journeyStage == JourneyStage::MarketInquiry)
    {
        return storySites[(marketEvidence & 1u) ? 8 : 7];
    }
    if (journeyStage == JourneyStage::MarketTrail)
    {
        return storySites[6];
    }

    if (journeyStage == JourneyStage::Ruins || journeyStage == JourneyStage::Witness)
    {
        for (int i = 0; i < 3; ++i)
        {
            if (!clues[i])
            {
                return storySites[i];
            }
        }
    }
    return storySites[journeyStage == JourneyStage::Crossing ? 3
                      : journeyStage == JourneyStage::Camp   ? 4
                                                             : 5];
}

std::string LevelOne::JourneyObjective() const
{
    switch (journeyStage)
    {
        case JourneyStage::Ruins:
            return "고향 폐허의 금빛 표식을 E로 조사하기";
        case JourneyStage::Witness:
            return "피난 전언을 조사하거나 폐허 주민에게 소식 묻기";
        case JourneyStage::Crossing:
            return "길목의 전령 흔적에서 이동 경로 선택하기";
        case JourneyStage::Camp:
            return routeChoice == 0 ? "옛길의 짐 보관처 조사 → 피난민 캠프"
                                    : "이어지는 야영 흔적을 따라 피난민 캠프로 이동";
        case JourneyStage::Arrival:
            return "피난민 캠프의 불씨 표식에서 E로 귀환 알리기";
        case JourneyStage::Reunited:
            return "캠프 담당자에게 본대 소식 묻기 / 불씨 옆 기록 조사";
        case JourneyStage::MarketTrail:
            return "교역마을의 행렬 장부에서 먼저 떠난 본대 흔적 확인";
        case JourneyStage::MarketInquiry:
            return (marketEvidence & 1u) ? "아델에게 길 소식 묻기 / 교역마을 출입 기록 조사"
                                         : "마로에게 거래 내역 묻기 / 교역마을 거래 명세 조사";
        case JourneyStage::RouteLead:
            return checkpoint.discovered ? "전투·교환·소개·우회로 정착지행 통행 확보"
                                         : "정착지행 길목 정찰 · 본대의 대기터로 갈 방법 찾기";
        case JourneyStage::PassageReady:
            return "본대 대기터에서 구성원과 대화 / 입구의 공동 이동 기록 확인";
        case JourneyStage::CaravanReunion:
            return "본대의 여정·정착 의견·이동 조건 확인 / 공동 기록으로 대조";
        case JourneyStage::CommunityCouncil:
            return "본대 인물 또는 공동 기록에서 다음 조사 계획 정하기";
        case JourneyStage::SettlementSurvey:
            return SettlementSurveyObjective();
        case JourneyStage::SurveyReturn:
            return "본대 생활 담당자에게 조사 결과 전달 / 공동 기록에 보고 남기기";
        case JourneyStage::JourneyPreparation:
            return DeparturePreparationObjective();
        case JourneyStage::DepartureReady:
        case JourneyStage::SettlementNegotiation:
            return SettlementCouncilObjective();
        case JourneyStage::SettlementPlanReady:
        case JourneyStage::ConvoyGathering:
        case JourneyStage::ConvoyTravel:
        case JourneyStage::ConvoyRest:
        case JourneyStage::ConvoyArrival:
            return ConvoyJourneyObjective();
        case JourneyStage::TemporaryStayReady:
        case JourneyStage::SettlementPledge:
        case JourneyStage::EmberTransfer:
        case JourneyStage::HearthSteady:
            return SettlementFinaleObjective();
        case JourneyStage::JourneyComplete:
            return SettledLifeObjective();
    }

    return "J에서 현재 여정 확인";
}

void LevelOne::LearnCaravanDeparture(const std::string& source)
{
    if (journeyStage != JourneyStage::Reunited)
    {
        return;
    }

    journeyStage = marketRecordRead ? JourneyStage::MarketInquiry : JourneyStage::MarketTrail;
    journeyRoute.clear();
    journal.push_back("확인한 사실 · " + source + ": 캠프에는 일부가 남았고 본대는 교역마을로 먼저 떠났다.");
    if (!marketRecordRead)
    {
        journal.push_back(
            "다음 행동 · 물자와 길 소식을 구하러 간 본대의 흔적을 교역마을 행렬 장부에서 확인하자.");
    }
    if (marketRecordRead)
    {
        journal.push_back(
            "앞서 발견한 교역마을 장부가 본대의 방문 기록임을 확인했다. 거래 내역과 출입 기록을 대조하자.");
    }
    ResolveMarketInquiry();
    Save();
    OpenStory("먼저 떠난 사람들",
        source +
            "\n\n캠프에는 부족 일부가 남아 다친 이들과 뒤따를 사람을 기다린다.\n"
            "불씨는 나누어 지키고 있다.\n"
            "본대는 계곡으로 갈 물자와 길 소식을 구하려 교역마을로 먼저 떠났다.\n\n" +
            (marketRecordRead ? std::string("이미 살펴본 교역마을 장부가 그들의 흔적이다.\n")
                              : std::string("교역마을의 행렬 장부에서 그들이 들렀는지 확인하자.\n")) +
            (journeyStage >= JourneyStage::RouteLead
                    ? "앞서 모은 거래·출입 기록과 대조했다. 본대는 갈림길 정착지 외곽으로 향했다.\n\n"
                    : "본대의 다음 행방은 교역마을의 거래·출입 기록과 대조해야 한다.\n\n") +
            JourneyObjective());
}

void LevelOne::ResolveMarketInquiry()
{
    if (journeyStage != JourneyStage::MarketInquiry || !marketRecordRead || marketEvidence != 3u)
    {
        return;
    }

    journeyStage = JourneyStage::RouteLead;
    journeyRoute.clear();
    journal.push_back(
        "대조 결과 · 거래 내역과 출입 기록의 불씨 표식이 일치한다. 본대는 갈림길 정착지 외곽 대기터로 향했다.");
    journal.push_back(
        "길의 제보 · 돌아온 운송자는 무장한 잔병들이 옛길에서 식량을 통행 대가로 요구한다고 전했다. 본대의 현재 안전은 미확인이다.");
    journal.push_back("다음 행동 · 정착지행 길목을 살피고, 본대가 기다리는 곳으로 갈 방법을 찾자.");
    AdvanceCheckpointJourney();
}

void LevelOne::LearnMarketEvidence(unsigned evidence, const std::string& source)
{
    if (evidence != 1u && evidence != 2u)
    {
        return;
    }

    const char* information =
        evidence == 1u
            ? "거래 당시 본대는 식량과 붕대를 구하며 갈림길 정착지 외곽 대기터에서 뒤따를 사람을 기다리겠다고 말했다. 지금도 있는지는 확인되지 않았다."
            : "불씨 표식의 행렬은 정착지 방향으로 출발했다. 뒤에 돌아온 운송자는 옛길의 무장한 잔병들이 식량을 통행 대가로 요구한다고 전했다. 현재 현장 상황은 미확인이다.";
    if (!(marketEvidence & evidence))
    {
        marketEvidence |= evidence;
        journal.push_back(source + " · " + information);
    }
    ResolveMarketInquiry();
    Save();
    OpenStory(evidence == 1u ? "본대의 거래 내역" : "출입 기록과 길의 제보",
        source + "\n\n" + information + "\n\n" +
            (journeyStage >= JourneyStage::RouteLead
                    ? "장부와 두 경로의 정보가 같은 행렬을 가리킨다.\n" + JourneyObjective()
                : journeyStage == JourneyStage::MarketInquiry
                    ? JourneyObjective()
                    : "먼저 발견한 정보로 기록했다. 캠프의 출발 소식과 행렬 장부를 확인하면 대조할 수 있다."));
}

void LevelOne::ChooseJourneyRoute(int choice)
{
    routeChoice = choice;
    choosingRoute = false;
    storySites[4] = crossingSites[choice];
    journeyRoute = map.FindPath(storySites[3], storySites[4]);
    auto onward = map.FindPath(storySites[4], storySites[5]);
    journeyRoute.insert(journeyRoute.end(), onward.begin(), onward.end());
    journeyStage = JourneyStage::Camp;
    journal.push_back(
        choice == 0
            ? "옛길 선택: 짐 보관처에서 남은 보급품을 찾는다."
            : "우회로 선택: 잿자리·버려진 짐·발자국을 따라 캠프로 간다. 가까이 지나면 흔적을 확인한다.");
    panel = Panel::None;
    ClearInput();
    Save();
    Notice(choice == 1
               ? "흔적이 여러 방향으로 갈라집니다. 현장의 발자국과 야영 흔적을 따라 자유롭게 이동하세요."
               : "경로를 기록했습니다. 지도와 J의 목표를 확인하세요.");
}

bool LevelOne::InteractJourney()
{
    int site = NearbyStorySite();
    int witness = NearestNpc();
    if (journeyStage == JourneyStage::MarketInquiry && site < 0 && witness >= 0)
    {
        auto relation = npcs[witness].relations.find(-1);
        bool friendly = relation == npcs[witness].relations.end() || relation->second >= -10;
        if (friendly && witness == namedNpcs[0] && !(marketEvidence & 1u))
        {
            LearnMarketEvidence(1u, npcs[witness].name + "의 거래 당시 증언");
            return true;
        }
        if (friendly && witness == namedNpcs[2] && !(marketEvidence & 2u))
        {
            LearnMarketEvidence(2u, npcs[witness].name + "가 확인한 출입 기록·운송자의 전언");
            return true;
        }
    }

    if (journeyStage == JourneyStage::Reunited && site < 0 && witness >= 0 &&
        (witness == campStory.actors[0] || witness == campStory.actors[1]) &&
        map.VillageAt(npcs[witness].position) == 0)
    {
        auto relation = npcs[witness].relations.find(-1);
        if (relation == npcs[witness].relations.end() || relation->second >= -10)
        {
            LearnCaravanDeparture(npcs[witness].name + "의 증언");
            return true;
        }
    }

    if (site < 0 && journeyStage == JourneyStage::Witness && witness >= 0 && npcs[witness].village == 1 &&
        (npcs[witness].relations.find(-1) == npcs[witness].relations.end() ||
            npcs[witness].relations.at(-1) >= -10))
    {
        // Testimony provides the destination without inspecting the physical message.
        journeyStage = JourneyStage::Crossing;
        journal.push_back(npcs[witness].name + ": 사람들은 불씨를 챙겨 피난민 캠프로 떠났다.");
        Save();
        OpenStory("생존자의 증언",
            "사람들은 끌려간 게 아니오. 함께 떠났소.\n길에 전령의 짐이 남아 있을 거요. 거기서 방향을 확인하시오.");
        return true;
    }
    if (site < 0)
    {
        return false;
    }
    if (site < 3)
    {
        clues[site] = true;
        const char* records[] = {"꺼진 화덕: 불씨를 옮긴 자국. 사람들은 떠날 준비를 했다.",
            "버려진 짐: 아이들의 물건과 식량은 챙겼다. 급습의 흔적과 다르다.",
            "피난 전언: 살아 있는 사람들은 불씨 피난민 캠프로 향했다."};
        journal.push_back(records[site]);
        // Revisiting an optional clue must not reset route selection or completion.
        if (journeyStage == JourneyStage::Ruins || journeyStage == JourneyStage::Witness)
        {
            journeyStage = clues[2] ? JourneyStage::Crossing : JourneyStage::Witness;
        }
        Save();
        OpenStory("고향에 남은 흔적", std::string(records[site]) + "\n\n" + JourneyObjective());
    }
    else if (site == 3)
    {
        choosingRoute = true;
        OpenStory("길목에 남겨진 전령의 짐",
            "전언: 불씨를 품은 행렬은 캠프에서 쉬고 있다.\n옛길에는 보급품을, 옆길에는 야영 흔적을 남겼다.\n\n1 옛길 · 보급품을 챙겨 간다\n2 우회로 · 야영 흔적을 따라간다\n\nEsc 닫기 · 이곳에서 다시 선택 가능");
    }
    else if (site == 4)
    {
        routeInvestigated = true;
        journal.push_back(routeChoice == 0 ? "보관처 확인: 남겨진 약초 2개와 캠프행 전언을 찾았다."
                                           : "야영 흔적 확인: 부족의 불씨 표식이 캠프를 가리킨다.");
        if (routeChoice == 0)
        {
            progress.herbs = std::min(999, progress.herbs + 2);
        }
        journeyStage = JourneyStage::Arrival;
        Save();
        OpenStory("행렬을 따라", journal.back() + "\n\n이제 캠프의 금빛 표식에서 귀환을 알리자.");
    }
    else if (site == 5)
    {
        if (journeyStage == JourneyStage::Reunited)
        {
            LearnCaravanDeparture("불씨 옆에 남긴 출발 기록");
            return true;
        }

        if (!routeInvestigated)
        {
            OpenStory("아직 확인하지 못한 길",
                "캠프에 도착했다. 먼저 선택한 경로의 흔적을 확인하자.\nJ와 지도에서 조사 지점을 찾을 수 있다.");
            return true;
        }
        if (journeyStage != JourneyStage::Reunited)
        {
            journal.push_back(
                "첫 재회: 피난민 캠프에서 부족 일부의 생존을 확인했다. 본대의 소식을 확인하자.");
            journeyStage = JourneyStage::Reunited;
            if (!progress.reunionRewarded)
            {
                progress.AddExperience(100);
                progress.reunionRewarded = true;
                Notice("첫 재회 보급품 · " + GrantQuestItems(RewardSettings::Reunion));
            }
            health = progress.MaxHealth();
            Save();
            NpcEvent("reunion", -1, -1, player, "귀환한 전사가 피난민 캠프에서 부족의 생존을 확인");
        }
        std::string greeting = "남겨진 장부: 살아남은 이들은 교역마을로 향했다.";
        for (const auto& npc : npcs)
        {
            if (npc.health > 0 && npc.village == 0 && map.VillageAt(npc.position) == 0)
            {
                greeting = npc.name + ": 돌아왔구나. 고향에서 나눈 불씨는 여기에도 있어.";
                break;
            }
        }
        OpenStory("돌아온 사람 · 첫 여정 완료",
            greeting + "\n\n캠프에는 남아서 쉬거나 뒤따를 사람을 기다리는 이들이 있다.\n"
                       "부족 모두를 만난 것은 아니다. 본대의 소식을 더 확인하자.\n\n"
                       "첫 여정 보상: 경험치 100 · 생명력 회복\n"
                       "담당자 로엔·이샤에게 묻거나 같은 불씨 표식을 다시 조사하자.");
    }
    else if (site == 6)
    {
        if (!marketRecordRead)
        {
            marketRecordRead = true;
            journal.push_back(
                "교역마을 행렬 장부: 고향의 불씨 표식을 쓴 피난 행렬이 물자와 길 소식을 구하러 들렀다. 이후 행선지는 적혀 있지 않다.");
        }
        if (journeyStage == JourneyStage::MarketTrail)
        {
            journeyStage = JourneyStage::MarketInquiry;
            journal.push_back(
                "캠프의 출발 기록과 교역마을 장부가 이어진다. 본대의 다음 행방은 이곳에서 더 알아봐야 한다.");
        }
        ResolveMarketInquiry();
        Save();
        OpenStory("교역마을의 행렬 장부",
            "낡은 장부에 고향의 불씨 표식과 피난 행렬의 방문 기록이 남아 있다.\n"
            "사람들은 계곡으로 갈 물자와 길 소식을 구했다. 이후 행선지는 적혀 있지 않다.\n\n" +
                (journeyStage >= JourneyStage::MarketInquiry
                        ? "본대가 이곳에 들렀다는 사실을 확인했다.\n" + JourneyObjective()
                        : std::string("캠프에서 들을 소식과 대조할 수 있도록 기록해 두자.")));
    }
    else if (site == 7 || site == 8)
    {
        LearnMarketEvidence(site == 7 ? 1u : 2u,
            site == 7 ? "교역마을 거래 명세의 불씨 표식·구매자 메모"
                      : "교역마을 출입 기록의 행렬 표식·귀환 운송자 제보");
    }
    else if (site == 9)
    {
        OpenStory("정착지행 길목",
            "기록과 전언은 이 길 너머 정착지 외곽의 대기터를 가리킨다.\n"
            "본대의 현재 안전은 아직 확인하지 못했다.\n\n"
            "길목에서 통행 조건을 듣거나, 주변으로 돌아갈 길을 살펴보자.");
    }
    return true;
}

void LevelOne::BuildBypassTrail()
{
    bypassTrail.clear();
    bypassTrailDirections.clear();
    bypassRoutes.clear();
    bypassTrailSeen.clear();
    // The physical trail network belongs to the fixed world, not a dialogue choice.
    Point start = storySites[3], finish = storySites[5];
    Point forward = Normalize({finish.x - start.x, finish.y - start.y});
    Point side = {-forward.y, forward.x};
    float length = Distance(start, finish);
    const auto reachable = map.Distances(map.Index(start));
    auto spine = map.FindPath(start, finish);
    std::vector<Point> nodes = {start};
    auto reserveNode = [&](float along, float across)
    {
        Point desired = {start.x + forward.x * length * along + side.x * across,
            start.y + forward.y * length * along + side.y * across};
        Point best = spine.empty() ? start : spine[static_cast<size_t>((spine.size() - 1) * along)];
        float bestScore = StoryTrailSettings::PlacementSearchRadius;
        for (int cell : map.OpenCells())
        {
            Point candidate = map.Center(cell);
            float score = Distance(candidate, desired);
            if (score >= bestScore || reachable[cell] < 0 || !map.CanOccupy(candidate) ||
                map.VillageAt(candidate) >= 0)
            {
                continue;
            }
            bool distinct = true;
            for (Point previous : nodes)
            {
                distinct = distinct && Distance(candidate, previous) >= 14;
            }
            for (const auto& building : map.Buildings())
            {
                distinct = distinct && Distance(candidate, building.position) >= 7;
            }
            if (distinct)
            {
                best = candidate;
                bestScore = score;
            }
        }
        nodes.push_back(best);
    };
    reserveNode(.16f, 12);
    reserveNode(.32f, StoryTrailSettings::BypassWidth);
    reserveNode(.34f, -StoryTrailSettings::BypassWidth);
    reserveNode(.51f, 2);
    reserveNode(.67f, StoryTrailSettings::BypassWidth);
    reserveNode(.69f, -StoryTrailSettings::BypassWidth);
    reserveNode(.86f, -8);
    nodes.push_back(finish);

    // Two loops, with a cross-link between the first pair of branches.
    const int links[][2] = {
        {0, 1}, {1, 2}, {1, 3}, {2, 3}, {2, 4}, {3, 4}, {4, 5}, {4, 6}, {5, 7}, {6, 7}, {7, 8}};
    for (const auto& link : links)
    {
        auto path = map.FindPath(nodes[link[0]], nodes[link[1]]);
        if (!path.empty())
        {
            bypassRoutes.push_back(std::move(path));
        }
    }
    for (const auto& path : bypassRoutes)
    {
        float walked = 0;
        for (size_t i = 1; i < path.size(); ++i)
        {
            walked += Distance(path[i - 1], path[i]);
            if (walked < 3)
            {
                continue;
            }
            Point point = path[i];
            bool nearStructure = false;
            for (const auto& building : map.Buildings())
            {
                nearStructure = nearStructure || Distance(point, building.position) < 7;
            }
            for (const auto& prop : map.Props())
            {
                nearStructure = nearStructure || Distance(point, prop.position) < 4;
            }
            if (nearStructure)
            {
                continue;
            }
            bool distinct = Distance(point, start) > 4 && Distance(point, finish) > 4;
            for (Point previous : bypassTrail)
            {
                distinct = distinct && Distance(point, previous) >= 2;
            }
            if (distinct)
            {
                bypassTrail.push_back(point);
                Point next = i + 1 < path.size() ? path[i + 1] : path[i];
                Point previous = path[i - 1];
                bypassTrailDirections.push_back(
                    Distance(next, point) > .001f ? Normalize({next.x - point.x, next.y - point.y})
                                                  : Normalize({point.x - previous.x, point.y - previous.y}));
                walked = 0;
            }
        }
    }
    if (bypassTrail.empty())
    {
        bypassTrail.push_back(storySites[4]);
        bypassTrailDirections.push_back(
            Normalize({storySites[5].x - storySites[4].x, storySites[5].y - storySites[4].y}));
    }
    map.ClearTrailScenery(bypassTrail);
    flowTarget = -1;
    pathTimer = 0;
    bypassTrailSeen.assign(bypassTrail.size(), false);
}

void LevelOne::UpdateBypassTrail()
{
    if (routeChoice != 1 || health <= 0 ||
        (journeyStage != JourneyStage::Camp && journeyStage != JourneyStage::Arrival))
    {
        return;
    }
    for (size_t i = 0; i < bypassTrail.size(); ++i)
    {
        if (!bypassTrailSeen[i] && Distance(player, bypassTrail[i]) < 3 &&
            map.ClearLine(player, bypassTrail[i]))
        {
            bypassTrailSeen[i] = true;
            if (i % 3 == 0)
            {
                const char* traces[] = {"식은 잿자리 옆에 여러 사람의 발자국이 이어진다.",
                    "남겨진 생활 짐에 고향에서 쓰던 천이 묶여 있다.",
                    "불씨 표식과 작은 야영 흔적이 캠프 방향으로 이어진다."};
                Notice(traces[(i / 3) % 3]);
                if (journeyStage == JourneyStage::Camp)
                {
                    routeInvestigated = true;
                    journeyStage = JourneyStage::Arrival;
                    journal.push_back(
                        "우회로: 야영 흔적과 고향의 표식을 확인했다. 흔적은 피난민 캠프로 이어진다.");
                    Save();
                }
            }
        }
    }
}

void LevelOne::EquipWeapon(int slot)
{
    if (slot < 0 || slot > 1 || health <= 0)
    {
        return;
    }
    if (attackAge < progress.AttackDuration() || dodgeTime > 0 || lookoutDirection != 0)
    {
        Notice("공격이나 회피가 끝난 뒤 무기를 교체하세요.");
        return;
    }
    auto weapon = static_cast<PlayerProgress::Weapon>(slot);
    if (!progress.OwnsWeapon(weapon))
    {
        Notice("아직 양손창이 없습니다. 옛길 밖의 버려진 전사 야영지를 찾아보세요.");
        return;
    }
    if (progress.equippedWeapon == weapon)
    {
        return;
    }
    progress.equippedWeapon = weapon;
    attackAge = progress.AttackDuration();
    hitPending = false;
    Save();
    Notice(std::string(progress.WeaponName()) + " 장착 / " +
           (slot == 0 ? "가까운 적을 넓게 베기" : "긴 거리의 적을 좁게 찌르기"));
}

bool LevelOne::WeaponHits(Point target) const
{
    Point delta = {target.x - player.x, target.y - player.y};
    const float squaredDistance = delta.x * delta.x + delta.y * delta.y;
    const float reach = progress.AttackReach();
    if (squaredDistance > reach * reach)
        return false;
    const float distance = std::sqrt(squaredDistance);
    float forward = delta.x * attackAim.x + delta.y * attackAim.y;
    if (progress.equippedWeapon == PlayerProgress::Weapon::Spear)
    {
        float side = std::fabs(delta.x * attackAim.y - delta.y * attackAim.x);
        return distance <= .5f || (forward >= 0 && side <= .65f);
    }
    return distance <= .4f || forward >= distance * .38f;
}

bool LevelOne::WeaponHitsPerson(Point target) const
{
    const float reach = progress.AttackReach() + .35f;
    Point delta = {target.x - player.x, target.y - player.y};
    if (delta.x * delta.x + delta.y * delta.y > reach * reach)
        return false;
    if (WeaponHits(target) && CombatClearLine(player, target))
        return true;
    for (Point offset : {Point{-.35f, 0}, Point{.35f, 0}, Point{0, -.35f}, Point{0, .35f}})
    {
        Point edge = {target.x + offset.x, target.y + offset.y};
        if (WeaponHits(edge) && CombatClearLine(player, edge) && map.ClearLine(edge, target))
            return true;
    }
    return false;
}

template <class Archive> void LevelOne::ArchiveJourney(Archive& ar)
{
    int repairsRemaining = map.HometownRepairSteps();
    ar(progress.weaponUpgrades, progress.fieldPouches, progress.ownsSkinningKit, repairsRemaining);
    if (ar.Applying() && repairsRemaining >= 0)
        while (map.HometownRepairSteps() > repairsRemaining && map.RepairHometownHouse())
        {
        }
    ar(caravan.stage, caravan.discovered, caravan.helped, caravan.cart, caravan.site);
    ar(clock, marketRecordRead, marketEvidence, journeyAidReports, journal);
    ar(checkpoint.discovered,
        checkpoint.hostile,
        checkpoint.introduction,
        checkpoint.approached,
        checkpoint.flankSeen,
        checkpoint.resolution,
        checkpoint.allowAge,
        checkpoint.guards,
        checkpoint.health);
    ar(communityScene.discovered,
        communityScene.contacted,
        communityScene.heardStories,
        communityScene.surveyFirst,
        communityScene.storySources,
        communityScene.positions,
        communityScene.health,
        communityScene.recognized,
        communityScene.afraid);
    for (auto& guide : settlementSurvey.guides)
        ar(guide.health, guide.afraid);
    ar(settlementSurvey.observed,
        settlementSurvey.notes,
        settlementSurvey.termsSources,
        settlementSurvey.directTerms,
        settlementSurvey.reportedDirect,
        settlementSurvey.reportKnown);
    ar(departurePreparation.ready,
        departurePreparation.routeChecked,
        departurePreparation.sources,
        departurePreparation.reportedDirect,
        departurePreparation.reportKnown);
    ar(settlementCouncil.heard,
        settlementCouncil.unavailable,
        settlementCouncil.candidate,
        settlementCouncil.terms,
        settlementCouncil.directTerms,
        settlementCouncil.accepted,
        settlementCouncil.sources,
        settlementCouncil.reportedDirect,
        settlementCouncil.reportKnown);
    ar(convoyJourney.answered,
        convoyJourney.participants,
        convoyJourney.hostMask,
        convoyJourney.candidate,
        convoyJourney.hostRegion,
        convoyJourney.hostSpeaker,
        convoyJourney.leg,
        convoyJourney.resumeStage,
        convoyJourney.transport,
        convoyJourney.pickup,
        convoyJourney.plannedRest,
        convoyJourney.arrivalHost,
        convoyJourney.arrived,
        convoyJourney.restAge,
        convoyJourney.pickupOrigin,
        convoyJourney.hostSource,
        convoyJourney.pauseReason);
    ar(settlementFinale.answered,
        settlementFinale.settlers,
        settlementFinale.hostTerms,
        settlementFinale.hostSpeaker,
        settlementFinale.emberSource,
        settlementFinale.performer,
        settlementFinale.fire,
        settlementFinale.age,
        settlementFinale.toolsReady,
        settlementFinale.lifeReady,
        settlementFinale.acting,
        settlementFinale.paused,
        settlementFinale.hostSource,
        settlementFinale.ending);
    ar(settledLife.seen,
        settledLife.ready,
        settledLife.campSeen,
        settledLife.knownDeaths,
        settledLife.seenLiving,
        settledLife.memorialActive,
        settledLife.completed);

    ar(northwestRegion.discovered,
        northwestRegion.inspected,
        banditCamp.discovered,
        banditCamp.patrolSeen,
        banditCamp.bypassSeen,
        fortress.discovered,
        banditLeader.encountered,
        banditLeader.defeated,
        banditLeader.killRewarded,
        fortressRewards.claimed,
        fortressRewards.recordRead,
        fortressRewards.completed);
    // 굴과 야영지는 고정 슬롯 순서대로 상태를 정리함.
    std::array<int, 4> caveFlags{};
    for (size_t i = 0; i < bearCaves.size() && i < caveFlags.size(); ++i)
    {
        auto& cave = static_cast<int>(i) == activeBearCave ? bearCave : bearCaves[i];
        caveFlags[cave.slot] = (cave.discovered ? 1 : 0) | (cave.cleared ? 2 : 0) | (cave.claimed ? 4 : 0);
    }
    ar(caveFlags);
    for (size_t i = 0; ar.Applying() && i < bearCaves.size() && i < caveFlags.size(); ++i)
    {
        auto& cave = bearCaves[i];
        cave.discovered = (caveFlags[cave.slot] & 1) != 0;
        cave.cleared = (caveFlags[cave.slot] & 2) != 0;
        cave.claimed = (caveFlags[cave.slot] & 4) != 0;
    }
    std::array<int, 12> banditHealth{};
    for (size_t i = 0; i < banditHealth.size() && i < banditCamp.actors.size(); ++i)
        banditHealth[i] = banditCamp.actors[i].health;
    ar(banditHealth);
    for (size_t i = 0; ar.Applying() && i < banditHealth.size() && i < banditCamp.actors.size(); ++i)
        banditCamp.actors[i].health = banditHealth[i];

    ar(northwestTrade.reportedSafe,
        northwestTrade.sampled,
        northwestTrade.known,
        northwestTrade.phase,
        northwestTrade.stop,
        northwestTrade.depotStock,
        northwestTrade.cargo,
        northwestTrade.carried,
        northwestTrade.delivered,
        northwestTrade.report);
    ar(boardRequestStates,
        campStory.flags,
        campStory.priority,
        campStory.promised,
        campStory.ellaBriefed,
        campStory.seonBriefed,
        campGarden.stage,
        campGarden.readyAt);
    for (auto& work : villageWork)
        ar(work.accepted, work.finished);
    ar(marketStory.priority,
        marketStory.metal,
        marketStory.leather,
        marketStory.clinic,
        marketStory.guard,
        marketStory.bought,
        marketStory.helped,
        marketStory.rewarded,
        marketStory.promised,
        marketStory.adelBriefed,
        marketStory.directlySupported);
    ar(settlementStory.priority,
        settlementStory.materials,
        settlementStory.aided,
        settlementStory.returned,
        settlementStory.reunited,
        settlementStory.unloaded,
        settlementStory.repaired,
        settlementStory.reported,
        settlementStory.helped,
        settlementStory.rewarded,
        settlementStory.promised,
        settlementStory.tarenAdvice,
        settlementStory.agreement);
    ar(valleyStory.priority,
        valleyStory.materials,
        valleyStory.reserve,
        valleyStory.seeds,
        valleyStory.harvest,
        valleyStory.water,
        valleyStory.shelter,
        valleyStory.reserveGiven,
        valleyStory.loan,
        valleyStory.repaid,
        valleyStory.rested,
        valleyStory.welcomed,
        valleyStory.hadanBriefed,
        valleyStory.helped,
        valleyStory.promised,
        valleyStory.rewarded);
    ar(lakeEncounter.health,
        lakeEncounter.discovered,
        lakeEncounter.found,
        lakeEncounter.following,
        lakeEncounter.completed,
        lakeEncounter.treated,
        lakeEncounter.trust,
        lakeEncounter.survivor,
        lakeEncounter.memory);
    ar(roadsideParcel.inspected,
        roadsideParcel.metOwner,
        roadsideParcel.reported,
        roadsideParcel.delivered,
        roadsideParcel.ownerHealth);
    ar(villageLinksHelped, villageLinksRewarded, playerVillageCargo);
    for (auto& link : villageLinks)
        ar(link.stage,
            link.cargo,
            link.waitUntil,
            link.escorted,
            link.previous,
            link.playerResponsible,
            link.known,
            link.promised);
    uint32_t npcCount = static_cast<uint32_t>(npcs.size());
    if (!ar.Count(npcCount, 2048))
        return;
    for (uint32_t index = 0; index < npcCount; ++index)
    {
        Npc* npc = index < npcs.size() ? &npcs[index] : nullptr;
        std::string name = npc ? npc->name : "";
        int trust = 0;
        if (npc)
        {
            auto relation = npc->relations.find(-1);
            if (relation != npc->relations.end())
                trust = relation->second;
        }
        int hp = npc ? npc->health : 0, supplies = npc ? npc->supplies : 0, coins = npc ? npc->coins : 0;
        Point position = npc ? npc->position : Point{};
        ar(name, trust, hp, supplies, coins, position);
        if (!ar.Applying() || !npc || name != npc->name)
            continue;
        npc->health = std::max(0, hp);
        npc->supplies = std::max(0, supplies);
        npc->coins = std::max(0, coins);
        if (trust != 0)
            npc->relations[-1] = trust;
        else
            npc->relations.erase(-1);
        if (map.CanOccupy(position))
            npc->position = position;
        npc->route.clear();
        npc->routeIndex = 0;
        npc->timer = static_cast<float>(index % 20) * .05f;
    }
}

void LevelOne::CaptureWorldState()
{
    progress.worldState.clear();
    JourneyArchive archive(progress.worldState, JourneyArchive::Mode::Write);
    ArchiveJourney(archive);
}

bool LevelOne::RestoreWorldState()
{
    if (progress.worldState.empty())
        return false;
    JourneyArchive validator(progress.worldState, JourneyArchive::Mode::Validate);
    ArchiveJourney(validator);
    if (!validator.Complete())
        return false;
    JourneyArchive archive(progress.worldState, JourneyArchive::Mode::Read);
    ArchiveJourney(archive);

    for (auto& cave : bearCaves)
        if (cave.cleared)
        {
            cave.boss.health = 0;
            cave.boss.clip = 5;
            cave.boss.state = WildState::Death;
            cave.boss.age = 10.f;
        }
    if (banditLeader.defeated)
    {
        banditLeader.actor.health = 0;
        banditLeader.actor.state = BanditState::Dead;
        banditLeader.actor.clip = 5;
        banditLeader.actor.age = 10.f;
    }
    for (auto& bandit : banditCamp.actors)
        if (bandit.health <= 0)
        {
            bandit.state = BanditState::Dead;
            bandit.clip = 8;
            bandit.age = 10.f;
            bandit.respawn = 45.f;
        }
    if (northwestTrade.reportedSafe && northwestTrade.placed)
    {
        const bool barrier = SetTradeProp(2, 5);
        const bool sign = SetTradeProp(3, 7);
        northwestTrade.opened = barrier && sign;
    }
    // 중간 이동 경로는 저장된 발 위치에서 다시 계산함.
    if ((journeyStage == JourneyStage::ConvoyGathering || journeyStage == JourneyStage::ConvoyTravel) &&
        !PlanConvoyLeg(convoyJourney.leg))
        PauseConvoyJourney("저장 지점에서 이어갈 행렬 경로를 다시 확인해야 한다.", false);
    if (settlementFinale.acting)
    {
        settlementFinale.acting = false;
        settlementFinale.paused = true;
    }
    return true;
}

void LevelOne::RestoreJourney()
{
    if (!progress.hasWorldSnapshot)
    {
        return;
    }
    journeyStage = static_cast<JourneyStage>(progress.savedJourneyStage);
    const bool restored = RestoreWorldState();
    if (!restored)
    {
        marketRecordRead = journeyStage >= JourneyStage::MarketInquiry;
        marketEvidence = journeyStage >= JourneyStage::RouteLead ? 3u : 0u;
        if (journeyStage >= JourneyStage::PassageReady && checkpoint.placed)
        {
            // 기존 단계에서는 통행 가능 여부만 복원함. 전투·지불·소개 상태의 별도 저장은 추후 연결.
            checkpoint.resolution = 6;
            checkpoint.allowAge = 1.5f;
        }
        if (journeyStage >= JourneyStage::CaravanReunion)
        {
            communityScene.contacted = true;
        }
        if (journeyStage >= JourneyStage::CommunityCouncil)
        {
            communityScene.heardStories = 7u;
            communityScene.storySources.fill("이전 여정의 확인 기록");
        }
        if (journeyStage >= JourneyStage::SurveyReturn)
        {
            settlementSurvey.observed.fill(15u);
            settlementSurvey.termsSources.fill("이전 여정의 조사 기록");
        }
        if (journeyStage >= JourneyStage::DepartureReady)
        {
            departurePreparation.ready = 7u;
            departurePreparation.routeChecked = 63u;
            departurePreparation.sources.fill("이전 여정의 이동 준비 완료 기록 · 세부 경위 미확인");
        }
        if (journeyStage >= JourneyStage::SettlementNegotiation)
        {
            journeyStage = JourneyStage::DepartureReady;
            journal.push_back(
                "이전 협의 단계 기록 · 후보와 조건별 출처가 없어 본대에서 협의안을 다시 대조해야 한다.");
        }
    }
    routeChoice = progress.savedRouteChoice;
    routeInvestigated = progress.savedRouteInvestigated;
    for (int i = 0; i < 3; ++i)
    {
        clues[i] = (progress.savedClueMask & (1 << i)) != 0;
    }
    if (routeChoice >= 0)
    {
        storySites[4] = crossingSites[routeChoice];
        journeyRoute = map.FindPath(storySites[3], storySites[4]);
        auto onward = map.FindPath(storySites[4], storySites[5]);
        journeyRoute.insert(journeyRoute.end(), onward.begin(), onward.end());
    }
    if (journeyStage >= JourneyStage::Reunited)
    {
        journeyRoute.clear();
    }
    Point saved = {progress.savedX, progress.savedY};
    if (CanMoveActor(saved))
        player = camera = saved;
    else
        for (int cell : map.NearbyOpenCells(saved, 8.f))
            if (CanMoveActor(map.Center(cell)))
            {
                player = camera = map.Center(cell);
                break;
            }
    health = progress.savedHealth;
    flowTarget = -1;
    pathTimer = 0;
    if (restored)
        return;
    const char* restoredClues[] = {"꺼진 화덕: 불씨를 옮긴 흔적을 확인했다.",
        "버려진 짐: 피난을 준비한 흔적을 확인했다.",
        "피난 전언: 사람들은 불씨 피난민 캠프로 향했다."};
    for (int i = 0; i < 3; ++i)
    {
        if (clues[i])
        {
            journal.push_back(restoredClues[i]);
        }
    }
    journal.push_back("저장한 여정 복원: " + JourneyObjective());
    for (int village = 0; village < 5; ++village)
    {
        if (progress.townStates[village] > 0)
        {
            journal.push_back(VillageTitle(village) + ": " + VillageQuestStatus(village));
        }
    }
    if (progress.warriorCampCleared)
    {
        journal.push_back(progress.ownsSpear ? "전사 야영지에서 양손창을 획득했다."
                                             : "전사 야영지의 방패병을 물리쳤다. 남겨진 창을 찾을 수 있다.");
    }
}
