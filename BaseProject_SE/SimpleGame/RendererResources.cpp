#include "stdafx.h"
#include "Renderer.h"
#include "../Resource/Baked/AnimationLayout.h"
#include "../Resource/Baked/PlayerDiagonals/PlayerDiagonalLayout.h"
#include "../Resource/Baked/CheckpointLayout.h"
#include "../Resource/Baked/CommunityLayout.h"
#include "../Resource/Baked/SurveyLayout.h"
#include "../Resource/Baked/PreparationLayout.h"
#include "../Resource/Baked/CouncilLayout.h"
#include "../Resource/Baked/ConvoyLayout.h"
#include "../Resource/Baked/FinaleLayout.h"
#include "../Resource/Baked/SettledLayout.h"
#include "../Resource/Baked/WildlifeLayout.h"
#include "../Resource/Baked/BorderPostLayout.h"
#include "../Resource/Baked/BanditCampLayout.h"
#include "../Resource/Baked/PatrolRouteLayout.h"
#include "../Resource/Baked/FortressLayout.h"
#include "../Resource/Baked/LeaderLayout.h"
#include "../Resource/Baked/FortressRewardLayout.h"
#include "../Resource/Baked/VillageDensityLayout.h"
#include "GameStorage.h"
#include "Platform.h"
#include <fstream>
#include <iostream>
#include <cmath>
#include <cstdint>
#include <algorithm>
#include <cstring>

namespace
{
    bool ReadAtlasPixels(std::ifstream& file, std::vector<unsigned char>& pixels)
    {
        if (pixels.size() % 4)
            return false;
        // 압축 블록을 한 번에 읽고 메모리에서 해석함. 픽셀마다 스트림·알고리즘 호출하지 않음.
        auto begin = file.tellg();
        if (begin < 0)
            return false;
        file.seekg(0, std::ios::end);
        auto end = file.tellg();
        if (end < begin || static_cast<uint64_t>(end - begin) > static_cast<uint64_t>(pixels.size()) * 2)
            return false;
        std::vector<unsigned char> encoded(static_cast<size_t>(end - begin));
        file.seekg(begin);
        if (!encoded.empty())
            file.read(reinterpret_cast<char*>(encoded.data()), static_cast<std::streamsize>(encoded.size()));
        if (!file)
            return false;
        size_t cursor = 0, written = 0, total = pixels.size() / 4;
        while (written < total)
        {
            if (encoded.size() - cursor < sizeof(uint32_t))
                return false;
            uint32_t token = 0;
            std::memcpy(&token, encoded.data() + cursor, sizeof(token));
            cursor += sizeof(token);
            size_t count = token & 0x7fffffffu;
            if (!count || count > total - written)
                return false;
            size_t bytes = count * 4;
            auto* output = pixels.data() + written * 4;
            if (token & 0x80000000u)
            {
                if (encoded.size() - cursor < 4)
                    return false;
                const auto* color = encoded.data() + cursor;
                cursor += 4;
                if (color[0] == color[1] && color[0] == color[2] && color[0] == color[3])
                    std::memset(output, color[0], bytes);
                else
                {
                    std::memcpy(output, color, 4);
                    for (size_t filled = 4; filled < bytes;)
                    {
                        size_t copy = std::min(filled, bytes - filled);
                        // 읽는 영역과 쓰는 영역이 겹치지 않는 길이로 복사량을 두 배씩 늘림.
                        std::memcpy(output + filled, output, copy);
                        filled += copy;
                    }
                }
            }
            else
            {
                if (bytes > encoded.size() - cursor)
                    return false;
                std::memcpy(output, encoded.data() + cursor, bytes);
                cursor += bytes;
            }
            written += count;
        }
        return cursor == encoded.size();
    }
}

void Renderer::WildAnimal(Point feet, int species, int clip, int facing, float age, float gait, float flash)
{
    if (species < 0 || species > 3 || clip < 0 || clip > 15)
        return;
    const auto& animation = WildlifeResources::Clips[species][clip];
    float phase =
        animation.speed > 0 ? gait / (animation.speed * animation.seconds) : age / animation.seconds;
    if (animation.loop)
        phase -= std::floor(phase);
    else
        phase = std::min(1.f, std::max(0.f, phase));
    unsigned sample = std::min(animation.frames - 1, static_cast<unsigned>(phase * animation.frames));
    ResourceQuad(WildlifeResources::First[species] + (facing % 4) * WildlifeResources::Stride[species] +
                     animation.offset + sample,
        feet,
        1.f / WildlifeResources::Scales[species],
        {1, 1, 1},
        flash > 0);
}

