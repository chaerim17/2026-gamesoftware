/*
Copyright 2022 Lee Taek Hee (Tech University of Korea)
This program is free software: you can redistribute it and/or modify
it under the terms of the What The Hell License. Do it plz.
This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY.
*/
#include "stdafx.h"
#include "Renderer.h"
#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>
#include "Platform.h"
#include "Tutorial.h"
#include "LevelOne.h"
#include "Monitor.h"
#include "LoadingScreen.h"
#include <memory>
#include <iostream>
#include <chrono>
#include <algorithm>
#include <atomic>
#include <future>
#include <mutex>

namespace
{
    std::unique_ptr<Renderer> renderer;
    std::unique_ptr<Tutorial> tutorial;
    std::unique_ptr<LevelOne> level;
    GLFWwindow* window = nullptr;

    struct LoadingCancelled
    {
    };

    void ClearInput()
    {
        if (level)
            level->ClearInput();
        if (tutorial)
            tutorial->ClearInput();
    }

    void Key(GLFWwindow*, int key, int, int action, int)
    {
        if (action == GLFW_REPEAT)
            return;
        unsigned char mapped = 0;
        if (key >= GLFW_KEY_A && key <= GLFW_KEY_Z)
            mapped = static_cast<unsigned char>('a' + key - GLFW_KEY_A);
        else if (key >= GLFW_KEY_0 && key <= GLFW_KEY_9)
            mapped = static_cast<unsigned char>('0' + key - GLFW_KEY_0);
        else if (key == GLFW_KEY_SPACE)
            mapped = ' ';
        else if (key == GLFW_KEY_ESCAPE)
            mapped = 27;
        else if (key == GLFW_KEY_TAB)
            mapped = '\t';
        else if (key == GLFW_KEY_ENTER)
            mapped = '\r';
        else if (key == GLFW_KEY_UP)
            mapped = 128;
        else if (key == GLFW_KEY_DOWN)
            mapped = 129;
        else if (key == GLFW_KEY_LEFT)
            mapped = 130;
        else if (key == GLFW_KEY_RIGHT)
            mapped = 131;
        else if (key == GLFW_KEY_PAGE_UP)
            mapped = 132;
        else if (key == GLFW_KEY_PAGE_DOWN)
            mapped = 133;
        if (!mapped)
            return;
        if (action == GLFW_PRESS)
        {
            if (level)
                level->KeyDown(mapped);
            else if (tutorial)
                tutorial->KeyDown(mapped);
        }
        else if (action == GLFW_RELEASE)
        {
            if (level)
                level->KeyUp(mapped);
            else if (tutorial)
                tutorial->KeyUp(mapped);
        }
    }

    void Mouse(GLFWwindow* target, int button, int action, int)
    {
        if ((!level && !tutorial) || !renderer || button != GLFW_MOUSE_BUTTON_LEFT || action != GLFW_PRESS)
            return;
        int width = 0, height = 0, fbWidth = 0, fbHeight = 0;
        double x = 0, y = 0;
        glfwGetWindowSize(target, &width, &height);
        glfwGetFramebufferSize(target, &fbWidth, &fbHeight);
        glfwGetCursorPos(target, &x, &y);
        if (width <= 0 || height <= 0 || fbWidth <= 0 || fbHeight <= 0)
            return;
        Point canvas;
        if (renderer->ToCanvas(
                static_cast<int>(x * fbWidth / width), static_cast<int>(y * fbHeight / height), canvas))
        {
            if (level)
            {
                if (!level->UiClick(canvas))
                    level->AttackAt(canvas);
            }
            else if (tutorial)
                tutorial->UiClick(canvas);
        }
    }

    void Resize(GLFWwindow*, int width, int height)
    {
        if (renderer && width > 0 && height > 0)
            renderer->Resize(width, height);
    }

