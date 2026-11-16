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
#include <memory>
#include <iostream>
#include <chrono>
#include <algorithm>

namespace
{
    std::unique_ptr<Renderer> renderer;
    std::unique_ptr<Tutorial> tutorial;
    std::unique_ptr<LevelOne> level;
    GLFWwindow* window = nullptr;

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
        if (!level || !renderer || button != GLFW_MOUSE_BUTTON_LEFT || action != GLFW_PRESS)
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
            level->AttackAt(canvas);
    }

    void Resize(GLFWwindow*, int width, int height)
    {
        if (renderer && width > 0 && height > 0)
            renderer->Resize(width, height);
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
        if (tutorial && tutorial->Completed())
        {
            ClearInput();
            level = std::make_unique<LevelOne>();
            tutorial.reset();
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
    // TODO: 게임 완성 단계에서 튜토리얼 시작 분기와 옵션 복구.
    // bool tutorialMode=false, villageTest=false;
    // if(tutorialMode) tutorial=std::make_unique<Tutorial>(villageTest); else
    level = std::make_unique<LevelOne>();
    Monitor::StartServer();
    glfwSetKeyCallback(window, Key);
    glfwSetMouseButtonCallback(window, Mouse);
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
