#include "stdafx.h"
#include "LevelOne.h"
#include <algorithm>

void LevelOne::BeginRoadsideParcel()
{
    const auto road = map.FindPath(storySites[5], storySites[6], true);
    if (road.size() < 30)
        return;

    Point delivery{};
    bool hasDelivery = false;
    for (int cell : map.NearbyOpenCells(storySites[6], 14.f))
    {
        Point point = map.Center(cell);
        if (map.VillageAt(point) != 2 || !map.CanOccupy(point) ||
            Distance(point, villageActivities[2].facility) < 5.f ||
            std::any_of(storySites.begin(),
                storySites.end(),
                [&](Point site)
                {
                    return Distance(site, point) < 5.f;
                }) ||
            map.FindPath(storySites[6], point).empty())
            continue;
        delivery = point;
        hasDelivery = true;
        break;
    }
    if (!hasDelivery)
        return;

    auto suitable = [&](Point point)
    {
        return WildlifeHomeFits(point, 0) && std::none_of(storySites.begin(),
                                                 storySites.end(),
                                                 [&](Point site)
                                                 {
                                                     return Distance(site, point) < 8.f;
                                                 });
    };
    for (size_t i = road.size() / 3; i < road.size() * 2 / 3; i += 4)
    {
        Point tangent = Normalize({road[i + 2].x - road[i - 2].x, road[i + 2].y - road[i - 2].y});
        for (float side : {-1.f, 1.f})
        {
            Point clue = {road[i].x - tangent.y * side * 2.f, road[i].y + tangent.x * side * 2.f};
            if (!suitable(clue) || !map.ClearLine(road[i], clue))
                continue;
            Point desired = {clue.x - tangent.y * side * 12.f, clue.y + tangent.x * side * 12.f};
            for (int cell : map.NearbyOpenCells(desired, 5.f))
            {
                Point shelter = map.Center(cell);
                if (!suitable(shelter) || Distance(clue, shelter) < 8.f ||
                    std::any_of(road.begin(),
                        road.end(),
                        [&](Point p)
                        {
                            return Distance(p, shelter) < 6.f;
                        }))
                    continue;
                auto path = map.FindPath(clue, shelter);
                if (path.empty() || path.size() > 28)
                    continue;
                roadsideParcel.clue = clue;
                roadsideParcel.shelter = shelter;
                roadsideParcel.delivery = delivery;
                roadsideParcel.trail = std::move(path);
                roadsideParcel.placed = true;
                return;
            }
        }
    }
}

void LevelOne::HurtRoadsideOwner()
{
    auto& parcel = roadsideParcel;
    Point position = parcel.OwnerPosition();
    if (!parcel.placed || parcel.ownerHealth <= 0 || !WeaponHitsPerson(position))
        return;
    int damage = std::min(parcel.ownerHealth, progress.Attack());
    parcel.ownerHealth -= damage;
    ShowPopup(position, std::to_string(damage), {1, .4f, .3f});
    if (parcel.ownerHealth == 0)
        journal.push_back("쉼터의 운송인이 플레이어의 공격으로 사망했다.");
    NpcEvent("parcel_owner_harm",
        -1,
        -2,
        position,
        parcel.ownerHealth > 0 ? "쉼터의 운송인이 공격당했다." : "쉼터의 운송인이 사망했다.");
}

