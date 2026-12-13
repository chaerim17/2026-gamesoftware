#include "stdafx.h"
#include "LoadingScreen.h"
#include "Renderer.h"
#include "Ui.h"
#include <algorithm>
#include <cmath>

namespace
{
    constexpr float Pi = 3.14159265f;
    const Color Ivory{.97f, .94f, .85f};
    const Color Ember{1.f, .66f, .29f};

    void Reeds(Renderer& r, float x, float y, float height, float time, Color color)
    {
        float wind = std::sin(time * .45f + x * .018f) * height * .045f;
        Point middle{x + wind * .4f, y - height * .55f}, tip{x + wind, y - height};
        r.Line({x, y}, middle, 1.5f, color);
        r.Line(middle, tip, 1.2f, color);
        r.Line({tip.x, tip.y + 10}, {tip.x + 2, tip.y - 7}, 3, color);
        r.Line({x, y - height * .32f}, {x + 12 + wind, y - height * .62f}, 1.2f, color);
    }

    void Camp(Renderer& r, float time)
    {
        // Mountains, fog and foreground are inexpensive shapes; existing atlas props form the camp.
        r.GradientQuad({0, 0}, {1280, 0}, {1280, 800}, {0, 800}, {.055f, .085f, .115f}, {.13f, .17f, .17f});
        r.Ellipse(1035, 120, 40, 40, {.60f, .65f, .60f, .12f}, 40);
        r.Triangle({-80, 394}, {180, 142}, {470, 394}, {.09f, .13f, .16f});
        r.Triangle({240, 400}, {620, 170}, {935, 400}, {.075f, .115f, .14f});
        r.Triangle({660, 420}, {1030, 182}, {1380, 420}, {.08f, .125f, .145f});
        r.Triangle({-60, 470}, {380, 282}, {790, 470}, {.06f, .10f, .115f});
        r.Triangle({500, 478}, {970, 304}, {1400, 478}, {.055f, .095f, .105f});
        r.GradientQuad(
            {0, 405}, {1280, 405}, {1280, 800}, {0, 800}, {.075f, .105f, .095f}, {.025f, .04f, .035f});
        float drift = std::sin(time * .08f) * 10;
        for (int i = 0; i < 5; ++i)
            r.Ellipse(150.f + i * 280 + drift, 365.f + i % 2 * 28, 260, 30, {.35f, .43f, .43f, .022f}, 32);

        float zoom = 1.f + .012f * (1.f - std::exp(-time * .035f));
        auto point = [&](float x, float y)
        {
            return Point{800 + (x - 800) * zoom, 440 + (y - 440) * zoom};
        };
        auto prop = [&](ModelKind kind, float x, float y, float scale, float opacity = 1.f)
        {
            r.Model(kind, point(x, y), scale * zoom, opacity);
        };
        prop(ModelKind::Pine, 740, 415, 1.8f, .40f);
        prop(ModelKind::Pine, 1260, 420, 2.1f, .42f);
        prop(ModelKind::Pine, 650, 440, 1.4f, .46f);
        prop(ModelKind::Pine, 1180, 440, 1.8f, .48f);
        r.Ellipse(1035, 491, 222, 53, {0, 0, 0, .27f}, 36);
        prop(ModelKind::StoryTent, 1090, 480, 2.8f);
        prop(ModelKind::StoryCampsite, 795, 496, 3.2f);
        prop(ModelKind::StoryBaggage, 1137, 534, 2.25f);
        prop(ModelKind::StorySatchel, 1020, 522, 2.4f);
        prop(ModelKind::GroundSpear, 1200, 494, 2.1f);
        // Cool the scene before painting warm light around the one remaining fire.
        r.Rect(0, 0, 1280, 800, {.015f, .035f, .055f, .54f});
        Point fire = point(898, 506);
        float flicker = .94f + std::sin(time * 3.7f) * .035f + std::sin(time * 6.3f) * .025f;
        for (int i = 5; i > 0; --i)
            r.Ellipse(
                fire.x, fire.y + 7, 42.f + i * 22, 14.f + i * 6, {1.f, .39f, .09f, .012f * flicker}, 32);
        prop(ModelKind::StoryHearth, 898, 516, 3.f);
        r.Flame({fire.x, fire.y + 2}, .79f * flicker);
        for (int i = 0; i < 14; ++i)
        {
            float phase = std::fmod(time * (.10f + (i % 3) * .012f) + i * .271f, 1.f);
            float x = fire.x + std::sin(phase * 5 + i * 1.7f) * (9 + phase * 28) + phase * 14;
            float y = fire.y - 22 - phase * (110 + i % 4 * 14);
            float alpha = std::sin(phase * Pi) * .65f;
            r.Ellipse(x, y, i % 4 == 0 ? 1.8f : 1.f, i % 4 == 0 ? 2.5f : 1.6f, {1.f, .64f, .24f, alpha}, 8);
        }
        for (int i = 0; i < 6; ++i)
        {
            float phase = std::fmod(time * .055f + i * .17f, 1.f);
            r.Ellipse(fire.x + phase * 25 + std::sin(phase * 6 + i) * 9,
                fire.y - 55 - phase * 120,
                9 + phase * 20,
                8 + phase * 14,
                {.40f, .44f, .42f, .025f * (1 - phase)},
                20);
        }
        for (int i = 0; i < 24; ++i)
            Reeds(r,
                710.f + i * 25,
                625.f + (i * 17) % 49,
                44.f + (i * 13) % 65,
                time,
                {.025f, .04f, .035f, .85f});
        for (int i = 0; i < 11; ++i)
            Reeds(r,
                12.f + i * 23,
                535.f + (i * 11) % 59,
                48.f + (i * 19) % 83,
                time,
                {.025f, .04f, .035f, .75f});
        // Horizontal fade reserves quiet space for the title, without boxing it in.
        r.GradientQuad(
            {0, 0}, {0, 800}, {790, 800}, {790, 0}, {.018f, .028f, .029f, .94f}, {.018f, .028f, .029f, 0});
        r.GradientQuad({0, 560},
            {1280, 560},
            {1280, 800},
            {0, 800},
            {.015f, .025f, .025f, 0},
            {.015f, .025f, .025f, .98f});
        r.GradientQuad({0, 0}, {1280, 0}, {1280, 90}, {0, 90}, {0, 0, 0, .35f}, {0, 0, 0, 0});
    }

