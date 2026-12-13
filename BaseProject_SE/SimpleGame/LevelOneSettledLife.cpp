#include "stdafx.h"
#include "LevelOne.h"
#include "../Resource/Baked/SettledLayout.h"
#include <algorithm>
#include <cmath>

namespace
{
    const char* LifeRoles[] = {"불씨 담당자",
        "귀환을 기다린 사람",
        "생활 담당자",
        "노년 구성원",
        "짐꾼",
        "젊은 구성원",
        "앉아서 쉬는 부상자",
        "누워 쉬는 부상자"};
    const char* LifeTasks[] = {
        "함께 먹을 자리", "공동 작업 자리", "개인 생활 자리", "전언과 후일담", "기억할 사람들"};
}

bool LevelOne::SettledResident(int actor) const
{
    return journeyStage == JourneyStage::JourneyComplete && actor >= 0 && actor < 6 && ConvoyMember(actor) &&
           communityScene.health[actor] > 0 && !communityScene.afraid[actor] &&
           (settlementFinale.settlers & (1u << actor));
}

bool LevelOne::AtSettledSite(int slot) const
{
    int region = convoyJourney.candidate - 1;
    if (journeyStage != JourneyStage::JourneyComplete || region < 0 || region > 1 || slot < 0 || slot > 4)
    {
        return false;
    }
    const auto& site = settledLife.sites[region * 5 + slot];
    return site.placed && (slot != 4 || settledLife.memorialActive) &&
           Distance(player, site.inspect) < 2.2f && map.ClearLine(player, site.inspect);
}

void LevelOne::RecordSettledActivity(int slot)
{
    if (journeyStage != JourneyStage::JourneyComplete || slot < 0 || slot > 4)
    {
        return;
    }
    unsigned bit = 1u << slot;
    if (!(settledLife.seen & bit))
    {
        settledLife.seen |= bit;
        journal.push_back(
            std::string("정착 후일담 · ") + LifeTasks[slot] + "에서 직접 생활을 돕거나 확인했다.");
        if (slot < 3)
        {
            settledLife.ready |= bit;
        }
        if (!settledLife.completed && (settledLife.seen & 15u) == 15u)
        {
            settledLife.completed = true;
            journal.push_back(
                "후일담 정리 · 식사·수선·개인 생활·전언을 직접 확인했다. 메인 여정의 결말과 개인의 답변은 그대로 남는다.");
            NpcEvent("settled_epilogue", -1, -2, player, "새 터전의 선택형 생활 후일담을 직접 정리했다.");
        }
        Save();
    }
}

std::string LevelOne::SettledEpilogueText() const
{
    int arrived = 0, settled = 0, temporary = 0, uncertain = 0, camp = 0, witnessed = 0;
    for (int actor = 0; actor < 8; ++actor)
    {
        unsigned bit = 1u << actor;
        if (convoyJourney.participants & bit)
        {
            ++arrived;
            if (!(settlementFinale.answered & bit))
            {
                ++uncertain;
            }
            else if (settlementFinale.settlers & bit)
            {
                ++settled;
            }
            else
            {
                ++temporary;
            }
        }
        else
        {
            ++camp;
            witnessed += (settledLife.campSeen & bit) ? 1 : 0;
        }
    }
    std::string text = std::string("여정이 끝난 터전: ") +
                       (convoyJourney.candidate == 1 ? "첫 불의 계곡" : "갈림길 정착지") +
                       "\n실제 도착 기록 " + std::to_string(arrived) + "명 / 도착 때 함께 살아볼 답변 " +
                       std::to_string(settled) + " / 임시 체류 " + std::to_string(temporary) +
                       " / 당시 답변 미확인 " + std::to_string(uncertain);
    text += "\n이번 도착 명단 밖의 기존 구성원 " + std::to_string(camp) +
            "명 / 이 중 이후 직접 다시 만난 기록 " + std::to_string(witnessed) + "명";
    text += "\n이 기록은 남은 사람의 현재 생사·이동을 원격으로 확인한 전언이 아니다.";
    text += "\n불씨 기록: " + std::string(settlementFinale.emberSource == 1
                                              ? "고향 불씨 한 몫을 이어 옮김"
                                              : "보존 미확인을 남기고 새 불을 피움");
    text += "\n선택형 생활: ";
    for (int slot = 0; slot < 4; ++slot)
    {
        text += std::string(slot == 0 ? "" : " / ") + LifeTasks[slot] +
                ((settledLife.seen & (1u << slot)) ? " 확인" : " 미확인");
    }
    text += "\n이 숫자는 도착 당시 답변의 기록이다. 이후 소식·사망은 당사자나 현장에서 직접 확인한다.";
    return text;
}

