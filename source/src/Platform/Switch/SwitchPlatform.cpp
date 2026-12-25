#include "SwitchPlatform.h"
#include <GLFW/glfw3.h>
#include <GL/glew.h>

#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <switch.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

struct GLFWwindow {
    NWindow *nwin{nullptr};
    EGLDisplay display{EGL_NO_DISPLAY};
    EGLSurface surface{EGL_NO_SURFACE};
    EGLContext context{EGL_NO_CONTEXT};
    int width{1280};
    int height{720};
    bool shouldClose{false};
    int cursorMode{GLFW_CURSOR_NORMAL};
    void *userPointer{nullptr};
    GLFWwindowsizefun sizeCallback{nullptr};
    GLFWscrollfun scrollCallback{nullptr};
};

namespace {
    GLFWwindow *g_currentWindow = nullptr;
    GLFWerrorfun g_errorCallback = nullptr;
    PadState g_pad{};
    bool g_padReady = false;
    bool g_touchReady = false;
    u64 g_startTicks = 0;
    u64 g_buttonsHeld = 0;
    u64 g_buttonsDown = 0;
    double g_cursorX = 640.0;
    double g_cursorY = 360.0;
    bool g_touchActive = false;
    bool g_inMenu = true;
    bool g_isDocked = false;
    bool g_isApplet = false;
    OpenNFS::SwitchPlatform::AnalogInput g_analog{};
    double g_scrollLastTime = 0.0;

    float NormalizeStick(s32 raw, float deadzone = 0.14f) {
        float v = static_cast<float>(raw) / 32767.0f;
        v = std::clamp(v, -1.0f, 1.0f);
        float a = std::fabs(v);
        if (a < deadzone) return 0.0f;
        float scaled = (a - deadzone) / (1.0f - deadzone);
        // 轻微非线性曲线，让微调入弯更顺手
        float curved = scaled * (0.65f + 0.35f * scaled);
        return v < 0.0f ? -curved : curved;
    }

    void UpdateDockedResolution(GLFWwindow *win) {
        if (!win || !win->nwin) return;
        bool const docked = (appletGetOperationMode() == AppletOperationMode_Console);
        int const targetW = docked ? 1920 : 1280;
        int const targetH = docked ? 1080 : 720;
        g_isDocked = docked;
        if (win->width != targetW || win->height != targetH) {
            win->width = targetW;
            win->height = targetH;
            nwindowSetDimensions(win->nwin, targetW, targetH);
            if (win->sizeCallback) {
                win->sizeCallback(win, targetW, targetH);
            }
        }
    }

