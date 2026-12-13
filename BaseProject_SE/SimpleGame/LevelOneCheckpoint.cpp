#include "stdafx.h"
#include "LevelOne.h"
#include "../Resource/Baked/CheckpointLayout.h"
#include <algorithm>
#include <cmath>

Point LevelOne::CheckpointPoint(float x, float y) const
{
    return {checkpoint.center.x + checkpoint.right.x * x - checkpoint.forward.x * y,
        checkpoint.center.y + checkpoint.right.y * x - checkpoint.forward.y * y};
}

Point LevelOne::CheckpointLocal(Point position) const
{
    Point delta = {position.x - checkpoint.center.x, position.y - checkpoint.center.y};
    return {delta.x * checkpoint.right.x + delta.y * checkpoint.right.y,
        -delta.x * checkpoint.forward.x - delta.y * checkpoint.forward.y};
}

void LevelOne::BeginCheckpoint()
{
    checkpoint = Checkpoint{};
    Point destination = map.Villages()[3].center;
    Point delta = {destination.x - map.Villages()[2].center.x, destination.y - map.Villages()[2].center.y};
    // GLB의 -Z가 길의 진행 방향. 원본 기준점을 네 방향으로 함께 회전함.
    checkpoint.facing =
        std::fabs(delta.x) > std::fabs(delta.y) ? (delta.x > 0 ? 3 : 1) : (delta.y > 0 ? 2 : 0);
    float angle = checkpoint.facing * 1.57079632679f;
    checkpoint.right = {std::cos(angle), -std::sin(angle)};
    checkpoint.forward = {-std::sin(angle), -std::cos(angle)};
    Point desired = storySites[9];
    Point selected = desired;
    float best = 36;
    auto reachable = map.Distances(map.Index(player));
    for (int cell : map.OpenCells())
    {
        Point candidate = map.Center(cell);
        float distance = Distance(candidate, desired);
        if (distance >= best || reachable[cell] < 0)
        {
            continue;
        }
        bool free = true;
        for (const auto& prop : map.Props())
        {
            free = free && Distance(candidate, prop.position) > 18;
        }
        for (const auto& landmark : landmarks)
        {
            free = free && (!landmark.placed || Distance(candidate, landmark.position) > 26);
        }
        free = free && (!warriorCamp.placed || Distance(candidate, warriorCamp.site) > 28) &&
               (caravan.stage == CaravanStage::Absent || Distance(candidate, caravan.site) > 28);
        checkpoint.center = candidate;
        for (int y = -9; free && y <= 9; ++y)
        {
            for (int x = -13; x <= 11; ++x)
            {
                Point point = CheckpointPoint(static_cast<float>(x), static_cast<float>(y));
                int index = map.Index(point);
                if (index < 0 || map.At(index) == LevelMap::Tile::Water || map.IsStructure(index) ||
                    map.VillageAt(point) >= 0)
                {
                    free = false;
                    break;
                }
            }
        }
        if (free)
        {
            best = distance;
            selected = candidate;
        }
    }
    if (best == 36)
    {
        checkpoint = Checkpoint{};
        return;
    }
    checkpoint.center = selected;
    checkpoint.entrance = CheckpointPoint(0, 3.8f);
    checkpoint.exit = CheckpointPoint(0, -5.5f);
    checkpoint.camp = CheckpointPoint(-8, -2);
    checkpoint.sign = CheckpointPoint(-5, 4);
    checkpoint.guards = {CheckpointPoint(-1.1f, -.8f), CheckpointPoint(1.1f, -.8f)};
    checkpoint.aims.fill({-checkpoint.forward.x, -checkpoint.forward.y});
    std::vector<Point> clearing;
    for (int y = -7; y <= 7; y += 2)
    {
        for (int x = -11; x <= 9; x += 2)
        {
            clearing.push_back(CheckpointPoint(static_cast<float>(x), static_cast<float>(y)));
        }
    }
    // 선택 전에 고정 배치. 기존 물·건물·방벽은 제거하지 않음.
    map.ClearTrailScenery(clearing);
    const Point centers[] = {checkpoint.center, checkpoint.center, checkpoint.camp, checkpoint.sign};
    for (unsigned part = 0; part < 4; ++part)
    {
        auto span = CheckpointResources::Spans[part];
        for (unsigned i = 0; i < span.count; ++i)
        {
            auto box = CheckpointResources::Collisions[span.first + i];
            Point origin = centers[part];
            Point center = {origin.x + checkpoint.right.x * box.x - checkpoint.forward.x * box.y,
                origin.y + checkpoint.right.y * box.x - checkpoint.forward.y * box.y};
            map.PlaceStaticObstacle(center, {box.hx, box.hy}, angle);
        }
    }
    checkpoint.placed = true;
    storySites[9] = checkpoint.entrance;
    for (float y = 5; y >= -5; y -= 2.5f)
    {
        checkpoint.trail.push_back(CheckpointPoint(8, y));
    }
    for (auto& enemy : enemies)
    {
        if (!enemy.dead && Distance(enemy.position, checkpoint.center) < 19 && !RespawnEnemy(enemy))
        {
            enemy.dead = true;
            enemy.respawn = .5f;
        }
    }
    flowTarget = -1;
    pathTimer = 0;
}