void LevelOne::OpenSettledEpilogue()
{
    if (journeyStage != JourneyStage::JourneyComplete)
    {
        return;
    }
    OpenStory("새 불 이후의 기록",
        SettledEpilogueText() +
            "\n\n1  지금 직접 확인한 후일담을 기록한다\n2  메인 여정의 원래 결말을 다시 읽는다");
    settledLife.menu = 1;
    surveyReportPanel = true;
}

void LevelOne::OpenSettledPerson(int actor)
{
    if (journeyStage != JourneyStage::JourneyComplete || !AtFinalePerson(actor))
    {
        return;
    }
    unsigned bit = 1u << actor;
    if (!ConvoyMember(actor))
    {
        if (!(settledLife.campSeen & bit))
        {
            settledLife.campSeen |= bit;
            journal.push_back(std::string("대기터 재방문 · ") + LifeRoles[actor] +
                              "을 직접 다시 만났다. 이 사람을 도착 명단에 넣지는 않는다.");
            Save();
        }
        OpenStory(LifeRoles[actor],
            "나는 이번 행렬에는 참가하지 않고 대기터에 남았어. 지금 네가 직접 찾아와 만난 거야.\n"
            "내가 새 터전에 도착했거나 정착에 동의한 것으로 쓰지는 말아 줘.\n\n"
            "새 불의 소식은 들려줄 수 있지만, 내 다음 선택은 따로 이야기해야 해.");
        return;
    }
    std::string text;
    if (!(settlementFinale.answered & bit))
    {
        text =
            "여기까지 왔지만 앞으로 어디서 살지에 대한 내 답은 아직 기록하지 않았어. 결말이 끝났다고 내 답까지 만들어 주지는 마.";
    }
    else if (!(settlementFinale.settlers & bit))
    {
        text =
            "당분간 머물며 더 지켜보겠다는 답은 그대로야. 함께 식사하거나 쉬는 것과 이곳에 정착하겠다는 약속은 다른 일이야.";
    }
    else if (actor >= 6)
    {
        text =
            "함께 살아보자는 마음은 있어. 그래도 아직 아픈 몸은 쉬어야 해. 새 불을 밝혔다고 다 나은 것은 아니야.";
    }
    else
    {
        const char* lines[] = {
            "새 불을 지키는 일도 매일 해야 해. 장작과 사람들의 사정을 살피며 여기서 살아보려고 해.",
            "함께 살아보겠다고 답한 마음은 그대로야. 그렇다고 오래 기다린 상처까지 한 번에 사라진 건 아니야.",
            "먹을 자리와 도구를 정리하고 있어. 물과 일, 쉬는 몫을 나누는 약속은 내일도 다시 살펴야 해.",
            "길은 끝났지만 몸은 여전히 천천히 움직여. 이곳에서 쉴 자리를 마련해 가는 중이야.",
            "이제 짐을 옮기는 것 말고도 손볼 도구와 정리할 자리가 있어. 사람마다 들 몫은 다르지.",
            "새로운 일상이 조금씩 생기고 있어. 남은 사람들의 소식도 직접 확인해서 전하고 싶어."};
        text = lines[actor];
    }
    OpenStory(LifeRoles[actor],
        text + "\n\n메인 여정 이후의 현재 대화다. 사망자·불참자·다른 사람의 동의를 대신하지 않는다.");
    surveyReportPanel = true;
}