    bool InitEGL(GLFWwindow *win) {
        setenv("MESA_NO_ERROR", "1", 1);
        win->nwin = nwindowGetDefault();
        if (!win->nwin) {
            std::fprintf(stderr, "[SwitchPlatform] nwindowGetDefault() failed\n");
            return false;
        }
        g_isDocked = (appletGetOperationMode() == AppletOperationMode_Console);
        win->width = g_isDocked ? 1920 : 1280;
        win->height = g_isDocked ? 1080 : 720;
        // 精确设置 1:1 帧缓冲尺寸，避免 Y 轴裁剪错位导致画面放大截断
        nwindowSetDimensions(win->nwin, win->width, win->height);

        win->display = eglGetDisplay(EGL_DEFAULT_DISPLAY);
        if (win->display == EGL_NO_DISPLAY) {
            std::fprintf(stderr, "[SwitchPlatform] eglGetDisplay failed: 0x%x\n", eglGetError());
            return false;
        }
        if (eglInitialize(win->display, nullptr, nullptr) == EGL_FALSE) {
            std::fprintf(stderr, "[SwitchPlatform] eglInitialize failed: 0x%x\n", eglGetError());
            return false;
        }
        if (eglBindAPI(EGL_OPENGL_API) == EGL_FALSE) {
            std::fprintf(stderr, "[SwitchPlatform] eglBindAPI(EGL_OPENGL_API) failed: 0x%x\n", eglGetError());
            return false;
        }

        // Switch Tegra X1 掌机模式 GPU 仅 307.2 MHz、带宽 21.3 GB/s，
        // 关闭硬件 2x MSAA 可直接省去双倍颜色/深度带宽与每帧全屏 Resolve，帧率大幅跃升且原生 720p/1080p 依然清晰锐利
        static EGLint const configAttribs[] = {
            EGL_RENDERABLE_TYPE, EGL_OPENGL_BIT,
            EGL_RED_SIZE, 8,
            EGL_GREEN_SIZE, 8,
            EGL_BLUE_SIZE, 8,
            EGL_ALPHA_SIZE, 8,
            EGL_DEPTH_SIZE, 24,
            EGL_STENCIL_SIZE, 8,
            EGL_NONE
        };
        EGLConfig config = nullptr;
        EGLint numConfigs = 0;
        bool const msaaEnabled = false;
        if (!eglChooseConfig(win->display, configAttribs, &config, 1, &numConfigs) || numConfigs == 0) {
            std::fprintf(stderr, "[SwitchPlatform] eglChooseConfig failed: 0x%x\n", eglGetError());
            return false;
        }

        win->surface = eglCreateWindowSurface(win->display, config, win->nwin, nullptr);
        if (win->surface == EGL_NO_SURFACE) {
            std::fprintf(stderr, "[SwitchPlatform] eglCreateWindowSurface failed: 0x%x\n", eglGetError());
            return false;
        }

        static EGLint const ctx43Attribs[] = {
            EGL_CONTEXT_OPENGL_PROFILE_MASK_KHR, EGL_CONTEXT_OPENGL_CORE_PROFILE_BIT_KHR,
            EGL_CONTEXT_MAJOR_VERSION_KHR, 4,
            EGL_CONTEXT_MINOR_VERSION_KHR, 3,
            EGL_NONE
        };
        win->context = eglCreateContext(win->display, config, EGL_NO_CONTEXT, ctx43Attribs);
        if (win->context == EGL_NO_CONTEXT) {
            std::fprintf(stderr, "[SwitchPlatform] GL 4.3 Core context failed (0x%x), retrying 3.3 Core...\n", eglGetError());
            static EGLint const ctx33Attribs[] = {
                EGL_CONTEXT_OPENGL_PROFILE_MASK_KHR, EGL_CONTEXT_OPENGL_CORE_PROFILE_BIT_KHR,
                EGL_CONTEXT_MAJOR_VERSION_KHR, 3,
                EGL_CONTEXT_MINOR_VERSION_KHR, 3,
                EGL_NONE
            };
            win->context = eglCreateContext(win->display, config, EGL_NO_CONTEXT, ctx33Attribs);
        }
        if (win->context == EGL_NO_CONTEXT) {
            std::fprintf(stderr, "[SwitchPlatform] eglCreateContext failed: 0x%x\n", eglGetError());
            return false;
        }

        if (eglMakeCurrent(win->display, win->surface, win->surface, win->context) == EGL_FALSE) {
            std::fprintf(stderr, "[SwitchPlatform] eglMakeCurrent failed: 0x%x\n", eglGetError());
            return false;
        }
        eglSwapInterval(win->display, 1);
        if (msaaEnabled) {
            glEnable(GL_MULTISAMPLE);
        }
        char dbg[180];
        int n = std::snprintf(dbg, sizeof(dbg), "[SwitchPlatform] EGL Desktop OpenGL initialized (%dx%d, docked=%d, msaa=%s)\n",
                              win->width, win->height, g_isDocked ? 1 : 0, msaaEnabled ? "2x" : "off");
        if (n > 0) svcOutputDebugString(dbg, static_cast<size_t>(n));
        return true;
    }