bool LevelOne::CheckpointCanOccupy(Point position, bool ignoreGuard) const
{
    if (!checkpoint.placed || ignoreGuard || Distance(position, checkpoint.center) > 18)
    {
        return true;
    }
    Point local = CheckpointLocal(position);
    if (!checkpoint.resolution && !checkpoint.hostile && std::fabs(local.x) < 1.7f &&
        std::fabs(local.y) < .45f)
    {
        return false;
    }
    for (unsigned i = 0; i < checkpoint.guards.size(); ++i)
    {
        if (checkpoint.health[i] > 0 && Distance(position, checkpoint.guards[i]) < .55f)
        {
            return false;
        }
    }
    return true;
}

void LevelOne::AdvanceCheckpointJourney()
{
    if (journeyStage != JourneyStage::RouteLead || !checkpoint.resolution)
    {
        return;
    }
    journeyStage = JourneyStage::PassageReady;
    journal.push_back(
        "다음 행동 · 정착지행 통행을 확보했다. 길목 너머의 대기터에서 본대를 확인할 준비를 하자.");
    AdvanceCommunityReunion();
}

void LevelOne::ResolveCheckpoint(int result)
{
    if (checkpoint.resolution)
    {
        return;
    }
    checkpoint.resolution = result;
    const char* methods[] = {"",
        "가죽을 식량 구할 교환물로 지불",
        "부상자에게 쓸 약초로 협상",
        "직접 받은 소개와 거래 신뢰로 협상",
        "길목의 잔병 두 명을 전투로 제압",
        "길목 바깥의 지형을 돌아 우회 통과"};
    std::string text = std::string("정착지행 통행 확보 · ") + methods[result];
    journal.push_back(text);
    NpcEvent("checkpoint_passage", -1, -2, checkpoint.center, text);
    AdvanceCheckpointJourney();
    Save();
    Notice(text);
}

void LevelOne::HurtCheckpoint()
{
    if (!checkpoint.placed)
    {
        return;
    }
    bool hit = false;
    for (unsigned i = 0; i < checkpoint.guards.size(); ++i)
    {
        if (checkpoint.health[i] <= 0 || !WeaponHits(checkpoint.guards[i]) ||
            !CombatClearLine(player, checkpoint.guards[i]))
        {
            continue;
        }
        int damage = progress.Attack();
        // 예고·회복 중에는 방패를 내리고 있어 정면 방어를 적용하지 않음.
        Point toward = Normalize({player.x - checkpoint.guards[i].x, player.y - checkpoint.guards[i].y});
        if (!checkpoint.attackState[i] &&
            toward.x * checkpoint.aims[i].x + toward.y * checkpoint.aims[i].y > .65f)
        {
            damage = std::max(1, damage / 2);
        }
        checkpoint.health[i] = std::max(0, checkpoint.health[i] - damage);
        checkpoint.flash[i] = .18f;
        ShowPopup(checkpoint.guards[i], std::to_string(damage), {1, .65f, .3f});
        hit = true;
    }
    if (hit)
    {
        checkpoint.hostile = true;
        checkpoint.pending = 0;
        NpcEvent("checkpoint_fight", -1, -2, player, "플레이어가 길목의 잔병을 공격했다.");
    }
    if (checkpoint.health[0] <= 0 && checkpoint.health[1] <= 0)
    {
        ResolveCheckpoint(4);
    }
}

