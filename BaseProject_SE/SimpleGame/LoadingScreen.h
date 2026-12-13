#pragma once

class Renderer;

// Presentation only: no world access, resource I/O or loading-state mutation.
namespace LoadingScreen
{
    void Draw(Renderer& renderer, float elapsedSeconds, float progress, bool ready = false);
}