void LevelOne::ChooseSettledEpilogue(int action)
{
    if (journeyStage != JourneyStage::JourneyComplete || settledLife.menu != 1)
    {
        return;
    }
    if (action == 2)
    {
        OpenSettlementFinale();
        return;
    }
    if (action == 1 && AtSettledSite(3))
    {
        RecordSettledActivity(3);
        OpenSettledEpilogue();
    }
    else if (action == 1)
    {
        Notice("전언·후일담 기록 자리 가까이에서 현재 확인한 내용을 기록하세요.");
    }
}

bool LevelOne::InteractSettledLife()
{
    if (journeyStage != JourneyStage::JourneyComplete)
    {
        return false;
    }
    int actor = -1;
    float nearest = 2.4f;
    for (int i = 0; i < 8; ++i)
    {
        float distance = Distance(player, communityScene.positions[i]);
        if (communityScene.health[i] > 0 && distance < nearest &&
            map.ClearLine(player, communityScene.positions[i]))
        {
            nearest = distance;
            actor = i;
        }
    }
    if (actor >= 0)
    {
        if (communityScene.afraid[actor])
        {
            OpenStory(LifeRoles[actor],
                "지금은 경계하고 있어 대화하거나 공동 작업에 참여하지 않는다. 결말이 끝났다고 관계를 복구하지 않는다.");
        }
        else
        {
            OpenSettledPerson(actor);
        }
        return true;
    }
    for (int slot = 0; slot < 5; ++slot)
    {
        if (!AtSettledSite(slot))
        {
            continue;
        }
        if (slot < 3)
        {
            if (settledLife.ready & (1u << slot))
            {
                RecordSettledActivity(slot);
                OpenStory(LifeTasks[slot],
                    slot == 0
                        ? "이미 준비한 식사와 그릇을 살폈다. 식량 아이템을 무한히 만들거나 전원이 정착한 것으로 처리하지 않는다."
                    : slot == 1
                        ? "수선한 생활 도구와 천을 확인했다. 주민의 일과 참여 여부는 별개다."
                        : "정리한 개인 짐과 생활 흔적을 살폈다. 다른 집을 점유하거나 불참자의 짐을 옮기지 않는다.");
            }
            else if (!DepartureAreaSafe(player))
            {
                Notice("주변 위협 때문에 생활 정리를 도울 수 없습니다.");
            }
            else
            {
                settledLife.working = slot;
                settledLife.workAge = 0;
                Notice(std::string(LifeTasks[slot]) + " 정리를 돕습니다. 이 자리에서 4초 동안 기다리세요.");
            }
        }
        else if (slot == 3)
        {
            OpenSettledEpilogue();
        }
        else
        {
            std::string text =
                "현장에서 사망을 직접 확인한 구성원을 기억한다. 이름과 유품을 임의로 만들지 않는다.\n";
            for (int i = 0; i < 8; ++i)
            {
                if (settledLife.knownDeaths & (1u << i))
                {
                    text += "\n직접 확인한 사망 · " + std::string(LifeRoles[i]);
                }
            }
            RecordSettledActivity(4);
            OpenStory("기억할 사람들", text);
            surveyReportPanel = true;
        }
        return true;
    }
    return false;
}

