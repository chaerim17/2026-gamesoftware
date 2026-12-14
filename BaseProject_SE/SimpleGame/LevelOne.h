#pragma once
#include "LevelMap.h"
#include "PlayerProgress.h"
#include "Ui.h"
#include "NpcWalking.h"
#include "RewardSettings.h"
#include <array>
#include <random>
#include <string>
#include <vector>
#include <map>
#include <deque>
#include <functional>

class LevelOne
{
  public:
    explicit LevelOne(const std::function<void(const char*, float)>& loading = {});
    ~LevelOne();
    void Update(float dt);
    void Render(Renderer& renderer);
    void KeyDown(unsigned char key);
    void KeyUp(unsigned char key);
    void ClearInput();
    std::string MonitorJson() const;
    void AttackAt(Point canvas);
    bool UiClick(Point canvas);
    void UiScroll(int direction);

    void UiPointer(Point canvas)
    {
        uiPointer = canvas;
    }

    bool WantsQuit() const;

    bool WantsFullRestart() const
    {
        return fullRestartRequested;
    }

    void SaveCheckpoint()
    {
        Save();
    }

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
        std::string personalGoal, personalMemory;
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
        int service = 0, direction = 0, walkDiagonal = -1;
        int village = -1;
        int travelVillage = -1, journeyStep = 0;
        int courierPreviousVillage = -1;
        int communityRole = -1, communityStage = 0;
        float gait = 0, timer = 0;
        float nextSocial = 0, routineUntil = 0, contactUntil = 0;
        int lastContact = -2, routinePhase = 0;
        std::array<Point, 4> dailySpots{};
        int dailyStop = 0, dailyVariant = 0;
        bool dailyReady = false;
        Point navigationSample = {};
        float navigationAge = 0;
        int stalledRoutes = 0;
        int guardDuty = 0; // 1 출입구 고정 경계, 2 외곽 순찰
        Point guardStation = {};
        std::array<Point, 4> guardPatrol{};
        int guardStep = 0;
        float guardAttackAge = 10;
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
    void PlaceVillageGuards();

    struct VillageGuardAlert
    {
        Point lastSeen{};
        float until = 0;
    };

    std::array<VillageGuardAlert, 5> villageGuardAlerts{};
    void AlertVillageGuards(int village, Point incident);
    bool PlanVillageGuard(int index, int hostile);
    void UpdateNpcs(float dt);

    struct ResidentTalk
    {
        int speaker = -1, listener = -1;
        float replyAt = 0, nextAt = 0;
        std::string reply;
    };

    std::array<ResidentTalk, 5> residentTalks{};
    size_t residentTalkTurn = 0;
    std::vector<float> residentTalkLastSpoken;
    bool CanResidentsTalk(int speaker, int listener) const;
    int ResidentTalkPartner(int actor) const;
    void StartResidentTalk(int village,
        int speaker,
        int listener,
        const char* line,
        const char* reply,
        bool witnessedAction = false);
    void UpdateResidentTalks();
    void RecordNpcMovement(Npc& npc, Point previous);
    void SetNpcRoutine(int npc);
    void InitializeNpcDaily();
    void SeparateNpcs(float dt);
    Point NpcSpacePoint(int npc, Point center, float radius) const;
    void FinishNpcContact(int npc);
    Point NpcMeetingPoint(int npc, int target) const;
    std::array<int, 10> namedNpcs{};

    struct HometownStory
    {
        std::array<int, 4> actors = {-1, -1, -1, -1};
        unsigned flags = 0;
        int priority = 0, materials = 0, selected = -1;
        float care = 0, salvageWork = 0, repairWork = 0, saveTimer = 0;
        Point worksite = {};
        int laborHunter = -1, laborGatherer = -1;
        int foodCargo = 0, timberCargo = 0, foodStock = 0, timberStock = 0;
        int salvageRemaining = 6, houseJobs = 0, mealsServed = 0;
        float timberWork = 0, houseWork = 0;
        Point timberSite = {};
        std::vector<float> nextMeal;
    } hometown;

    void BeginHometown();
    void SnapshotHometown();
    void UpdateHometown(float dt);
    void MoveHometownNpc(int npc, Point target, float dt);
    bool IsHometownActor(int npc) const;
    bool PlanHometownVisitor(int npc);
    bool PlanHometownLabor(int npc);
    void UpdateHometownLabor(float dt, bool builderBlocked);
    bool InteractHometown(int npc);
    void HometownAction(int action);
    std::string HometownDescription() const;
    void HometownEvent(unsigned flag, int actor, int target, const std::string& text);

    struct CampStory
    {
        std::array<int, 4> actors = {-1, -1, -1, -1};
        unsigned flags = 0;
        int priority = 1, selected = -1, carePatient = -1;
        float care = 0, shortage = 0, escort = 0;
        Point huntingGround = {}, lastScout = {};
        bool ellaBriefed = false, seonBriefed = false, promised = false;
    } campStory;

    struct CampGarden
    {
        enum class Stage
        {
            Dry,
            Growing,
            Harvested,
            Cooking,
            Shared
        };
        Point workPoint{};
        int crop = -1;
        Stage stage = Stage::Dry;
        float readyAt = 0;
    } campGarden;

    void BeginCampGarden();
    bool InteractCampGarden();
    void CampMealAction();
    const char* CampGardenPrompt() const;

    struct VillageWork
    {
        Point site{};
        bool placed = false, accepted = false, finished = false;
    };

    std::array<VillageWork, 3> villageWork{};
    void BeginVillageWork();
    bool InteractVillageWork();
    void AcceptVillageWork(int job);
    int VillageWorkNpc(int job) const;
    const char* VillageWorkResult(int job) const;

