#include "stdafx.h"
#include "LevelOne.h"

namespace
{
    constexpr int Villages[] = {1, 2, 3};
    const char* Titles[] = {"고향의 집 수리", "교역마을 주문품 마무리", "갈림길 들것 정비"};
    const char* Directions[] = {
        "무크: 수리할 집 앞에 자재를 내려뒀소. 고철 두 개를 가져가 받침을 고쳐 주시오.",
        "오덴: 작업대 옆에 주문품을 뒀소. 고철 두 개와 가죽 한 개로 마무리해 주시오.",
        "코단: 공방 옆 들것의 끈이 해졌소. 가죽 두 개를 가져가 새 끈으로 갈아 주시오."};
    constexpr int Metal[] = {2, 2, 0};
    constexpr int Leather[] = {0, 1, 2};
}

int LevelOne::VillageWorkNpc(int job) const
{
    const int actors[] = {hometown.actors[0], marketStory.actors[0], settlementStory.actors[2]};
    return actors[job];
}

const char* LevelOne::VillageWorkResult(int job) const
{
    const char* lines[] = {
        "“고쳐 준 집의 받침이 단단하오. 이제 비가 와도 한결 마음을 놓겠소.”",
        "“마무리해 준 주문품은 포장해 뒀소. 손님이 오면 바로 건넬 수 있겠군.”",
        "“바꿔 준 가죽끈으로 들것을 묶어 뒀소. 다친 사람이 생기면 바로 꺼내겠소.”"};
    return lines[job];
}

void LevelOne::BeginVillageWork()
{
    villageWork = {};
    for (int job = 0; job < static_cast<int>(villageWork.size()); ++job)
    {
        int npc = VillageWorkNpc(job), village = Villages[job];
        if (npc < 0 || (job == 0 && map.HometownRepairSteps() <= 0))
            continue;
        Point facility = villageActivities[village].placed ? villageActivities[village].facility : npcs[npc].home;
        Point destination = job == 0 ? map.HometownRepairSite() : facility;
        for (int cell : map.NearbyOpenCells(destination, job == 0 ? 7.f : 10.f))
        {
            Point point = map.Center(cell);
            if (map.VillageAt(point) != village || !map.CanOccupy(point) ||
                Distance(point, facility) < 4.5f || Distance(point, npcs[npc].home) < 3.f ||
                map.FindPath(npcs[npc].home, point).empty())
                continue;
            villageWork[job].site = point;
            villageWork[job].placed = true;
            break;
        }
    }
}

void LevelOne::AcceptVillageWork(int job)
{
    auto& work = villageWork[job];
    const int selected[] = {hometown.selected, marketStory.selected, settlementStory.selected};
    int npc = VillageWorkNpc(job);
    if (!work.placed || work.finished || npc < 0 || selected[job] != npc || health <= 0 ||
        npcs[npc].health <= 0 || NearestNpc() != npc)
        return;
    const auto& relations = npcs[npc].relations;
    auto trust = relations.find(-1);
    if (trust != relations.end() && trust->second < -10)
    {
        Notice("주민이 지금은 일을 맡기기 어렵다고 한다.");
        return;
    }
    if (job == 0 && map.HometownRepairSteps() <= 0)
    {
        Notice("무크: 집 수리는 이미 마쳤소.");
        return;
    }
    if (!work.accepted)
        journal.push_back(std::string("마을 일거리 · ") + Titles[job] + "을 맡았다.");
    work.accepted = true;
    uiTrackedQuest = 20 + job;
    OpenStory(Titles[job], Directions[job]);
}

bool LevelOne::InteractVillageWork()
{
    if (health <= 0 || bearCave.inside)
        return false;
    for (int job = 0; job < static_cast<int>(villageWork.size()); ++job)
    {
        auto& work = villageWork[job];
        if (!work.accepted || work.finished || Distance(player, work.site) >= 2.f ||
            !map.ClearLine(player, work.site))
            continue;
        if (job == 0 && map.HometownRepairSteps() <= 0)
        {
            work.accepted = false;
            work.placed = false;
            Notice("집 수리는 이미 끝났다. 챙겨 온 자재는 그대로 남았다.");
            return true;
        }
        if (progress.salvage < Metal[job] || progress.hides < Leather[job])
        {
            Notice("작업 재료가 부족하다. 고철 " + std::to_string(Metal[job]) +
                   " · 가죽 " + std::to_string(Leather[job]) + " 필요");
            return true;
        }
        if (job == 0 && !map.RepairHometownHouse())
            return false;
        progress.salvage -= Metal[job];
        progress.hides -= Leather[job];
        work.finished = true;
        journal.push_back(std::string("마을 일거리 완료 · ") + Titles[job]);
        std::string items = GrantQuestItems({2, 0, 0});
        OpenStory(Titles[job], std::string(VillageWorkResult(job)) + "\n\n" + items);
        Save();
        return true;
    }
    return false;
}