void Renderer::WildProp(Point feet, int asset)
{
    if (asset < 0 || asset > 6)
        return;
    ResourceQuad(
        WildlifeResources::PropFirst[asset], feet, 1.f / WildlifeResources::PropScales[asset], {1, 1, 1});
}

void Renderer::WildCave(Point feet)
{
    ResourceQuad(WildlifeResources::Cave, feet, 1.f / WildlifeResources::CaveScale, {1, 1, 1});
}

void Renderer::BorderPostProp(Point feet, int asset)
{
    if (asset < 0 || asset >= 5)
        return;
    ResourceQuad(
        BorderPostResources::First[asset], feet, 1.f / BorderPostResources::Scales[asset], {1, 1, 1});
}

void Renderer::BanditProp(Point feet, int asset)
{
    if (asset < 0 || asset >= 6)
        return;
    ResourceQuad(
        BanditCampResources::PropFirst[asset], feet, 1.f / BanditCampResources::PropScales[asset], {1, 1, 1});
}

void Renderer::BanditCharacter(Point feet, int direction, int clip, float age, float gait, float flash)
{
    if (direction < 0 || direction > 3 || clip < 0 || clip > 8)
        return;
    const auto& animation = BanditCampResources::Clips[clip];
    float phase =
        animation.speed > 0 ? gait / (animation.speed * animation.seconds) : age / animation.seconds;
    if (animation.loop)
        phase -= std::floor(phase);
    else
        phase = std::min(1.f, std::max(0.f, phase));
    unsigned frame = std::min(animation.frames - 1, static_cast<unsigned>(phase * animation.frames));
    ResourceQuad(BanditCampResources::ActorFirst[direction] + animation.offset + frame,
        feet,
        1.f / BanditCampResources::ActorScales[direction],
        {1, 1, 1},
        flash > 0);
}

void Renderer::DensityProp(Point feet, int asset, int facing, float opacity)
{
    if (asset < 0 || asset >= VillageDensityResources::AssetCount)
        return;
    facing = (facing % 2 + 2) % 2;
    ResourceQuad(VillageDensityResources::First[asset][facing],
        feet,
        1.f / VillageDensityResources::Scales[asset][facing],
        {1, 1, 1, opacity});
}

void Renderer::FortressRewardProp(Point feet, int asset)
{
    if (asset < 0 || asset > 2)
        return;
    ResourceQuad(
        FortressRewardResources::First[asset], feet, 1.f / FortressRewardResources::Scales[asset], {1, 1, 1});
}

void Renderer::LeaderCharacter(Point feet, int direction, int clip, float age, float gait, float flash)
{
    if (direction < 0 || direction > 3 || clip < 0 || clip > 11)
        return;
    const auto& animation = LeaderResources::Clips[clip];
    float phase =
        animation.speed > 0 ? gait / (animation.speed * animation.seconds) : age / animation.seconds;
    if (animation.loop)
        phase -= std::floor(phase);
    else
        phase = std::min(1.f, std::max(0.f, phase));
    unsigned frame = std::min(animation.frames - 1,
        static_cast<unsigned>(phase * (animation.loop ? animation.frames : animation.frames - 1)));
    ResourceQuad(LeaderResources::First[direction][clip] + frame,
        feet,
        1.f / LeaderResources::Scales[direction][clip],
        {1, 1, 1},
        flash > 0);
}

void Renderer::PatrolProp(Point feet, int asset, int direction)
{
    if (asset < 0 || asset > 3)
        return;
    ResourceQuad(PatrolRouteResources::First[asset] + static_cast<unsigned>(direction % 2),
        feet,
        1.f / PatrolRouteResources::Scales[asset],
        {1, 1, 1});
}

void Renderer::FortressProp(Point feet,int asset,int direction)
{
    if (asset<0 || asset>=8) return;
    direction=(direction%4+4)%4;
    ResourceQuad(FortressResources::First[asset][direction],feet,
        1.f/FortressResources::Scales[asset][direction],{1,1,1});
}

