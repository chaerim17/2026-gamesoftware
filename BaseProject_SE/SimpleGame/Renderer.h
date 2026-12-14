#pragma once
#include <array>
#include <vector>
#include <string>
#include <GL/glew.h>

struct Point
{
    float x, y;
};

struct Color
{
    float r, g, b, a;

    Color(float red, float green, float blue, float alpha = 1.f) : r(red), g(green), b(blue), a(alpha)
    {
    }
};
enum class Material
{
    Solid = 0,
    Grass = 1,
    Dirt = 2,
    Stone = 3,
    Water = 4,
    Shadow = 5,
    Wood = 6,
    Thatch = 7,
    Sprite = 8,
    Font = 9,
    Flame = 10,
    Resource = 11,
    ResourceFlash = 12,
    PlayerDiagonal = 13,
    PlayerDiagonalFlash = 14
};

enum class ModelKind
{
    Pine,
    Rock,
    Boar,
    Wolf,
    Deer,
    Supply,
    Cabin,
    Camp,
    Table,
    Stool,
    GrassClump,
    Tent,
    StoryHearth,
    StoryBaggage,
    StoryMarker,
    StorySatchel,
    StorySupplies,
    StoryCampsite,
    StoryBrazier,
    StoryBurnedHouse,
    StoryFenceCart,
    StoryTent,
    GroundSword,
    GroundSpear,
    Watchtower,
    VillageHomeA,
    VillageHomeB,
    VillageCarpenter,
    VillageClinic,
    VillageDistribution,
    VillageKitchen,
    VillageForge,
    VillageDepot,
    VillagePatchA,
    VillagePatchB,
    VillageLeather,
    VillageGuardPost,
    VillageStoneA,
    VillageStoneB,
    VillageGranary,
    VillageRuinWall,
    VillageRuinDoor,
    VillageRuinBase,
    VillageStallSmall,
    VillageStallWide,
    VillageStallCorner,
    VillageChannel,
    VillageChannelCurve,
    VillageChannelBranch,
    VillageSluice,
    VillageFence,
    VillageFenceShort,
    VillageGate,
    VillageFenceBroken,
    VillageFenceCorner,
    VillageStoneWall,
    VillageStoneCurve,
    VillageStoneEnd,
    VillageStoneGap,
    VillagePartition,
    VillageLaundry,
    VillageCanopy,
    VillageHerbBench,
    VillageWoodBench,
    VillageGrainBench,
    VillageFieldEmpty,
    VillageFieldYoung,
    VillageFieldMature,
    VillageGuardShelter,
    VillageStorage,
    VillageDining,
    VillageHouseFrame,
    VillageScaffolding,
    VillageFamilyTent,
    VillageSleepingAwning,
    VillageInn,
    VillageScaleCounter,
    VillageWell,
    VillageBarn,
    VillageDryingRack,
    VillageHall,
    VillagePalisade,
    VillagePalisadeCorner,
    VillagePalisadeEnd,
    VillagePalisadeBroken,
    VillageEntryGate,
    VillagePenFence,
    VillagePenShort,
    VillagePenGate,
    VillageFeedingTrough,
    VillageWaterTrough,
    VillageLaundryRack,
    VillageJarStand,
    VillageWoodpile,
    VillageCartWheel,
    VillageBasket,
    VillageLifeHomeRebuildYard,
    VillageLifeHomeRepairHouseKitRuin,
    VillageLifeHomeRepairHouseKitBraced,
    VillageLifeHomeRepairHouseKitRepaired,
    VillageLifeHomeHuntersYard,
    VillageLifeHomeDomesticCourtyard,
    VillageLifeHomeMemorySquare,
    VillageLifeHomePlotBoundaryKit,
    VillageLifeCampTriageStation,
    VillageLifeCampRationQueueKit,
    VillageLifeCampCommunalHearth,
    VillageLifeCampMissingPersonsBoard,
    VillageLifeCampRefugeeBelongings,
    VillageLifeCampTentPartitionKit,
    VillageLifeMarketArcadeKit,
    VillageLifeMarketGoodsDisplay,
    VillageLifeMarketSmithCourtyard,
    VillageLifeMarketCaravanLoading,
    VillageLifeMarketInnCourtyard,
    VillageLifeMarketShopfrontKit,
    VillageLifeSettlementAllotmentKit,
    VillageLifeSettlementWaterWorkyard,
    VillageLifeSettlementLeatherYard,
    VillageLifeSettlementFamilyPlots,
    VillageLifeSettlementWatchYard,
    VillageLifeSettlementHouseExtensions,
    VillageLifeValleyThreshingYard,
    VillageLifeValleyGrainMill,
    VillageLifeValleyTerraceEdges,
    VillageLifeValleyFirstFireShrine,
    VillageLifeValleyStoneCourtyard,
    VillageLifeValleyHouseExtensions,
    VillagePartHomeRebuildYardSawTrestle,
    VillagePartHomeRebuildYardSawingTable,
    VillagePartHomeRebuildYardSquaredTimberStack,
    VillagePartHomeRebuildYardCarpenterToolRack,
    VillagePartHomeRepairHouseKitRuinHouseFoundation,
    VillagePartHomeRepairHouseKitRuinHousePosts,
    VillagePartHomeRepairHouseKitRuinHouseWalls,
    VillagePartHomeRepairHouseKitRuinHouseRoof,
    VillagePartHomeRepairHouseKitRuinHouseDoor,
    VillagePartHomeRepairHouseKitRuinHouseWindow,
    VillagePartHomeRepairHouseKitBracedHouseFoundation,
    VillagePartHomeRepairHouseKitBracedHousePosts,
    VillagePartHomeRepairHouseKitBracedHouseWalls,
    VillagePartHomeRepairHouseKitBracedHouseRoof,
    VillagePartHomeRepairHouseKitBracedHouseShoring,
    VillagePartHomeRepairHouseKitBracedHouseDoor,
    VillagePartHomeRepairHouseKitBracedHouseWindow,
    VillagePartHomeRepairHouseKitRepairedHouseFoundation,
    VillagePartHomeRepairHouseKitRepairedHousePosts,
    VillagePartHomeRepairHouseKitRepairedHouseWalls,
    VillagePartHomeRepairHouseKitRepairedHouseRoof,
    VillagePartHomeRepairHouseKitRepairedHousePorchPosts,
    VillagePartHomeRepairHouseKitRepairedHousePorchRoof,
    VillagePartHomeRepairHouseKitRepairedHouseDoor,
    VillagePartHomeRepairHouseKitRepairedHouseWindow,
    VillagePartHomeHuntersYardHideDryingFrame,
    VillagePartHomeHuntersYardGameDressingTable,
    VillagePartHomeHuntersYardSpearStand,
    VillagePartHomeHuntersYardPackCarryFrame,
    VillagePartHomeDomesticCourtyardFamilyTable,
    VillagePartHomeDomesticCourtyardTableBowl0,
    VillagePartHomeDomesticCourtyardTableBowl1,
    VillagePartHomeDomesticCourtyardFamilyBench0,
    VillagePartHomeDomesticCourtyardFamilyBench1,
    VillagePartHomeDomesticCourtyardChoppingBlock,
    VillagePartHomeDomesticCourtyardLowFamilyHearth,
    VillagePartHomeDomesticCourtyardFamilyLaundry,
    VillagePartHomeMemorySquareOldVillageMarker,
    VillagePartHomeMemorySquareSmallMemorial,
    VillagePartHomeMemorySquareRelicOfferingShelf,
    VillagePartHomeMemorySquareFlowerOfferings,
    VillagePartHomeMemorySquareFloorMemorial,
    VillagePartHomePlotBoundaryKitOldLowFence,
    VillagePartHomePlotBoundaryKitRepairedLowFence,
    VillagePartHomePlotBoundaryKitSmallGatePosts,
    VillagePartHomePlotBoundaryKitSmallGateLeaf,
    VillagePartHomePlotBoundaryKitFloorTimberWalk,
    VillagePartCampTriageStationPatientStretcher,
    VillagePartCampTriageStationPatientMat,
    VillagePartCampTriageStationBandageShelf,
    VillagePartCampTriageStationTreatmentPrivacy,
    VillagePartCampRationQueueKitRationShelf,
    VillagePartCampRationQueueKitFoodSacks,
    VillagePartCampRationQueueKitQueuePosts,
    VillagePartCampRationQueueKitDishReturnCounter,
    VillagePartCampCommunalHearthCommunalStoneHearth,
    VillagePartCampCommunalHearthLargeCookingPot,
    VillagePartCampCommunalHearthFoodPreparationTable,
    VillagePartCampCommunalHearthWaterTub,
    VillagePartCampMissingPersonsBoardFamilyMessageBoard,
    VillagePartCampMissingPersonsBoardPictureNotes,
    VillagePartCampMissingPersonsBoardKeepsakeShelf,
    VillagePartCampRefugeeBelongingsFoldedBlankets,
    VillagePartCampRefugeeBelongingsTiedBelongings,
    VillagePartCampRefugeeBelongingsChildBedding,
    VillagePartCampRefugeeBelongingsPersonalBasket,
    VillagePartCampTentPartitionKitTentClothDivider,
    VillagePartCampTentPartitionKitLowRopeBoundary,
    VillagePartCampTentPartitionKitTentNamePlaque,
    VillagePartCampTentPartitionKitFloorTentMat,
    VillagePartMarketArcadeKitStraightArcadePosts,
    VillagePartMarketArcadeKitStraightArcadeRoof,
    VillagePartMarketArcadeKitCornerArcadePosts,
    VillagePartMarketArcadeKitCornerArcadeRoof,
    VillagePartMarketArcadeKitIndependentSupport,
    VillagePartMarketArcadeKitConnectingCanvas,
    VillagePartMarketArcadeKitIndependentSalesCounter,
    VillagePartMarketGoodsDisplayHerbsDisplayStand,
    VillagePartMarketGoodsDisplayHerbsGoods,
    VillagePartMarketGoodsDisplayLeatherDisplayStand,
    VillagePartMarketGoodsDisplayLeatherGoods,
    VillagePartMarketGoodsDisplayGrainDisplayStand,
    VillagePartMarketGoodsDisplayGrainGoods,
    VillagePartMarketGoodsDisplayToolsDisplayStand,
    VillagePartMarketGoodsDisplayToolsGoods,
    VillagePartMarketSmithCourtyardSmithAnvil,
    VillagePartMarketSmithCourtyardQuenchTub,
    VillagePartMarketSmithCourtyardGrindingWheel,
    VillagePartMarketSmithCourtyardSmithWorkbench,
    VillagePartMarketSmithCourtyardMetalBlanks,
    VillagePartMarketCaravanLoadingParkedCartFrame,
    VillagePartMarketCaravanLoadingCartWheel0,
    VillagePartMarketCaravanLoadingCartWheel1,
    VillagePartMarketCaravanLoadingCartChocks,
    VillagePartMarketCaravanLoadingCartShaftSupport,
    VillagePartMarketCaravanLoadingGoodsHandoffTable,
    VillagePartMarketCaravanLoadingTransportBundles,
    VillagePartMarketInnCourtyardTravellerBench,
    VillagePartMarketInnCourtyardLuggageRack,
    VillagePartMarketInnCourtyardHorseManger,
    VillagePartMarketInnCourtyardCourtyardDiningTable,
    VillagePartMarketInnCourtyardDiningBench0,
    VillagePartMarketInnCourtyardDiningBench1,
    VillagePartMarketInnCourtyardDiningBowls,
    VillagePartMarketShopfrontKitShopEavePosts,
    VillagePartMarketShopfrontKitShopEaveRoof,
    VillagePartMarketShopfrontKitSellingWindowFrame,
    VillagePartMarketShopfrontKitFoldDownSellingShutter,
    VillagePartMarketShopfrontKitTradePictureSigns,
    VillagePartMarketShopfrontKitShopDisplayShelf,
    VillagePartSettlementAllotmentKitAllotmentEmpty,
    VillagePartSettlementAllotmentKitBoundaryStakes0,
    VillagePartSettlementAllotmentKitAllotmentGrowing,
    VillagePartSettlementAllotmentKitBoundaryStakes1,
    VillagePartSettlementAllotmentKitAllotmentRipe,
    VillagePartSettlementAllotmentKitBoundaryStakes2,
    VillagePartSettlementAllotmentKitSeedShelf,
    VillagePartSettlementWaterWorkyardLaundryWashboard,
    VillagePartSettlementWaterWorkyardWaterJarShelf,
    VillagePartSettlementWaterWorkyardDrainChannel,
    VillagePartSettlementWaterWorkyardFloorWaterDrawing,
    VillagePartSettlementWaterWorkyardDrawingBucket,
    VillagePartSettlementLeatherYardTanningVat,
    VillagePartSettlementLeatherYardHideScrapingBeam,
    VillagePartSettlementLeatherYardHideDryingFrame,
    VillagePartSettlementLeatherYardLeatherCuttingTable,
    VillagePartSettlementFamilyPlotsPersonalStoragePosts,
    VillagePartSettlementFamilyPlotsPersonalStorageWalls,
    VillagePartSettlementFamilyPlotsPersonalStorageRoof,
    VillagePartSettlementFamilyPlotsTemporaryPorchPosts,
    VillagePartSettlementFamilyPlotsTemporaryPorchRoof,
    VillagePartSettlementFamilyPlotsScrapTimberFence,
    VillagePartSettlementFamilyPlotsFamilyBelongings,
    VillagePartSettlementWatchYardTrainingTarget,
    VillagePartSettlementWatchYardSpearPracticeRest,
    VillagePartSettlementWatchYardEquipmentRepairTable,
    VillagePartSettlementWatchYardBoundaryBellPost,
    VillagePartSettlementWatchYardBoundaryBell,
    VillagePartSettlementHouseExtensionsAddedRoomFoundation,
    VillagePartSettlementHouseExtensionsAddedRoomPosts,
    VillagePartSettlementHouseExtensionsAddedRoomWalls,
    VillagePartSettlementHouseExtensionsAddedRoomRoof,
    VillagePartSettlementHouseExtensionsAddedRoomShoring,
    VillagePartSettlementHouseExtensionsAddedRoomDoor,
    VillagePartSettlementHouseExtensionsAddedRoomWindow,
    VillagePartSettlementHouseExtensionsWorkEavePosts,
    VillagePartSettlementHouseExtensionsWorkEaveRoof,
    VillagePartSettlementHouseExtensionsFirewoodStorePosts,
    VillagePartSettlementHouseExtensionsFirewoodStoreRoof,
    VillagePartSettlementHouseExtensionsStoredWood,
    VillagePartSettlementHouseExtensionsPorchAPosts,
    VillagePartSettlementHouseExtensionsPorchARoof,
    VillagePartSettlementHouseExtensionsPorchBPosts,
    VillagePartSettlementHouseExtensionsPorchBRoof,
    VillagePartValleyThreshingYardFloorThreshingCircle,
    VillagePartValleyThreshingYardThreshingTools,
    VillagePartValleyThreshingYardWinnowingStand,
    VillagePartValleyThreshingYardGrainSacks,
    VillagePartValleyThreshingYardGrainSheaves,
    VillagePartValleyGrainMillHandMillBase,
    VillagePartValleyGrainMillRotaryQuern,
    VillagePartValleyGrainMillFlourCatchStand,
    VillagePartValleyGrainMillStorageJars,
    VillagePartValleyGrainMillMillWorkStool,
    VillagePartValleyTerraceEdgesStraightStoneRetaining,
    VillagePartValleyTerraceEdgesCornerStoneRetaining,
    VillagePartValleyTerraceEdgesLowTerraceStep,
    VillagePartValleyTerraceEdgesStoneStaircase,
    VillagePartValleyFirstFireShrineStoneAltar,
    VillagePartValleyFirstFireShrineAncientFirstFireBrazier,
    VillagePartValleyFirstFireShrineTextileHangingFrame,
    VillagePartValleyFirstFireShrineOfferingShelf,
    VillagePartValleyFirstFireShrineAncientStonePedestal,
    VillagePartValleyStoneCourtyardStoneBench,
    VillagePartValleyStoneCourtyardStoneDiningTable,
    VillagePartValleyStoneCourtyardHerbPots,
    VillagePartValleyStoneCourtyardCourtyardEavePosts,
    VillagePartValleyStoneCourtyardCourtyardEaveRoof,
    VillagePartValleyStoneCourtyardHangingDriedGoods,
    VillagePartValleyHouseExtensionsStonePorchPillars,
    VillagePartValleyHouseExtensionsStonePorchLintel,
    VillagePartValleyHouseExtensionsFloorStonePorch,
    VillagePartValleyHouseExtensionsLowCourtyardWall,
    VillagePartValleyHouseExtensionsGrainStoragePosts,
    VillagePartValleyHouseExtensionsGrainStorageRoof,
    VillagePartValleyHouseExtensionsGrainStorageJars,
    VillagePartValleyHouseExtensionsWovenDoorCurtain,

