#include "stdafx.h"
#include "Renderer.h"
#include "Platform.h"
#define STB_TRUETYPE_IMPLEMENTATION
#include <stb_truetype.h>
#include <unordered_map>
#include <fstream>
#include <cmath>
#include <iostream>
#include <cstdint>
#include <algorithm>

namespace
{
    std::u32string Decode(const std::string& text)
    {
        std::u32string result;
        result.reserve(text.size());
        for (size_t i = 0; i < text.size();)
        {
            unsigned char c = static_cast<unsigned char>(text[i++]);
            if (c < 128)
            {
                result += c;
                continue;
            }
            int extra = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : c >= 0xC2 ? 1 : 0;
            uint32_t value = c & (extra == 3 ? 7 : extra == 2 ? 15 : 31);
            if (!extra || i + extra > text.size())
            {
                result += U'?';
                continue;
            }
            bool valid = true;
            for (int n = 0; n < extra; ++n)
            {
                unsigned char next = static_cast<unsigned char>(text[i++]);
                if ((next & 0xC0) != 0x80)
                    valid = false;
                value = (value << 6) | (next & 63);
            }
            uint32_t minimum = extra == 3 ? 0x10000 : extra == 2 ? 0x800 : 0x80;
            result += valid && value >= minimum && value <= 0x10FFFF && !(value >= 0xD800 && value <= 0xDFFF)
                          ? value
                          : U'?';
        }
        return result;
    }
}

struct Renderer::FontCache
{
    struct Glyph
    {
        int x, y;
        float advance;
    };

    static constexpr int Cell = 48, Size = 2048, Columns = Size / Cell;
    std::vector<unsigned char> bytes;
    stbtt_fontinfo info = {};
    float scale = 1;
    int baseline = 0;
    std::unordered_map<uint32_t, Glyph> glyphs;

    bool Load()
    {
        auto path = Platform::ExecutableDirectory() / "Resource" / "Fonts" / "NanumGothic-Regular.ttf";
        std::ifstream file(path, std::ios::binary | std::ios::ate);
        if (!file)
            return false;
        auto size = static_cast<std::streamoff>(file.tellg());
        if (size <= 0 || size > 32 * 1024 * 1024)
            return false;
        bytes.resize(static_cast<size_t>(size));
        file.seekg(0);
        file.read(reinterpret_cast<char*>(bytes.data()), bytes.size());
        int offset = stbtt_GetFontOffsetForIndex(bytes.data(), 0);
        if (!file || offset < 0 || !stbtt_InitFont(&info, bytes.data(), offset))
            return false;
        // Match the old 32-pixel em and retain the 48-pixel cell / 0.375 layout scale.
        scale = stbtt_ScaleForMappingEmToPixels(&info, 32.f);
        int ascent = 0, descent = 0, gap = 0;
        stbtt_GetFontVMetrics(&info, &ascent, &descent, &gap);
        baseline = static_cast<int>(std::round(ascent * scale));
        return true;
    }

    Glyph Get(uint32_t ch, GLuint texture)
    {
        auto found = glyphs.find(ch);
        if (found != glyphs.end())
            return found->second;
        int glyph = stbtt_FindGlyphIndex(&info, static_cast<int>(ch));
        if ((!glyph || glyphs.size() >= Columns * Columns) && ch != U'?')
            return Get(U'?', texture);
        if (glyphs.size() >= Columns * Columns)
            return {0, 0, 24};
        int advance = 0, bearing = 0;
        stbtt_GetGlyphHMetrics(&info, glyph, &advance, &bearing);
        int width = 0, height = 0, xoff = 0, yoff = 0;
        unsigned char* bitmap =
            stbtt_GetGlyphBitmap(&info, scale, scale, glyph, &width, &height, &xoff, &yoff);
        unsigned char mask[Cell * Cell] = {};
        for (int y = 0; y < height; ++y)
            for (int x = 0; x < width; ++x)
            {
                int dx = x + xoff + 2, dy = y + yoff + baseline;
                if (bitmap && dx >= 0 && dx < Cell && dy >= 0 && dy < Cell)
                    mask[dy * Cell + dx] = bitmap[y * width + x];
            }
        stbtt_FreeBitmap(bitmap, nullptr);
        int index = static_cast<int>(glyphs.size());
        Glyph g = {(index % Columns) * Cell, (index / Columns) * Cell, advance * scale};
        glActiveTexture(GL_TEXTURE2);
        glBindTexture(GL_TEXTURE_2D, texture);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        glTexSubImage2D(GL_TEXTURE_2D, 0, g.x, g.y, Cell, Cell, GL_RED, GL_UNSIGNED_BYTE, mask);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
        glActiveTexture(GL_TEXTURE0);
        glyphs.emplace(ch, g);
        return g;
    }
};