    void BeginCampStory();
    bool IsCampActor(int npc) const;
    bool PlanCampNpc(int npc);
    bool CampContact(int npc, int target);
    void UpdateCampStory(float dt);
    bool InteractCampStory(int npc);
    void CampStoryAction(int action);
    std::string CampStoryDescription() const;
    void CampStoryEvent(unsigned flag, int actor, int target, const std::string& text);

    struct MarketStory
    {
        std::array<int, 4> actors = {-1, -1, -1, -1};
        int selected = -1, priority = 1, metal = 2, leather = 2;
        int making = 0, ready = 0, cargo = 0;
        float work = 0, escort = 0;
        Point lastCarrier = {};
        bool clinic = false, guard = false, bought = false, helped = false, rewarded = false,
             promised = false;
        bool adelBriefed = false, directlySupported = false;
    } marketStory;

    void BeginMarketStory();
    bool IsMarketActor(int npc) const;
    bool PlanMarketNpc(int npc);
    bool MarketContact(int npc, int target);
    void UpdateMarketStory(float dt);
    bool InteractMarketStory(int npc);
    void MarketStoryAction(int action);
    std::string MarketStoryDescription() const;

    struct SettlementStory
    {
        std::array<int, 4> actors = {-1, -1, -1, -1};
        std::vector<int> wolves;
        Point site = {}, lastSurvivor = {};
        int selected = -1, priority = 1, materials = 0;
        float repair = 0, escort = 0;
        bool aided = false, returned = false, reunited = false, unloaded = false, repaired = false,
             reported = false;
        bool helped = false, rewarded = false, promised = false, tarenAdvice = false, agreement = false;
    } settlementStory;

    void BeginSettlementStory();
    bool IsSettlementActor(int npc) const;
    bool PlanSettlementNpc(int npc);
    bool SettlementContact(int npc, int target);
    void UpdateSettlementStory(float dt);
    bool InteractSettlementStory(int npc);
    void SettlementStoryAction(int action);
    std::string SettlementStoryDescription() const;

    struct ValleyStory
    {
        std::array<int, 4> actors = {-1, -1, -1, -1};
        int selected = -1, priority = 1, materials = 2, reserve = 2;
        int workKind = 0, seeds = 0, harvest = 0;
        float work = 0, farming = 0, rest = 0, cooperation = 0;
        Point field = {}, waterWork = {}, restSpot = {};
        bool water = false, shelter = false, reserveGiven = false, loan = false, repaid = false;
        bool rested = false, welcomed = false, hadanBriefed = false, helped = false, promised = false,
             rewarded = false;
    } valleyStory;

    void BeginValleyStory();
    bool IsValleyActor(int npc) const;
    bool PlanValleyNpc(int npc);
    bool ValleyContact(int npc, int target);
    void UpdateValleyStory(float dt);
    bool InteractValleyStory(int npc);
    void ValleyStoryAction(int action);
    std::string ValleyStoryDescription() const;

    struct VillageLink
    {
        int courier = -1, sender = -1, receiver = -1;
        int stage = 0, cargo = 0;
        float waitUntil = 0, escorted = 0;
        Point previous = {};
        bool playerResponsible = false, known = false, promised = false;
    };

    std::array<VillageLink, 5> villageLinks{};
    int selectedVillageLink = -1, playerVillageCargo = -1;
    bool villageLinksHelped = false, villageLinksRewarded = false;
    void BeginVillageLinks();
    bool IsVillageCourier(int npc) const;
    bool PlanVillageLink(int npc);
    bool VillageLinkContact(int npc, int target);
    bool DeliverVillageLink(int route, int actor);
    void AcknowledgeVillageLink(int route, int actor);
    void UpdateVillageLinks(float dt);
    bool InteractVillageLink(int npc);
    void VillageLinkAction(int action);
    std::string VillageLinkDescription() const;

    struct NpcAftermath
    {
        bool doanReport = false, complaint = false, restitution = false;
        bool familyVisit = false, valleyReport = false, agreementReported = false;
        bool robbed = false, escortReleased = false;
        std::array<bool, 10> questReports{};
    } npcAftermath;

    bool PlanNpcAftermath(int npc);
    void UpdateNpcAftermath(float dt);
    bool InteractNpcAftermath(int npc);
    void NpcRelationshipEvent(int actor, int target, const std::string& text, int trust);
    bool npcRelationshipPanel = false;
    bool doanDelivered = false;
    void UpdateCommunity();
    void BeginCommunity();
    void SnapshotCommunity();
    bool PlanCommunityNpc(int index);
    bool CommunityContact(int index, int target);
    int NearestNpc() const;

