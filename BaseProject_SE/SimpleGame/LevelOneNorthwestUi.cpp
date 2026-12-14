#include "stdafx.h"
#include "LevelOne.h"
#include <cmath>

bool LevelOne::NorthwestKnown(int site) const
{
    if (site == 0)
        return northwestRegion.outpostReady && northwestRegion.discovered;
    if (site == 1)
        return banditCamp.placed && banditCamp.discovered;
    if (site == 2)
        return fortress.placed && (fortress.discovered || banditLeader.encountered || banditLeader.defeated);
    return false;
}

LevelOne::FortressProgress LevelOne::NorthwestProgress() const
{
    if (!NorthwestKnown(2))
        return FortressProgress::Unseen;
    if (banditLeader.defeated && fortressRewards.claimed && fortressRewards.completed)
        return FortressProgress::Complete;
    if (banditLeader.defeated)
        return FortressProgress::Reward;
    if (banditLeader.encountered)
        return FortressProgress::Leader;
    return FortressProgress::Found;
}

const char* LevelOne::NorthwestStatus() const
{
    switch (NorthwestProgress())
    {
        case FortressProgress::Found:
            return "폐허 산성 · 발견";
        case FortressProgress::Leader:
            return "폐허 산성 · 대장 미처치";
        case FortressProgress::Reward:
            return "폐허 산성 · 대장 처치·보관함 남음";
        case FortressProgress::Complete:
            return "폐허 산성 · 대장 처치·회수 완료";
        default:
            return "폐허 산성 · 미발견";
    }
}

const char* LevelOne::NorthwestHint() const
{
    if (northwestTrade.placed && banditLeader.defeated && northwestTrade.phase == 0)
        return "캠프 보급 거점의 정찰자에게 E로 소식을 전하면 현장 확인과 보급 운송을 시작합니다.";
    switch (NorthwestProgress())
    {
        case FortressProgress::Found:
            return "성문 안쪽을 살펴보세요. 위험하면 같은 성문으로 물러날 수 있습니다.";
        case FortressProgress::Leader:
            return "준비 동작을 보고 V로 회피 · 공격 뒤 회복 중 반격 · 성문으로 철수 가능";
        case FortressProgress::Reward:
            return "주변 위협을 피하고 산성 안쪽 벽 근처 보관함에서 E로 회수하세요.";
        case FortressProgress::Complete:
            return fortressRewards.recordRead
                       ? "선택 탐험 완료 · 야영지와 순찰은 별개 · 자유롭게 탐험하세요."
                       : "선택 탐험 완료 · 야영지와 순찰은 별개 · 남은 장부는 자유롭게 조사";
        default:
            if (banditCamp.bypassSeen)
                return "직접 발견한 숲 우회길을 따라 안쪽을 살펴보세요. 접근 경로는 자유입니다.";
            if (NorthwestKnown(1))
                return "야영지 안쪽과 숲 가장자리를 살펴보세요. 접근 경로는 자유입니다.";
            if (NorthwestKnown(0))
                return "초소의 짐과 흔적을 E로 살피거나 숲길을 따라 자유롭게 탐험하세요.";
            if (banditCamp.patrolSeen)
                return "목격한 순찰의 움직임을 살피며 숲 안쪽을 탐험하거나 물러날 수 있습니다.";
            return "선택 탐험 지역 · 현장에서 직접 확인하면 발견 기록이 남습니다.";
    }
}