bool Renderer::LoadResourceAssets()
{
    static_assert(sizeof(ResourceSprite) == 32, "Resource atlas metadata layout changed.");
    auto directory = Platform::ExecutableDirectory() / "Resource" / "Baked";
    std::ifstream file(directory / "world-atlas.bin", std::ios::binary);
    uint32_t header[6] = {};
    file.read(reinterpret_cast<char*>(header), sizeof(header));
    if (!file || header[0] != ResourceAnimation::Magic || header[1] != ResourceAnimation::AtlasWidth ||
        header[2] != ResourceAnimation::AtlasHeight || header[3] != ResourceAnimation::Count ||
        header[4] != ResourceAnimation::FingerprintLow || header[5] != ResourceAnimation::FingerprintHigh)
    {
        std::cerr
            << "Resource/Baked/world-atlas.bin이 없거나 형식이 다릅니다. 리소스를 변환하고 다시 빌드하세요.\n";
        return false;
    }
    resourceSprites.resize(header[3]);
    file.read(
        reinterpret_cast<char*>(resourceSprites.data()), resourceSprites.size() * sizeof(ResourceSprite));
    for (const auto& sprite : resourceSprites)
    {
        if (sprite.x + sprite.w > header[1] || sprite.y + sprite.h > header[2] || !sprite.w || !sprite.h ||
            !std::isfinite(sprite.left) || !std::isfinite(sprite.top) || sprite.width != sprite.w ||
            sprite.height != sprite.h)
            return false;
    }
    std::vector<unsigned char> pixels(static_cast<size_t>(header[1]) * header[2] * 4);
    if (!ReadAtlasPixels(file, pixels))
        return false;
    GLint maximum = 0;
    glGetIntegerv(GL_MAX_TEXTURE_SIZE, &maximum);
    if (maximum < static_cast<GLint>(ResourceAnimation::AtlasWidth) ||
        maximum < static_cast<GLint>(ResourceAnimation::AtlasHeight))
    {
        std::cerr << "요청된 크기의 리소스 아틀라스를 지원하지 않습니다.\n";
        return false;
    }
    auto upload = [&](GLuint& texture, int w, int h, const unsigned char* bytes)
    {
        glActiveTexture(GL_TEXTURE0);
        glGenTextures(1, &texture);
        glBindTexture(GL_TEXTURE_2D, texture);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, bytes);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    };
    upload(resourceAtlas, ResourceAnimation::AtlasWidth, ResourceAnimation::AtlasHeight, pixels.data());
    pixels.resize(1024 * 128 * 4);
    std::ifstream terrain(directory / "terrain.rgba", std::ios::binary);
    terrain.read(reinterpret_cast<char*>(pixels.data()), pixels.size());
    if (!terrain)
        return false;
    upload(terrainAtlas, 1024, 128, pixels.data());
    std::ifstream diagonals(directory / "PlayerDiagonals" / "player-diagonals.bin", std::ios::binary);
    uint32_t diagonalHeader[6] = {};
    diagonals.read(reinterpret_cast<char*>(diagonalHeader), sizeof(diagonalHeader));
    using namespace PlayerDiagonalAnimation;
    if (!diagonals || diagonalHeader[0] != Magic || diagonalHeader[1] != AtlasWidth ||
        diagonalHeader[2] != AtlasHeight || diagonalHeader[3] != Rows ||
        diagonalHeader[4] != FingerprintLow || diagonalHeader[5] != FingerprintHigh)
    {
        std::cerr << "PlayerDiagonals/player-diagonals.bin이 없거나 형식이 다릅니다.\n";
        return false;
    }
    pixels.resize(static_cast<size_t>(AtlasWidth) * AtlasHeight * 4);
    if (!ReadAtlasPixels(diagonals, pixels))
        return false;
    upload(playerDiagonalAtlas, AtlasWidth, AtlasHeight, pixels.data());
    std::cout << "Resource 개선 모델·애니메이션 캐시 로딩 완료 | build_id=" << ResourceAnimation::BuildId
              << "\n";
    return true;
}