    enum class WolfAttack
    {
        Hunt,
        Windup,
        Charge,
        Recovery
    };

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
        bool caravanWolf = false;
        bool lakeWolf = false;
        bool settlementWolf = false;
        int towerGuard = -1;
        int villageThreat = -1;
        bool villageCredited = false;
        int maxHealth = 0;
        WolfAttack attack = WolfAttack::Hunt;
        float attackTimer = 0;
        Point chargeDirection = {};
        std::vector<Point> retreatRoute;
        size_t retreatStep = 0;
    };

    struct Loot
    {
        Point position;
        int kind = 0;
        int quantity = 1;
        int wildlifeIndex = -1;
    };

    void DropHuntingLoot(Point position, int kind, int quantity, int wildlifeIndex = -1);
    std::string GrantQuestItems(RewardSettings::Items reward);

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
        Story,
        Village,
        VillageBoard,
        NpcPlan,
        Hometown,
        LakeSurvivor,
        CampStory,
        MarketStory,
        SettlementStory,
        ValleyStory,
        VillageLinks,
        WorldMap,
        Checkpoint,
        Records
    };

    enum class JourneyStage
    {
        Ruins,
        Witness,
        Crossing,
        Camp,
        Arrival,
        Reunited,
        MarketTrail,
        MarketInquiry,
        RouteLead,
        PassageReady,
        CaravanReunion,
        CommunityCouncil,
        SettlementSurvey,
        SurveyReturn,
        JourneyPreparation,
        DepartureReady,
        SettlementNegotiation,
        SettlementPlanReady,
        ConvoyGathering,
        ConvoyTravel,
        ConvoyRest,
        ConvoyArrival,
        TemporaryStayReady,
        SettlementPledge,
        EmberTransfer,
        HearthSteady,
        JourneyComplete
    };

    JourneyStage journeyStage = JourneyStage::Ruins;
    std::array<Point, 10> storySites{};
    bool marketRecordRead = false;
    unsigned marketEvidence = 0; // 1 거래 기록·증언, 2 출입 기록·위험 제보
    void LearnCaravanDeparture(const std::string& source);
    void LearnMarketEvidence(unsigned evidence, const std::string& source);
    void ResolveMarketInquiry();

    struct Checkpoint
    {
        bool placed = false, discovered = false, hostile = false;
        bool introduction = false, approached = false, flankSeen = false;
        int facing = 0, pending = 0, resolution = 0;
        float allowAge = 0;
        Point center = {}, right = {1, 0}, forward = {0, -1};
        Point entrance = {}, exit = {}, camp = {}, sign = {};
        std::array<Point, 2> guards{};
        std::array<Point, 2> aims{};
        std::array<int, 2> health = {100, 85};
        std::array<int, 2> attackState{};
        std::array<float, 2> attackAge{}, flash{}, gait{};
        std::array<int, 2> walkDiagonals{{-1, -1}}, moveFacings{};
        std::array<bool, 2> walking{};
        std::vector<Point> trail;
    } checkpoint;

    void BeginCheckpoint();
    Point CheckpointPoint(float x, float y) const;
    Point CheckpointLocal(Point position) const;
    bool CheckpointCanOccupy(Point position, bool ignoreGuard) const;
    void UpdateCheckpoint(float dt);
    void HurtCheckpoint();
    bool InteractCheckpoint();
    void CheckpointAction(int action);
    void ResolveCheckpoint(int result);
    void AdvanceCheckpointJourney();
    void DrawCheckpoint(Renderer& renderer, int index);

    struct SceneProp
    {
        Point position = {};
        int asset = 0, direction = 0;
    };

    struct CommunityScene
    {
        bool placed = false, discovered = false;
        bool contacted = false;
        unsigned heardStories = 0;
        int surveyFirst = 0;
        std::array<std::string, 3> storySources{};
        Point center = {}, entrance = {};
        std::array<Point, 8> homes{}, positions{}, targets{};
        std::array<int, 8> health{}, clips{}, directions{}, stops{};
        std::array<int, 8> diagonals{{-1, -1, -1, -1, -1, -1, -1, -1}};
        std::array<float, 8> ages{}, gait{}, waits{};
        std::array<bool, 8> recognized{}, afraid{};
        std::array<std::vector<Point>, 8> routes;
        std::array<size_t, 8> routeSteps{};
        std::vector<SceneProp> props;
    } communityScene;

    std::vector<SceneProp> lakeScenery;
    void BeginCommunityScene();
    void BeginLakeScenery();
    void PlaceSceneProp(const SceneProp& prop, bool solid);
    bool ScenePropFits(const SceneProp& prop) const;
    void UpdateCommunityScene(float dt);
    bool InteractCommunityScene();
    void HurtCommunityScene();
    bool CommunityCanOccupy(Point position, bool ignoreActors) const;
    void DrawCommunityScene(Renderer& renderer, int index);
    void AdvanceCommunityReunion();
    void RecordCommunityStory(int actor, const std::string& source);
    void ReadCommunityRecord();
    std::string CommunityReunionText(int actor) const;
    void OpenCommunityCouncil();
    void ChooseCommunitySurvey(int choice);

    struct SurveySite
    {
        bool placed = false;
        Point position = {}, inspect = {};
        int asset = 0;
    };

    struct SurveyGuide
    {
        Point position = {}, target = {};
        int health = 100, stop = 0, clip = 0, facing = 0, walkDiagonal = -1;
        bool placed = false, afraid = false;
        float age = 0, gait = 0, wait = 4;
        std::vector<Point> route;
        size_t step = 0;
    };

    struct SettlementInvestigation
    {
        std::array<std::array<SurveySite, 5>, 2> sites{};
        std::array<SurveyGuide, 2> guides{};
        std::array<unsigned, 2> observed{};
        std::array<std::array<std::string, 3>, 2> notes{};
        std::array<std::string, 2> termsSources{};
        std::array<bool, 2> directTerms{};
        bool reportedDirect = false;
        bool reportKnown = false;
    } settlementSurvey;

    void BeginSettlementSurvey();
    void UpdateSettlementSurvey(float dt);
    void AdvanceSettlementSurvey();
    bool InteractSettlementSurvey();
    void RecordSettlementObservation(int region, int category);
    void RecordSettlementTerms(int region, const std::string& source, bool direct);
    void ReportSettlementSurvey(bool direct);
    std::string SettlementReportText() const;
    Point SettlementSurveyTarget() const;
    std::string SettlementSurveyObjective() const;
    void DrawSettlementSurvey(Renderer& renderer, int index);
    bool SurveyCanOccupy(Point position, bool ignoreActors) const;
    void HurtSurveyGuides();

    struct DeparturePreparation
    {
        std::array<SurveySite, 10> sites{};
        std::array<std::vector<Point>, 2> routes;
        unsigned ready = 0, routeChecked = 0;
        int choosing = -1, working = -1;
        float workAge = 0;
        bool reportedDirect = false, reportKnown = false;
        std::array<std::string, 3> sources{};
    } departurePreparation;

    void BeginDeparturePreparation();
    bool InteractDeparturePreparation();
    void ChooseDeparturePreparation(int action);
    void UpdateDeparturePreparation(float dt);
    void ReportDeparturePreparation(bool direct);
    bool DepartureAreaSafe(Point point) const;
    bool DepartureRoutesReady() const;
    std::string DeparturePreparationText() const;
    std::string DeparturePreparationObjective() const;
    Point DeparturePreparationTarget() const;
    void DrawDeparturePreparation(Renderer& renderer, int index);

    struct SettlementCouncil
    {
        std::array<SurveySite, 6> sites{};
        unsigned heard = 0, unavailable = 0;
        int candidate = 0, menu = 0, menuRegion = -1, speaker = -2;
        std::array<unsigned, 2> terms{}, directTerms{};
        std::array<bool, 2> accepted{};
        std::array<std::array<std::string, 4>, 2> sources{};
        bool reportedDirect = false, reportKnown = false;
    } settlementCouncil;

    void BeginSettlementCouncil();
    bool InteractSettlementCouncil();
    void HearSettlementOpinion(int actor);
    bool SettlementOpinionsReady() const;
    bool AtSettlementCouncil() const;
    void OpenSettlementCouncil();
    void OpenSettlementNegotiation(int region, int speaker);
    bool SettlementSpeakerPresent(int region, int speaker) const;
    void ChooseSettlementCouncil(int action);
    void ReportSettlementPlan(bool direct);
    std::string SettlementCouncilText() const;
    std::string SettlementCouncilObjective() const;
    Point SettlementCouncilTarget() const;
    void DrawSettlementCouncil(Renderer& renderer, int index);

    struct ConvoyJourney
    {
        std::array<SurveySite, 7> sites{};
        unsigned answered = 0, participants = 0, hostMask = 0;
        int candidate = 0, hostRegion = -1, hostSpeaker = -2;
        int menu = 0, actor = -1, leg = 0, resumeStage = 0, menuRegion = -1, menuSpeaker = -2;
        bool transport = false, pickup = false, plannedRest = false, arrivalHost = false;
        bool arrived = false;
        float restAge = 0, stalledAge = 0;
        Point pickupOrigin = {};
        std::array<Point, 8> targets{};
        std::array<std::vector<Point>, 8> routes;
        std::array<size_t, 8> steps{};
        std::array<int, 8> facing{};
        std::array<bool, 8> walking{};
        std::string hostSource, pauseReason;
    } convoyJourney;

    void BeginConvoyJourney();
    void ResetConvoyPlan();
    bool InteractConvoyJourney();
    void OpenConvoyJourney();
    void OpenConvoyConsent(int actor);
    void OpenConvoyHost(int region, int speaker);
    void ChooseConvoyJourney(int action);
    bool ConvoyParticipantsReady() const;
    bool ConvoyHostPresent(int region, int speaker) const;
    bool ConvoyHostValid() const;
    bool ConvoyMember(int actor) const;
    bool ConvoyFootprint(Point point) const;
    bool ConvoySafe() const;
    Point ConvoyGround(Point wanted, float spacing, int actor) const;
    std::vector<Point> FindConvoyPath(Point start, Point finish, bool stretcher) const;
    bool PlanConvoyLeg(int leg);
    void PauseConvoyJourney(const std::string& reason, bool planned);
    void UpdateConvoyJourney(float dt);
    bool DrawConvoyMember(Renderer& renderer, int actor);
    void DrawConvoyJourney(Renderer& renderer, int index);
    std::string ConvoyJourneyText() const;
    std::string ConvoyJourneyObjective() const;
    Point ConvoyJourneyTarget() const;

    struct SettlementFinale
    {
        std::array<SurveySite, 10> sites{};
        unsigned answered = 0, settlers = 0, hostTerms = 0;
        int menu = 0, actor = -1, speaker = -2, hostSpeaker = -2;
        int emberSource = 0, performer = -1, fire = 0, working = -1;
        float age = 0, workAge = 0;
        bool toolsReady = false, lifeReady = false, acting = false, paused = false;
        std::vector<Point> route;
        size_t step = 0;
        std::string hostSource, ending;
    } settlementFinale;

    void BeginSettlementFinale();
    bool InteractSettlementFinale();
    bool FinaleHostValid() const;
    bool FinalePeopleReady() const;
    bool AtFinaleSite(int slot) const;
    bool AtFinalePerson(int actor) const;
    void OpenSettlementFinale();
    void OpenFinalePerson(int actor);
    void OpenFinaleHost(int speaker);
    void ChooseSettlementFinale(int action);
    bool StartFinaleFire();
    void UpdateSettlementFinale(float dt);
    void CompleteSettlementFinale();
    bool DrawFinaleMember(Renderer& renderer, int actor);
    void DrawSettlementFinale(Renderer& renderer, int index);
    std::string SettlementFinaleText() const;
    std::string SettlementFinaleObjective() const;
    Point SettlementFinaleTarget() const;

    struct SettledRoutine
    {
        std::vector<Point> route;
        size_t step = 0;
        Point target = {};
        int stop = -1, activity = -1, facing = 0;
        float age = 0, wait = 5, elevation = 0, stalled = 0;
        bool walking = false;
    };

    struct SettledLife
    {
        std::array<SurveySite, 10> sites{};
        std::array<SettledRoutine, 8> routines{};
        unsigned seen = 0, ready = 0, campSeen = 0, knownDeaths = 0, seenLiving = 0;
        bool memorialActive = false, completed = false;
        int working = -1, menu = 0;
        float workAge = 0;
    } settledLife;

    void BeginSettledLife();
    bool SettledResident(int actor) const;
    bool AtSettledSite(int slot) const;
    void RecordSettledActivity(int slot);
    void OpenSettledEpilogue();
    void OpenSettledPerson(int actor);
    void ChooseSettledEpilogue(int action);
    bool InteractSettledLife();
    void UpdateSettledLife(float dt);
    bool DrawSettledMember(Renderer& renderer, int actor);
    void DrawSettledLife(Renderer& renderer, int index);
    std::string SettledEpilogueText() const;
    std::string SettledLifeObjective() const;
    Point SettledLifeTarget() const;
    enum class WildState
    {
        Idle,
        Walk,
        Escape,
        Warning,
        Chase,
        Windup,
        Strike,
        Recovery,
        Hit,
        Death,
        Return
    };

    struct WildAnimal
    {
        Point home = {}, position = {}, target = {}, attackAim = {0, 1};
        int species = 0, health = 0, clip = 0, facing = 0, attackKind = 0, sequence = 0;
        int denCave = -1;
        WildState state = WildState::Idle;
        float age = 0, gait = 0, cooldown = 0, flash = 0, repath = 0, respawn = 0;
        bool provoked = false, hit = false;
        Point spawnAnchor = {};
        float harvestedAge = -1.f;
        std::vector<Point> route;
        size_t step = 0;
    };

    struct BearCave
    {
        int slot = 0;
        bool placed = false, inside = false, cleared = false, claimed = false, discovered = false;
        float elapsed = 0;
        Point position = {}, inspect = {}, returnPoint = {};
        WildAnimal boss;
    } bearCave;

    std::vector<BearCave> bearCaves;
    int activeBearCave = -1;

    std::vector<WildAnimal> wildlife;

    std::vector<SceneProp> wildlifeProps;
    void BeginWildlife();

    struct NorthwestRegion
    {
        bool placed = false;
        bool outpostReady = false, discovered = false;
        unsigned inspected = 0;
        std::array<Point, 5> inspections{};
        std::array<bool, 5> inspectionAvailable{};
        std::vector<SceneProp> props;
        Point center = {}, entrance = {};
        std::array<Point, 4> sites{}, halfSizes{};
        std::vector<Point> approach;
        std::vector<std::vector<Point>> paths;
    } northwestRegion;

    struct NorthwestTrade
    {
        bool placed = false, reportedSafe = false, opened = false, sampled = false, known = false;
        int phase = 0, scout = -1, merchant = -1, stop = 0;
        int depotStock = 3, cargo = 0, carried = 0, delivered = 0;
        float work = 0, sample = 0, refresh = 0;
        Point hub = {}, load = {};
        std::array<Point, 2> posts{};
        std::array<Point, 3> checks{};
        std::vector<SceneProp> props;
        std::vector<int> obstacles;
        std::string report = "북서 길목의 새 소식을 기다리고 있다.";
    } northwestTrade;

    void BeginNorthwestTrade();
    void UpdateNorthwestTrade(float dt);
    bool PlanNorthwestTrade(int npc);
    bool InteractNorthwestTrade();
    bool NorthwestTradeCleared() const;
    bool TradeThreat(Point point, float range = 10) const;
    bool SetTradeProp(int slot, int asset);
    void DrawTradeProp(Renderer& renderer, int slot);
    const char* TradeStatus() const;

    void BeginNorthwestRegion();
    void BeginNorthwestOutpost();
    void UpdateNorthwestOutpost();
    int NearbyNorthwestInspect() const;
    bool InteractNorthwestOutpost();
    void DrawNorthwestOutpost(Renderer& renderer, int index);

    struct FortressFoundation
    {
        Point position, half;
        float angle;
    };

    struct FortressState
    {
        bool placed = false, connected = false, discovered = false;
        Point origin = {}, front = {}, forest = {}, merge = {}, gate = {}, inside = {}, courtyard = {},
              arena = {}, retreat = {};
        std::vector<SceneProp> props;
        std::vector<FortressFoundation> foundations;
        std::vector<Point> frontPath, interiorPath, retreatPath, forestPath;
    } fortress;

    void BeginFortress();
    void LinkFortressRoutes();
    void UpdateFortress();
    void DrawFortress(Renderer& renderer, int index);
    enum class FortressProgress
    {
        Unseen,
        Found,
        Leader,
        Reward,
        Complete
    };
    bool NorthwestKnown(int site) const;
    FortressProgress NorthwestProgress() const;
    const char* NorthwestStatus() const;
    const char* NorthwestHint() const;
    void DiscoverBanditLeader();
    void DrawNorthwestMapMarker(Renderer& renderer, Point position, int site, bool compact) const;
    void DrawNorthwestHud(Renderer& renderer) const;
    void DrawNorthwestJournal(Renderer& renderer) const;
    bool NorthwestReserved(Point point, float margin = 0) const;
    enum class BanditState
    {
        Idle,
        Alert,
        Chase,
        Prepare,
        Strike,
        Recover,
        Hit,
        Return,
        Dead,
        Patrol
    };

    struct BanditActor
    {
        Point position = {}, home = {}, returnPoint = {}, leashCenter = {};
        BanditState state = BanditState::Idle;
        int health = 0, clip = 0, facing = 0, walkDiagonal = -1;
        float age = 0, gait = 0, cooldown = 0, repath = 0, flash = 0, respawn = 0;
        bool attackHit = false, walking = false;
        bool patrol = false;
        int patrolStop = 0, patrolHomeStop = 0, patrolDirection = 1;
        float patrolWait = 0;
        std::vector<Point> route;
        size_t step = 0;
    };

    struct BanditLeader
    {
        bool placed = false, encountered = false, defeated = false, killRewarded = false;
        int attack = 0, sequence = 0;
        BanditActor actor;
    } banditLeader;

    struct FortressRewards
    {
        bool placed = false, chestReady = false, recordReady = false;
        bool claimed = false, recordRead = false, completed = false;
        Point chest = {}, inspect = {}, approach = {}, record = {}, recordInspect = {};
    } fortressRewards;

    void BeginFortressRewards();
    int NearbyFortressReward() const;
    bool InteractFortressRewards();
    void RewardBanditLeader();
    void DrawFortressReward(Renderer& renderer, int index);
    void BeginBanditLeader();
    void UpdateBanditLeader(float dt);
    void HurtBanditLeader();
    void MoveBanditLeader(Point goal, float speed, float dt);
    bool LeaderCanOccupy(Point point, bool ignoreActors) const;
    bool LeaderThreatNear(Point point) const;
    void DrawBanditLeader(Renderer& renderer);

    struct BanditCamp
    {
        bool placed = false, discovered = false;
        Point origin = {}, entrance = {}, exit = {};
        std::vector<SceneProp> props;
        std::vector<BanditActor> actors;
        std::vector<SceneProp> routeProps;
        std::vector<Point> patrolPath, patrolStops, bypass;
        bool patrolSeen = false, bypassSeen = false;
    } banditCamp;

    void BeginBanditCamp();
    void BeginBanditRoutes();
    void UpdateBanditRoutes();
    void DrawBanditRouteProp(Renderer& renderer, int index);
    void UpdateBanditCamp(float dt);
    void SetBanditState(BanditActor& actor, BanditState state, int clip);
    void MoveBandit(BanditActor& actor, Point goal, float speed, float dt);
    bool BanditCanOccupy(Point point, bool ignoreActors) const;
    bool BanditThreatNear(Point point) const;
    void HurtBandits();
    void DrawBanditCamp(Renderer& renderer, int index);
    bool WildlifeHomeFits(Point point) const;
    bool WildlifeCanOccupy(Point point, bool ignoreAnimals) const;
    bool WildlifeThreatNear(Point point) const;
    void SetWildState(WildAnimal& animal, WildState state, int clip);
    float MoveWildAnimal(WildAnimal& animal, Point target, float speed, float dt);
    void TickWildAnimal(WildAnimal& animal, float dt);
    void UpdateWildlife(float dt);
    void HurtWildlife();
    void DefeatWildlife(WildAnimal& animal);
    void DrawWildlife(Renderer& renderer, int index);
    void DrawWildlifeProp(Renderer& renderer, int index);
    bool InteractBearCave();
    void EnterBearCave();
    void ExitBearCave();
    bool CaveCanOccupy(Point point, bool actors) const;
    bool CaveClearLine(Point from, Point to) const;
    void DrawBearCave(Renderer& renderer);
    void DrawBearCaveHud(Renderer& renderer);
    std::array<bool, 3> clues{};
    std::array<Point, 2> crossingSites{};
    std::vector<Point> journeyRoute;

    struct JourneyTrail
    {
        std::vector<Point> path, points, directions;
    };

    std::array<JourneyTrail, 8> journeyTrails;
    Point journeyTrailDestination = {};
    int journeyTrailStage = -1;
    float journeyTrailRefresh = 0;

    struct RoadsideParcel
    {
        int ownerHealth = 55;

        Point OwnerPosition() const
        {
            return {shelter.x + .4f, shelter.y - .4f};
        }

        Point clue{}, shelter{}, delivery{};
        std::vector<Point> trail;
        bool placed = false, inspected = false, metOwner = false, reported = false, delivered = false;
    } roadsideParcel;

    void BeginRoadsideParcel();
    bool InteractRoadsideParcel();
    void HurtRoadsideOwner();
    void DrawRoadsideParcel(Renderer& r, int item);
    void BuildJourneyTrails();

    struct JourneyStop
    {
        Point position;
        std::string name;
        int kind = 0, index = 0;
        bool visited = false;
    };

    std::vector<JourneyStop> journeyStops;
    int journeyStop = -1, journeyStopStage = -1, journeyStopCount = 0;
    unsigned journeyAidReports = 0;
    float journeyStopRefresh = 0;
    bool journeyStopRouting = false;
    void BeginJourneyStops();
    void UpdateJourneyStops(float dt);
    bool JourneyStopFinished(const JourneyStop& stop) const;
    int JourneyConversationTarget() const;
    Point GuidedJourneyDestination() const;
    std::string GuidedJourneyObjective() const;
    bool JourneyCampAid() const;
    bool JourneyMarketAid() const;
    std::string JourneyAidSummary() const;
    std::string JourneyRequestText() const;
    bool InteractJourneyAid();
    void PrepareJourneyTrail(JourneyTrail& trail);
    void UpdateJourneyTrails(float dt);
    int ActiveJourneyTrail() const;
    Point JourneyDestination() const;
    void DrawJourneyTrail(Renderer& renderer, int index);
    std::vector<Point> bypassTrail, bypassTrailDirections;
    std::vector<std::vector<Point>> bypassRoutes;
    std::vector<bool> bypassTrailSeen;
    void BuildBypassTrail();
    void UpdateBypassTrail();
    std::vector<std::string> journal;
    std::string storyTitle, storyText;
    int routeChoice = -1;
    bool choosingRoute = false;
    bool choosingCouncil = false;
    bool surveyReportPanel = false;
    bool routeInvestigated = false;
    enum class CaravanStage
    {
        Absent,
        Blocked,
        Travelling,
        Arrived,
        Failed
    };

    struct CaravanEncounter
    {
        CaravanStage stage = CaravanStage::Absent;
        Point site = {}, cart = {};
        int merchant = -1;
        std::vector<int> wolves;
        std::vector<Point> route, cartRoute;
        size_t routeStep = 0, cartStep = 0;
        bool discovered = false;
        bool helped = false;
    } caravan;

    struct VillageActivity
    {
        Point facility = {};
        int building = -1;
        std::array<Point, 3> spawns{};
        bool placed = false;
    };

    std::array<VillageActivity, 5> villageActivities{};
    int selectedVillage = -1;
    void BeginVillageActivities();
    void SpawnVillageThreats(int village);
    void UpdateVillageActivities();
    int NearbyVillageFacility() const;
    std::array<Point, 5> villageBoards{};
    unsigned placedVillageBoards = 0;

    struct BoardRequest
    {
        const char* title;
        int herbs, hides, salvage;
    };

    static const BoardRequest& VillageBoardRequest(int village, int slot);
    std::array<std::array<int, 2>, 5> boardRequestStates{};
    void VillageBoardAction(int action);
    void AcceptVillageCommission(int village);
    void BeginVillageBoards();
    int NearbyVillageBoard() const;
    bool InteractVillageBoard();
    bool InteractVillageFacility();
    void VillageAction(int action);
    std::string VillageTitle(int village) const;
    std::string VillageDescription(int village) const;
    bool VillageQuestReady(int village) const;
    std::string VillageQuestStatus(int village) const;

    enum class SupplyPhase
    {
        Preparing,
        Assembling,
        Travelling,
        Returning,
        Completed,
        Robbed,
        Failed
    };

    struct SupplyStory
    {
        std::array<int, 3> actors = {-1, -1, -1};
        std::array<int, 3> memories{};
        std::array<float, 3> attackAges = {10, 10, 10};
        std::array<int, 3> attackFaces{};
        SupplyPhase phase = SupplyPhase::Preparing;
        Point ambush = {}, hideout = {};
        float timer = 0, banditTimer = 0, escortDistance = 0, awayTime = 0, riskWait = 0;
        int cargo = 0, campStock = 0, banditState = 0, deposit = 0;
        bool promised = false, helped = false, broken = false, appeased = false;
        bool rewarded = false, known = false, delivered = false, reserved = false;
    } supplyStory;

    int selectedStoryActor = -1;
    float storySaveTimer = 0;
    bool IsStoryActor(int npc) const;
    void BeginNpcStory();
    void UpdateNpcStory(float dt);
    void MoveStoryActor(int actor, Point target, float dt);
    void RememberStory(int actor, int memory);
    void MarkStoryAttack(int actor, Point target);
    void SetSupplyPhase(SupplyPhase phase, const std::string& reason);
    void SnapshotNpcStory();
    bool InteractNpcStory(int npc);
    void NpcStoryAction(int action);
    std::string NpcStoryDescription(int actor) const;
    std::string NpcSpokenLine(int index) const;
    std::string NpcConversationText(int index) const;

    struct Landmark
    {
        Point position = {}, entrance = {}, exit = {};
        bool placed = false;
    };

    std::array<Landmark, 3> landmarks{};
    float lookoutElevation = 0, lookoutTravel = 0, explorationSaveTimer = 0;
    int lookoutDirection = 0, lastMapCell = -1;
    bool explorationDirty = false;

    struct LakeEncounter
    {
        int health = 60;
        bool placed = false, discovered = false, found = false, following = false, completed = false;
        Point camp = {}, survivor = {}, destination = {}, inspect = {};
        std::vector<Point> traces, route;
        size_t routeStep = 0;
        float routeTimer = 0, gait = 0;
        int direction = 0, waiting = 0, walkDiagonal = -1;
        bool walking = false, treated = false, settled = false;
        float care = 0, routineUntil = 0, newsTimer = 0;
        int routineStop = 0, newsId = 0, trust = 5;
        std::array<Point, 3> routineSpots{};
        std::vector<int> informed;
        std::string memory = "당신이 호숫가에서 저를 찾아 고향까지 데려와 주었어요.";
    } lakeEncounter;

    void BeginLakeEncounter();
    void UpdateLakeEncounter(float dt);
    bool InteractLakeEncounter();
    void HurtLakeSurvivor();
    void DrawLakeEncounter(Renderer& renderer, int part, int index = 0);
    void MoveLakeSurvivor(Point target, float dt);
    void UpdateLakeVillageLife(float dt);
    bool CareLakeSurvivor(int healer, float dt);
    void LakeSurvivorAction(int action);
    std::string LakeSurvivorDescription() const;

    void BeginExploration();
    void UpdateExploration(float dt);
    bool UpdateLookoutMovement(float dt);
    bool PlayerOnLookout() const;
    bool InteractExploration();
    int NearbyLandmark() const;
    bool MapExplored(Point position) const;
    Point RespawnPoint() const;
    Color RegionGroundColor(Point position, Color base) const;
    void DrawLookout(Renderer& renderer);

    enum class GuardState
    {
        Guarding,
        Windup,
        Strike,
        Recovering,
        Returning
    };

    struct WarriorCamp
    {
        bool placed = false, discovered = false, walking = false;
        Point site = {}, guard = {}, aim = {1, 0};
        std::vector<Point> breadcrumbs, route;
        size_t routeStep = 0;
        int health = 110, walkDiagonal = -1, moveFacing = 0;
        float timer = 0, attackAge = 10, gait = 0, flash = 0, pathTimer = 0;
        GuardState state = GuardState::Guarding;
        bool struck = false;
    } warriorCamp;

    void BeginWarriorCamp();
    void UpdateWarriorCamp(float dt);
    void HurtCampGuard();
    bool InteractWarriorCamp();

    Point dodgeDirection = {};
    float dodgeTime = 0, dodgeCooldown = 0;
    void BeginCaravan();
    void UpdateCaravan(float dt);
    void UpdateCaravanWolf(Enemy& enemy, float dt);
    void StartDodge();
    bool CanMoveActor(Point position, bool ignoreGuard = false) const;
    bool CombatClearLine(Point from, Point to) const;
    Point MoveCombatActor(Point position, Point direction, float distance, bool ignoreGuard = false) const;
    void BeginJourney();
    void ChooseJourneyRoute(int choice);
    bool InteractJourney();
    int NearbyStorySite() const;
    bool StorySiteActive(int site) const;
    Point JourneyTarget() const;
    std::string JourneyObjective() const;
    void OpenStory(const std::string& title, const std::string& text);
    void RestartWorld(const std::function<void(const char*, float)>& loading = {});
    void RestoreJourney();
    template <class Archive> void ArchiveJourney(Archive& archive);
    bool RestoreWorldState();
    void CaptureWorldState();
    bool fullRestartRequested = false, confirmFullRestart = false;
    void StartAttack();
    void EquipWeapon(int slot);
    bool WeaponHits(Point target) const;
    bool WeaponHitsPerson(Point target) const;
    void ResolveAttack();
    void UpdateEnemies(float dt);
    void Defeat(Enemy& enemy);
    void Interact();
    void Heal();
    void UseFieldPouch();
    std::vector<int> InventoryItems() const;
    void Save();
    void Respawn();
    void Notice(const std::string& text);
    void ShowPopup(Point position, const std::string& text, Color color);
    Point Project(Point world, float height = 0) const;
    Point World(Point canvas) const;
    bool Visible(Point world, float margin = 150) const;
    static float Distance(Point a, Point b);
    static Point Normalize(Point value);
    void DrawWorld(Renderer& renderer);
    void DrawPlayer(Renderer& renderer);
    void DrawHud(Renderer& renderer);
    void DrawMap(Renderer& renderer);
    void DrawWorldMap(Renderer& renderer);
    void DrawPanels(Renderer& renderer);

    struct UiChoice
    {
        unsigned char key;
        std::string label, unavailable;
    };

    struct UiConversation
    {
        std::string title, body;
        std::vector<UiChoice> choices;
        bool investigation = false;
    };

    struct UiQuest
    {
        int id;
        std::string title, objective, detail;
        Point target;
        bool complete = false, hasTarget = true;
    };

    struct UiRecord
    {
        std::string title, text;
    };

    struct UiHit
    {
        Ui::Bounds bounds;
        int command;
    };

    struct UiSpeech
    {
        int actor;
        std::string text;
        float until;
        int partner;
    };

    std::vector<UiSpeech> uiSpeech;
    std::vector<UiRecord> uiRecords;
    std::vector<UiHit> uiHits;
    Point uiPointer = {-1, -1};
    Ui::Bounds uiTrackerBounds = {-1, -1, 0, 0};
    Ui::ListState uiQuestList, uiRecordList, uiItemList, uiChoiceList;
    int uiPage = 0, uiPages = 1, uiDetailLine = 0, uiDetailMax = 0;
    int uiResumePage = -1;
    int uiCategory = 0, uiQuestFilter = 0, uiTrackedQuest = -1;
    std::string uiSignature;
    Panel uiLastPanel = Panel::None;
    Panel uiRecordReturn = Panel::None;
    bool uiSpokenStory = false, uiApplyingChoice = false;
    std::string uiFeedback;
    UiConversation UiDialogue() const;
    std::vector<UiQuest> UiQuests(bool details = true) const;
    bool UiConversationOpen() const;
    bool HandleUiKey(unsigned char& key);
    void UiCommand(int command);
    void DrawUiChrome(Renderer& r, const std::string& title);
    void DrawUiDialogue(Renderer& r);
    void DrawUiJournal(Renderer& r);
    void DrawUiInventory(Renderer& r);
    void DrawUiStats(Renderer& r);
    void DrawUiRecords(Renderer& r);
    void DrawUiHelp(Renderer& r);
    void DrawUiAmbient(Renderer& r);
    void UiAmbientLine(int actor, const std::string& text, float duration = 6.f, int partner = -1);
    void UiAddRecord(const std::string& title, const std::string& text);
    void OpenDialogue(const std::string& speaker, const std::string& text);
    bool UiTrackedTarget(Point& target) const;
    std::vector<Point> questApproachPath;
    Point questApproachGoal{}, questApproachOrigin{};
    int questApproachId = -1;
    float questApproachRefresh = 0;
    void UpdateQuestApproach(float dt);
    bool QuestApproach(Point goal, Point& next, const char*& label) const;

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
    Panel mapReturnPanel = Panel::None;
    int health = 100;
    int facing = 0, attackFacing = 0;
    int walkDiagonal = -1; // Screen directions: SW=0, SE=1, NE=2, NW=3; cardinal=-1.
    float clock = 0;
    float walkPhase = 0;
    float attackAge = 10;
    float attackCooldown = 0;
    float attackInputBuffer = 0;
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