    Count
};

class Renderer
{
  public:
    Renderer(int width, int height);
    ~Renderer();
    Renderer(const Renderer&) = delete;
    Renderer& operator=(const Renderer&) = delete;

    bool IsInitialized() const
    {
        return initialized;
    }

    void Resize(int width, int height);
    void Begin(float time = 0, bool effects = true);
    void BeginShadows();
    void EndShadows();
    void FinishWorld();
    void End();
    void Triangle(Point a, Point b, Point c, Color color);
    void Quad(Point a, Point b, Point c, Point d, Color color);
    void GradientQuad(Point a, Point b, Point c, Point d, Color bottom, Color top);
    void SurfaceTriangle(
        Point a, Point b, Point c, Point ua, Point ub, Point uc, Material material, Color color);
    void SurfaceQuad(Point a,
        Point b,
        Point c,
        Point d,
        Point ua,
        Point ub,
        Point uc,
        Point ud,
        Material material,
        Color color);
    void Rect(float x, float y, float w, float h, Color color);
    void Ellipse(float x, float y, float rx, float ry, Color color, int segments = 24);
    void Line(Point a, Point b, float thickness, Color color);
    void SoftShadow(Point center, float rx, float ry, float length, float opacity);
    void Model(ModelKind kind,
        Point base,
        float scale = 1,
        float opacity = 1,
        float gait = 0,
        int facing = 1,
        float flash = 0,
        int motion = -1,
        int variant = 0);
    void Flame(Point base, float scale = 1);
    bool ToCanvas(int x, int y, Point& output) const;
    static int WalkingDiagonal(Point delta);
    static int WalkingFacing(Point delta);
    void Character(Point feet,
        int appearance,
        int direction,
        float frame,
        int motion = 1,
        int diagonal = -1,
        bool npc = true);
    void ArmedCharacter(Point feet,
        int weapon,
        int direction,
        float steps,
        float attackAge,
        int motion,
        int diagonal = -1,
        bool npc = false);
    void GuardCharacter(
        Point feet, int direction, float steps, float attackAge, bool walking, int diagonal = -1);
    void CheckpointAsset(Point feet,
        int asset,
        int direction,
        int clip = 0,
        float age = 0,
        bool flash = false,
        float gait = 0,
        bool walking = false,
        int diagonal = -1);
    void CommunityCharacter(
        Point feet, int asset, int direction, int clip, float age, float gait, int diagonal = -1);
    void CommunityProp(Point feet, int asset, int direction = 0);
    void WildAnimal(Point feet, int species, int clip, int facing, float age, float gait, float flash);
    void WildProp(Point feet, int asset, float scale = 1.f);
    void WildCave(Point feet);
    void BorderPostProp(Point feet, int asset);
    void BanditProp(Point feet, int asset);
    void DensityProp(Point feet, int asset, int facing, float opacity = 1);
    void FortressRewardProp(Point feet, int asset);
    void LeaderCharacter(Point feet,
        int direction,
        int clip,
        float age,
        float gait,
        float flash,
        int diagonal = -1,
        bool walking = true);
    void BanditCharacter(Point feet,
        int direction,
        int clip,
        float age,
        float gait,
        float flash,
        int diagonal = -1,
        bool walking = true);
    void PatrolProp(Point feet, int asset, int direction = 0);
    void FortressProp(Point feet, int asset, int direction);
    void SettledProp(Point feet, int asset);
    void SettledAction(Point feet, int action, float age);
    void FinaleProp(Point feet, int asset, int fire, float age);
    void FinaleAction(Point feet, bool tend, float age);
    void ConvoyProp(Point feet, int asset, int facing = 0);
    void ConvoyActor(
        Point feet, int kind, int facing, bool walking, float age, float gait, int diagonal = -1);
    void CouncilProp(Point feet, int asset);
    void PreparationProp(Point feet, int asset);
    void SurveyProp(Point feet, int asset);
    void SurveyResident(Point feet, int facing, int clip, float age, float gait, int diagonal = -1);
    void SurvivorCharacter(
        Point feet, int direction, float steps, bool walking, bool recovered, int diagonal = -1);
    void OutskirtsProp(Point feet, int asset, int facing);
    void TradeRouteProp(Point feet, int asset);
    void TradeScout(Point feet, int direction, int diagonal, float gait, bool walking);
    void EquipmentIcon(int weapon, Point topLeft, float size);
    void ClimbingCharacter(Point feet, float ascentPixels);
    void Text(
        float x, float y, const std::string& utf8, Color color, float scale = 2.f, float maxWidth = 0.f);
    float TextWidth(const std::string& utf8, float scale = 2.f);
    // Uses the same glyph advances and line spacing as Text(). Empty lines are preserved.
    std::vector<std::string> WrapText(const std::string& utf8, float scale, float maxWidth);