void Renderer::ResourceQuad(unsigned index, Point base, float scale, Color color, bool flash)
{
    if (index >= resourceSprites.size())
        return;
    const auto& s = resourceSprites[index];
    float x = base.x + s.left * scale, y = base.y + s.top * scale;
    SurfaceQuad({x, y},
        {x + s.width * scale, y},
        {x + s.width * scale, y + s.height * scale},
        {x, y + s.height * scale},
        {s.x / static_cast<float>(ResourceAnimation::AtlasWidth),
            s.y / static_cast<float>(ResourceAnimation::AtlasHeight)},
        {(s.x + s.w) / static_cast<float>(ResourceAnimation::AtlasWidth),
            s.y / static_cast<float>(ResourceAnimation::AtlasHeight)},
        {(s.x + s.w) / static_cast<float>(ResourceAnimation::AtlasWidth),
            (s.y + s.h) / static_cast<float>(ResourceAnimation::AtlasHeight)},
        {s.x / static_cast<float>(ResourceAnimation::AtlasWidth),
            (s.y + s.h) / static_cast<float>(ResourceAnimation::AtlasHeight)},
        flash ? Material::ResourceFlash : Material::Resource,
        color);
}

int Renderer::WalkingDiagonal(Point delta)
{
    float x = (delta.x - delta.y) * 28.f, y = (delta.x + delta.y) * 15.f;
    float ax = std::fabs(x), ay = std::fabs(y);
    if (std::max(ax, ay) < .00001f || std::min(ax, ay) < std::max(ax, ay) * .41421356f)
        return -1;
    return y > 0 ? (x < 0 ? 0 : 1) : (x > 0 ? 2 : 3);
}

bool Renderer::DiagonalWalk(Point feet, unsigned asset, int diagonal, float cycle, Color color, float scale)
{
    using namespace PlayerDiagonalAnimation;
    if (diagonal < 0 || diagonal >= 4 || asset * 4 + 3 >= Rows)
        return false;
    unsigned frame = static_cast<unsigned>(std::max(0.f, cycle) * Frames) % Frames;
    unsigned row = (asset / Columns) * 4 + static_cast<unsigned>(diagonal);
    unsigned column = asset % Columns;
    float x = feet.x - AnchorX * scale, y = feet.y - AnchorY * scale, size = FrameSize * scale;
    float u0 = (column * Frames + frame) * FrameSize / static_cast<float>(AtlasWidth),
          u1 = (column * Frames + frame + 1) * FrameSize / static_cast<float>(AtlasWidth);
    float v0 = row * FrameSize / static_cast<float>(AtlasHeight),
          v1 = (row + 1) * FrameSize / static_cast<float>(AtlasHeight);
    SurfaceQuad({x, y},
        {x + size, y},
        {x + size, y + size},
        {x, y + size},
        {u0, v0},
        {u1, v0},
        {u1, v1},
        {u0, v1},
        Material::PlayerDiagonal,
        color);
    return true;
}

void Renderer::Character(Point feet, int appearance, int direction, float frame, int motion, int diagonal)
{
    unsigned offset = motion == 0   ? static_cast<unsigned>(clock / ResourceAnimation::IdleSeconds[0] * 2) % 2
                      : motion == 2 ? 10 + static_cast<unsigned>(frame) % 4
                      : motion == 3
                          ? 14 + static_cast<unsigned>(frame / ResourceAnimation::RunStride[0] * 4) % 4
                          : 2 + static_cast<unsigned>(frame / ResourceAnimation::WalkStride[0] * 8) % 8;
    static const Color colors[] = {{1.08f, 1.05f, .96f},
        {1, .9f, .8f},
        {.85f, .96f, 1},
        {.9f, 1, .86f},
        {1.12f, 1.08f, 1},
        {.92f, .8f, .78f}};
    if (motion == 1 && DiagonalWalk(feet,
                           PlayerDiagonalAnimation::Human,
                           diagonal,
                           frame / ResourceAnimation::WalkStride[0],
                           colors[appearance % 6]))
        return;
    ResourceQuad((direction % 4) * 18 + offset, feet, 1, colors[appearance % 6]);
}