void LevelOne::UpdateCheckpoint(float dt)
{
    if (!checkpoint.placed)
    {
        return;
    }
    float distance = Distance(player, checkpoint.center);
    if (!checkpoint.discovered && distance < 18 &&
        (map.ClearLine(player, checkpoint.entrance) || map.ClearLine(player, checkpoint.guards[0]) ||
            map.ClearLine(player, checkpoint.guards[1])))
    {
        checkpoint.discovered = true;
        journal.push_back(
            "길목에서 확인 · 검과 창을 든 잔병 둘이 통행을 막고 있다. 교환·소개·전투 외에 주변으로 돌아갈 여지도 있다.");
        Notice("잔병 길목 · 입구에서 E 협상 / 주변 지형 우회 / 공격하면 전투");
    }
    if (checkpoint.pending)
    {
        checkpoint.allowAge += dt;
        if (checkpoint.allowAge >= CheckpointResources::AllowEventSeconds)
        {
            int result = checkpoint.pending;
            checkpoint.pending = 0;
            ResolveCheckpoint(result);
        }
    }
    else if (checkpoint.resolution && checkpoint.allowAge < 1.5f)
    {
        checkpoint.allowAge += dt;
    }
    Point local = CheckpointLocal(player);
    checkpoint.approached = checkpoint.approached || (distance < 17 && local.y > 2);
    if (checkpoint.approached && std::fabs(local.x) > 6 && std::fabs(local.x) < 13 && std::fabs(local.y) < 6)
    {
        checkpoint.flankSeen = true;
    }
    if (!checkpoint.resolution && checkpoint.flankSeen && local.y < -4 && local.y > -9 &&
        std::fabs(local.x) < 3.5f)
    {
        ResolveCheckpoint(5);
    }
    for (unsigned i = 0; i < checkpoint.guards.size(); ++i)
    {
        checkpoint.flash[i] = std::max(0.f, checkpoint.flash[i] - dt);
        checkpoint.walking[i] = false;
        checkpoint.walkDiagonals[i] = -1;
        Point oldPosition = checkpoint.guards[i];
        auto recordWalk = [&]()
        {
            Point delta = {checkpoint.guards[i].x - oldPosition.x, checkpoint.guards[i].y - oldPosition.y};
            float moved = Distance(oldPosition, checkpoint.guards[i]);
            checkpoint.gait[i] += NpcWalking::ScreenDistance(delta.x, delta.y);
            checkpoint.walking[i] = moved > .001f;
            checkpoint.walkDiagonals[i] = checkpoint.walking[i] ? Renderer::WalkingDiagonal(delta) : -1;
            if (checkpoint.walking[i])
                checkpoint.moveFacings[i] = Renderer::WalkingFacing(delta);
        };
        if (checkpoint.health[i] <= 0)
        {
            continue;
        }
        if (!checkpoint.hostile)
        {
            bool permitting = checkpoint.pending || checkpoint.resolution;
            float side = (i == 0 ? -1.f : 1.f) * (permitting ? .75f : 1.1f);
            Point home = CheckpointPoint(side, permitting ? -3.6f : -.8f);
            Point direction = Normalize({home.x - checkpoint.guards[i].x, home.y - checkpoint.guards[i].y});
            checkpoint.guards[i] = MoveCombatActor(checkpoint.guards[i],
                direction,
                std::min(
                    Distance(home, checkpoint.guards[i]), NpcWalking::Step(direction.x, direction.y, dt)),
                true);
            recordWalk();
            continue;
        }
        checkpoint.attackAge[i] += dt;
        if (checkpoint.attackState[i] == 1)
        {
            if (checkpoint.attackAge[i] >= .8f)
            {
                float reach = i == 0 ? 1.8f : 2.6f;
                Point toward =
                    Normalize({player.x - checkpoint.guards[i].x, player.y - checkpoint.guards[i].y});
                if (health > 0 && immunity <= 0 && Distance(player, checkpoint.guards[i]) < reach &&
                    toward.x * checkpoint.aims[i].x + toward.y * checkpoint.aims[i].y > .5f &&
                    CombatClearLine(checkpoint.guards[i], player))
                {
                    int damage = std::max(1, (i == 0 ? 18 : 15) - progress.Defense());
                    health = std::max(0, health - damage);
                    immunity = .5f;
                    ShowPopup(player, "-" + std::to_string(damage), {1, .35f, .25f});
                    if (health <= 0)
                    {
                        hitPending = false;
                        ClearInput();
                        Save();
                    }
                }
                checkpoint.attackState[i] = 2;
                checkpoint.attackAge[i] = 0;
            }
            continue;
        }
        if (checkpoint.attackState[i] == 2)
        {
            if (checkpoint.attackAge[i] >= 1)
            {
                checkpoint.attackState[i] = 0;
                checkpoint.attackAge[i] = 0;
            }
            continue;
        }
        Point home = CheckpointPoint(i == 0 ? -1.1f : 1.1f, -.8f);
        bool pursuing = health > 0 && distance < 9 && !PlayerOnLookout();
        Point goal = pursuing ? player : home;
        Point desiredAim = pursuing
                               ? Normalize({goal.x - checkpoint.guards[i].x, goal.y - checkpoint.guards[i].y})
                               : Point{-checkpoint.forward.x, -checkpoint.forward.y};
        float turn = std::min(1.f, dt * 3);
        checkpoint.aims[i] = Normalize({checkpoint.aims[i].x * (1 - turn) + desiredAim.x * turn,
            checkpoint.aims[i].y * (1 - turn) + desiredAim.y * turn});
        float reach = i == 0 ? 1.8f : 2.6f;
        if (pursuing && Distance(player, checkpoint.guards[i]) < reach &&
            CombatClearLine(checkpoint.guards[i], player))
        {
            checkpoint.attackState[i] = 1;
            checkpoint.attackAge[i] = 0;
        }
        else
        {
            Point direction = Normalize({goal.x - checkpoint.guards[i].x, goal.y - checkpoint.guards[i].y});
            Point next = MoveCombatActor(checkpoint.guards[i],
                direction,
                std::min(
                    Distance(goal, checkpoint.guards[i]), NpcWalking::Step(direction.x, direction.y, dt)),
                true);
            if (Distance(next, checkpoint.center) < 10)
            {
                checkpoint.guards[i] = next;
            }
            recordWalk();
        }
    }
}

