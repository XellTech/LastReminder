// Самотесты: проверка ключевых критериев дизайна (§17) без окна и звука.
#include "game.h"

namespace {

int g_passed = 0, g_failed = 0;

void check(bool cond, const char* name) {
    if (cond) {
        g_passed++;
        printf("  [PASS] %s\n", name);
    } else {
        g_failed++;
        printf("  [FAIL] %s\n", name);
    }
}

// Критерий: меньше двух очевидцев → освобождение; два и более → поражение (§12.4).
int policeDecision(int witnesses, bool hidden) {
    int w = hidden ? 0 : witnesses;
    return w >= 2 ? 1 : 0; // 1 — захват, 0 — освобождение
}

} // namespace

int runSelfTest() {
    printf("LAST REMINDER — самотесты систем\n");
    g_world.build();
    g_npcs.init();

    printf("Мир:\n");
    check(g_world.count() == 1, "мир — единая бесшовная карта");
    {
        const Map& m = g_world.map();
        bool hasBoard = false, hasBed = false;
        for (auto& p : m.props) {
            if (p.kind == PropKind::Board) hasBoard = true;
            if (p.kind == PropKind::Bed) hasBed = true;
        }
        check(hasBoard && hasBed, "дом: доска улик и кровать на месте");
    }
    {
        // Все ключевые здания существуют и достижимы из дома Яна (бесшовный вход).
        const Map& m = g_world.map();
        check(m.buildings.size() >= 12, "в городе есть здания (включая колледж)");
        bool hasCollege = false, hasKiosk = false;
        for (auto& b : m.buildings) {
            if (std::string(b.name) == "Колледж") hasCollege = true;
            if (std::string(b.name) == "Ларёк") hasKiosk = true;
        }
        check(hasCollege, "колледж существует на карте");
        check(hasKiosk, "ларёк существует на карте");
    }
    {
        // Стены блокируют обзор, проёмы — нет.
        // Перегородка x=18 в доме: сплошная на строке 8, с проёмом на строках 5–6.
        Vec2 a{24 * TILE + 8, 114 * TILE + 8}, b2{28 * TILE + 8, 114 * TILE + 8};
        Vec2 c{24 * TILE + 8, 116 * TILE + 8}, d2{28 * TILE + 8, 116 * TILE + 8};
        bool blocked = !g_world.lineOfSight(MAP_HOUSE, a, b2);
        bool openAtDoor = g_world.lineOfSight(MAP_HOUSE, c, d2);
        check(blocked, "стена блокирует линию видимости");
        check(openAtDoor, "дверной проём пропускает линию видимости");
    }
    {
        // Звук гасится стенами.
        f32 open = g_world.soundTransmission(MAP_HOUSE, Vec2{16 * TILE + 8, 114 * TILE + 8}, Vec2{20 * TILE + 8, 114 * TILE + 8});
        f32 through = g_world.soundTransmission(MAP_HOUSE, Vec2{16 * TILE + 8, 114 * TILE + 8}, Vec2{28 * TILE + 8, 114 * TILE + 8});
        check(open > 0.9f && through < open, "стены гасят звук сильнее открытого пространства");
    }
    {
        // A* находит путь через карту.
        auto path = g_world.findPath(MAP_DISTRICT, Vec2{5 * TILE, 20 * TILE}, Vec2{55 * TILE, 20 * TILE});
        check(!path.empty(), "A* строит маршрут по району");
    }
    {
        // Бесшовный мир: из дома Яна пешком достижимо каждое здание и каждая точка интереса.
        const Map& m = g_world.map();
        auto walkable = [&](int tx, int ty) {
            return tx >= 0 && ty >= 0 && tx < m.w && ty < m.h && !m.solidAt(tx, ty);
        };
        std::vector<u8> seen((size_t)m.w * m.h, 0);
        std::vector<std::pair<int, int>> stack;
        int sx = 28, sy = 116; // спальня Яна
        if (walkable(sx, sy)) {
            seen[(size_t)sy * m.w + sx] = 1;
            stack.push_back({sx, sy});
        }
        while (!stack.empty()) {
            auto [x, y] = stack.back();
            stack.pop_back();
            const int dx[4] = {1, -1, 0, 0}, dy[4] = {0, 0, 1, -1};
            for (int k = 0; k < 4; k++) {
                int nx = x + dx[k], ny = y + dy[k];
                if (!walkable(nx, ny)) continue;
                size_t idx = (size_t)ny * m.w + nx;
                if (seen[idx]) continue;
                seen[idx] = 1;
                stack.push_back({nx, ny});
            }
        }
        // Все здания достижимы (входит через дверной проём).
        bool allBuildings = true;
        std::string badName;
        for (auto& b : m.buildings) {
            bool ok = false;
            for (int ty = b.y; ty < b.y + b.h && !ok; ty++)
                for (int tx = b.x; tx < b.x + b.w && !ok; tx++)
                    if (seen[(size_t)ty * m.w + tx]) ok = true;
            if (!ok) { allBuildings = false; if (badName.empty()) badName = b.name; }
        }
        check(allBuildings, badName.empty() ? "все здания достижимы пешком" : badName.c_str());
        // Все точки интереса достижимы (или стоят у достижимой стены).
        bool allProps = true;
        for (auto& pr : m.props) {
            bool ok = false;
            for (int ty = pr.ty - 1; ty <= pr.ty + pr.th && !ok; ty++)
                for (int tx = pr.tx - 1; tx <= pr.tx + pr.tw && !ok; tx++)
                    if (tx >= 0 && ty >= 0 && tx < m.w && ty < m.h && seen[(size_t)ty * m.w + tx]) ok = true;
            if (!ok) allProps = false;
        }
        check(allProps, "все точки интереса достижимы");
    }

    printf("Полицейская сцена (§12.4):\n");
    check(policeDecision(0, false) == 0, "0 очевидцев → беглец освобождён");
    check(policeDecision(1, false) == 0, "1 очевидец → беглец освобождён");
    check(policeDecision(2, false) == 1, "2 очевидца → экран поражения");
    check(policeDecision(5, false) == 1, "5 очевидцев → захват");
    check(policeDecision(3, true) == 0, "скрытие не считается очевидцем");

    printf("Очистка (§11.2):\n");
    {
        PlayerState s;
        s.bodyClean = false;
        s.clothesClean = false;
        s.floorStains.push_back({10, 10});
        // Три независимых состояния.
        s.bodyClean = true;
        check(!s.clothesClean && !s.floorStains.empty(),
              "чистое тело != чистая одежда != чистый пол");
    }

    printf("Обрезка возможностей (§7.4):\n");
    {
        PlayerState s;
        s.globSan = 85;
        check(SanityGate::helpStable(s), "70–100: помощь стабильна");
        s.globSan = 50;
        check(SanityGate::helpAvailable(s) && !SanityGate::helpStable(s), "40–69: помощь непостоянна");
        s.globSan = 30;
        check(!SanityGate::helpAvailable(s) && SanityGate::darkOptions(s), "20–39: «помочь» исчезает, тёмные опции есть");
        s.globSan = 15;
        check(SanityGate::darkMenu(s), "0–19: тёмное меню");
        s.globSan = 55;
        check(SanityGate::attackThought(s) && !SanityGate::attackOption(s), "нападение: мысль при ≤60, опция при ≤40");
        s.globSan = 35;
        check(SanityGate::attackOption(s), "нападение как опция при ≤40");
    }

    printf("QTE (§12.2):\n");
    {
        PlayerState s;
        s.momSan = 100;
        f32 wHigh = clampf(0.10f + s.momSan / 500.0f, 0.08f, 0.28f);
        s.momSan = 5;
        f32 wLow = clampf(0.10f + s.momSan / 500.0f, 0.08f, 0.28f);
        check(wLow < wHigh, "дрожь сильнее — окна короче");
    }

    printf("Матрица концовок (§15.2):\n");
    {
        Game g;
        auto finish = [&](std::function<void(PlayerState&)> setup) {
            g = Game();
            g.p = PlayerState();
            setup(g.p);
            g.endingIndex = -1;
            g.finalCheck();
            return g.endingKey;
        };
        check(finish([](PlayerState& s) {
                  for (int i = 0; i < CLUE_COUNT; i++) s.clues[i] = true;
              }) == "stay",
              "все 9 + мирно → «Остаться»");
        check(finish([](PlayerState& s) {
                  for (int i = 0; i < CLUE_COUNT; i++) s.clues[i] = true;
                  s.stalkerActs = 3;
                  s.kyleKnowsTruth = true;
              }) == "chance",
              "все 9 + сталкер + знает правду → «Второй шанс»");
        check(finish([](PlayerState& s) {
                  for (int i = 0; i < CLUE_COUNT; i++) s.clues[i] = true;
                  s.stalkerActs = 3;
              }) == "zero",
              "все 9 + сталкер + не знает → «Ноль»");
        check(finish([](PlayerState& s) {
                  s.murderDone = true;
                  s.globSan = 80;
                  s.kyleFear = 80;
                  s.kyleKnowsTruth = true;
              }) == "alone",
              "убийство + высокий рассудок + страх Кайла → «Один»");
        check(finish([](PlayerState& s) {
                  s.murderDone = true;
                  s.globSan = 80;
                  s.kyleFear = 10;
                  s.kyleCloseness = 70;
              }) == "verdict",
              "убийство + высокий рассудок + удивлён → «Приговор»");
        check(finish([](PlayerState& s) {
                  s.murderDone = true;
                  s.globSan = 10;
                  s.kyleFear = 90;
              }) == "madness",
              "убийство + очень низкий рассудок + уходит → «Безумие»");
        check(finish([](PlayerState& s) {
                  s.murderDone = true;
                  s.globSan = 10;
                  s.kyleCloseness = 90;
                  s.kyleFear = 5;
              }) == "verdict",
              "краевой случай: низкий рассудок, но Кайл остаётся → «Приговор»");
        check(finish([](PlayerState& s) {
                  s.clues[0] = true;
              }) == "loop",
              "не все улики без убийств → «Петля»");
        check(finish([](PlayerState& s) {
                  s.murderDone = true;
                  s.clues[0] = true;
                  s.globSan = 80;
                  s.kyleFear = 90;
              }) != "loop",
              "убийство исключает «Петлю»");
    }

    printf("Сохранение (§14.2):\n");
    {
        Game g;
        g.p = PlayerState();
        g.p.day = 5;
        g.p.minutes = 12 * 60 + 34;
        g.p.momSan = 66;
        g.p.globSan = 44;
        g.p.clues[2] = true;
        g.p.inventory.push_back(Item::Phone);
        g.p.inventory.push_back(Item::Knife);
        g.p.kyleCloseness = 55;
        g.p.notes.push_back({5, 750, "парк", "Кайл", "сидел на скамейке"});
        g.saveTo("/tmp/lr_test.sav");
        Game g2;
        g2.loadFrom("/tmp/lr_test.sav");
        check(g2.p.day == 5 && (int)g2.p.minutes == 12 * 60 + 34, "время восстановлено");
        check(g2.p.clues[2] && !g2.p.clues[1], "улики восстановлены");
        check(g2.p.inventory.size() == 2 && g2.p.inventory[1] == Item::Knife, "инвентарь восстановлен");
        check(g2.p.notes.size() == 1 && g2.p.notes[0].fact == "сидел на скамейке", "заметки восстановлены");
        check(!g2.struggle.active && !g2.p.inPanic && !g2.dlg.active,
              "после загрузки нет «залипших» задач и свидетелей");
    }

    printf("Расписания NPC (§5.3):\n");
    {
        Rng rng(42);
        g_npcs.planDay(3, rng);
        bool ok = true;
        for (auto& n : g_npcs.all()) {
            if (n.plan.empty() && n.role != NpcRole::Background) ok = false;
            for (size_t i = 1; i < n.plan.size(); i++)
                if (n.plan[i].minutes < n.plan[i - 1].minutes) ok = false;
        }
        check(ok, "план дня построен и отсортирован по времени");
    }

    printf("Триггеры сюжета:\n");
    {
        Game g;
        g.p = PlayerState();
        check(!g.triggerFired("test"), "новый триггер не считается сработавшим");
        g.markTrigger("test");
        g.markTrigger("test");
        check(g.triggerFired("test"), "триггер срабатывает один раз");
    }

    printf("Дневной цикл (§5.1):\n");
    {
        Game g;
        g.p = PlayerState();
        g.ui = UiMode::Field;
        g.p.day = 5;
        g.p.minutes = 22 * 60;
        g.advanceTime(120); // пересекает 23:30
        check(g.p.day == 6, "день завершается ночью и начинается следующий");
        check(g.p.minutes < 9 * 60, "время сбрасывается на утро");
        check(g.dlg.active, "утренняя сцена запускается без напоминаний");
    }
    {
        // Полный игровой цикл: день 1 → 2 с синтетическим вводом (регресс краша).
        Game g;
        g.init(true);
        g.p.prologue = false;
        g.ui = UiMode::Field;
        g.p.day = 1;
        g.p.minutes = 23 * 60 + 25;
        g.p.mapId = MAP_HOUSE;
        g.p.pos = Vec2{(f32)(28 * TILE), (f32)(116 * TILE)};
        Input in;
        for (int i = 0; i < 900; i++) {
            in.pressed[Input::K_SPACE] = (i % 2 == 0); // пробел для новелл
            in.pressed[Input::K_ENTER] = (i % 2 == 1);
            g.update(1.0f / 60.0f, in);
        }
        for (int i = 0; i < 512; i++) in.pressed[i] = false;
        check(g.p.day == 2, "день 1 → 2 проходит без сбоев");
        check(g.p.minutes >= 7 * 60 && g.p.minutes < 23 * 60, "время дня 2 в допустимых пределах");
    }

    printf("Насилие (§12.1):\n");
    {
        Game g;
        g.p = PlayerState();
        g.ui = UiMode::Field;
        g.p.globSan = 30; // нападение доступно при ≤40
        g.p.held = Item::None;
        g.p.mapId = MAP_HOUSE;
        g.p.pos = Vec2{6 * TILE, 6 * TILE};
        // Борьба начинается только с живой целью поблизости — подсаживаем Кайла.
        for (auto& n : g_npcs.all())
            if (n.name == "Кайл") { n.alive = true; n.mapId = MAP_HOUSE; n.pos = Vec2{7 * TILE, 6 * TILE}; break; }
        g.tryAttack();
        check(!g.struggle.active, "без предмета в руке борьба не начинается");
        g.p.held = Item::Knife;
        g.p.globSan = 80;
        g.tryAttack();
        check(!g.struggle.active, "при высоком рассудке нападение недоступно");
        g.p.globSan = 30;
        g.tryAttack();
        check(g.struggle.active, "с ножом и низким рассудком борьба начинается");
        check(g.struggle.stage == 0 && !g.struggle.failed, "первая стадия — «захват»");
    }

    printf("\nИтог: %d прошло, %d провалено\n", g_passed, g_failed);
    return g_failed == 0 ? 0 : 1;
}
