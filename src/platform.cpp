// Платформа SDL2: окно, ввод, рендер кадра, аудио.
#include "platform.h"
#include "audio.h"
#include <SDL.h>

static void audioCallback(void* /*ud*/, Uint8* stream, int len) {
    g_audio.mix(stream, len);
}

bool Platform::init(const char* title, bool fullscreen) {
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_TIMER) != 0) {
        fprintf(stderr, "SDL_Init: %s\n", SDL_GetError());
        return false;
    }
    winW = VIEW_W;
    winH = VIEW_H;
    u32 flags = SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI;
    if (fullscreen) flags |= SDL_WINDOW_FULLSCREEN_DESKTOP;
    SDL_Window* w = SDL_CreateWindow(title, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                                     winW, winH, flags);
    if (!w) {
        fprintf(stderr, "SDL_CreateWindow: %s\n", SDL_GetError());
        return false;
    }
    window = w;
    SDL_Renderer* r = SDL_CreateRenderer(w, -1, SDL_RENDERER_PRESENTVSYNC | SDL_RENDERER_ACCELERATED);
    if (!r) r = SDL_CreateRenderer(w, -1, 0);
    if (!r) {
        fprintf(stderr, "SDL_CreateRenderer: %s\n", SDL_GetError());
        return false;
    }
    renderer = r;
    SDL_RenderSetLogicalSize(r, VIEW_W, VIEW_H);
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "0");
    SDL_Texture* t = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING,
                                       VIEW_W, VIEW_H);
    if (!t) return false;
    texture = t;

    // Аудио: 44100 Гц, стерео, float32.
    SDL_AudioSpec want, have;
    SDL_zero(want);
    want.freq = 44100;
    want.format = AUDIO_F32SYS;
    want.channels = 2;
    want.samples = 1024;
    want.callback = audioCallback;
    SDL_AudioDeviceID dev = SDL_OpenAudioDevice(nullptr, 0, &want, &have, 0);
    if (dev) {
        audioDev = (void*)(uintptr_t)dev;
        audioOk = true;
        SDL_PauseAudioDevice(dev, 0);
    } else {
        fprintf(stderr, "Аудио недоступно: %s\n", SDL_GetError());
    }
    SDL_StartTextInput();
    return true;
}

void Platform::shutdown() {
    if (audioDev) SDL_CloseAudioDevice((SDL_AudioDeviceID)(uintptr_t)audioDev);
    if (texture) SDL_DestroyTexture((SDL_Texture*)texture);
    if (renderer) SDL_DestroyRenderer((SDL_Renderer*)renderer);
    if (window) SDL_DestroyWindow((SDL_Window*)window);
    SDL_Quit();
}

void Platform::poll(Input& in) {
    std::memset(in.pressed, 0, sizeof(in.pressed));
    in.textInput.clear();
    in.mouseClicked = false;
    in.windowResized = false;

    SDL_Event ev;
    while (SDL_PollEvent(&ev)) {
        switch (ev.type) {
        case SDL_QUIT:
            in.quit = true;
            break;
        case SDL_KEYDOWN:
            if (ev.key.keysym.scancode < 512 && !ev.key.repeat)
                in.pressed[ev.key.keysym.scancode] = true;
            break;
        case SDL_TEXTINPUT:
            in.textInput += ev.text.text;
            break;
        case SDL_MOUSEBUTTONDOWN:
            if (ev.button.button == SDL_BUTTON_LEFT) {
                in.mouseClicked = true;
                SDL_GetMouseState(&in.mouseX, &in.mouseY);
            }
            break;
        case SDL_WINDOWEVENT:
            if (ev.window.event == SDL_WINDOWEVENT_SIZE_CHANGED) in.windowResized = true;
            break;
        }
    }
    const Uint8* st = SDL_GetKeyboardState(nullptr);
    for (int i = 0; i < 512; i++) in.down[i] = st[i] != 0;

    int mx, my;
    SDL_GetMouseState(&mx, &my);
    // Переводим в логические координаты кадра.
    int lw, lh;
    SDL_Renderer* r = (SDL_Renderer*)renderer;
    SDL_GetRendererOutputSize(r, &lw, &lh);
    SDL_Rect vp;
    SDL_RenderGetViewport(r, &vp);
    if (vp.w > 0 && vp.h > 0) {
        in.mouseX = (mx - vp.x) * VIEW_W / vp.w;
        in.mouseY = (my - vp.y) * VIEW_H / vp.h;
    }
}

void Platform::present(const Framebuffer& fb) {
    SDL_Texture* t = (SDL_Texture*)texture;
    SDL_UpdateTexture(t, nullptr, fb.px.data(), fb.w * 4);
    SDL_Renderer* r = (SDL_Renderer*)renderer;
    SDL_RenderClear(r);
    SDL_RenderCopy(r, t, nullptr, nullptr);
    SDL_RenderPresent(r);
}

void Platform::setRelativeTitle(const char* title) {
    if (window) SDL_SetWindowTitle((SDL_Window*)window, title);
}