void Renderer::Model(ModelKind kind,
    Point base,
    float scale,
    float opacity,
    float gait,
    int facing,
    float flash,
    int motion,
    int variant)
{
    unsigned sprite = 160;
    if (kind == ModelKind::Boar || kind == ModelKind::Wolf || kind == ModelKind::Deer)
    {
        unsigned first = kind == ModelKind::Boar ? 72 : kind == ModelKind::Wolf ? 100 : 128;
        if (motion < 0)
            motion = gait != 0 ? 1 : 0;
        unsigned species = kind == ModelKind::Boar ? 1 : kind == ModelKind::Wolf ? 2 : 3;
        unsigned frame =
            motion == 0   ? static_cast<unsigned>(clock / ResourceAnimation::IdleSeconds[species] * 2) % 2
            : motion == 2 ? 10 + static_cast<unsigned>(clock * 4) % 4
                          : 2 + static_cast<unsigned>(gait / ResourceAnimation::WalkStride[species] * 8) % 8;
        sprite = first + (facing < 0 ? 14 : 0) + frame;
    }
    else if (kind == ModelKind::Pine)
        sprite = 156 + static_cast<unsigned>(clock * 3) % 4;
    else if (kind == ModelKind::Rock)
        sprite = 160 + variant % 4;
    else if (kind == ModelKind::Supply)
        sprite = 164;
    else if (kind == ModelKind::Cabin)
        sprite = 165 + variant % 4;
    else if (kind == ModelKind::Table)
        sprite = 169;
    else if (kind == ModelKind::Stool)
        sprite = 170;
    else if (kind == ModelKind::GrassClump)
        sprite = 171 + static_cast<unsigned>(clock * 3) % 4;
    else if (kind == ModelKind::Camp)
        sprite = 176;
    else if (kind == ModelKind::Tent)
        sprite = 175;
    else if (kind == ModelKind::StoryHearth)
        sprite = ResourceAnimation::StoryHearth;
    else if (kind == ModelKind::StoryBaggage)
        sprite = ResourceAnimation::StoryBaggage;
    else if (kind == ModelKind::StoryMarker)
        sprite = ResourceAnimation::StoryMarker;
    else if (kind == ModelKind::StorySatchel)
        sprite = ResourceAnimation::StorySatchel;
    else if (kind == ModelKind::StorySupplies)
        sprite = ResourceAnimation::StorySupplies;
    else if (kind == ModelKind::StoryCampsite)
        sprite = ResourceAnimation::StoryCampsite;
    else if (kind == ModelKind::StoryBrazier)
        sprite = ResourceAnimation::StoryBrazier;
    else if (kind == ModelKind::StoryBurnedHouse)
        sprite = ResourceAnimation::StoryBurnedHouse;
    else if (kind == ModelKind::StoryFenceCart)
        sprite = ResourceAnimation::StoryFenceCart;
    else if (kind == ModelKind::StoryTent)
        sprite = ResourceAnimation::StoryTent;
    else if (kind == ModelKind::GroundSword)
        sprite = ResourceAnimation::GroundSword;
    else if (kind == ModelKind::GroundSpear)
        sprite = ResourceAnimation::GroundSpear;
    else if (kind == ModelKind::Watchtower)
    {
        sprite = ResourceAnimation::Watchtower;
        scale /= ResourceAnimation::WatchtowerScale;
    }
    if (kind >= ModelKind::VillageHomeA &&
        kind <= ModelKind::VillagePartValleyHouseExtensionsWovenDoorCurtain)
    {
        unsigned index = static_cast<unsigned>(kind) - static_cast<unsigned>(ModelKind::VillageHomeA);
        sprite = ResourceAnimation::VillageFirst[index] +
                 static_cast<unsigned>(std::max(0, facing)) % ResourceAnimation::VillageFrames[index];
        scale /= ResourceAnimation::VillageScales[index];
    }
    if (kind == ModelKind::Rock && sprite < resourceSprites.size())
        scale *= 38.f / resourceSprites[sprite].width;
    Color tint(flash > 0 ? flash : 1.f, 1, 1, opacity);
    if (kind == ModelKind::Pine && variant >= 1 && variant <= 5)
    {
        const Color trees[] = {{.86f, 1.04f, .79f},
            {1.02f, .76f, .58f},
            {1.12f, 1.02f, .81f},
            {1.12f, .90f, .72f},
            {.85f, .98f, 1.05f}};
        tint.r *= trees[variant - 1].r;
        tint.g *= trees[variant - 1].g;
        tint.b *= trees[variant - 1].b;
    }
    ResourceQuad(sprite, base, scale, tint, flash > 0);
}

