// Платформа: окно SDL2, ввод, вывод кадра, аудиоустройство.
#pragma once
#include "render.h"

struct Input {
    bool down[512] = {false};
    bool pressed[512] = {false};
    bool quit = false;
    std::string textInput;      // символы, введённые в текстовом режиме
    bool textMode = false;
    int mouseX = 0, mouseY = 0;
    bool mouseClicked = false;
    bool windowResized = false;
    // Удобные коды клавиш (см. Приложение A документа).
    enum {
        K_ESC = 41, K_ENTER = 40, K_SPACE = 44, K_TAB = 43,
        K_LSHIFT = 225, K_LCTRL = 224,
        K_W = 26, K_A = 4, K_S = 22, K_D = 7,
        K_UP = 82, K_DOWN = 81, K_LEFT = 80, K_RIGHT = 79,
        K_E = 8, K_R = 21, K_T = 23, K_Y = 28, K_U = 24, K_I = 12,
        K_O = 18, K_P = 19, K_F = 9, K_G = 10, K_H = 11, K_J = 13,
        K_K = 14, K_L = 15, K_Z = 29, K_X = 27, K_C = 6, K_V = 25,
        K_B = 5, K_N = 17, K_M = 16, K_Q = 20,
        K_1 = 30, K_2 = 31, K_3 = 32, K_4 = 33, K_5 = 34,
        K_6 = 35, K_7 = 36, K_8 = 37, K_9 = 38, K_0 = 39,
        K_F1 = 58, K_F2 = 59, K_F5 = 62,
    };
};

class Platform {
public:
    bool init(const char* title, bool fullscreen);
    void shutdown();
    void poll(Input& in);
    void present(const Framebuffer& fb);
    void setRelativeTitle(const char* title);
    bool audioOk = false;
private:
    void* window = nullptr;
    void* renderer = nullptr;
    void* texture = nullptr;
    void* audioDev = nullptr;
    int winW = 0, winH = 0;
};