bool LevelOne::InteractCheckpoint()
{
    if (!checkpoint.placed)
    {
        return false;
    }
    int npc = NearestNpc();
    if (journeyStage >= JourneyStage::RouteLead && !checkpoint.introduction && !checkpoint.resolution &&
        (npc == namedNpcs[0] || npc == namedNpcs[2]) && npc >= 0)
    {
        auto trust = npcs[npc].relations.find(-1);
        if (trust != npcs[npc].relations.end() && trust->second >= 8)
        {
            checkpoint.introduction = true;
            journal.push_back(
                npcs[npc].name + "이 길목에서 쓸 소개를 직접 건넸다. 본대 소식과 기존 거래 신뢰를 보증한다.");
            OpenStory("길목에 전할 소개",
                npcs[npc].name +
                    ": 내 이름과 우리가 지킨 약속을 전하시오.\n식량을 빼앗기보다 거래를 잇는 편이 낫다고 말해 주겠소.\n\n길목 입구에서 E로 소개를 전할 수 있다.");
            return true;
        }
    }
    if (Distance(player, checkpoint.entrance) > 3 || !map.ClearLine(player, checkpoint.entrance))
    {
        return false;
    }
    if (checkpoint.hostile || checkpoint.resolution || checkpoint.pending)
    {
        OpenStory("잔병 길목",
            checkpoint.hostile
                ? "잔병들은 공격을 기억하고 무기를 들고 있다.\n전투를 끝내거나 주변으로 돌아갈 수 있다."
            : checkpoint.pending
                ? "잔병들이 무기를 내리고 길을 비키고 있다."
                : "이 길목의 통행을 확보했다.\n길목 너머에서 본대의 대기터를 확인할 준비를 하자.");
        return true;
    }
    panel = Panel::Checkpoint;
    hitPending = false;
    attackAge = progress.AttackDuration();
    ClearInput();
    return true;
}