void Renderer::ArmedCharacter(
    Point feet, int weapon, int direction, float steps, float attackAge, int motion, int diagonal)
{
    if (weapon < 0 || weapon > 1)
    {
        return;
    }
    if (motion == 1 && DiagonalWalk(feet,
                           static_cast<unsigned>(weapon),
                           diagonal,
                           steps / ResourceAnimation::CombatWalkStride[weapon],
                           {1.08f, 1.05f, .96f}))
        return;
    unsigned offset = 0;
    if (motion == 2)
    {
        float phase = std::max(0.f, std::min(1.f,
            attackAge / ResourceAnimation::CombatAttackSeconds[weapon]));
        const auto& samples = ResourceAnimation::CombatAttackSamplePhases[weapon];
        unsigned frame = 0;
        while (frame < 7 && phase >= (samples[frame] + samples[frame + 1]) * .5f)
            ++frame;
        // Sword's authored impact sample starts on the gameplay hit, never early.
        float hitPhase = ResourceAnimation::CombatHitSeconds[weapon] /
                         ResourceAnimation::CombatAttackSeconds[weapon];
        if (weapon == 0 && frame > 0 && phase < hitPhase && samples[frame] >= hitPhase)
            --frame;
        offset = 10 + frame;
    }
    else if (motion == 3)
    {
        offset = 18 + static_cast<unsigned>(steps / ResourceAnimation::CombatRunStride[weapon] * 4) % 4;
    }
    else if (motion == 1)
    {
        offset = 2 + static_cast<unsigned>(steps / ResourceAnimation::CombatWalkStride[weapon] * 8) % 8;
    }
    else
    {
        offset = static_cast<unsigned>(clock / ResourceAnimation::CombatIdleSeconds[weapon] * 2) % 2;
    }
    unsigned first = weapon == 0 ? ResourceAnimation::PlayerSword : ResourceAnimation::PlayerSpear;
    ResourceQuad(first + (direction % 4) * 22 + offset, feet, 1, {1.08f, 1.05f, .96f});
}

void Renderer::EquipmentIcon(int weapon, Point topLeft, float size)
{
    if (weapon < 0 || weapon > 1)
    {
        return;
    }
    ResourceQuad(weapon == 0 ? ResourceAnimation::IconSword : ResourceAnimation::IconSpear,
        topLeft,
        size / 192.f,
        {1, 1, 1});
}

void Renderer::ClimbingCharacter(Point feet, float ascentPixels)
{
    float cyclePixels = ResourceAnimation::ClimbPixelsPerSecond * ResourceAnimation::ClimbSeconds;
    unsigned frame = static_cast<unsigned>(ascentPixels / cyclePixels * 8) % 8;
    ResourceQuad(ResourceAnimation::ClimbPlayer + frame,
        feet,
        1.f / ResourceAnimation::ClimbScale,
        {1.08f, 1.05f, .96f});
}

void Renderer::GuardCharacter(
    Point feet, int direction, float steps, float attackAge, bool walking, int diagonal)
{
    if (walking && attackAge >= ResourceAnimation::CombatAttackSeconds[1] &&
        DiagonalWalk(feet,
            PlayerDiagonalAnimation::Guard,
            diagonal,
            steps / ResourceAnimation::CombatWalkStride[1],
            {1, 1, 1},
            1.f / ResourceAnimation::VillageGuardScale))
        return;
    unsigned frame = attackAge < ResourceAnimation::CombatAttackSeconds[1]
                         ? 10 + std::min(7u,
                                    static_cast<unsigned>(
                                        attackAge / ResourceAnimation::CombatAttackSeconds[1] * 7.f + .5f))
                     : walking
                         ? 2 + static_cast<unsigned>(steps / ResourceAnimation::CombatWalkStride[1] * 8) % 8
                         : static_cast<unsigned>(clock / ResourceAnimation::CombatIdleSeconds[1] * 2) % 2;
    ResourceQuad(ResourceAnimation::VillageGuard + (direction % 4) * 22 + frame,
        feet,
        1.f / ResourceAnimation::VillageGuardScale,
        {1, 1, 1});
}

void Renderer::SurvivorCharacter(
    Point feet, int direction, float steps, bool walking, bool recovered, int diagonal)
{
    if (walking && DiagonalWalk(feet,
                       PlayerDiagonalAnimation::Survivor,
                       diagonal,
                       steps / ResourceAnimation::SurvivorWalkStride,
                       {1, 1, 1},
                       1.f / ResourceAnimation::SurvivorScale))
        return;
    unsigned offset =
        recovered && !walking
            ? 12 + static_cast<unsigned>(clock / ResourceAnimation::SurvivorRecoverySeconds * 4) % 4
        : walking ? 4 + static_cast<unsigned>(steps / ResourceAnimation::SurvivorWalkStride * 8) % 8
                  : static_cast<unsigned>(clock / ResourceAnimation::SurvivorIdleSeconds * 4) % 4;
    ResourceQuad(ResourceAnimation::InjuredSurvivor + (direction % 4) * 16 + offset,
        feet,
        1.f / ResourceAnimation::SurvivorScale,
        {1, 1, 1});
}