    std::unique_ptr<LevelOne> LoadWorld()
    {
        const auto loadingStarted = std::chrono::steady_clock::now();
        std::atomic<bool> cancelLoading{false};
        std::string lastLoadingStage;
        auto showLoading = [&](const char* stage, float progress, bool ready = false)
        {
            glfwPollEvents();
            if (glfwWindowShouldClose(window))
            {
                cancelLoading.store(true);
                throw LoadingCancelled{};
            }
            int w = 0, h = 0;
            glfwGetFramebufferSize(window, &w, &h);
            if (w <= 0 || h <= 0)
                return;
            renderer->Resize(w, h);
            if (lastLoadingStage != stage)
            {
                lastLoadingStage = stage;
                std::cout << "[loading] " << lastLoadingStage << '\n';
            }
            float elapsed =
                std::chrono::duration<float>(std::chrono::steady_clock::now() - loadingStarted).count();
            LoadingScreen::Draw(*renderer, elapsed, progress, stage, ready);
            glfwSwapBuffers(window);
        };
        showLoading("월드 준비 시작", 0.f);
        std::mutex stageMutex;
        std::string stage = "월드 준비 시작";
        float stageProgress = 0.f;
        // 월드 준비는 CPU 작업만 수행함. GLFW와 렌더러는 메인 스레드에 둠.
        auto pending = std::async(std::launch::async,
            [&]()
            {
                return std::make_unique<LevelOne>(
                    [&](const char* nextStage, float progress)
                    {
                        if (cancelLoading.load())
                            throw LoadingCancelled{};
                        std::lock_guard<std::mutex> lock(stageMutex);
                        stage = nextStage;
                        stageProgress = std::max(stageProgress, progress);
                    });
            });
        while (pending.wait_for(std::chrono::milliseconds(0)) != std::future_status::ready)
        {
            std::string currentStage;
            float currentProgress = 0.f;
            {
                std::lock_guard<std::mutex> lock(stageMutex);
                currentStage = stage;
                currentProgress = stageProgress;
            }
            showLoading(currentStage.c_str(), currentProgress);
            glfwWaitEventsTimeout(.016);
        }
        auto prepared = pending.get();
        showLoading("준비 완료", 1.f, true);
        return prepared;
    }

    bool Tick(float dt, bool focused)
    {
        bool changed = false;
        if (!focused)
            ClearInput();
        if (level)
            level->Update(dt);
        else if (tutorial)
            tutorial->Update(dt);
        if ((level && level->WantsQuit()) || (tutorial && tutorial->WantsQuit()))
            glfwSetWindowShouldClose(window, GLFW_TRUE);
        if (level && level->WantsFullRestart())
        {
            ClearInput();
            level.reset();
            tutorial = std::make_unique<Tutorial>();
            glfwSetWindowTitle(window, "재와 갈대 - 튜토리얼");
            changed = true;
        }
        if (tutorial && tutorial->Completed())
        {
            ClearInput();
            tutorial.reset();
            glfwSetWindowTitle(window, "재와 갈대 - 월드 준비");
            try
            {
                level = LoadWorld();
            }
            catch (const LoadingCancelled&)
            {
                return true;
            }
            catch (const std::exception& error)
            {
                std::cerr << "월드 준비 실패: " << error.what() << "\n";
                glfwSetWindowShouldClose(window, GLFW_TRUE);
                return true;
            }
            level->SaveCheckpoint();
            ClearInput();
            glfwSetWindowTitle(window, "재와 갈대 - 첫 사냥터");
            Monitor::Publish(level->MonitorJson(), focused);
            changed = true;
        }
        return changed;
    }

    void Close()
    {
        // Release all GPU objects before destroying the current GLFW context.
        level.reset();
        tutorial.reset();
        renderer.reset();
        if (window)
            glfwDestroyWindow(window);
        window = nullptr;
        glfwTerminate();
    }
}