void LevelOne::UpdateSettledLife(float dt)
{
    auto& life = settledLife;
    for (int actor = 0; actor < 8; ++actor)
    {
        Point point = communityScene.positions[actor];
        if (!communityScene.placed || Distance(player, point) > 10 || !map.ClearLine(player, point))
        {
            continue;
        }
        unsigned bit = 1u << actor;
        if (communityScene.health[actor] > 0)
        {
            life.seenLiving |= bit;
        }
        else if (life.seenLiving & bit)
        {
            if (!(life.knownDeaths & bit) && journeyStage == JourneyStage::JourneyComplete)
            {
                journal.push_back(
                    std::string("직접 확인한 사망 · ") + LifeRoles[actor] + "의 죽음을 현장에서 확인했다.");
            }
            life.knownDeaths |= bit;
        }
    }
    if (journeyStage != JourneyStage::JourneyComplete)
    {
        return;
    }
    int region = convoyJourney.candidate - 1;
    if (region < 0 || region > 1)
    {
        return;
    }
    if (life.knownDeaths && !life.memorialActive)
    {
        const auto& site = life.sites[region * 5 + 4];
        bool free = site.placed && Distance(player, site.position) > 5 &&
                    Distance(player, site.position) < 35 && map.CanOccupy(site.inspect);
        for (int actor = 0; actor < 8; ++actor)
        {
            free = free && (communityScene.health[actor] <= 0 ||
                               Distance(communityScene.positions[actor], site.position) > 5);
        }
        for (const auto& npc : npcs)
        {
            free = free && (npc.health <= 0 || Distance(npc.position, site.position) > 5);
        }
        for (const auto& enemy : enemies)
        {
            free = free && (enemy.dead || Distance(enemy.position, site.position) > 5);
        }
        if (free)
        {
            auto span = SettledResources::Spans[4];
            for (unsigned i = 0; i < span.count; ++i)
            {
                auto box = SettledResources::Collisions[span.first + i];
                map.PlaceStaticObstacle(
                    {site.position.x + box.x, site.position.y + box.y}, {box.hx, box.hy}, 0);
            }
            life.memorialActive = true;
        }
    }
    if (life.working >= 0 && life.working < 3)
    {
        if (health <= 0 || !AtSettledSite(life.working) || !DepartureAreaSafe(player) ||
            attackAge < progress.AttackDuration() || dodgeTime > 0)
        {
            life.working = -1;
            life.workAge = 0;
            Notice("생활 정리를 중단했습니다. 현장에서 다시 도울 수 있습니다.");
        }
        else
        {
            life.workAge += dt;
            if (life.workAge >= 4)
            {
                int slot = life.working;
                life.working = -1;
                life.workAge = 0;
                RecordSettledActivity(slot);
                Notice(std::string(LifeTasks[slot]) + " 정리 완료 · 메인 여정 완료 상태는 유지됩니다.");
            }
        }
    }
    for (int actor = 0; actor < 6; ++actor)
    {
        auto& routine = life.routines[actor];
        routine.walking = false;
        if (!SettledResident(actor) || !DepartureAreaSafe(communityScene.positions[actor]))
        {
            routine.activity = -1;
            routine.route.clear();
            routine.wait = 5 + actor;
            continue;
        }
        while (routine.step < routine.route.size() &&
               Distance(communityScene.positions[actor], routine.route[routine.step]) < .06f)
        {
            ++routine.step;
        }
        if (routine.step < routine.route.size())
        {
            Point old = communityScene.positions[actor], target = routine.route[routine.step];
            Point direction = Normalize({target.x - old.x, target.y - old.y});
            Point next = MoveCombatActor(old,
                direction,
                std::min(Distance(old, target), NpcWalking::Step(direction.x, direction.y, dt)),
                true);
            float moved = Distance(old, next);
            communityScene.positions[actor] = next;
            communityScene.diagonals[actor] =
                moved > .0001f ? Renderer::WalkingDiagonal({next.x - old.x, next.y - old.y}) : -1;
            communityScene.gait[actor] += NpcWalking::ScreenDistance(next.x - old.x, next.y - old.y);
            routine.walking = moved > .0001f;
            communityScene.clips[actor] = routine.walking ? 1 : 0;
            routine.stalled = routine.walking ? 0 : routine.stalled + dt;
            if (routine.walking)
            {
                routine.facing =
                    (static_cast<int>(std::round(std::atan2(direction.x, direction.y) / 1.57079632679f)) +
                        4) %
                    4;
                float x = direction.x - direction.y, y = direction.x + direction.y;
                communityScene.directions[actor] =
                    std::fabs(x) > std::fabs(y) ? (x < 0 ? 1 : 2) : (y < 0 ? 3 : 0);
            }
            if (routine.stalled > 3)
            {
                routine.route.clear();
                routine.activity = -1;
                routine.wait = 8;
            }
            continue;
        }
        if (!routine.route.empty())
        {
            routine.route.clear();
            routine.age = 0;
            routine.stalled = 0;
            communityScene.clips[actor] = 0;
            routine.wait = 8 + actor;
        }
        if (routine.activity >= 0)
        {
            routine.age += dt;
            int task = routine.activity == 0 ? 0 : routine.activity == 2 ? 1 : -1;
            float event = routine.activity == 0 ? 1.5f : 2.5f;
            if (task >= 0 && routine.age >= event)
            {
                life.ready |= 1u << task;
                if (Distance(player, communityScene.positions[actor]) < 8 &&
                    map.ClearLine(player, communityScene.positions[actor]))
                {
                    RecordSettledActivity(task);
                }
            }
            if (routine.age < (routine.activity == 3 ? 2.f : 3.f))
            {
                continue;
            }
            routine.activity = -1;
            routine.wait = 10 + actor;
        }
        routine.wait = std::max(0.f, routine.wait - dt);
        if (routine.wait > 0)
        {
            continue;
        }
        int slot = 0;
        Point offset = {};
        routine.elevation = 0;
        if (actor == 2)
        {
            routine.stop = (routine.stop + 1) % 4;
            routine.activity = routine.stop;
            slot = routine.stop < 2 ? 0 : routine.stop == 2 ? 1 : 3;
            auto work = routine.stop == 1 ? SettledResources::EatRoot : SettledResources::Work[slot];
            offset = {work.x, work.y};
            routine.elevation = work.z;
        }
        else
        {
            routine.stop = (routine.stop + 1) % 3;
            slot = routine.stop == 0 ? 2 : routine.stop == 1 ? 0 : 3;
        }
        const auto& site = life.sites[region * 5 + slot];
        if (!site.placed)
        {
            routine.activity = -1;
            routine.wait = 10;
            continue;
        }
        Point target =
            actor == 2 ? Point{site.position.x + offset.x, site.position.y + offset.y} : site.inspect;
        if (actor != 2)
        {
            target.x += (actor % 3 - 1) * 1.2f;
            target.y += (actor / 3) * 1.2f;
        }
        if (!map.CanOccupy(target))
        {
            // 원본 작업·좌석 기준점에 설 수 없으면 동작을 억지로 맞추지 않고 보행·대기만 함.
            target = site.inspect;
            routine.activity = -1;
            routine.elevation = 0;
        }
        routine.route = map.FindPath(communityScene.positions[actor], target);
        if (routine.route.empty())
        {
            routine.activity = -1;
            routine.wait = 10;
            continue;
        }
        routine.route.push_back(target);
        routine.step = 0;
        routine.target = target;
        routine.age = 0;
    }
}

