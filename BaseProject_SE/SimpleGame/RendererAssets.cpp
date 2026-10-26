#include "stdafx.h"
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "Renderer.h"
#include "GameStorage.h"
#include <windows.h>
#include <unordered_map>
#include <cmath>
#include <iostream>

namespace
{
    std::wstring Wide(const std::string& text)
    {
        if (text.empty())
            return {};

        int count = MultiByteToWideChar(
            CP_UTF8, MB_ERR_INVALID_CHARS, text.data(), static_cast<int>(text.size()), nullptr, 0);

        if (count <= 0)
            return L"?";

        std::wstring result(count, L' ');
        MultiByteToWideChar(
            CP_UTF8, MB_ERR_INVALID_CHARS, text.data(), static_cast<int>(text.size()), &result[0], count);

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

    HDC dc = nullptr;
    HFONT face = nullptr;
    HBITMAP bitmap = nullptr;
    HGDIOBJ oldFace = nullptr, oldBitmap = nullptr;
    void* pixels = nullptr;
    std::unordered_map<wchar_t, Glyph> glyphs;
    static constexpr int Cell = 48, Size = 2048, Columns = Size / Cell;

    Glyph Get(wchar_t ch, GLuint texture)
    {
        auto found = glyphs.find(ch);

        if (found != glyphs.end())
            return found->second;

        // The prototype uses fewer than 500 glyphs; retain a visible fallback if expanded.
        if (glyphs.size() >= Columns * Columns)
        {
            auto q = glyphs.find(L'?');

            return q == glyphs.end() ? Glyph{0, 0, 24} : q->second;
        }

        PatBlt(dc, 0, 0, Cell, Cell, BLACKNESS);
        TextOutW(dc, 2, 0, &ch, 1);
        GdiFlush();
        SIZE extent = {};
        GetTextExtentPoint32W(dc, &ch, 1, &extent);
        int index = static_cast<int>(glyphs.size());
        Glyph g = {(index % Columns) * Cell, (index / Columns) * Cell, static_cast<float>(extent.cx)};
        unsigned char mask[Cell * Cell];
        const unsigned char* bgra = static_cast<const unsigned char*>(pixels);

        for (int i = 0; i < Cell * Cell; ++i)
            mask[i] = bgra[i * 4 + 1];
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
    font->dc = CreateCompatibleDC(nullptr);

    if (!font->dc)
        return false;

    BITMAPINFO info = {};
    info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth = FontCache::Cell;
    info.bmiHeader.biHeight = -FontCache::Cell;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    info.bmiHeader.biCompression = BI_RGB;
    font->bitmap = CreateDIBSection(font->dc, &info, DIB_RGB_COLORS, &font->pixels, nullptr, 0);
    font->face = CreateFontW(-32,
        0,
        0,
        0,
        FW_NORMAL,
        FALSE,
        FALSE,
        FALSE,
        DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS,
        CLIP_DEFAULT_PRECIS,
        ANTIALIASED_QUALITY,
        DEFAULT_PITCH,
        L"Malgun Gothic");

    if (!font->bitmap || !font->face || !font->pixels)
    {
        std::cerr << "한글 글꼴 생성 실패\n";

        return false;
    }

    font->oldBitmap = SelectObject(font->dc, font->bitmap);
    font->oldFace = SelectObject(font->dc, font->face);
    SetBkMode(font->dc, TRANSPARENT);
    SetTextColor(font->dc, RGB(255, 255, 255));
    glGenTextures(1, &fontTex);
    glBindTexture(GL_TEXTURE_2D, fontTex);
    std::vector<unsigned char> empty(FontCache::Size * FontCache::Size, 0);
    glTexImage2D(
        GL_TEXTURE_2D, 0, GL_R8, FontCache::Size, FontCache::Size, 0, GL_RED, GL_UNSIGNED_BYTE, empty.data());
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    font->Get(L'?', fontTex);
    bool resourcesLoaded = LoadResourceAssets();

    return resourcesLoaded && fontTex != 0;
}

void Renderer::ReleaseAssets()
{
    if (resourceAtlas)
        glDeleteTextures(1, &resourceAtlas);
    if (terrainAtlas)
        glDeleteTextures(1, &terrainAtlas);
    if (font)
    {
        if (font->dc)
        {
            if (font->oldFace)
                SelectObject(font->dc, font->oldFace);

            if (font->oldBitmap)
                SelectObject(font->dc, font->oldBitmap);
        }

        if (font->face)
            DeleteObject(font->face);

        if (font->bitmap)
            DeleteObject(font->bitmap);

        if (font->dc)
            DeleteDC(font->dc);
        delete font;
        font = nullptr;
    }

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

    for (wchar_t ch : Wide(text))
    {
        if (ch == L'\n')
        {
            if (line > width)
                width = line;
            line = 0;
        }
        else
            line += font->Get(ch, fontTex).advance * scale * .375f;
    }

    return line > width ? line : width;
}

void Renderer::Text(float x, float y, const std::string& text, Color color, float scale, float maxWidth)
{
    if (!font)
        return;

    float start = x, factor = scale * .375f, cell = FontCache::Cell * factor;

    for (wchar_t ch : Wide(text))
    {
        if (ch == L'\n')
        {
            x = start;
            y += scale * 17.f;
            continue;
        }

        FontCache::Glyph g = font->Get(ch, fontTex);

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
