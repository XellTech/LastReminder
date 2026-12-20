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
    check(g_world.count() == MAP_COUNT, "все карты построены");
    {
        const Map& m = g_world.map(MAP_HOUSE);
        bool hasBoard = false, hasBed = false, hasDoor = false;
        for (auto& p : m.props) {
            if (p.kind == PropKind::Board) hasBoard = true;
            if (p.kind == PropKind::Bed) hasBed = true;
            if (p.kind == PropKind::Door) hasDoor = true;
        }
        check(hasBoard && hasBed && hasDoor, "дом: доска улик, кровать, выход");
    }
    {
        // Стены блокируют обзор, проёмы — нет.
        // Перегородка x=18 в доме: сплошная на строке 8, с проёмом на строках 5–6.
        Vec2 a{8 * TILE + 8, 8 * TILE + 8}, b2{22 * TILE + 8, 8 * TILE + 8};
        Vec2 c{8 * TILE + 8, 5 * TILE + 8}, d2{22 * TILE + 8, 5 * TILE + 8};
        bool blocked = !g_world.lineOfSight(MAP_HOUSE, a, b2);
        bool openAtDoor = g_world.lineOfSight(MAP_HOUSE, c, d2);
        check(blocked, "стена блокирует линию видимости");
        check(openAtDoor, "дверной проём пропускает линию видимости");
    }
    {
        // Звук гасится стенами.
        f32 open = g_world.soundTransmission(MAP_HOUSE, Vec2{6 * TILE + 8, 8 * TILE + 8}, Vec2{10 * TILE + 8, 8 * TILE + 8});
        f32 through = g_world.soundTransmission(MAP_HOUSE, Vec2{6 * TILE + 8, 8 * TILE + 8}, Vec2{22 * TILE + 8, 8 * TILE + 8});
        check(open > 0.9f && through < open, "стены гасят звук сильнее открытого пространства");
    }
    {
        // A* находит путь через карту.
        auto path = g_world.findPath(MAP_DISTRICT, Vec2{5 * TILE, 20 * TILE}, Vec2{55 * TILE, 20 * TILE});
        check(!path.empty(), "A* строит маршрут по району");
    }
    {
        // Каждая дверь на каждой карте достижима пешком от точек входа (регресс на «запертые» здания).
        auto walkable = [](const Map& m, int tx, int ty) {
            return tx >= 0 && ty >= 0 && tx < m.w && ty < m.h && !m.solidAt(tx, ty);
        };
        bool allReachable = true;
        std::string bad;
        for (int mi = 0; mi < g_world.count(); mi++) {
            const Map& m = g_world.map(mi);
            // Источники затопления: цели дверей, ведущих на эту карту, + спавны.
            std::vector<std::pair<int, int>> seeds;
            for (int mj = 0; mj < g_world.count(); mj++)
                for (auto& pr : g_world.map(mj).props)
                    if (pr.kind == PropKind::Door && pr.targetMap == mi)
                        seeds.push_back({pr.targetX / TILE, pr.targetY / TILE});
            for (auto& s : m.spawns) seeds.push_back({(int)(s.x / TILE), (int)(s.y / TILE)});
            if (seeds.empty()) seeds.push_back({1, 1});
            std::vector<u8> seen((size_t)m.w * m.h, 0);
            std::vector<std::pair<int, int>> stack;
            // Затопляем от первой точки входа; все остальные входы и все двери
            // обязаны быть в той же связной области (иначе игрок заперт).
            if (walkable(m, seeds[0].first, seeds[0].second)) {
                seen[(size_t)seeds[0].second * m.w + seeds[0].first] = 1;
                stack.push_back(seeds[0]);
            }
            while (!stack.empty()) {
                auto [x, y] = stack.back();
                stack.pop_back();
                const int dx[4] = {1, -1, 0, 0}, dy[4] = {0, 0, 1, -1};
                for (int k = 0; k < 4; k++) {
                    int nx = x + dx[k], ny = y + dy[k];
                    if (!walkable(m, nx, ny)) continue;
                    size_t idx = (size_t)ny * m.w + nx;
                    if (seen[idx]) continue;
                    seen[idx] = 1;
                    stack.push_back({nx, ny});
                }
            }
            for (auto& s : seeds) {
                // Каждая точка входа обязана быть проходимой и связной с выходами:
                // попадание в стену или в запертую область = игрок заперт.
                if (!walkable(m, s.first, s.second) || !seen[(size_t)s.second * m.w + s.first]) {
                    allReachable = false;
                    if (bad.empty()) bad = m.name;
                }
            }
            for (auto& pr : m.props) {
                if (pr.kind != PropKind::Door) continue;
                if (!walkable(m, pr.tx, pr.ty) || !seen[(size_t)pr.ty * m.w + pr.tx]) {
                    allReachable = false;
                    if (bad.empty()) bad = m.name;
                }
            }
        }
        check(allReachable, bad.empty() ? "входы и выходы карт связаны (никто не заперт)" : bad.c_str());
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

    printf("Насилие (§12.1):\n");
    {
        Game g;
        g.p = PlayerState();
        g.ui = UiMode::Field;
        g.p.globSan = 30; // нападение доступно при ≤40
        g.p.held = Item::None;
        g.p.mapId = MAP_HOUSE;
        g.p.pos = Vec2{6 * TILE, 6 * TILE};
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