bool LevelOne::DrawSettledMember(Renderer& r, int actor)
{
    if (!SettledResident(actor))
    {
        return false;
    }
    const auto& routine = settledLife.routines[actor];
    if (actor == 2 && routine.activity >= 0 && routine.route.empty() && !routine.walking)
    {
        r.SettledAction(
            Project(communityScene.positions[actor], routine.elevation), routine.activity, routine.age);
        if (Distance(player, communityScene.positions[actor]) < 12)
        {
            r.Text(Project(communityScene.positions[actor]).x - 70,
                Project(communityScene.positions[actor]).y - 95,
                "[E] 생활 담당자의 일상",
                {.91f, .86f, .72f},
                .85f);
        }
        return true;
    }
    if (actor == 3)
    {
        r.ConvoyActor(Project(communityScene.positions[actor]),
            1,
            routine.facing,
            routine.walking,
            communityScene.ages[actor],
            communityScene.gait[actor],
            communityScene.diagonals[actor]);
        return true;
    }
    return false;
}

void LevelOne::DrawSettledLife(Renderer& r, int index)
{
    if (index < 0 || index >= 10)
    {
        return;
    }
    const auto& site = settledLife.sites[index];
    bool selected = index / 5 == convoyJourney.candidate - 1 && journeyStage == JourneyStage::JourneyComplete;
    if (!site.placed || (site.asset == 4 && (!selected || !settledLife.memorialActive)))
    {
        return;
    }
    int asset = site.asset;
    if (selected && asset < 3 && (settledLife.ready & (1u << asset)))
    {
        asset += 5;
    }
    r.SettledProp(Project(site.position), asset);
    if (selected && Distance(player, site.inspect) < 10)
    {
        Point label = Project(site.inspect);
        bool close = Distance(player, site.inspect) < 2.2f && map.ClearLine(player, site.inspect);
        std::string text = std::string(close ? "[E] " : "") + LifeTasks[site.asset];
        if (settledLife.working == site.asset)
        {
            text += " · 정리 중";
        }
        r.Text(label.x - 65, label.y - 35, text, {.94f, .69f, .34f}, .85f);
    }
}