void LevelOne::CheckpointAction(int action)
{
    // 메뉴를 연 채 원격 지급하거나, 이미 지불한 비용을 반복 차감하지 않음.
    if (!checkpoint.placed || checkpoint.hostile || checkpoint.resolution || checkpoint.pending ||
        Distance(player, checkpoint.entrance) > 3 || !map.ClearLine(player, checkpoint.entrance))
    {
        return;
    }
    if (action == 1 && progress.hides < 3)
    {
        Notice("교환할 가죽 3개가 필요합니다. 약초 협상·소개·우회도 가능합니다.");
        return;
    }
    if (action == 2 && progress.herbs < 2)
    {
        Notice("나눌 약초 2개가 필요합니다.");
        return;
    }
    if (action == 3 && !checkpoint.introduction)
    {
        Notice("신뢰 8 이상인 살아 있는 마로 또는 아델에게 직접 소개를 받아야 합니다.");
        return;
    }
    if (action < 1 || action > 4)
    {
        return;
    }
    if (action == 4)
    {
        checkpoint.hostile = true;
        journal.push_back(
            "길목의 요구를 거절하고 무력으로 통행을 확보하기로 했다. 주변을 돌아갈 가능성도 남아 있다.");
    }
    else
    {
        if (action == 1)
        {
            progress.hides -= 3;
        }
        else if (action == 2)
        {
            progress.herbs -= 2;
        }
        checkpoint.pending = action;
        checkpoint.allowAge = 0;
        journal.push_back("잔병과 통행 조건을 합의했다. 무기를 내리고 길을 비키는 중이다.");
    }
    panel = Panel::None;
    ClearInput();
    Save();
}

void LevelOne::DrawCheckpoint(Renderer& r, int index)
{
    if (index < 4)
    {
        Point positions[] = {checkpoint.center, checkpoint.center, checkpoint.camp, checkpoint.sign};
        r.CheckpointAsset(Project(positions[index]), index + 2, checkpoint.facing);
        return;
    }
    unsigned guard = static_cast<unsigned>(index - 4);
    if (guard >= checkpoint.guards.size() || checkpoint.health[guard] <= 0)
    {
        return;
    }
    int clip = checkpoint.pending || (checkpoint.resolution && checkpoint.allowAge < 1.5f) ? 3
               : checkpoint.resolution && !checkpoint.hostile                              ? 4
               : checkpoint.hostile && checkpoint.attackState[guard] == 1                  ? 1
               : panel == Panel::Checkpoint                                                ? 2
                                                                                           : 0;
    float age = clip == 3 ? checkpoint.allowAge : clip == 1 ? checkpoint.attackAge[guard] : clock;
    Point feet = Project(checkpoint.guards[guard]);
    int direction = 0;
    Point aim = checkpoint.aims[guard];
    float x = aim.x - aim.y, y = aim.x + aim.y;
    direction = std::fabs(x) > std::fabs(y) ? (x < 0 ? 1 : 2) : (y < 0 ? 3 : 0);
    if (checkpoint.walking[guard] && (clip == 0 || clip == 3 || clip == 4))
        direction = checkpoint.moveFacings[guard];
    r.CheckpointAsset(feet,
        static_cast<int>(guard),
        direction,
        clip,
        age,
        checkpoint.flash[guard] > 0,
        checkpoint.gait[guard],
        checkpoint.walking[guard],
        checkpoint.walkDiagonals[guard]);
    if (Distance(player, checkpoint.guards[guard]) < 14)
    {
        r.Text(feet.x - 45,
            feet.y - 105,
            guard == 0 ? "통행료를 걷는 잔병" : "창을 든 보초",
            {1, .8f, .5f},
            .9f);
        if (checkpoint.hostile)
        {
            r.Text(feet.x - 40,
                feet.y - 85,
                checkpoint.attackState[guard] == 1   ? "공격 예고"
                : checkpoint.attackState[guard] == 2 ? "빈틈"
                                                     : "적대",
                {1, .45f, .3f},
                .9f);
        }
    }
}
