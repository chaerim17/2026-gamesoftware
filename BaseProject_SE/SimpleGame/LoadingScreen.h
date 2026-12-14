#pragma once

class Renderer;

// Presentation only: no world access, resource I/O or loading-state mutation.
namespace LoadingScreen
{
    void Draw(Renderer& renderer, float elapsedSeconds, float progress, const char* stage, bool ready = false);
}