int main(int argc, char** argv)
{
    Platform::Initialize(argc > 0 ? argv[0] : nullptr);
    glfwSetErrorCallback(
        [](int code, const char* message)
        {
            std::cerr << "GLFW " << code << ": " << message << '\n';
        });
    if (!glfwInit())
        return 1;
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
#ifdef __APPLE__
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GLFW_TRUE);
#endif
    glfwWindowHint(GLFW_RED_BITS, 8);
    glfwWindowHint(GLFW_GREEN_BITS, 8);
    glfwWindowHint(GLFW_BLUE_BITS, 8);
    glfwWindowHint(GLFW_ALPHA_BITS, 8);
    glfwWindowHint(GLFW_DEPTH_BITS, 0);
    glfwWindowHint(GLFW_STENCIL_BITS, 0);
    glfwWindowHint(GLFW_SAMPLES, 0);
    glfwWindowHint(GLFW_SRGB_CAPABLE, GLFW_FALSE);
    glfwWindowHint(GLFW_DOUBLEBUFFER, GLFW_TRUE);
    window = glfwCreateWindow(1280, 800, "재와 갈대 - 첫 사냥터", nullptr, nullptr);
    if (!window)
    {
        glfwTerminate();
        return 1;
    }
    glfwMakeContextCurrent(window);
    // Keep the old timer-paced cadence; do not add a second VSync wait.
    glfwSwapInterval(0);
    glewExperimental = GL_TRUE;
    GLenum status = glewInit();
    if (status != GLEW_OK || !GLEW_VERSION_3_3)
    {
        std::cerr << "OpenGL 3.3 지원과 GLEW 초기화가 필요합니다.\n";
        Close();
        return 1;
    }
    while (glGetError() != GL_NO_ERROR)
    {
    }
    renderer = std::make_unique<Renderer>(1280, 800);
    if (!renderer->IsInitialized())
    {
        std::cerr << "렌더러 초기화 실패\n";
        Close();
        return 1;
    }
    PlayerProgress savedProgress;
    try
    {
        if (!savedProgress.Load() || !savedProgress.hasWorldSnapshot)
        {
            tutorial = std::make_unique<Tutorial>();
            glfwSetWindowTitle(window, "재와 갈대 - 튜토리얼");
        }
        else
            level = LoadWorld();
    }
    catch (const LoadingCancelled&)
    {
        Close();
        return 0;
    }
    catch (const std::exception& error)
    {
        std::cerr << "월드 준비 실패: " << error.what() << "\n";
        Close();
        return 1;
    }
    Monitor::StartServer();
    glfwSetKeyCallback(window, Key);
    glfwSetMouseButtonCallback(window, Mouse);
    glfwSetScrollCallback(window,
        [](GLFWwindow*, double, double y)
        {
            if (level && y != 0)
                level->UiScroll(y > 0 ? -1 : 1);
            else if (tutorial && y != 0)
                tutorial->UiScroll(y > 0 ? -1 : 1);
        });
    glfwSetCursorPosCallback(window,
        [](GLFWwindow* target, double x, double y)
        {
            if (!level || !renderer)
                return;
            int w = 0, h = 0, fw = 0, fh = 0;
            glfwGetWindowSize(target, &w, &h);
            glfwGetFramebufferSize(target, &fw, &fh);
            Point p = {-1, -1};
            if (w > 0 && h > 0)
                renderer->ToCanvas(static_cast<int>(x * fw / w), static_cast<int>(y * fh / h), p);
            level->UiPointer(p);
        });
    glfwSetFramebufferSizeCallback(window, Resize);
    glfwSetWindowFocusCallback(window,
        [](GLFWwindow*, int focused)
        {
            if (!focused)
                ClearInput();
        });
    int width = 0, height = 0;
    glfwGetFramebufferSize(window, &width, &height);
    Resize(window, width, height);
    using Clock = std::chrono::steady_clock;
    auto previous = Clock::now(), next = previous + std::chrono::milliseconds(16);
    auto lastMonitor = previous - std::chrono::seconds(1);
    while (!glfwWindowShouldClose(window))
    {
        auto now = Clock::now();
        if (now < next)
        {
            glfwWaitEventsTimeout(std::chrono::duration<double>(next - now).count());
            continue;
        }
        glfwPollEvents();
        if (glfwWindowShouldClose(window))
            break;
        now = Clock::now();
        float dt = std::chrono::duration<float>(now - previous).count();
        previous = now;
        bool focused = glfwGetWindowAttrib(window, GLFW_FOCUSED) == GLFW_TRUE;
        if (Tick(dt, focused))
            previous = Clock::now();
        if (glfwWindowShouldClose(window))
            break;
        if (now - lastMonitor >= std::chrono::seconds(1))
        {
            Monitor::Publish(level ? level->MonitorJson() : tutorial->MonitorJson(), focused);
            lastMonitor = now;
        }
        next = Clock::now() + std::chrono::milliseconds(16);
        glfwGetFramebufferSize(window, &width, &height);
        if (width > 0 && height > 0)
        {
            if (level)
                level->Render(*renderer);
            else if (tutorial)
                tutorial->Render(*renderer);
            glfwSwapBuffers(window);
        }
    }
    Close();
    return 0;
}
