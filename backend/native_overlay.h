#pragma once

#include "native_frame_gate.h"
#include "imgui.h"
#include "imgui_impl_glfw.h"
#include "imgui_impl_opengl3.h"
#include <GLFW/glfw3.h>
#define GLFW_EXPOSE_NATIVE_X11
#include <GLFW/glfw3native.h>
#include <X11/Xatom.h>
#include <algorithm>
#include <cmath>
#include <iostream>

class NativeOverlay {
public:
    NativeOverlay() = default;
    NativeOverlay(const NativeOverlay&) = delete;
    NativeOverlay& operator=(const NativeOverlay&) = delete;
    ~NativeOverlay() { close(); }
    bool active() const { return window_ != nullptr; }
    bool shouldClose() const { return window_ && glfwWindowShouldClose(window_); }

    bool open(int x, int y, int w, int h) {
        close();
        glfwDefaultWindowHints();
        glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
        glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 0);
        glfwWindowHint(GLFW_TRANSPARENT_FRAMEBUFFER, GLFW_TRUE);
        glfwWindowHint(GLFW_DECORATED, GLFW_FALSE);
        glfwWindowHint(GLFW_FOCUSED, GLFW_FALSE);
        glfwWindowHint(GLFW_FOCUS_ON_SHOW, GLFW_FALSE);
        glfwWindowHint(GLFW_MOUSE_PASSTHROUGH, GLFW_TRUE);
        glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
        window_ = glfwCreateWindow(w, h, "Motion Cue Dots", nullptr, nullptr);
        if (!window_) return false;
        if (!glfwGetWindowAttrib(window_, GLFW_TRANSPARENT_FRAMEBUFFER)) {
            std::cerr << "Transparent framebuffer unavailable." << std::endl;
            close();
            return false;
        }
        Display* display = glfwGetX11Display();
        Window xid = glfwGetX11Window(window_);
        if (!display || !xid) { close(); return false; }
        const Atom atom = XInternAtom(display, "GAMESCOPE_EXTERNAL_OVERLAY", False);
        // Xlib expects a long for format=32 even on LP64.
        unsigned long value = 1;
        XChangeProperty(display, xid, atom, XA_CARDINAL, 32, PropModeReplace,
                        reinterpret_cast<unsigned char*>(&value), 1);
        XFlush(display);
        resize(x, y, w, h);
        glfwMakeContextCurrent(window_);
        glfwSwapInterval(1);
        ImGui::CreateContext();
        context_ = true;
        ImGui::GetIO().IniFilename = nullptr;
        // No input callbacks; the overlay must never handle the game's input.
        platform_ = ImGui_ImplGlfw_InitForOpenGL(window_, false);
        renderer_ = platform_ && ImGui_ImplOpenGL3_Init("#version 130");
        if (!renderer_) { close(); return false; }
        glfwShowWindow(window_);
        glfwSetWindowAttrib(window_, GLFW_MOUSE_PASSTHROUGH, GLFW_TRUE);
        return true;
    }

    bool resize(int x, int y, int w, int h) {
        if (!window_) return false;
        const bool changed = x != x_ || y != y_ || w != width_ || h != height_;
        if (x != x_ || y != y_) glfwSetWindowPos(window_, x, y);
        if (w != width_ || h != height_) glfwSetWindowSize(window_, w, h);
        x_ = x; y_ = y; width_ = w; height_ = h;
        return changed;
    }

    // Geometry matches the original native dots: use premultiplied transparent
    // background and the same eye mask, spacing, and wave animation.
    bool render(int w, int h, float spacing, float radius, double x, double y,
                float wavePhase, bool wave, float red, float green, float blue, float opacity) {
        if (!window_) return false;
        int fbw = 0, fbh = 0;
        glfwGetFramebufferSize(window_, &fbw, &fbh);
        if (fbw <= 0 || fbh <= 0) return false;
        glfwMakeContextCurrent(window_);
        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();
        ImDrawList* dots = ImGui::GetForegroundDrawList();
        const float cx = w * .5f, cy = h * .5f;
        const float eyeHalfW = .375f * w, eyeHalfH = .275f * h;
        const long wrapX = static_cast<long>(std::floor(x / spacing));
        const long wrapY = static_cast<long>(std::floor(y / spacing));
        const float offX = static_cast<float>(x - wrapX * spacing);
        const float offY = static_cast<float>(y - wrapY * spacing);
        const auto ease = [](float v) {
            v = std::clamp(v, 0.f, 1.f); return v * v * (3.f - 2.f * v);
        };
        const int r = static_cast<int>(red*255), g = static_cast<int>(green*255),
                  b = static_cast<int>(blue*255);
        for (int col = -2; col <= static_cast<int>(std::ceil(w / spacing)) + 2; ++col) {
            for (int row = -2; row <= static_cast<int>(std::ceil(h / spacing)) + 2; ++row) {
                const float px = col * spacing + offX, py = row * spacing + offY;
                const float u = (px-cx)/eyeHalfW;
                const float mask = ease((u*u + std::abs(py-cy)/eyeHalfH - 1.f)/1.5f);
                if (mask <= .001f) continue;
                const int alpha = static_cast<int>(opacity * 255 * mask);
                if (!alpha) continue;
                const float scale = !wave ? 1.f : .35f + .90f *
                    ease(((col-wrapX+row-wrapY) & 1L) ? 1.f-wavePhase : wavePhase);
                const float size = radius * mask * scale;
                if (px + size < 0 || py + size < 0 || px - size > w || py - size > h)
                    continue;
                dots->AddCircleFilled({px, py}, size, IM_COL32(r,g,b,alpha), 16);
            }
        }
        ImGui::Render();
        glViewport(0, 0, fbw, fbh);
        glClearColor(0,0,0,0);
        glClear(GL_COLOR_BUFFER_BIT);
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
        glfwSwapBuffers(window_);
        return true;
    }
    void close() {
        if (!window_) return;
        glfwMakeContextCurrent(window_);
        if (renderer_) ImGui_ImplOpenGL3_Shutdown();
        if (platform_) ImGui_ImplGlfw_Shutdown();
        if (context_) ImGui::DestroyContext();
        glfwDestroyWindow(window_);
        window_ = nullptr;
        renderer_ = platform_ = context_ = false;
        x_ = y_ = -1;
        width_ = height_ = 0;
    }
private:
    GLFWwindow* window_ = nullptr;
    bool context_ = false, platform_ = false, renderer_ = false;
    int x_ = -1, y_ = -1, width_ = 0, height_ = 0;
};
