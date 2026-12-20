// LAST REMINDER / «ЭХО» — точка входа.
// Игра на C++17 + SDL2, нативная под Linux. Без Python, без веба.
#include "platform.h"
#include "audio.h"
#include "game.h"
#include "assets.h"
#include <SDL.h>

int runSelfTest(); // selftest.cpp

int main(int argc, char** argv) {
    bool selftest = false;
    int maxFrames = -1;
    const char* screenshot = nullptr;
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--selftest")) selftest = true;
        else if (!strcmp(argv[i], "--frames") && i + 1 < argc) maxFrames = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--screenshot") && i + 1 < argc) screenshot = argv[++i];
        else if (!strcmp(argv[i], "--help")) {
            printf("Использование: lastreminder [--selftest] [--frames N] [--screenshot file.ppm]\n");
            return 0;
        }
    }

    if (selftest) {
        g_world.build();
        g_npcs.init();
        g_assets.init();
        return runSelfTest();
    }

    // Шрифт и рендер.
    Renderer rnd;
    if (!rnd.init()) {
        fprintf(stderr, "Не удалось загрузить шрифт. Нужен файл assets/fonts/JetBrainsMono-Regular.ttf\n"
                        "Запускайте из каталога репозитория или установите: make install\n");
        return 1;
    }
    g_assets.init();
    g_audio.init();
    g_world.build();
    g_game.init(true);
    g_npcs.planDay(0, g_game.rng);

    Platform pf;
    if (!pf.init("LAST REMINDER / ЭХО", false)) return 1;

    Input in;
    u64 prev = SDL_GetPerformanceCounter();
    const u64 freq = SDL_GetPerformanceFrequency();
    int frame = 0;

    // Быстрый старт для смоук-тестов: LASTREMINDER_WARP="map,tx,ty" и LASTREMINDER_UI.
    if (maxFrames > 0) {
        g_game.init(true);
        g_game.p.prologue = false;
        g_game.p.day = 3;
        g_game.p.minutes = 12 * 60;
        g_game.p.mapId = MAP_DISTRICT;
        g_game.p.pos = Vec2{20 * TILE, 20 * TILE};
        g_game.ui = UiMode::Field;
        if (const char* w = getenv("LASTREMINDER_WARP")) {
            int mx = MAP_DISTRICT, tx = 20, ty = 20;
            sscanf(w, "%d,%d,%d", &mx, &tx, &ty);
            if (mx >= 0 && mx < MAP_COUNT) {
                g_game.p.mapId = mx;
                g_game.p.pos = Vec2{(f32)(tx * TILE + 8), (f32)(ty * TILE + 8)};
            }
        }
        if (const char* u = getenv("LASTREMINDER_UI")) {
            if (!strcmp(u, "phone")) g_game.ui = UiMode::Phone;
            else if (!strcmp(u, "phonemap")) { g_game.ui = UiMode::Phone; g_game.phoneTab = 4; }
            else if (!strcmp(u, "board")) g_game.ui = UiMode::Board;
            else if (!strcmp(u, "inventory")) g_game.ui = UiMode::Inventory;
            else if (!strcmp(u, "novel")) {
                g_game.ui = UiMode::Novel;
                g_game.startDialogue(Story::morning(3));
            } else if (!strcmp(u, "title")) g_game.ui = UiMode::Title;
            else if (!strcmp(u, "warning")) { g_game.ui = UiMode::Warning; g_game.warningPage = 0; }
        }
        if (const char* t = getenv("LASTREMINDER_TIME")) {
            g_game.p.minutes = (f32)atoi(t);
        }
        if (const char* d = getenv("LASTREMINDER_DAY")) {
            g_game.p.day = atoi(d);
        }
        if (const char* s = getenv("LASTREMINDER_SAN")) {
            g_game.p.momSan = (f32)atoi(s);
            g_game.p.globSan = (f32)atoi(s);
        }
    }

    while (true) {
        pf.poll(in);
        if (in.quit) break;
        if (g_game.p.day < 0 && g_game.ui == UiMode::Title) {
            // Выход из титульного меню.
            break;
        }
        u64 now = SDL_GetPerformanceCounter();
        f32 dt = (f32)(now - prev) / freq;
        prev = now;
        if (dt > 0.1f) dt = 0.1f;

        g_game.update(dt, in);
        g_game.draw(rnd);
        pf.present(rnd.fb());

        if (maxFrames > 0 && ++frame >= maxFrames) {
            if (screenshot) rnd.savePPM(screenshot);
            break;
        }
    }
    pf.shutdown();
    g_audio.shutdown();
    return 0;
}