    static float TextLineHeight(float scale)
    {
        return scale * 17.f;
    }

    void DrawSolidRect(float x, float y, float z, float size, float r, float g, float b, float a);
    static constexpr float Width = 1280.f, Height = 800.f;

  private:
    struct Vertex
    {
        float x, y, r, g, b, a, u, v, kind;
    };

    struct ResourceSprite
    {
        unsigned x, y, w, h;
        float left, top, width, height;
    };

    std::vector<ResourceSprite> resourceSprites;
    GLuint resourceAtlas = 0, terrainAtlas = 0;

    // 인물별 클립 정보만 전달하고 프레임 계산과 출력은 이 경로로 모음.
    struct CharacterClip
    {
        unsigned first, frames;
        float phase;
        bool loop;
        float scale;
        Color tint;
        bool flash = false;
        int walkAsset = -1, diagonal = -1;
        bool endpointSamples = true;
    };

    static unsigned CharacterSample(float phase, unsigned frames, bool loop, bool endpointSamples = true);
    void DrawCharacterClip(Point feet, const CharacterClip& clip);
    bool DiagonalWalk(
        Point feet, unsigned asset, int diagonal, float cycle, Color color, float scale, bool flash);
    GLuint playerDiagonalAtlas = 0;
    bool LoadResourceAssets();
    void ResourceQuad(unsigned index, Point base, float scale, Color tint, bool flash = false);
    struct FontCache;
    void Push(Point p, Color c, Point uv = {0, 0}, Material m = Material::Solid);
    void Flush();
    GLuint Program(const char* vs, const char* fs);
    bool Target(GLuint& fbo, GLuint& texture, int w, int h, GLint format);
    void ScreenPass(GLuint target, int w, int h, int pass, GLuint texture, GLuint extra = 0);
    bool CreateAssets();
    void ReleaseAssets();
    GLuint program = 0, post = 0, vao = 0, vbo = 0;
    GLuint sceneFbo = 0, sceneTex = 0, shadowFbo = 0, shadowTex = 0;
    GLuint bloomFbo[2] = {}, bloomTex[2] = {};
    GLuint sprites = 0, fontTex = 0;
    FontCache* font = nullptr;
    GLint canvasLocation = -1, timeLocation = -1, passLocation = -1, effectsLocation = -1;
    float canvasW = 1280, canvasH = 800, clock = 0;
    int windowHeight = 800;
    int viewportX = 0, viewportY = 0, viewportW = 1280, viewportH = 800;
    bool initialized = false, worldFinished = false, postEnabled = true;
    std::vector<Vertex> vertices;
};