std::string LevelOne::SettledLifeObjective() const
{
    return settledLife.completed ? "메인 여정 완료 · 후일담 정리 완료 · 자유 탐험과 생활 계속하기"
                                 : "메인 여정 완료 · 선택형 후일담: 식사·수선·개인 짐·전언 자리 살펴보기";
}

Point LevelOne::SettledLifeTarget() const
{
    int region = convoyJourney.candidate - 1;
    if (region >= 0 && region < 2)
    {
        for (int slot = 0; slot < 4; ++slot)
        {
            const auto& site = settledLife.sites[region * 5 + slot];
            if (!(settledLife.seen & (1u << slot)) && site.placed)
            {
                return site.inspect;
            }
        }
        const auto& messages = settledLife.sites[region * 5 + 3];
        if (messages.placed)
        {
            return messages.inspect;
        }
    }
    return SettlementFinaleTarget();
}

void LevelOne::BeginSettledLife()
{
    settledLife = SettledLife{};
    if (!communityScene.placed)
    {
        return;
    }
    auto& life = settledLife;
    for (int actor = 0; actor < 8; ++actor)
    {
        life.routines[actor].wait = 5.f + actor * 3.f;
    }
    for (int slot = 0; slot < 10; ++slot)
    {
        int region = slot / 5, asset = slot % 5;
        const auto& arrival = convoyJourney.sites[3 + region * 3];
        if (!arrival.placed)
        {
            continue;
        }
        Point wanted = {
            arrival.position.x - 15 - (asset % 2) * 8.f, arrival.position.y + (asset / 2 - 1) * 9.f};
        auto bounds = SettledResources::PropBounds[asset];
        // 준비 전후 모델을 같은 바닥과 충돌 영역에 담음.
        if (asset < 3)
        {
            auto after = SettledResources::PropBounds[5 + asset];
            bounds.left = std::min(bounds.left, after.left);
            bounds.top = std::min(bounds.top, after.top);
            bounds.right = std::max(bounds.right, after.right);
            bounds.bottom = std::max(bounds.bottom, after.bottom);
        }
        float best = 1000000;
        Point chosen = wanted, inspection = wanted;
        auto anchor = SettledResources::Inspect[asset];
        std::vector<int> reachable;
        for (int cell : map.NearbyOpenCells(wanted, 28.f))
        {
            Point point = map.Center(cell);
            float distance = Distance(point, wanted);
            if (distance > 28.f || distance >= best || Distance(point, communityScene.center) < 18 ||
                (checkpoint.placed && Distance(point, checkpoint.center) < 20))
            {
                continue;
            }
            int village = region == 0 ? 4 : 3;
            bool free = map.VillageAt(point) == village ||
                        (map.VillageAt(point) < 0 && Distance(point, map.Villages()[village].center) <
                                                         map.Villages()[village].radius + 25);
            free = free && (!warriorCamp.placed || Distance(point, warriorCamp.site) > 15) &&
                   (!lakeEncounter.placed || Distance(point, lakeEncounter.camp) > 20) &&
                   (caravan.stage == CaravanStage::Absent || Distance(point, caravan.site) > 18);
            for (const auto& landmark : landmarks)
            {
                free = free && (!landmark.placed || Distance(point, landmark.position) > 10);
            }
            for (const auto& site : life.sites)
            {
                free = free && (!site.placed || Distance(point, site.position) > 8);
            }
            for (const auto& sites : settlementSurvey.sites)
            {
                for (const auto& site : sites)
                {
                    free = free && (!site.placed || Distance(point, site.position) > 8);
                }
            }
            for (const auto& npc : npcs)
            {
                free = free && Distance(point, npc.position) > 6 && Distance(point, npc.home) > 6;
                if (npc.dailyReady)
                {
                    for (Point stop : npc.dailySpots)
                    {
                        free = free && Distance(point, stop) > 6;
                    }
                }
            }
            for (Point story : storySites)
            {
                free = free && Distance(point, story) > 7;
            }
            for (const auto& activity : villageActivities)
            {
                free = free && (!activity.placed || Distance(point, activity.facility) > 7);
            }
            for (const auto& site : settlementFinale.sites)
            {
                free = free && (!site.placed || Distance(point, site.position) > 8);
            }
            for (const auto& site : convoyJourney.sites)
            {
                free = free && (!site.placed || Distance(point, site.position) > 8);
            }
            for (const auto& site : settlementCouncil.sites)
            {
                free = free && (!site.placed || Distance(point, site.position) > 8);
            }
            for (const auto& site : departurePreparation.sites)
            {
                free = free && (!site.placed || Distance(point, site.position) > 8);
            }
            for (const auto& path : departurePreparation.routes)
            {
                for (Point step : path)
                {
                    free = free && Distance(point, step) > 4;
                }
            }
            Point inspect = {point.x + anchor.x, point.y + anchor.y};
            free = free && map.CanOccupy(inspect);
            for (float y = bounds.top - 1; free && y <= bounds.bottom + 1; y += .5f)
            {
                for (float x = bounds.left - 1; x <= bounds.right + 1; x += .5f)
                {
                    Point sample = {point.x + x, point.y + y};
                    int index = map.Index(sample);
                    if (index < 0 || map.At(index) == LevelMap::Tile::Water || map.IsStructure(index) ||
                        map.GroundAt(index) == LevelMap::Tile::Dirt || !map.CanOccupy(sample))
                    {
                        free = false;
                        break;
                    }
                }
            }
            if (free && map.PlacementReachable(communityScene.entrance, inspect, reachable))
            {
                best = distance;
                chosen = point;
                inspection = inspect;
                break;
            }
        }
        if (best == 1000000)
        {
            continue;
        }
        auto& site = life.sites[slot];
        site.placed = true;
        site.position = chosen;
        site.inspect = inspection;
        site.asset = asset;
        // 교체 시 충돌을 중복 추가하지 않고 두 상태의 합집합을 처음에 한 번 등록함.
        if (asset == 4)
        {
            // 추모는 사망을 실제로 확인한 뒤 활성화하므로 보이지 않는 충돌도 만들지 않음.
            continue;
        }
        for (int state = 0; state < (asset < 3 ? 2 : 1); ++state)
        {
            int model = state == 0 ? asset : 5 + asset;
            auto span = SettledResources::Spans[model];
            for (unsigned i = 0; i < span.count; ++i)
            {
                auto box = SettledResources::Collisions[span.first + i];
                map.PlaceStaticObstacle({chosen.x + box.x, chosen.y + box.y}, {box.hx, box.hy}, 0);
            }
        }
    }
    for (auto& enemy : enemies)
    {
        if (!enemy.dead && !enemy.caravanWolf && !enemy.lakeWolf && !enemy.settlementWolf &&
            enemy.villageThreat < 0 && enemy.towerGuard < 0 && !map.CanOccupy(enemy.position))
        {
            if (!RespawnEnemy(enemy))
            {
                enemy.dead = true;
            }
        }
    }
}
