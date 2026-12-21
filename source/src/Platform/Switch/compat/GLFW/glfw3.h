#pragma once

#include <cstdint>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct GLFWwindow GLFWwindow;
typedef struct GLFWmonitor GLFWmonitor;

typedef void (*GLFWerrorfun)(int error_code, const char *description);
typedef void (*GLFWwindowsizefun)(GLFWwindow *window, int width, int height);
typedef void (*GLFWscrollfun)(GLFWwindow *window, double xoffset, double yoffset);
typedef void (*GLFWglproc)(void);

#define GLFW_TRUE 1
#define GLFW_FALSE 0
#define GLFW_RELEASE 0
#define GLFW_PRESS 1
#define GLFW_REPEAT 2

#define GLFW_CONTEXT_VERSION_MAJOR 0x00022002
#define GLFW_CONTEXT_VERSION_MINOR 0x00022003
#define GLFW_OPENGL_FORWARD_COMPAT 0x00022006
#define GLFW_OPENGL_PROFILE        0x00022008
#define GLFW_OPENGL_CORE_PROFILE   0x00032001
#define GLFW_CLIENT_API            0x00022001
#define GLFW_NO_API                0

#define GLFW_CURSOR                0x00033001
#define GLFW_STICKY_KEYS           0x00033002
#define GLFW_CURSOR_NORMAL         0x00034001
#define GLFW_CURSOR_HIDDEN         0x00034002
#define GLFW_CURSOR_DISABLED       0x00034003

#define GLFW_MOUSE_BUTTON_1        0
#define GLFW_MOUSE_BUTTON_2        1
#define GLFW_MOUSE_BUTTON_3        2
#define GLFW_MOUSE_BUTTON_LEFT     GLFW_MOUSE_BUTTON_1
#define GLFW_MOUSE_BUTTON_RIGHT    GLFW_MOUSE_BUTTON_2
#define GLFW_MOUSE_BUTTON_MIDDLE   GLFW_MOUSE_BUTTON_3

#define GLFW_KEY_UNKNOWN           -1
#define GLFW_KEY_SPACE             32
#define GLFW_KEY_A                 65
#define GLFW_KEY_C                 67
#define GLFW_KEY_D                 68
#define GLFW_KEY_H                 72
#define GLFW_KEY_J                 74
#define GLFW_KEY_K                 75
#define GLFW_KEY_L                 76
#define GLFW_KEY_P                 80
#define GLFW_KEY_R                 82
#define GLFW_KEY_S                 83
#define GLFW_KEY_W                 87
#define GLFW_KEY_LEFT_BRACKET      91
#define GLFW_KEY_RIGHT_BRACKET     93
#define GLFW_KEY_ESCAPE            256
#define GLFW_KEY_ENTER             257
#define GLFW_KEY_TAB               258
#define GLFW_KEY_BACKSPACE         259
#define GLFW_KEY_RIGHT             262
#define GLFW_KEY_LEFT              263
#define GLFW_KEY_DOWN              264
#define GLFW_KEY_UP                265
#define GLFW_KEY_KP_SUBTRACT       333
#define GLFW_KEY_KP_ADD            334
#define GLFW_KEY_LEFT_SHIFT        340

int glfwInit(void);
void glfwTerminate(void);
GLFWerrorfun glfwSetErrorCallback(GLFWerrorfun callback);
void glfwWindowHint(int hint, int value);
GLFWmonitor *glfwGetPrimaryMonitor(void);
void glfwGetMonitorWorkarea(GLFWmonitor *monitor, int *xpos, int *ypos, int *width, int *height);
GLFWwindow *glfwCreateWindow(int width, int height, const char *title, GLFWmonitor *monitor, GLFWwindow *share);
void glfwDestroyWindow(GLFWwindow *window);
void glfwMakeContextCurrent(GLFWwindow *window);
GLFWwindow *glfwGetCurrentContext(void);
void glfwSwapBuffers(GLFWwindow *window);
void glfwPollEvents(void);
int glfwWindowShouldClose(GLFWwindow *window);
void glfwSetWindowShouldClose(GLFWwindow *window, int value);
double glfwGetTime(void);
void glfwSetInputMode(GLFWwindow *window, int mode, int value);
int glfwGetKey(GLFWwindow *window, int key);
int glfwGetMouseButton(GLFWwindow *window, int button);
void glfwGetCursorPos(GLFWwindow *window, double *xpos, double *ypos);
void glfwSetCursorPos(GLFWwindow *window, double xpos, double ypos);
void glfwGetWindowSize(GLFWwindow *window, int *width, int *height);
void glfwGetFramebufferSize(GLFWwindow *window, int *width, int *height);
void glfwSetWindowSizeCallback(GLFWwindow *window, GLFWwindowsizefun callback);
void glfwSetScrollCallback(GLFWwindow *window, GLFWscrollfun callback);
void glfwSetWindowUserPointer(GLFWwindow *window, void *pointer);
void *glfwGetWindowUserPointer(GLFWwindow *window);
GLFWglproc glfwGetProcAddress(const char *procname);

#ifdef __cplusplus
}
#endif