bool Renderer::CreateAssets()
{
    font = new FontCache();
    if (!font->Load())
    {
        std::cerr << "Resource/Fonts/NanumGothic-Regular.ttf 로딩 실패\n";
        return false;
    }
    glGenTextures(1, &fontTex);
    glBindTexture(GL_TEXTURE_2D, fontTex);
    std::vector<unsigned char> empty(FontCache::Size * FontCache::Size, 0);
    glTexImage2D(
        GL_TEXTURE_2D, 0, GL_R8, FontCache::Size, FontCache::Size, 0, GL_RED, GL_UNSIGNED_BYTE, empty.data());
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    font->Get(U'?', fontTex);
    return LoadResourceAssets() && fontTex != 0;
}

void Renderer::ReleaseAssets()
{
    if (resourceAtlas)
        glDeleteTextures(1, &resourceAtlas);
    if (terrainAtlas)
        glDeleteTextures(1, &terrainAtlas);
    if (playerDiagonalAtlas)
        glDeleteTextures(1, &playerDiagonalAtlas);
    delete font;
    font = nullptr;
    if (fontTex)
        glDeleteTextures(1, &fontTex);
    if (sprites)
        glDeleteTextures(1, &sprites);
}

float Renderer::TextWidth(const std::string& text, float scale)
{
    if (!font)
        return 0;
    float width = 0, line = 0;
    for (char32_t ch : Decode(text))
    {
        if (ch == U'\n')
        {
            width = std::max(width, line);
            line = 0;
        }
        else
            line += font->Get(ch, fontTex).advance * scale * .375f;
    }
    return std::max(width, line);
}

std::vector<std::string> Renderer::WrapText(const std::string& text, float scale, float maxWidth)
{
    std::vector<std::string> lines(1);
    float width = 0;
    for (char32_t ch : Decode(text))
    {
        if (ch == U'\n')
        {
            lines.emplace_back();
            width = 0;
            continue;
        }
        float advance = font ? font->Get(ch, fontTex).advance * scale * .375f : 0;
        if (maxWidth > 0 && !lines.back().empty() && width + advance > maxWidth)
        {
            lines.emplace_back();
            width = 0;
        }
        // Re-encode decoded code points so Korean is never split at a byte boundary.
        auto append = [&](unsigned value) { lines.back() += static_cast<char>(value); };
        if (ch < 0x80) append(ch);
        else if (ch < 0x800)
        {
            append(0xC0 | (ch >> 6)); append(0x80 | (ch & 63));
        }
        else if (ch < 0x10000)
        {
            append(0xE0 | (ch >> 12)); append(0x80 | ((ch >> 6) & 63)); append(0x80 | (ch & 63));
        }
        else
        {
            append(0xF0 | (ch >> 18)); append(0x80 | ((ch >> 12) & 63));
            append(0x80 | ((ch >> 6) & 63)); append(0x80 | (ch & 63));
        }
        width += advance;
    }
    return lines;
}

void Renderer::Text(float x, float y, const std::string& text, Color color, float scale, float maxWidth)
{
    if (!font)
        return;
    float start = x, factor = scale * .375f, cell = FontCache::Cell * factor;
    for (char32_t ch : Decode(text))
    {
        if (ch == U'\n')
        {
            x = start;
            y += scale * 17.f;
            continue;
        }
        auto g = font->Get(ch, fontTex);
        if (maxWidth > 0 && x > start && x - start + g.advance * factor > maxWidth)
        {
            x = start;
            y += scale * 17.f;
        }
        float u = g.x / 2048.f, v = g.y / 2048.f;
        SurfaceQuad({x, y},
            {x + cell, y},
            {x + cell, y + cell},
            {x, y + cell},
            {u, v},
            {u + 48 / 2048.f, v},
            {u + 48 / 2048.f, v + 48 / 2048.f},
            {u, v + 48 / 2048.f},
            Material::Font,
            color);
        x += g.advance * factor;
    }
}