void Renderer::CheckpointAsset(Point feet, int asset, int direction, int clip, float age, bool flash)
{
    if (asset < 0 || asset >= 6)
    {
        return;
    }
    unsigned frame = static_cast<unsigned>(std::max(0, direction)) % 4;
    if (asset < 2)
    {
        clip = std::max(0, std::min(clip, 5));
        float phase = std::max(0.f, age) / CheckpointResources::ClipSeconds[clip];
        if (clip == 0 || clip == 4)
        {
            phase -= std::floor(phase);
        }
        unsigned count = CheckpointResources::ClipFrames[clip];
        unsigned sample = std::min(count - 1,
            static_cast<unsigned>(std::min(phase, 1.f) * (clip == 0 || clip == 4 ? count : count - 1)));
        frame = frame * 16 + CheckpointResources::ClipFirst[clip] + sample;
    }
    ResourceQuad(CheckpointResources::First[asset] + frame,
        feet,
        1.f / CheckpointResources::Scales[asset],
        {1, 1, 1},
        flash);
}

void Renderer::CommunityCharacter(
    Point feet, int asset, int direction, int clip, float age, float gait, int diagonal)
{
    if (asset < 0 || asset >= 7)
    {
        return;
    }
    if (clip == 1 && DiagonalWalk(feet,
                         PlayerDiagonalAnimation::CommunityFirst + asset,
                         diagonal,
                         gait / CommunityResources::WalkStride[asset],
                         {1, 1, 1},
                         1.f / CommunityResources::ActorScales[asset]))
        return;
    clip = std::max(0, std::min(clip, asset == 6 ? 6 : 4));
    float phase = clip == 1 ? gait / CommunityResources::WalkStride[asset]
                            : age / CommunityResources::ClipSeconds[asset][clip];
    bool loop = clip != 2 && clip != 3;
    phase = std::max(0.f, phase);
    if (loop)
    {
        phase -= std::floor(phase);
    }
    unsigned count = CommunityResources::ClipFrames[clip];
    unsigned sample =
        std::min(count - 1, static_cast<unsigned>(std::min(phase, 1.f) * (loop ? count : count - 1)));
    unsigned first = CommunityResources::ActorFirst[asset];
    unsigned frame =
        (static_cast<unsigned>(std::max(0, direction)) % 4) * CommunityResources::DirectionFrames[asset] +
        CommunityResources::ClipFirst[clip] + sample;
    float scale = CommunityResources::ActorScales[asset];
    if (clip >= 5)
    {
        first = CommunityResources::RestFirst[clip - 5];
        frame = (static_cast<unsigned>(std::max(0, direction)) % 4) * 2 + sample;
        scale = CommunityResources::RestScales[clip - 5];
    }
    ResourceQuad(first + frame, feet, 1.f / scale, {1, 1, 1});
}

void Renderer::CommunityProp(Point feet, int asset, int direction)
{
    if (asset < 0 || asset >= 15)
    {
        return;
    }
    unsigned frame = static_cast<unsigned>(std::max(0, direction)) % CommunityResources::PropFrames[asset];
    ResourceQuad(CommunityResources::PropFirst[asset] + frame,
        feet,
        1.f / CommunityResources::PropScales[asset],
        {1, 1, 1});
}

void Renderer::SettledProp(Point feet, int asset)
{
    if (asset >= 0 && asset < 8)
    {
        ResourceQuad(SettledResources::PropFirst[asset], feet,
            1.f / SettledResources::PropScales[asset], {1, 1, 1});
    }
}

void Renderer::SettledAction(Point feet, int action, float age)
{
    if (action < 0 || action > 3)
    {
        return;
    }
    float time = std::max(0.f, age);
    if (action == 1 || action == 2)
    {
        time -= std::floor(time / 3.f) * 3.f;
    }
    unsigned sample = 0;
    while (sample + 1 < 4 && time >= SettledResources::Times[action][sample + 1])
    {
        ++sample;
    }
    ResourceQuad(SettledResources::ActionFirst[action] + sample, feet,
        1.f / SettledResources::ActionScales[action], {1, 1, 1});
}