void LevelOne::DrawNorthwestMapMarker(Renderer& r, Point p, int site, bool compact) const
{
    if (site < 0 || site > 2)
        return;
    bool placed = site == 0 ? northwestRegion.outpostReady : site == 1 ? banditCamp.placed : fortress.placed;
    bool known = NorthwestKnown(site);
    if (!placed || (compact && !known))
        return;
    const Color ink(.055f, .085f, .085f, .95f);
    Color color = known ? Color(.95f, .75f, .3f) : Color(.48f, .55f, .52f);
    bool complete = site == 2 && NorthwestProgress() == FortressProgress::Complete;
    if (site == 2 && NorthwestProgress() == FortressProgress::Reward)
        color = {.5f, .9f, .65f};
    if (complete)
        color = {.58f, .65f, .65f};
    float s = compact ? .35f : 1.f;
    if (site == 0)
    {
        r.Line({p.x - 3 * s, p.y + 6 * s}, {p.x - 3 * s, p.y - 7 * s}, 2 * s, color);
        r.Triangle({p.x - 3 * s, p.y - 7 * s}, {p.x + 6 * s, p.y - 4 * s}, {p.x - 3 * s, p.y - 1 * s}, color);
    }
    else if (site == 1)
    {
        r.Triangle({p.x, p.y - 7 * s}, {p.x - 7 * s, p.y + 5 * s}, {p.x + 7 * s, p.y + 5 * s}, color);
        r.Triangle({p.x, p.y - 2 * s}, {p.x - 2 * s, p.y + 5 * s}, {p.x + 2 * s, p.y + 5 * s}, ink);
    }
    else
    {
        r.Rect(p.x - 7 * s, p.y - 3 * s, 14 * s, 9 * s, color);
        for (int i = 0; i < 3; ++i)
            r.Rect(p.x + (-7 + 5 * i) * s, p.y - 7 * s, 4 * s, 5 * s, color);
        r.Rect(p.x - 2 * s, p.y + 1 * s, 4 * s, 5 * s, ink);
        if (complete)
        {
            r.Line({p.x + 3 * s, p.y - 8 * s}, {p.x + 6 * s, p.y - 5 * s}, 2 * s, {.7f, 1, .75f});
            r.Line({p.x + 6 * s, p.y - 5 * s}, {p.x + 11 * s, p.y - 11 * s}, 2 * s, {.7f, 1, .75f});
        }
    }
    if (!compact)
    {
        const char* names[] = {"버려진 초소", "산적 야영지", "폐허 산성"};
        r.Text(p.x + 10, p.y - 8, std::string(names[site]) + (known ? "" : " · 미발견"), color, .85f);
    }
}

void LevelOne::DrawNorthwestHud(Renderer& r) const
{
    if (bearCave.inside || panel != Panel::None || health <= 0 || !northwestRegion.placed ||
        std::fabs(player.x - northwestRegion.center.x) > 65 ||
        std::fabs(player.y - northwestRegion.center.y) > 90 ||
        (!NorthwestKnown(0) && !NorthwestKnown(1) && !NorthwestKnown(2) && !banditCamp.patrolSeen &&
            !banditCamp.bypassSeen))
        return;
    r.Rect(24, 365, 650, 100, {.055f, .085f, .085f, .95f});
    r.Text(40, 373, std::string("북서 선택 탐험 · ") + NorthwestStatus(), {.94f, .69f, .34f}, 1.05f);
    r.Text(40, 400, NorthwestHint(), {.91f, .86f, .72f}, 1.f, 615);
    if (northwestTrade.placed && northwestTrade.known)
        r.Text(40, 441, std::string("길목 생활 변화 · ") + TradeStatus(), {.91f, .86f, .72f}, .85f, 615);
}

void LevelOne::DrawNorthwestJournal(Renderer& r) const
{
    if (!NorthwestKnown(0) && !NorthwestKnown(1) && !NorthwestKnown(2) && !banditCamp.patrolSeen &&
        !banditCamp.bypassSeen)
        return;
    r.Rect(120, 660, 1040, 132, {.055f, .085f, .085f, .95f});
    std::string places = std::string("북서 선택 탐험 · 초소 ") + (NorthwestKnown(0) ? "발견" : "미발견") +
                         " / 야영지 " + (NorthwestKnown(1) ? "발견" : "미발견") + " / 산성 " +
                         (NorthwestKnown(2) ? "발견" : "미발견");
    r.Text(150, 667, places, {.94f, .69f, .34f}, 1.1f);
    r.Text(150, 694, std::string(NorthwestStatus()) + " · " + NorthwestHint(), {.91f, .86f, .72f}, 1.f, 970);
    std::string observed = std::string("직접 확인 · 순찰 ") + (banditCamp.patrolSeen ? "목격" : "미확인") +
                           " / 숲 우회길 " + (banditCamp.bypassSeen ? "발견" : "미확인") + " / 산성 장부 " +
                           (fortressRewards.recordRead ? "조사" : "미조사 · 선택") + " · 메인 여정과 별개";
    r.Text(150, 738, observed, {.91f, .86f, .72f}, .95f, 970);
    if (northwestTrade.placed && (northwestTrade.known || banditLeader.defeated))
        r.Text(150, 765, std::string("북서 보급 · ") + TradeStatus(), {.91f, .86f, .72f}, .95f, 970);
}