bool LevelOne::InteractRoadsideParcel()
{
    auto& parcel = roadsideParcel;
    if (!parcel.placed || health <= 0 || bearCave.inside)
        return false;
    auto near = [&](Point point)
    {
        return Distance(player, point) < 2.2f && map.ClearLine(player, point);
    };
    if (near(parcel.clue) && !parcel.metOwner)
    {
        if (!parcel.inspected)
            journal.push_back("길가에 남겨진 짐 · 운송 표식과 숲 쪽으로 이어지는 발자국을 확인했다.");
        parcel.inspected = true;
        OpenStory("길가에 남겨진 짐",
            "짐끈에 교역마을의 운송 표식이 붙어 있다. 발자국은 숲 가장자리로 이어진다. 따라가 보거나 교역마을 접수처에 위치를 알릴 수 있다.");
        return true;
    }
    if (near(parcel.shelter) && !parcel.metOwner)
    {
        if (parcel.ownerHealth < 55)
        {
            Notice(parcel.ownerHealth == 0 ? "운송인은 숨을 거뒀다." : "운송인: 다가오지 마시오.");
            return true;
        }
        parcel.metOwner = true;
        journal.push_back("길가에 남겨진 짐 · 쉼터의 운송인을 만나 교역마을에 전달할 짐을 맡았다.");
        OpenStory("쉬고 있던 운송인",
            "운송인: 길가에 내려둔 건 빈 짐틀이오. 발목을 쉬게 하느라 늦었소. 이 꾸러미를 교역마을 접수처에 맡겨 주겠소?");
        return true;
    }
    if (!near(parcel.delivery) || parcel.delivered ||
        (!parcel.metOwner && (!parcel.inspected || parcel.reported)))
        return false;

    if (parcel.metOwner)
    {
        parcel.delivered = true;
        journal.push_back("길가에 남겨진 짐 · 운송인의 꾸러미를 교역마을 접수처에 인계했다.");
        std::string result = "접수 담당자: 꾸러미는 잘 받았소. 운송인이 쉬고 있다는 것도 장부에 적겠소.";
        if (!parcel.reported)
            result += "\n\n" + GrantQuestItems({3, 0, 2});
        OpenStory("짐 인계", result);
    }
    else
    {
        parcel.reported = true;
        journal.push_back("길가에 남겨진 짐 · 짐이 놓인 위치를 제보했다. 운송인의 소재는 확인하지 않았다.");
        OpenStory("짐 위치 제보",
            "접수 담당자: 위치는 적어 두겠소. 주인 소식도 알게 되면 들러 주시오.\n\n" +
                GrantQuestItems({1, 0, 0}));
    }
    return true;
}

void LevelOne::DrawRoadsideParcel(Renderer& r, int item)
{
    const auto& parcel = roadsideParcel;
    if (item >= 3)
    {
        size_t index = static_cast<size_t>(item - 3);
        Point point = parcel.trail[index];
        bool endpoint = index == 0 || index + 1 == parcel.trail.size();
        bool turn = false;
        if (!endpoint)
        {
            Point before = parcel.trail[index - 1], after = parcel.trail[index + 1];
            Point incoming = Normalize({point.x - before.x, point.y - before.y});
            Point outgoing = Normalize({after.x - point.x, after.y - point.y});
            turn = incoming.x * outgoing.x + incoming.y * outgoing.y < .75f && Distance(point, after) > .01f;
        }
        if (!endpoint && !turn && index % 2 != 0)
            return;
        Point p = Project(point);
        r.Ellipse(p.x - 3.f, p.y, 3.5f, 2.f, {.55f, .38f, .20f}, 8);
        r.Ellipse(p.x + 3.f, p.y - 3.f, 3.5f, 2.f, {.55f, .38f, .20f}, 8);
        if (endpoint || turn)
            r.Ellipse(p.x, p.y, 8.f, 4.f, {.73f, .53f, .25f, .45f}, 10);
        return;
    }
    const Point sites[] = {parcel.clue, parcel.shelter, parcel.delivery};
    Point point = sites[item];
    Point p = Project(point);
    if (item == 2 &&
        (!(parcel.inspected || parcel.metOwner) || parcel.delivered || (parcel.reported && !parcel.metOwner)))
        return;
    r.Model(item == 0   ? ModelKind::StoryBaggage
            : item == 1 ? ModelKind::StoryCampsite
                        : ModelKind::StoryMarker,
        p,
        .65f);
    if (item == 1 && parcel.ownerHealth > 0)
        r.Character(Project(parcel.OwnerPosition()), 2, 0, 0, 0);
    if (Distance(player, point) < 8.f && map.ClearLine(player, point))
    {
        const char* label = item == 0 ? "길가의 짐" : item == 1 ? "운송인의 쉼터" : "교역마을 접수처";
        bool canAct = item == 2 || !parcel.metOwner;
        std::string text = canAct && Distance(player, point) < 2.2f ? std::string("[E] ") + label : label;
        r.Text(p.x - r.TextWidth(text, 1.f) * .5f,
            p.y - (item == 1 ? 85.f : 45.f),
            text,
            {1.f, .83f, .48f},
            1.f);
    }
}
