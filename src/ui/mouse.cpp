#include "ui/mouse.hpp"
#include <deque>

// 本项目的桌面版 Raylib 静态库内置 GLFW。只使用该库的两个接口，
// 避免另外链接一份 GLFW 导致当前窗口和输入状态不一致。
struct GLFWwindow;
using MouseCallback = void (*)(GLFWwindow*, int, int, int);
extern "C" GLFWwindow* glfwGetCurrentContext();
extern "C" MouseCallback glfwSetMouseButtonCallback(GLFWwindow*, MouseCallback);

namespace einstein::ui {
namespace {
GLFWwindow* window = nullptr;
MouseCallback original = nullptr;
ClickFrame frames[2];
std::deque<ClickFrame> queues[2];

void recordButton(GLFWwindow* source, int button, int action, int mods) {
    if (original) original(source,button,action,mods);
    if (button != MOUSE_BUTTON_LEFT && button != MOUSE_BUTTON_RIGHT) return;
    auto& pending=queues[button];
    // 在原回调中记录事件发生时的逻辑坐标，保留 Raylib 的 Retina 坐标系。
    const Vector2 point = GetMousePosition();
    if (action == 1) {
        pending.push_back({point, std::nullopt});
    } else if (action == 0) {
        if (pending.empty() || pending.back().release) pending.emplace_back();
        pending.back().release = point;
    }
}
}

MouseInput::MouseInput() {
    window = glfwGetCurrentContext();
    if (window) original = glfwSetMouseButtonCallback(window,recordButton);
}

MouseInput::~MouseInput() {
    if (window) glfwSetMouseButtonCallback(window,original);
    window = nullptr;
    original = nullptr;
    for (auto& queue : queues) queue.clear();
    for (auto& frame : frames) frame = {};
}

void MouseInput::beginFrame() {
    for (int i : {MOUSE_BUTTON_LEFT,MOUSE_BUTTON_RIGHT}) {
        auto& pending=queues[i];
        frames[i]={};
        if (pending.empty()) continue;
        frames[i]=pending.front();
        pending.pop_front();
    }
}

void MouseInput::consumeLeftPress() { frames[MOUSE_BUTTON_LEFT].press.reset(); }

const ClickFrame& MouseInput::left() { return frames[MOUSE_BUTTON_LEFT]; }
const ClickFrame& MouseInput::right() { return frames[MOUSE_BUTTON_RIGHT]; }
}