    void EmberMark(Renderer& r, Point p, float time)
    {
        float pulse = .65f + .25f * std::sin(time * 2.2f);
        r.Ellipse(p.x, p.y + 5, 16, 16, {1.f, .40f, .12f, .07f * pulse}, 24);
        r.Quad({p.x, p.y - 13},
            {p.x + 8, p.y + 1},
            {p.x, p.y + 12},
            {p.x - 7, p.y + 2},
            {1.f, .58f, .22f, pulse});
        r.Triangle({p.x + 1, p.y - 4}, {p.x + 4, p.y + 4}, {p.x - 3, p.y + 6}, {1.f, .90f, .60f, pulse});
        float phase = std::fmod(time * .45f, 1.f);
        r.Ellipse(p.x + std::sin(phase * 5) * 3,
            p.y - 17 - phase * 9,
            1,
            1,
            {1.f, .76f, .40f, (1 - phase) * .7f},
            8);
    }
}

void LoadingScreen::Draw(Renderer& r, float elapsedSeconds, float progress, bool ready)
{
    float time = std::max(0.f, elapsedSeconds);
    r.Begin(time, false);
    Camp(r, time);
    r.FinishWorld();

    Ui::Label(r, 88, 428, "불씨를 따라가는 여정", Ember, 1.4f);
    r.Line({88, 465}, {136, 465}, 2, {.95f, .62f, .28f, .7f});
    Ui::Label(r, 84, 484, "재와 갈대", Ivory, 5.f, 0, true);
    Ui::Label(r, 88, 586, "불이 꺼진 자리에도, 사람의 흔적은 남는다.", {.80f, .83f, .79f}, 1.5f);

    r.Line({88, 664}, {1192, 664}, 1, {.61f, .55f, .39f, .36f});
    const char* tips[] = {"주민에게 들은 이야기와 조사한 흔적은 L 기록에서 다시 읽을 수 있습니다.",
        "J 여정에서 목표를 선택하고 E를 누르면 추적을 켜거나 끌 수 있습니다.",
        "약초는 F로 사용합니다. 남은 수량은 화면 아래 퀵슬롯에서 확인하세요.",
        "모든 이야기가 의뢰는 아닙니다. 주변 사람들의 말에도 귀를 기울여 보세요.",
        "발견한 지역은 M 지도에 남습니다. 어두운 곳은 아직 살펴보지 않은 지역입니다.",
        "위험하다면 물러나도 됩니다. V 회피로 공격을 피하고 빈틈을 살펴보세요."};
    constexpr int count = sizeof(tips) / sizeof(tips[0]);
    constexpr float TipSeconds = 4.f;
    int tip = static_cast<int>(time / TipSeconds) % count;
    float age = std::fmod(time, TipSeconds);
    float opacity = .65f + .35f * std::min(1.f, age / .2f);
    Ui::Label(r, 88, 683, "길 위의 안내", {Ember.r, Ember.g, Ember.b, opacity}, 1.2f);
    Ui::LayoutText(r, tips[tip], 690, 1.4f)
        .Draw(r, {88, 716, 690, 58}, 0, {Ivory.r, Ivory.g, Ivory.b, opacity});

    std::string status = ready ? "여정 준비 완료" : "여정을 준비하는 중";
    float scale = 1.4f;
    Ui::Label(r, 1165 - r.TextWidth(status, scale), 714, status, Ivory, scale);
    EmberMark(r, {1201, 724}, time);
    // Progress advances only when the worker completes a stage; time never increases it.
    float fraction = ready ? 1.f : std::max(0.f, std::min(progress, .99f));
    int percent = ready ? 100 : static_cast<int>(fraction * 100.f);
    std::string percentage = std::to_string(percent) + "%";
    Ui::Label(r,850,682,"준비 단계",{.80f,.83f,.79f},1.2f);
    Ui::Label(r,1165-r.TextWidth(percentage,1.3f),682,percentage,Ivory,1.3f,0,true);
    r.Rect(850,760,350,5,{.19f,.22f,.21f});
    if(fraction>0)
    {
        r.Rect(850,760,350*fraction,5,Ember);
        r.Ellipse(850+350*fraction,762.5f,3.5f,3.5f,{1.f,.87f,.57f},12);
    }
    r.End();
}