void Renderer::FinaleProp(Point feet, int asset, int fire, float age)
{
    if (asset < 0 || asset >= 8)
    {
        return;
    }
    if (asset == 0 && fire > 0)
    {
        int state = std::max(0, std::min(fire - 1, 2));
        float phase = std::max(0.f, age) / 2.f;
        phase -= std::floor(phase);
        unsigned sample = std::min(2u, static_cast<unsigned>(phase * 3));
        ResourceQuad(FinaleResources::ExtraFirst[state] + sample, feet,
            1.f / FinaleResources::ExtraScales[state], {1, 1, 1});
    }
    else
    {
        ResourceQuad(FinaleResources::PropFirst[asset], feet,
            1.f / FinaleResources::PropScales[asset], {1, 1, 1});
    }
}

void Renderer::FinaleAction(Point feet, bool tend, float age)
{
    unsigned slot = tend ? 4u : 3u, count = tend ? 4u : 12u;
    const float* times = tend ? FinaleResources::TendTimes : FinaleResources::TransferTimes;
    unsigned sample = 0;
    while (sample + 1 < count && age >= times[sample + 1])
    {
        ++sample;
    }
    ResourceQuad(FinaleResources::ExtraFirst[slot] + sample, feet,
        1.f / FinaleResources::ExtraScales[slot], {1, 1, 1});
}

void Renderer::ConvoyProp(Point feet, int asset, int facing)
{
    if (asset >= 0 && asset < 7)
    {
        ResourceQuad(ConvoyResources::PropFirst[asset] + static_cast<unsigned>(std::max(0, facing) % 4),
            feet, 1.f / ConvoyResources::PropScales[asset], {1, 1, 1});
    }
}

void Renderer::ConvoyActor(Point feet, int kind, int facing, bool walking, float age, float gait)
{
    kind = std::max(0, std::min(kind, 2));
    int asset = kind * 2 + (walking ? 1 : 0);
    unsigned frames = walking ? 4 : 2;
    float stride = kind == 2 ? .512f : .666667f;
    float seconds = kind == 0 ? 2.f : kind == 1 ? 4.f : 3.f;
    float phase = walking ? gait / stride : age / seconds;
    phase = std::max(0.f, phase);
    phase -= std::floor(phase);
    unsigned sample = std::min(frames - 1, static_cast<unsigned>(phase * frames));
    ResourceQuad(ConvoyResources::ActorFirst[asset] + (std::max(0, facing) % 4) * frames + sample,
        feet, 1.f / ConvoyResources::ActorScales[asset], {1, 1, 1});
}

void Renderer::CouncilProp(Point feet, int asset)
{
    if (asset >= 0 && asset < 5)
    {
        ResourceQuad(CouncilResources::PropFirst[asset], feet,
            1.f / CouncilResources::PropScales[asset], {1, 1, 1});
    }
}

void Renderer::PreparationProp(Point feet, int asset)
{
    if (asset >= 0 && asset < 7)
    {
        ResourceQuad(PreparationResources::PropFirst[asset], feet,
            1.f / PreparationResources::PropScales[asset], {1, 1, 1});
    }
}

void Renderer::SurveyProp(Point feet, int asset)
{
    if (asset >= 0 && asset < 5)
    {
        ResourceQuad(
            SurveyResources::PropFirst[asset], feet, 1.f / SurveyResources::PropScales[asset], {1, 1, 1});
    }
}

void Renderer::SurveyResident(Point feet, int facing, int clip, float age, float gait)
{
    clip = std::max(0, std::min(clip, 5));
    bool loop = clip < 2;
    float phase = clip == 1 ? gait / SurveyResources::WalkStride : age / SurveyResources::ClipSeconds[clip];
    phase = std::max(0.f, phase);
    if (loop)
    {
        phase -= std::floor(phase);
    }
    unsigned frames = SurveyResources::ClipFrames[clip];
    unsigned sample =
        std::min(frames - 1, static_cast<unsigned>(std::min(phase, 1.f) * (loop ? frames : frames - 1)));
    unsigned sprite = SurveyResources::Resident + (static_cast<unsigned>(std::max(0, facing)) % 4) * 20 +
                      SurveyResources::ClipFirst[clip] + sample;
    ResourceQuad(sprite, feet, 1.f / SurveyResources::ResidentScale, {1, 1, 1});
}