    void DeinitEGL(GLFWwindow *win) {
        if (!win) return;
        if (win->display != EGL_NO_DISPLAY) {
            eglMakeCurrent(win->display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
            if (win->context != EGL_NO_CONTEXT) {
                eglDestroyContext(win->display, win->context);
                win->context = EGL_NO_CONTEXT;
            }
            if (win->surface != EGL_NO_SURFACE) {
                eglDestroySurface(win->display, win->surface);
                win->surface = EGL_NO_SURFACE;
            }
            eglTerminate(win->display);
            win->display = EGL_NO_DISPLAY;
        }
    }
} // namespace

namespace OpenNFS::SwitchPlatform {
    AnalogInput const &GetAnalogInput() { return g_analog; }
    void SetMenuMode(bool inMenu) { g_inMenu = inMenu; }
    bool IsMenuMode() { return g_inMenu; }
    int GetWidth() { return g_currentWindow ? g_currentWindow->width : 1280; }
    int GetHeight() { return g_currentWindow ? g_currentWindow->height : 720; }
    bool IsDocked() { return g_isDocked; }
    bool IsAppletMode() { return g_isApplet; }
} // namespace OpenNFS::SwitchPlatform

extern "C" {

int glfwInit(void) {
    g_startTicks = armGetSystemTick();
    AppletType const at = appletGetAppletType();
    g_isApplet = (at != AppletType_Application && at != AppletType_SystemApplication);

    if (!g_padReady) {
        padConfigureInput(1, HidNpadStyleSet_NpadStandard);
        padInitializeDefault(&g_pad);
        g_padReady = true;
    }
    if (!g_touchReady) {
        hidInitializeTouchScreen();
        g_touchReady = true;
    }
    return GLFW_TRUE;
}

void glfwTerminate(void) {
    if (g_currentWindow) {
        DeinitEGL(g_currentWindow);
        delete g_currentWindow;
        g_currentWindow = nullptr;
    }
}

GLFWerrorfun glfwSetErrorCallback(GLFWerrorfun callback) {
    GLFWerrorfun prev = g_errorCallback;
    g_errorCallback = callback;
    return prev;
}

void glfwWindowHint(int /*hint*/, int /*value*/) {}

GLFWmonitor *glfwGetPrimaryMonitor(void) {
    return reinterpret_cast<GLFWmonitor *>(1);
}

void glfwGetMonitorWorkarea(GLFWmonitor * /*monitor*/, int *xpos, int *ypos, int *width, int *height) {
    bool const docked = (appletGetOperationMode() == AppletOperationMode_Console);
    if (xpos) *xpos = 0;
    if (ypos) *ypos = 0;
    if (width) *width = docked ? 1920 : 1280;
    if (height) *height = docked ? 1080 : 720;
}

GLFWwindow *glfwCreateWindow(int /*width*/, int /*height*/, const char * /*title*/, GLFWmonitor * /*monitor*/, GLFWwindow * /*share*/) {
    auto *win = new GLFWwindow();
    if (!InitEGL(win)) {
        DeinitEGL(win);
        delete win;
        return nullptr;
    }
    g_currentWindow = win;
    // Switch 无实体鼠标：默认光标置于屏外，避免静止虚拟光标悬停在下拉框边缘触发自动滚动
    g_cursorX = -1000.0;
    g_cursorY = -1000.0;
    return win;
}

void glfwDestroyWindow(GLFWwindow *window) {
    if (!window) return;
    if (g_currentWindow == window) g_currentWindow = nullptr;
    DeinitEGL(window);
    delete window;
}

void glfwMakeContextCurrent(GLFWwindow *window) {
    g_currentWindow = window;
    if (window && window->display != EGL_NO_DISPLAY && window->context != EGL_NO_CONTEXT) {
        eglMakeCurrent(window->display, window->surface, window->surface, window->context);
    }
}

GLFWwindow *glfwGetCurrentContext(void) {
    return g_currentWindow;
}

void glfwSwapBuffers(GLFWwindow *window) {
    if (window && window->display != EGL_NO_DISPLAY && window->surface != EGL_NO_SURFACE) {
        eglSwapBuffers(window->display, window->surface);
        static bool firstPresented = false;
        static int frameCount = 0;
        static double fpsStart = 0.0;
        double const now = glfwGetTime();
        if (fpsStart == 0.0) fpsStart = now;
        ++frameCount;
        if (!firstPresented) {
            firstPresented = true;
            char msg[128];
            int n = std::snprintf(msg, sizeof(msg), "[SwitchPlatform] FIRST FRAME PRESENTED! (%dx%d)\n", window->width, window->height);
            if (n > 0) svcOutputDebugString(msg, static_cast<size_t>(n));
        } else if (now - fpsStart >= 2.0) {
            double const fps = static_cast<double>(frameCount) / (now - fpsStart);
            char msg[128];
            int n = std::snprintf(msg, sizeof(msg), "[SwitchPlatform] Perf: %.1f FPS (%dx%d)\n", fps, window->width, window->height);
            if (n > 0) svcOutputDebugString(msg, static_cast<size_t>(n));
            frameCount = 0;
            fpsStart = now;
        }
    }
}

void glfwPollEvents(void) {
    if (!appletMainLoop()) {
        if (g_currentWindow) g_currentWindow->shouldClose = true;
        return;
    }

    UpdateDockedResolution(g_currentWindow);

    padUpdate(&g_pad);
    g_buttonsHeld = padGetButtons(&g_pad);
    g_buttonsDown = padGetButtonsDown(&g_pad);

    HidAnalogStickState const stickL = padGetStickPos(&g_pad, 0);
    HidAnalogStickState const stickR = padGetStickPos(&g_pad, 1);

    g_analog.steerX = NormalizeStick(stickL.x, 0.14f);
    g_analog.steerY = NormalizeStick(stickL.y, 0.14f);
    g_analog.rightX = NormalizeStick(stickR.x, 0.16f);
    g_analog.rightY = NormalizeStick(stickR.y, 0.16f);
    g_analog.hasAnalogSteer = std::fabs(g_analog.steerX) > 0.001f;

    bool const accelBtn = (g_buttonsHeld & (HidNpadButton_ZR | HidNpadButton_A)) != 0;
    bool const brakeBtn = (g_buttonsHeld & (HidNpadButton_ZL | HidNpadButton_B)) != 0;
    g_analog.throttle = accelBtn ? 1.0f : 0.0f;
    g_analog.brake = brakeBtn ? 1.0f : 0.0f;

    // 调试面板组合键：同时按 L3+R3，或 L+R+Minus
    bool const sticksDown = ((g_buttonsHeld & HidNpadButton_StickL) && (g_buttonsDown & HidNpadButton_StickR)) ||
                            ((g_buttonsHeld & HidNpadButton_StickR) && (g_buttonsDown & HidNpadButton_StickL));
    bool const shoulderDebug = (g_buttonsHeld & HidNpadButton_L) && (g_buttonsHeld & HidNpadButton_R) &&
                               (g_buttonsDown & HidNpadButton_Minus);
    g_analog.debugTogglePressed = sticksDown || shoulderDebug;

    // 掌机触摸屏读取（触摸坐标为 1280x720 基准，缩放到当前窗口尺寸）
    HidTouchScreenState touchState{};
    bool const prevTouch = g_touchActive;
    g_touchActive = false;
    if (hidGetTouchScreenStates(&touchState, 1) && touchState.count > 0) {
        g_touchActive = true;
        int const w = g_currentWindow ? g_currentWindow->width : 1280;
        int const h = g_currentWindow ? g_currentWindow->height : 720;
        g_cursorX = static_cast<double>(touchState.touches[0].x) * static_cast<double>(w) / 1280.0;
        g_cursorY = static_cast<double>(touchState.touches[0].y) * static_cast<double>(h) / 720.0;
    } else if (g_inMenu && (std::fabs(g_analog.rightX) > 0.08f || std::fabs(g_analog.rightY) > 0.08f)) {
        // 菜单或选车展厅下，右摇杆可微移光标/旋转展厅视角
        int const w = g_currentWindow ? g_currentWindow->width : 1280;
        int const h = g_currentWindow ? g_currentWindow->height : 720;
        if (g_cursorX < 0.0 || g_cursorY < 0.0) {
            g_cursorX = w * 0.65;
            g_cursorY = h * 0.50;
        }
        g_cursorX = std::clamp(g_cursorX + g_analog.rightX * 14.0, 0.0, static_cast<double>(w));
        g_cursorY = std::clamp(g_cursorY - g_analog.rightY * 14.0, 0.0, static_cast<double>(h));
    } else if (prevTouch ||
               (g_inMenu && ((g_buttonsHeld & (HidNpadButton_Up | HidNpadButton_Down | HidNpadButton_Left | HidNpadButton_Right |
                                               HidNpadButton_A | HidNpadButton_B | HidNpadButton_L | HidNpadButton_R)) != 0 ||
                             std::fabs(g_analog.steerX) > 0.25f || std::fabs(g_analog.steerY) > 0.25f))) {
        // 手指松开触摸或使用手柄导航时，立刻将隐藏光标移出屏外，彻底杜绝幽灵光标悬停干扰下拉菜单
        g_cursorX = -1000.0;
        g_cursorY = -1000.0;
    }
    g_analog.touchDown = g_touchActive;
    g_analog.touchX = g_cursorX;
    g_analog.touchY = g_cursorY;

    // 菜单模式下 L / R 触发滚轮事件（方便长下拉菜单和车展缩放）
    if (g_currentWindow && g_currentWindow->scrollCallback && g_inMenu) {
        double const now = glfwGetTime();
        if (now - g_scrollLastTime > 0.14) {
            if (g_buttonsHeld & HidNpadButton_L) {
                g_currentWindow->scrollCallback(g_currentWindow, 0.0, 1.0);
                g_scrollLastTime = now;
            } else if (g_buttonsHeld & HidNpadButton_R) {
                g_currentWindow->scrollCallback(g_currentWindow, 0.0, -1.0);
                g_scrollLastTime = now;
            }
        }
    }
}

int glfwWindowShouldClose(GLFWwindow *window) {
    return (window && window->shouldClose) ? GLFW_TRUE : GLFW_FALSE;
}

void glfwSetWindowShouldClose(GLFWwindow *window, int value) {
    if (window) window->shouldClose = (value != 0);
}

double glfwGetTime(void) {
    u64 const elapsed = armGetSystemTick() - g_startTicks;
    // Tegra X1 系统计数器固定 19.2 MHz (625/12 ns per tick)
    return static_cast<double>(elapsed) / 19200000.0;
}

void glfwSetInputMode(GLFWwindow *window, int mode, int value) {
    if (window && mode == GLFW_CURSOR) {
        window->cursorMode = value;
        g_inMenu = (value == GLFW_CURSOR_NORMAL);
    }
}

int glfwGetKey(GLFWwindow * /*window*/, int key) {
    auto held = [](u64 mask) { return (g_buttonsHeld & mask) != 0; };
    constexpr float kMenuStickThresh = 0.55f;

    switch (key) {
    // 驾驶输入（InputManager::Scan 读取 W/S/A/D/R/Space/L/C/Tab/Backspace/Escape/[/]）
    case GLFW_KEY_W:
        return (held(HidNpadButton_ZR) || (!g_inMenu && held(HidNpadButton_A))) ? GLFW_PRESS : GLFW_RELEASE;
    case GLFW_KEY_S:
        return (held(HidNpadButton_ZL) || (!g_inMenu && held(HidNpadButton_B))) ? GLFW_PRESS : GLFW_RELEASE;
    case GLFW_KEY_A:
        return (!g_inMenu && (held(HidNpadButton_Left) || g_analog.steerX < -0.15f)) ? GLFW_PRESS : GLFW_RELEASE;
    case GLFW_KEY_D:
        return (!g_inMenu && (held(HidNpadButton_Right) || g_analog.steerX > 0.15f)) ? GLFW_PRESS : GLFW_RELEASE;
    case GLFW_KEY_SPACE:
        // 驾驶时 Y 为手刹；菜单中仅 A 映射到 Enter，避免 Y 误触发
        return (!g_inMenu && held(HidNpadButton_Y)) ? GLFW_PRESS : GLFW_RELEASE;
    case GLFW_KEY_R:
        return GLFW_RELEASE; // 倒车通过自动档刹车停稳后自动挂 R 或手动降档
    case GLFW_KEY_RIGHT_BRACKET:
        return (!g_inMenu && held(HidNpadButton_R)) ? GLFW_PRESS : GLFW_RELEASE;
    case GLFW_KEY_LEFT_BRACKET:
        return (!g_inMenu && held(HidNpadButton_L)) ? GLFW_PRESS : GLFW_RELEASE;
    case GLFW_KEY_C:
        return (!g_inMenu && held(HidNpadButton_X)) ? GLFW_PRESS : GLFW_RELEASE;
    case GLFW_KEY_L:
        return (!g_inMenu && held(HidNpadButton_Up)) ? GLFW_PRESS : GLFW_RELEASE;
    case GLFW_KEY_H:
        return (!g_inMenu && held(HidNpadButton_Up)) ? GLFW_PRESS : GLFW_RELEASE;
    case GLFW_KEY_J:
        return (!g_inMenu && held(HidNpadButton_StickL)) ? GLFW_PRESS : GLFW_RELEASE;
    case GLFW_KEY_K:
        return (!g_inMenu && held(HidNpadButton_StickR)) ? GLFW_PRESS : GLFW_RELEASE;
    case GLFW_KEY_P:
        return (!g_inMenu && held(HidNpadButton_X)) ? GLFW_PRESS : GLFW_RELEASE;
    case GLFW_KEY_BACKSPACE:
        return (!g_inMenu && held(HidNpadButton_Down)) ? GLFW_PRESS : GLFW_RELEASE;
    case GLFW_KEY_TAB:
        // 仅驾驶中按 Minus 切换小地图，避免菜单中 Tab 重复触发下移
        return (!g_inMenu && held(HidNpadButton_Minus)) ? GLFW_PRESS : GLFW_RELEASE;
    case GLFW_KEY_ESCAPE:
        // 驾驶中 Plus 暂停；菜单中 B 或 Plus 返回
        if (g_inMenu) return held(HidNpadButton_B | HidNpadButton_Plus) ? GLFW_PRESS : GLFW_RELEASE;
        return held(HidNpadButton_Plus) ? GLFW_PRESS : GLFW_RELEASE;

    // 菜单焦点导航（UIManager::HandleInput 读取 Up/Down/Left/Right/Enter）
    case GLFW_KEY_UP:
        return (held(HidNpadButton_Up) || g_analog.steerY > kMenuStickThresh) ? GLFW_PRESS : GLFW_RELEASE;
    case GLFW_KEY_DOWN:
        return (held(HidNpadButton_Down) || g_analog.steerY < -kMenuStickThresh) ? GLFW_PRESS : GLFW_RELEASE;
    case GLFW_KEY_LEFT:
        return (held(HidNpadButton_Left) || g_analog.steerX < -kMenuStickThresh) ? GLFW_PRESS : GLFW_RELEASE;
    case GLFW_KEY_RIGHT:
        return (held(HidNpadButton_Right) || g_analog.steerX > kMenuStickThresh) ? GLFW_PRESS : GLFW_RELEASE;
    case GLFW_KEY_ENTER:
        return (g_inMenu && held(HidNpadButton_A)) ? GLFW_PRESS : GLFW_RELEASE;
    case GLFW_KEY_KP_ADD:
    case GLFW_KEY_KP_SUBTRACT:
    case GLFW_KEY_LEFT_SHIFT:
    default:
        return GLFW_RELEASE;
    }
}

int glfwGetMouseButton(GLFWwindow * /*window*/, int button) {
    if (button == GLFW_MOUSE_BUTTON_LEFT) {
        // 触摸屏点击，或菜单里右摇杆拖动车展预览时模拟左键按下
        if (g_touchActive) return GLFW_PRESS;
        if (g_inMenu && (std::fabs(g_analog.rightX) > 0.1f || std::fabs(g_analog.rightY) > 0.1f)) {
            return GLFW_PRESS;
        }
    }
    return GLFW_RELEASE;
}

void glfwGetCursorPos(GLFWwindow * /*window*/, double *xpos, double *ypos) {
    if (xpos) *xpos = g_cursorX;
    if (ypos) *ypos = g_cursorY;
}

void glfwSetCursorPos(GLFWwindow * /*window*/, double xpos, double ypos) {
    g_cursorX = xpos;
    g_cursorY = ypos;
}

void glfwGetWindowSize(GLFWwindow *window, int *width, int *height) {
    int const w = window ? window->width : 1280;
    int const h = window ? window->height : 720;
    if (width) *width = w;
    if (height) *height = h;
}

void glfwGetFramebufferSize(GLFWwindow *window, int *width, int *height) {
    glfwGetWindowSize(window, width, height);
}

void glfwSetWindowSizeCallback(GLFWwindow *window, GLFWwindowsizefun callback) {
    if (window) window->sizeCallback = callback;
}

void glfwSetScrollCallback(GLFWwindow *window, GLFWscrollfun callback) {
    if (window) window->scrollCallback = callback;
}

void glfwSetWindowUserPointer(GLFWwindow *window, void *pointer) {
    if (window) window->userPointer = pointer;
}

void *glfwGetWindowUserPointer(GLFWwindow *window) {
    return window ? window->userPointer : nullptr;
}

GLFWglproc glfwGetProcAddress(const char *procname) {
    return reinterpret_cast<GLFWglproc>(eglGetProcAddress(procname));
}

} // extern "C"
