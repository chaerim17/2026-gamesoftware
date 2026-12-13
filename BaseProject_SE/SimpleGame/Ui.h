#pragma once
#include "Renderer.h"
#include <algorithm>
#include <cmath>

// Shared presentation only. Game state, quest ownership and input stay with the scene.
namespace Ui
{
    namespace Style
    {
        inline const Color Panel{.045f, .055f, .052f, .97f};
        inline const Color Text{.98f, .96f, .90f};
        inline const Color Accent{1.f, .73f, .34f};
        inline const Color Muted{.79f, .82f, .79f};
        inline const Color Selection{.23f, .18f, .105f};
        inline const Color Border{.36f, .34f, .27f, .85f};
        inline constexpr float Small = 1.25f, Body = 1.65f, Title = 2.4f;
        inline constexpr float Gap = 8, Padding = 20, Rule = 2;
    }

    struct Bounds
    {
        float x, y, width, height;

        bool Contains(Point p) const
        {
            return p.x >= x && p.y >= y && p.x < x + width && p.y < y + height;
        }
    };

    inline void Panel(Renderer& r, Bounds b, bool accent = false)
    {
        r.Rect(b.x + 3, b.y + 4, b.width, b.height, {0, 0, 0, .30f});
        r.Rect(b.x, b.y, b.width, b.height, Style::Panel);
        r.GradientQuad({b.x, b.y},
            {b.x + b.width, b.y},
            {b.x + b.width, b.y + b.height},
            {b.x, b.y + b.height},
            {0, 0, 0, .05f},
            {.24f, .25f, .20f, .12f});
        r.Rect(b.x, b.y, b.width, 1, Style::Border);
        r.Rect(b.x, b.y + b.height - 1, b.width, 1, Style::Border);
        r.Rect(b.x, b.y, 1, b.height, Style::Border);
        r.Rect(b.x + b.width - 1, b.y, 1, b.height, Style::Border);
        if (accent)
        {
            r.Rect(b.x, b.y, b.width, Style::Rule, Style::Accent);
            r.Rect(b.x, b.y, 14, 3, Style::Accent);
            r.Rect(b.x + b.width - 14, b.y, 14, 3, Style::Accent);
        }
    }

    inline void Selection(Renderer& r, Bounds b, bool selected)
    {
        Panel(r, b);
        if (selected)
        {
            r.Rect(b.x + 1, b.y + 1, b.width - 2, b.height - 2, Style::Selection);
            r.Rect(b.x, b.y, 3, b.height, Style::Accent);
            r.Rect(b.x, b.y, b.width, 1, Style::Accent);
            r.Rect(b.x, b.y + b.height - 1, b.width, 1, Style::Accent);
        }
    }

    inline void Label(Renderer& r,
        float x,
        float y,
        const std::string& text,
        Color color,
        float scale = 2.f,
        float maxWidth = 0.f,
        bool emphasis = false)
    {
        r.Text(x + 1, y + 1.5f, text, {0, 0, 0, .85f * color.a}, scale, maxWidth);
        if (emphasis)
            r.Text(x + .6f, y, text, color, scale, maxWidth);
        r.Text(x, y, text, color, scale, maxWidth);
    }

    // Returns the occupied width so callers can lay out multiple hints without overlap.
    inline float KeyHint(Renderer& r, Point p, const std::string& key, const std::string& label)
    {
        float keyWidth = r.TextWidth(key, Style::Small) + Style::Gap * 2;
        Panel(r, {p.x, p.y, keyWidth, 26}, true);
        Label(r, p.x + Style::Gap, p.y + 2, key, Style::Accent, Style::Small, 0, true);
        Label(r, p.x + keyWidth + Style::Gap, p.y + 2, label, Style::Text, Style::Small);
        return keyWidth + Style::Gap + r.TextWidth(label, Style::Small);
    }

    struct TextBlock
    {
        std::vector<std::string> lines;
        float scale = Style::Body;

        float LineHeight() const
        {
            return Renderer::TextLineHeight(scale);
        }

        // Glyph quads are 18*scale high, slightly taller than their 17*scale advance.
        float Height() const
        {
            return lines.empty() ? 0.f : (lines.size() - 1) * LineHeight() + 18.f * scale;
        }

        int LinesIn(float height) const
        {
            return height < 18.f * scale ? 0 : 1 + static_cast<int>((height - 18.f * scale) / LineHeight());
        }

        int PageCount(float height) const
        {
            int count = LinesIn(height);
            return count > 0 ? static_cast<int>((lines.size() + count - 1) / count) : 0;
        }

        // Draw whole lines only, never spill into the footer or an adjacent panel.
        void Draw(Renderer& r, Bounds b, int first = 0, Color color = Style::Text) const
        {
            if (first < 0)
                first = 0;
            int end = std::min(static_cast<int>(lines.size()), first + LinesIn(b.height));
            for (int i = first; i < end; ++i)
                Label(r, b.x, b.y + (i - first) * LineHeight(), lines[i], color, scale);
        }

        void DrawPage(Renderer& r, Bounds b, int page, Color color = Style::Text) const
        {
            int pages = PageCount(b.height);
            if (!pages)
                return;
            page = std::max(0, std::min(page, pages - 1));
            Draw(r, b, page * LinesIn(b.height), color);
        }
    };

    inline TextBlock LayoutText(Renderer& r, const std::string& text, float width, float scale = Style::Body)
    {
        return {r.WrapText(text, scale, width), scale};
    }

    // Scene owns one state per list. Normalize after the contents or viewport changes.
    struct ListState
    {
        int selected = 0, first = 0;

        void Normalize(int count, int visible)
        {
            if (count <= 0 || visible <= 0)
            {
                selected = first = 0;
                return;
            }
            selected = std::max(0, std::min(selected, count - 1));
            first = std::max(0, std::min(first, std::max(0, count - visible)));
            if (selected < first)
                first = selected;
            if (selected >= first + visible)
                first = selected - visible + 1;
        }

        void Move(int delta, int count, int visible)
        {
            selected += delta;
            Normalize(count, visible);
        }
    };

    inline void Scrollbar(Renderer& r, Bounds b, int first, int visible, int count)
    {
        if (count <= 0 || visible <= 0 || count <= visible)
            return;
        first = std::max(0, std::min(first, count - visible));
        r.Rect(b.x, b.y, b.width, b.height, Style::Panel);
        float thumb = b.height * visible / count;
        r.Rect(b.x, b.y + (b.height - thumb) * first / (count - visible), b.width, thumb, Style::Accent);
    }
}
