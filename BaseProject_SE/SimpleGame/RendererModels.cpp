#include "stdafx.h"
#include "Renderer.h"
#include "GameStorage.h"
#include <cmath>
#include <cstring>
#include <iostream>

void Renderer::Flame(Point base, float scale)
{
    SurfaceQuad({base.x - 42 * scale, base.y - 95 * scale},
        {base.x + 42 * scale, base.y - 95 * scale},
        {base.x + 42 * scale, base.y + 10 * scale},
        {base.x - 42 * scale, base.y + 10 * scale},
        {-1, 0},
        {1, 0},
        {1, 1},
        {-1, 1},
        Material::Flame,
        {1, 1, 1});
}

bool Renderer::ToCanvas(int x, int y, Point& output) const
{
    int top = windowHeight - viewportY - viewportH;

    if (viewportW <= 0 || viewportH <= 0 || x < viewportX || y < top || x >= viewportX + viewportW ||
        y >= top + viewportH)
    {
        return false;
    }

    output = {(x - viewportX) * Width / viewportW, (y - top) * Height / viewportH};
    return true;
}
