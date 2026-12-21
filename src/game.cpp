// Ядро игры: время, движение, действия, рассудок, насилие, сюжетные узлы, отрисовка.
#include "game.h"
#include <sys/stat.h>
#include <sys/types.h>
#include <fstream>

Game g_game;

// ================= Инициализация =================

void Game::init(bool freshStart) {
    if (freshStart) {
        p = PlayerState();
        rng = Rng(20260521);
        firedTriggers.clear();
        p.inventory.push_back(Item::Phone);
        p.inventory.push_back(Item::HouseKeys);
        p.mapId = MAP_HOSPITAL;
        p.pos = Vec2{(f32)(5 * TILE), (f32)(4 * TILE)};
        p.day = 0;
        p.minutes = 10 * 60;
        ui = UiMode::Warning;
        g_npcs.init();
    }
    g_audio.setVolumes(1.0f, 1.0f, 0.7f);
}

// ================= Время =================

void Game::advanceTime(f32 gameMinutes) {
    p.minutes += gameMinutes;
    // Регенерация моментального рассудка: +2 за 10 минут (§7.2).
    addMom(Tune::MS_CALM_REGEN * gameMinutes * 0.5f);
    // Длительное наблюдение — расход (режим Observe).
    if (p.mode == MoveMode::Observe) addMom(Tune::MS_WATCH_DECAY * gameMinutes * 2.0f);
    if (p.panicCooldown > 0) p.panicCooldown -= gameMinutes;
    if (p.minutes >= 23 * 60 + 30) {
        eveningCheck();
    }
}

f32 Game::dayLight() const {
    // Кривая света: утро 0.75, полдень 1.0, вечер 0.72, ночь 0.32.
    f32 h = p.minutes / 60.0f;
    if (h < 5.5f) return 0.30f;
    if (h < 7.5f) return lerpf(0.35f, 0.78f, (h - 5.5f) / 2.0f);
    if (h < 12) return lerpf(0.78f, 1.0f, (h - 7.5f) / 4.5f);
    if (h < 17.5f) return 1.0f;
    if (h < 20.5f) return lerpf(1.0f, 0.52f, (h - 17.5f) / 3.0f);
    return lerpf(0.52f, 0.30f, clampf((h - 20.5f) / 2.5f, 0, 1));
}

// ================= Рассудок =================

void Game::addMom(f32 v) {
    f32 before = p.momSan;
    p.momSan = clampf(p.momSan + v, 0, 100);
    if (before > 0 && p.momSan <= 0 && !p.inPanic && p.panicCooldown <= 0) triggerPanic();
}

void Game::addGlob(f32 v) {
    p.globSan = clampf(p.globSan + v, 0, 100);
}

void Game::triggerPanic() {
    p.inPanic = true;
    p.panicTimer = 24.0f;
    p.panicCooldown = 120.0f;
    ui = UiMode::Panic;
    // Стартуем диалог без смены режима (Panic рисует свой оверлей).
    dlg.start(Story::panicScene(), p);
    // Публичный след: время уходит, возможны свидетели.
    advanceTime(20);
    recordWitnesses("паника", true);
    g_audio.emit2D(Sfx::Panic, 1.0f);
}

// ================= Утилиты =================

bool Game::triggerFired(const std::string& id) const {
    for (auto& t : firedTriggers) if (t == id) return true;
    return false;
}
void Game::markTrigger(const std::string& id) {
    if (!triggerFired(id)) firedTriggers.push_back(id);
}

void Game::startDialogue(const Dialogue& d) {
    dlg.start(d, p);
    ui = d.novelStyle ? UiMode::Novel : UiMode::Field;
    if (d.novelStyle) ui = UiMode::Novel;
}

bool Game::sceneBusy() const {
    return ui == UiMode::Novel || ui == UiMode::QTE || ui == UiMode::Panic ||
           ui == UiMode::Ending || ui == UiMode::Defeat || ui == UiMode::Analysis ||
           (ui == UiMode::Field && dlg.active);
}

void Game::emitFootstep() {
    Sfx s = Sfx::Footstep;
    if (p.mode == MoveMode::Run) s = Sfx::FootstepRun;
    if (p.mode == MoveMode::Sneak) s = Sfx::FootstepSneak;
    u8 foot = tileProps(g_world.map(p.mapId).at((int)(p.pos.x / TILE), (int)(p.pos.y / TILE))).foot;
    f32 pitch = foot == 1 ? 0.85f : (foot == 3 ? 0.7f : 1.0f);
    f32 gain = p.mode == MoveMode::Run ? 1.0f : (p.mode == MoveMode::Sneak ? 0.35f : 0.7f);
    g_audio.emitAt(s, p.pos, p.mapId, gain, pitch, 0);
    // Шаги слышны ближайшим NPC при беге.
    if (p.mode == MoveMode::Run) {
        WorldSound snd;
        snd.pos = p.pos;
        snd.mapId = p.mapId;
        snd.radius = 5;
        snd.loudness = 0.5f;
        snd.kind = WorldSound::Run;
        g_npcs.propagateSound(snd);
    }
}

// ================= Движение и обновление =================

void Game::update(f32 dt, const Input& in) {
    promptT = std::max(0.0f, promptT - dt);
    messageT = std::max(0.0f, messageT - dt);
    if (fade > 0 && fadeCmd.empty()) fade = std::max(0.0f, fade - dt * 1.6f);

    switch (ui) {
    case UiMode::Title: {
        // Меню: Новая игра / Продолжить / Выход.
        int items = 3;
        if (in.pressed[Input::K_UP] || in.pressed[Input::K_W]) titleMenuSel = (titleMenuSel + items - 1) % items;
        if (in.pressed[Input::K_DOWN] || in.pressed[Input::K_S]) titleMenuSel = (titleMenuSel + 1) % items;
        if (in.pressed[Input::K_ENTER] || in.pressed[Input::K_SPACE]) {
            if (titleMenuSel == 0) { init(true); }
            else if (titleMenuSel == 1) {
                std::string dir = saveDir();
                if (loadFrom((dir + "/auto.sav").c_str()) || loadFrom((dir + "/manual.sav").c_str())) {
                    ui = UiMode::Field;
                } else {
                    message = "Сохранение не найдено";
                    messageT = 2.5f;
                }
            } else {
                // Выход — обрабатывается в main через p.day < 0.
                p.day = -1;
            }
        }
        return;
    }
    case UiMode::Warning: {
        if (in.pressed[Input::K_ENTER] || in.pressed[Input::K_SPACE] || in.pressed[Input::K_E]) {
            warningPage++;
            if (warningPage >= 2) {
                ui = UiMode::Novel;
                startDialogue(Story::prologue());
            }
        }
        return;
    }
    case UiMode::Panic: {
        p.panicTimer -= dt;
        if (dlg.active) {
            if (in.pressed[Input::K_E] || in.pressed[Input::K_SPACE] || in.pressed[Input::K_ENTER]) {
                dlg.advance(p);
            }
        }
        if (!dlg.active && p.panicTimer <= 0) {
            p.inPanic = false;
            ui = UiMode::Field;
        }
        return;
    }
    case UiMode::QTE: {
        updateStruggle(dt, in);
        return;
    }
    case UiMode::Novel: {
        if (!dlg.active) { ui = novelReturn; novelReturn = UiMode::Field; return; }
        const DlgNode& n = dlg.cur();
        if (dlg.waitingChoice) {
            int avail = 0;
            for (auto& c : n.choices) if (!c.cond || c.cond(p)) avail++;
            int sel = 0;
            // Навигация по выбору хранится в lastQteHint как индекс.
            sel = (int)lastQteHint;
            if (in.pressed[Input::K_UP] || in.pressed[Input::K_W]) sel = (sel + avail - 1) % std::max(1, avail);
            if (in.pressed[Input::K_DOWN] || in.pressed[Input::K_S]) sel = (sel + 1) % std::max(1, avail);
            lastQteHint = (f32)sel;
            if (in.pressed[Input::K_ENTER] || in.pressed[Input::K_SPACE]) {
                dlg.choose(p, sel);
                lastQteHint = 0;
                if (!dlg.active) ui = UiMode::Field;
            }
        } else {
            if (in.pressed[Input::K_E] || in.pressed[Input::K_SPACE] || in.pressed[Input::K_ENTER]) {
                dlg.advance(p);
                if (!dlg.active) ui = UiMode::Field;
            }
        }
        return;
    }
    case UiMode::Ending:
    case UiMode::Defeat:
    case UiMode::Analysis: {
        if (in.pressed[Input::K_ENTER] || in.pressed[Input::K_SPACE] || in.pressed[Input::K_E]) {
            if (ui == UiMode::Defeat) {
                // Продолжить с автосохранения дня или загрузить ручное (§14.2).
                std::string dir = saveDir();
                if (loadFrom((dir + "/auto.sav").c_str()) || loadFrom((dir + "/manual.sav").c_str())) {
                    ui = UiMode::Field;
                } else {
                    init(true);
                }
            } else {
                ui = UiMode::Title;
                titleMenuSel = 0;
            }
        }
        return;
    }
    case UiMode::Pause: {
        int items = 4;
        if (in.pressed[Input::K_UP] || in.pressed[Input::K_W]) pauseSel = (pauseSel + items - 1) % items;
        if (in.pressed[Input::K_DOWN] || in.pressed[Input::K_S]) pauseSel = (pauseSel + 1) % items;
        if (in.pressed[Input::K_ENTER] || in.pressed[Input::K_SPACE]) {
            if (pauseSel == 0) ui = UiMode::Field;
            else if (pauseSel == 1) { saveTo((saveDir() + "/manual.sav").c_str()); message = "Игра сохранена"; messageT = 2; }
            else if (pauseSel == 2) {
                std::string dir = saveDir();
                if (loadFrom((dir + "/manual.sav").c_str())) { ui = UiMode::Field; }
            } else {
                // «Выйти в меню» — в главное меню, а не обратно в игру.
                ui = UiMode::Title;
                titleMenuSel = 0;
            }
        }
        if (in.pressed[Input::K_ESC]) ui = UiMode::Field;
        return;
    }
    case UiMode::Phone: {
        if (in.pressed[Input::K_N] || in.pressed[Input::K_ESC]) { ui = UiMode::Field; return; }
        if (in.pressed[Input::K_LEFT] || in.pressed[Input::K_A]) phoneTab = (phoneTab + 4) % 5;
        if (in.pressed[Input::K_RIGHT] || in.pressed[Input::K_D]) phoneTab = (phoneTab + 1) % 5;
        // Заметки: N → ввод текста (§6.4).
        if (phoneTab == 1 && in.pressed[Input::K_E]) {
            Note n;
            n.day = p.day;
            n.minutes = nowMinutes();
            n.place = g_world.map(p.mapId).zoneAt(p.pos.x, p.pos.y);
            if (!*n.place.c_str()) n.place = g_world.map(p.mapId).name;
            n.who = "";
            n.fact = "";
            p.notes.push_back(n);
        }
        // Сообщения Кайлу (§8.3: три и больше навязчивых сообщений в день — страх растёт).
        if (phoneTab == 2 && in.pressed[Input::K_E]) {
            p.messagesToKyleToday++;
            if (p.messagesToKyleToday == 3) {
                p.kyleFear = clampf(p.kyleFear + 12, 0, 100);
                p.stalkerActs++;
                message = "Кайл не отвечает. Тревога в сообщениях растёт.";
            } else if (p.messagesToKyleToday > 3) {
                p.kyleFear = clampf(p.kyleFear + 6, 0, 100);
                p.stalkerActs++;
                message = "Ещё одно сообщение... Он не отвечает.";
            } else {
                message = "Сообщение отправлено";
            }
            messageT = 2.2f;
        }
        // Фото (§6.2): может сохранить улику или быть замеченным.
        if (phoneTab == 3 && in.pressed[Input::K_E]) {
            Npc* target = nullptr;
            for (auto& n : g_npcs.all()) {
                if (!n.alive || n.mapId != p.mapId) continue;
                if (vdist(n.pos, p.pos) < TILE * 9 && g_world.lineOfSight(p.mapId, p.pos, n.pos)) {
                    target = &n;
                    break;
                }
            }
            g_audio.emit2D(Sfx::Camera, 0.9f);
            if (target) {
                if (target->role == NpcRole::Kyle) {
                    // Фото без разрешения: страх растёт при обнаружении (§8.3).
                    p.kyleFear = clampf(p.kyleFear + 14, 0, 100);
                    p.stalkerActs++;
                    message = "Кайл заметил камеру. Он отвернулся.";
                    recordWitnesses("фото", true);
                } else {
                    message = fmt("Снимок: %s", target->name.c_str());
                    recordWitnesses("фото", true);
                }
            } else {
                message = "Снимок: пустая улица";
            }
            messageT = 2.4f;
        }
        // Телефон — диэгетическое время идёт.
        advanceTime(dt * 0.5f);
        return;
    }
    case UiMode::Inventory: {
        if (in.pressed[Input::K_I] || in.pressed[Input::K_TAB] || in.pressed[Input::K_ESC]) { ui = UiMode::Field; return; }
        int n = (int)p.inventory.size();
        if (n > 0) {
            if (in.pressed[Input::K_UP] || in.pressed[Input::K_W]) invSel = (invSel + n - 1) % n;
            if (in.pressed[Input::K_DOWN] || in.pressed[Input::K_S]) invSel = (invSel + 1) % n;
            if (in.pressed[Input::K_E] || in.pressed[Input::K_ENTER]) {
                p.held = p.inventory[invSel];
                g_audio.emit2D(Sfx::Pickup, 0.8f);
            }
        }
        advanceTime(dt * 0.25f);
        return;
    }
    case UiMode::Board: {
        if (in.pressed[Input::K_ESC] || in.pressed[Input::K_E]) { ui = UiMode::Field; return; }
        // Разбор при 9/9 (§10.2).
        if (p.allClues() && !p.analysisDone && in.pressed[Input::K_ENTER]) {
            ui = UiMode::Analysis;
            startDialogue(Story::boardAnalysis());
            ui = UiMode::Novel;
        }
        advanceTime(dt * 0.25f);
        return;
    }
    case UiMode::Field:
        break;
    }

    // ---------- Полевой режим ----------
    if (dlg.active) {
        const DlgNode& n = dlg.cur();
        if (dlg.waitingChoice) {
            int avail = 0;
            for (auto& c : n.choices) if (!c.cond || c.cond(p)) avail++;
            int sel = (int)lastQteHint;
            if (in.pressed[Input::K_UP] || in.pressed[Input::K_W]) sel = (sel + std::max(1, avail) - 1) % std::max(1, avail);
            if (in.pressed[Input::K_DOWN] || in.pressed[Input::K_S]) sel = (sel + 1) % std::max(1, avail);
            lastQteHint = (f32)sel;
            if (in.pressed[Input::K_ENTER] || in.pressed[Input::K_SPACE]) {
                dlg.choose(p, sel);
                lastQteHint = 0;
            }
        } else {
            if (in.pressed[Input::K_E] || in.pressed[Input::K_SPACE] || in.pressed[Input::K_ENTER])
                dlg.advance(p);
        }
    } else {
        // Управление (Приложение A).
        Vec2 mv{0, 0};
        if (in.down[Input::K_W] || in.down[Input::K_UP]) mv.y -= 1;
        if (in.down[Input::K_S] || in.down[Input::K_DOWN]) mv.y += 1;
        if (in.down[Input::K_A] || in.down[Input::K_LEFT]) mv.x -= 1;
        if (in.down[Input::K_D] || in.down[Input::K_RIGHT]) mv.x += 1;
        p.mode = MoveMode::Walk;
        if (in.down[Input::K_LSHIFT]) p.mode = MoveMode::Run;
        if (in.down[Input::K_LCTRL]) p.mode = MoveMode::Sneak;
        if (in.down[Input::K_O]) p.mode = MoveMode::Observe;
        if (p.hidden) p.mode = MoveMode::Hide;

        if (mv.len2() > 0) {
            mv = mv.norm();
            f32 speed = 46;
            if (p.mode == MoveMode::Run) speed = 92;
            if (p.mode == MoveMode::Sneak) speed = 26;
            if (p.mode == MoveMode::Observe) speed = 18;
            if (p.mode == MoveMode::Hide) speed = 14;
            // Плавный разгон/торможение: без резких рывков у препятствий.
            walkVel = walkVel + (mv * speed - walkVel) * std::min(1.0f, dt * 9.0f);
            Vec2 delta = walkVel * dt;
            Vec2 before = p.pos;
            p.pos = g_world.collide(p.mapId, p.pos, {9, 5}, delta);
            // Скольжение вдоль препятствия: если упёрлись — снимаем компоненту.
            Vec2 moved = p.pos - before;
            if (moved.len2() < delta.len2() * 0.04f) {
                Vec2 slideX = g_world.collide(p.mapId, before, {9, 5}, {delta.x, 0});
                Vec2 slideY = g_world.collide(p.mapId, before, {9, 5}, {0, delta.y});
                if (std::fabs(slideX.x - before.x) > std::fabs(slideY.y - before.y)) {
                    p.pos = slideX; walkVel.x *= 0.4f;
                } else {
                    p.pos = slideY; walkVel.y *= 0.4f;
                }
            }
            p.facing = mv;
            stepT += dt * speed / 26.0f;
            if (stepT > 1.0f) {
                stepT = 0;
                emitFootstep();
            }
        } else {
            // Плавная остановка.
            walkVel = walkVel * std::max(0.0f, 1.0f - dt * 10.0f);
        }

        if (in.pressed[Input::K_E]) tryInteract();
        if (in.pressed[Input::K_F]) tryAttack();
        if (in.pressed[Input::K_C]) tryCryForHelp();
        if (in.pressed[Input::K_H]) toggleHide();
        if (in.pressed[Input::K_I] || in.pressed[Input::K_TAB]) { ui = UiMode::Inventory; invSel = 0; }
        if (in.pressed[Input::K_N]) { ui = UiMode::Phone; }
        if (in.pressed[Input::K_P]) {
            saveTo((saveDir() + "/manual.sav").c_str());
            message = "Игра сохранена";
            messageT = 2;
        }
        if (in.pressed[Input::K_ESC]) { ui = UiMode::Pause; pauseSel = 0; }

        // Подсказка взаимодействия (§5.5: допустима контекстная подсказка).
        {
            const Map& mm = g_world.map(p.mapId);
            std::string bestLabel;
            f32 bestD = 40 * 40;
            for (auto& pr : mm.props) {
                Vec2 c{(pr.tx + pr.tw * 0.5f) * TILE, (pr.ty + pr.th * 0.5f) * TILE};
                f32 d = vdist2(c, p.pos);
                if (d < bestD && pr.label && *pr.label) { bestD = d; bestLabel = pr.label; }
            }
            for (auto& n : g_npcs.all()) {
                if (!n.alive || n.mapId != p.mapId) continue;
                f32 d = vdist2(n.pos, p.pos);
                if (d < bestD) { bestD = d; bestLabel = n.name; }
            }
            promptText = bestLabel.empty() ? "" : "E — " + bestLabel;
            promptT = bestLabel.empty() ? 0 : 0.5f;
        }
    }

    // Время идёт (реальное время — принцип 1).
    if (!dlg.active) advanceTime(dt * 1.0f);

    // NPC и восприятие (во время диалога и паузы город замирает).
    if (!dlg.active && ui != UiMode::Pause && ui != UiMode::Board)
        g_npcs.update(dt, nowMinutes(), p.day, rng);
    // Регион — производная от позиции (единая карта).
    p.mapId = g_world.regionAt(p.pos.x, p.pos.y);
    for (auto& n : g_npcs.all()) {
        // В первый день Кайла нет в городе (дом закрыт) — появляется со 2-го.
        if (n.role == NpcRole::Kyle) n.alive = (p.day >= 2);
        if (n.alive) n.mapId = g_world.regionAt(n.pos.x, n.pos.y);
    }
    g_npcs.updatePerception(p.pos, p.mapId, p.mode, p.hidden);

    // Пояснения мира: сюжет в местах начинается по дням, но ходить можно везде.
    {
        const Building* b = g_world.map().buildingAt(p.pos.x, p.pos.y);
        if (b != lastBuilding) {
            if (b && b->openDay > p.day && b->flavor && *b->flavor) {
                std::string id = fmt("flavor_%s_%d", b->name, p.day);
                if (!triggerFired(id)) {
                    markTrigger(id);
                    message = b->flavor;
                    messageT = 3.2f;
                }
            }
            lastBuilding = b;
        }
    }

    // Сюжетные узлы.
    storyTick(dt);

    // Звук/музыка.
    g_audio.setListener(p.pos, p.mapId);
    musicTension = clampf(musicTension + (struggle.active ? dt * 2 : -dt * 0.3f), 0, 1);
    musicCalm = clampf(1.0f - p.globSan / 140.0f - musicTension * 0.5f, 0.05f, 1);
    g_audio.setMusicState(musicCalm, musicTension, 0.3f + (100 - p.momSan) / 220.0f,
                          p.momSan < 35 || p.inPanic);
    g_audio.setRain(p.rain);

    // Погода: 1-2 дождливых дня (§4.3).
    if (p.day == 4 || p.day == 8) p.rain = 0.65f;
    else p.rain = std::max(0.0f, p.rain - dt * 0.02f);

    // Кайл рядом — тише эхо (§13.3).
    Npc* kyle = g_npcs.byRole(NpcRole::Kyle);
    if (kyle && kyle->mapId == p.mapId && vdist(kyle->pos, p.pos) < TILE * 8) {
        if (!kyleWasNear) {
            addMom(3);
            kyleWasNear = true;
        }
    } else kyleWasNear = false;
}

// ================= Действия =================

void Game::tryInteract() {
    const Map& m = g_world.map(p.mapId);
    // 1. Пропы рядом (только по прямой видимости — не сквозь стены).
    const Prop* best = nullptr;
    f32 bestD = 36 * 36;
    for (auto& pr : m.props) {
        Vec2 c{(pr.tx + pr.tw * 0.5f) * TILE, (pr.ty + pr.th * 0.5f) * TILE};
        f32 d = vdist2(c, p.pos);
        if (d >= bestD) continue;
        if (d > (TILE * 1.2f) * (TILE * 1.2f) &&
            !g_world.lineOfSight(p.mapId, p.pos, c)) continue;
        bestD = d; best = &pr;
    }
    // 2. NPC рядом — разговор важнее.
    Npc* near = nullptr;
    f32 nd = 40 * 40;
    for (auto& n : g_npcs.all()) {
        if (!n.alive || n.mapId != p.mapId) continue;
        f32 d = vdist2(n.pos, p.pos);
        if (d < nd) { nd = d; near = &n; }
    }
    if (near && (!best || nd < bestD)) {
        talkTo(*near);
        return;
    }
    if (!best) {
        message = "Здесь нечего делать";
        messageT = 1.6f;
        return;
    }
    switch (best->kind) {
    case PropKind::Bed:
        if (p.minutes >= 20 * 60 || p.day == 0) eveningCheck();
        else {
            message = "Слишком рано ложиться спать";
            messageT = 2;
        }
        break;
    case PropKind::Mailbox:
        if (!p.mailRead) startDialogue(Story::mailRead());
        else { message = "Почта прочитана"; messageT = 1.6f; }
        break;
    case PropKind::Board:
        ui = UiMode::Board;
        break;
    case PropKind::OldPhone:
        if (!p.boxGivenDay1) {
            // Телефон можно забрать в любой момент — он просто разряжен.
            p.boxGivenDay1 = true;
            p.inventory.push_back(Item::OldPhone);
            message = "Ты достаёшь старый телефон из коробки. Он разряжен.";
            messageT = 2.8f;
        } else if (!p.oldPhoneCharged) {
            message = "Телефон разряжен. Зарядка рядом — на столе.";
            messageT = 2.4f;
        } else if (!p.oldPhoneRead) {
            p.oldPhoneRead = true;
            if (!p.clues[CLUE_EMIL_MESSAGE]) {
                startDialogue(Story::phoneMessage());
            }
        } else {
            message = "Старый телефон. Сообщение уже прочитано.";
            messageT = 2;
        }
        break;
    case PropKind::Charger:
        if (p.oldPhoneCharged) {
            message = "Уже заряжено.";
            messageT = 1.5f;
        } else if (p.boxGivenDay1 ||
                   std::find(p.inventory.begin(), p.inventory.end(), Item::OldPhone) != p.inventory.end()) {
            p.oldPhoneCharged = true;
            message = "Телефон заряжается. Проверь его в коробке.";
            messageT = 2.4f;
            g_audio.emit2D(Sfx::PhoneOld, 0.7f);
        } else {
            message = "Зарядка. Подойдёт, если у тебя есть телефон.";
            messageT = 2.2f;
        }
        break;
    case PropKind::GraveFlowers:
        waterFlowers();
        break;
    case PropKind::Sink:
        doCleaning(PropKind::Sink);
        break;
    case PropKind::Shower:
        doCleaning(PropKind::Shower);
        break;
    case PropKind::WashingMachine:
        doCleaning(PropKind::WashingMachine);
        break;
    case PropKind::Wardrobe: {
        // Смена одежды: надеть чистый комплект.
        if (p.wardrobe.size() > 0 && !p.clothesClean) {
            p.wardrobe.pop_back();
            p.clothesClean = true;
            message = "Одежда заменена";
            messageT = 2;
        } else {
            message = "Запасных комплектов нет" ;
            if (p.clothesClean) message = "На тебе чистое";
            messageT = 2;
        }
        break;
    }
    case PropKind::Memorial:
        if (!p.clues[CLUE_MEMORIAL]) {
            bool known = p.clues[CLUE_EMIL_MESSAGE] || p.clues[CLUE_PHOTO] || p.clues[CLUE_DIARY];
            startDialogue(Story::memorialScene(known));
            recordWitnesses("мемориал", false);
        } else {
            message = "Мемориал";
            messageT = 1.5f;
        }
        break;
    case PropKind::KioskCam:
        if (p.globSan < 25 && p.depthsOpen) {
            message = "Острый снимок: шрам, кольцо, походка.";
            messageT = 3;
            p.clues[CLUE_MIRROR] = true;
        } else {
            message = "Камера ларька. Силуэт размыт.";
            messageT = 2.2f;
        }
        break;
    case PropKind::ArchiveDoor:
        if (p.wernerKey) {
            message = "Архив открыт";
            messageT = 2;
            if (!p.clues[CLUE_ARTICLE]) {
                startDialogue(Story::wernerArchive());
            }
        } else {
            message = "Заперто. Нужен ключ от Вернера.";
            messageT = 2.2f;
        }
        break;
    case PropKind::ShopClothes:
        if (p.money >= Tune::CLOTHES_PRICE && p.clothesSetsShop > 0) {
            p.money -= Tune::CLOTHES_PRICE;
            p.clothesSetsShop--;
            if ((int)p.wardrobe.size() < Tune::WARDROBE_MAX) {
                p.wardrobe.push_back(Item::Clothes);
                message = "Куплен комплект одежды";
            } else {
                message = "Шкаф полон (максимум 2)";
                p.money += Tune::CLOTHES_PRICE;
            }
            messageT = 2;
        } else {
            message = p.money < Tune::CLOTHES_PRICE ? "Не хватает денег" : "Запас магазина конечен";
            messageT = 2;
        }
        break;
    case PropKind::ShopFood:
        if (p.money >= 5) {
            p.money -= 5;
            addMom(4);
            message = "Тепло и сытно";
        } else message = "Не хватает денег";
        messageT = 2;
        break;
    case PropKind::FlowerShop:
        startDialogue(Story::rutaFlowers());
        break;
    case PropKind::BenchSitting:
        addMom(Tune::MS_SUNRISE * 0.4f);
        message = "Тишина. Покой (+)";
        messageT = 1.8f;
        break;
    case PropKind::CorpseSpot:
        if (p.mapId == MAP_LINDEN) {
            addMom(-8);
            message = "Эхо: крик. Стекло. Бегство.";
            messageT = 2.5f;
        }
        break;
    case PropKind::ItemPickup: {
        Item it = (Item)best->item;
        if (std::find(p.inventory.begin(), p.inventory.end(), it) != p.inventory.end()) {
            message = "Уже у тебя";
            messageT = 1.6f;
        } else {
            p.inventory.push_back(it);
            g_audio.emit2D(Sfx::Pickup, 0.8f);
            message = fmt("Взято: %s", itemName(it));
            messageT = 2;
            // Оружие в руке при виде NPC снижает репутацию (§11.4) — проверяется ниже при движении.
        }
        break;
    }
    case PropKind::Window:
        message = "За окном город. Он не ждёт.";
        messageT = 2;
        break;
    default:
        message = best->label && *best->label ? best->label : "Ничего особенного";
        messageT = 1.6f;
        break;
    }
}

void Game::talkTo(Npc& n) {
    switch (n.role) {
    case NpcRole::Kyle: {
        bool known = p.clues[CLUE_EMIL_MESSAGE] || p.clues[CLUE_PHOTO] || p.clues[CLUE_DIARY];
        if (!p.kyleEncounterDone && p.day >= 4) {
            p.kyleEncounterDone = true;
            startDialogue(Story::kyleFirst(known));
            return;
        }
        if (!p.kyleApproachDone && p.day >= 5) {
            startDialogue(Story::kyleApproach());
            return;
        }
        // Сцена «Зеркало» (§10.1 улика 7).
        if (!p.clues[CLUE_MIRROR] && p.kyleCloseness >= 60 && p.kyleFear <= 50 && known) {
            startDialogue(Story::kyleMirror());
            return;
        }
        startDialogue(Story::kyleTalk());
        break;
    }
    case NpcRole::Mira:
        if (p.day <= 2 && p.mapId == MAP_SCHOOL) startDialogue(Story::miraSchool());
        else if (p.day >= 9 && !p.departureAnnounced) startDialogue(Story::departure());
        else startDialogue(Story::miraLunch());
        break;
    case NpcRole::Werner: {
        bool known = p.clues[CLUE_EMIL_MESSAGE] || p.clues[CLUE_PHOTO] || p.clues[CLUE_DIARY];
        if (p.werner < 2 && !p.wernerKey) startDialogue(Story::wernerTrust(known));
        else if (p.wernerKey && !p.clues[CLUE_ARTICLE]) startDialogue(Story::wernerArchive());
        else startDialogue(Story::wernerTrust(known));
        break;
    }
    case NpcRole::Tommy: {
        bool known = p.clues[CLUE_EMIL_MESSAGE] || p.clues[CLUE_PHOTO] || p.clues[CLUE_DIARY];
        if (p.tommyPathClosed) { message = "Томми отводит глаза"; messageT = 2; break; }
        if (p.tommySpoke) { message = "Томми молча кивает"; messageT = 2; break; }
        if (p.mapId != MAP_LINDEN) { message = "Томми спешит"; messageT = 1.6f; break; } // разговор — на смене в ларьке
        if (p.tommyVisits == 0) startDialogue(Story::tommyVisit(1, known));
        else if (p.tommyVisits == 1 && p.tommy >= 1) startDialogue(Story::tommyVisit(2, known));
        else if (p.tommyVisits >= 1) startDialogue(Story::tommyVisit(2, known));
        else startDialogue(Story::tommyPressure());
        break;
    }
    case NpcRole::Officer:
        startDialogue(Story::officerNote());
        break;
    case NpcRole::Doctor:
        if (p.clinicVisits == 0) startDialogue(Story::doctorVisit(1));
        else if (!p.clues[CLUE_DOCTOR]) startDialogue(Story::doctorVisit(2));
        else { message = "Врач занят"; messageT = 1.5f; }
        break;
    case NpcRole::EmilMother:
    case NpcRole::EmilFather:
        if (!p.clues[CLUE_DIARY]) {
            // Дневник — только во второй половине игры (середина = день 5+).
            int step = (p.day >= 5 && p.globSan >= 50) ? 3 : ((p.day >= 4 && p.globSan >= 40) ? 2 : 1);
            startDialogue(Story::emilParents(step));
        } else {
            message = "Родители друга молча кивают";
            messageT = 2;
        }
        break;
    case NpcRole::Mother:
        if (!p.photoSceneDone) startDialogue(Story::motherPhoto());
        else if (!p.parentsTalked) startDialogue(Story::parentsTalk());
        else { message = "Мать смотрит в окно"; messageT = 1.8f; }
        break;
    case NpcRole::Father:
        if (!p.parentsTalked) startDialogue(Story::parentsTalk());
        else { message = "Отец молчит"; messageT = 1.8f; }
        break;
    case NpcRole::Ruta:
        startDialogue(Story::rutaFlowers());
        break;
    default: {
        // Фоновый житель: короткая реплика.
        static const char* bgLines[] = {
            "Привет... Ян? Давно не видели.",
            "Погода сегодня хорошая.",
            "Ты... лучше выглядишь. Честно.",
            "Я спешу, извини.",
            "Город такой тихий сегодня.",
        };
        message = bgLines[rng.range(0, 4)];
        messageT = 2.4f;
        break;
    }
    }
}

void Game::waterFlowers() {
    bool morning = p.minutes < 14 * 60;
    if (morning && !p.flowersMorning) {
        p.flowersMorning = true;
        addMom(Tune::MS_FLOWERS);
        message = "Цветы политы. Тишина в руках.";
    } else if (!morning && !p.flowersEvening) {
        p.flowersEvening = true;
        addMom(Tune::MS_FLOWERS);
        message = "Вечерний ритуал. (+)";
    } else {
        message = "Уже полито в этот слот";
    }
    messageT = 2.2f;
    g_audio.emitAt(Sfx::Water, p.pos, p.mapId, 0.7f, 1, 0);
}

void Game::doCleaning(PropKind kind) {
    int cost = kind == PropKind::Sink ? 0 : (kind == PropKind::Shower ? Tune::WATER_BODY : Tune::WATER_LAUNDRY);
    if (kind == PropKind::Shower) {
        if (p.waterShower < cost) { message = "Вода кончилась. Замените воду у раковины."; messageT = 2.4f; return; }
        p.waterShower -= cost;
        if (!p.bodyClean) {
            p.bodyClean = true;
            message = "Тело чистое. Одежду и пол надо отдельно.";
        } else message = "Тело уже чистое";
    } else if (kind == PropKind::WashingMachine) {
        if (p.waterBucket < cost) { message = "Нет воды"; messageT = 2; return; }
        p.waterBucket -= cost;
        if (!p.clothesClean) {
            p.clothesClean = true;
            message = "Одежда постирана";
        } else message = "Одежда чистая";
    } else if (kind == PropKind::Sink) {
        p.waterBucket = Tune::WATER_MAX;
        p.waterShower = Tune::WATER_MAX;
        message = "Вода заменена";
    }
    messageT = 2.2f;
    g_audio.emitAt(Sfx::Water, p.pos, p.mapId, 0.8f, 1, 0);
}

void Game::useHeldItem() {}

void Game::toggleHide() {
    // Скрытие: рядом с крупным объектом или в кустах.
    const Map& m = g_world.map(p.mapId);
    int tx = (int)(p.pos.x / TILE), ty = (int)(p.pos.y / TILE);
    bool canHide = false;
    for (int dy = -1; dy <= 1; dy++)
        for (int dx = -1; dx <= 1; dx++) {
            u8 t = m.at(tx + dx, ty + dy);
            if (t == T_BUSH || t == T_TREE || t == T_PINE || t == T_HEDGE) canHide = true;
        }
    // Укрытия-объекты (деревья, машины, кусты).
    if (!canHide) {
        for (auto& o : m.objects) {
            if (!o.hideable) continue;
            f32 ox = (o.tx + o.tw * 0.5f) * TILE, oy = (o.ty + o.th * 0.5f) * TILE;
            if (vdist2(Vec2{ox, oy}, p.pos) < (TILE * 2.2f) * (TILE * 2.2f)) { canHide = true; break; }
        }
    }
    if (!p.hidden && !canHide) {
        message = "Негде спрятаться";
        messageT = 1.8f;
        return;
    }
    p.hidden = !p.hidden;
    message = p.hidden ? "Ты скрылся" : "Ты вышел из укрытия";
    messageT = 1.8f;
}

void Game::tryCryForHelp() {
    g_audio.emitAt(Sfx::Scream, p.pos, p.mapId, 1.0f, 1.3f, 0);
    onScream(p.pos, 0.9f);
    addMom(-8);
}

void Game::observeArea() {}

// ================= Насилие (§12) =================

void Game::tryAttack() {
    if (!SanityGate::attackOption(p)) {
        if (SanityGate::attackThought(p)) {
            message = "Мысль проскальзывает... но руки не слушаются";
            messageT = 2.2f;
        } else {
            message = "Ты не можешь на это решиться";
            messageT = 2;
        }
        return;
    }
    if (!itemIsWeapon(p.held)) {
        message = "Нужен подходящий предмет в руке";
        messageT = 2;
        return;
    }
    Npc* victim = nullptr;
    f32 bestD = 42 * 42;
    for (auto& n : g_npcs.all()) {
        if (!n.alive || n.mapId != p.mapId) continue;
        if (n.role == NpcRole::Killer) continue;
        f32 d = vdist2(n.pos, p.pos);
        if (d < bestD) { bestD = d; victim = &n; }
    }
    if (!victim) {
        message = "Нет цели рядом";
        messageT = 1.8f;
        return;
    }
    startStruggle(victim->id);
}

void Game::startStruggle(int victimId) {
    struggle = Struggle();
    struggle.active = true;
    struggle.stage = 0;
    struggle.victimId = victimId;
    struggle.windowWidth = clampf(0.10f + p.momSan / 500.0f, 0.08f, 0.28f);
    struggle.hintText = "Захват: жми ПРОБЕЛ в момент окна";
    ui = UiMode::QTE;
    g_audio.emit2D(Sfx::Grapple, 1.0f);
    Npc* v = g_npcs.byId(victimId);
    if (v) {
        v->isVictim = true;
        v->task = Npc::Fight;
        // Крик жертвы (§12.3): радиус зависит от места и времени.
        f32 radius = v->mapId == MAP_CENTER || v->mapId == MAP_DISTRICT ? 14 : 8;
        if (isNight()) radius *= 0.8f;
        onScream(v->pos, 1.0f);
        WorldSound snd;
        snd.pos = v->pos;
        snd.mapId = v->mapId;
        snd.radius = radius;
        snd.loudness = 1.2f;
        snd.kind = WorldSound::Scream;
        g_npcs.propagateSound(snd);
    }
}

void Game::updateStruggle(f32 dt, const Input& in) {
    struggle.stageT += dt;
    // Смещение «окна»; дрожь от низкого рассудка ускоряет.
    f32 shake = (100 - p.momSan) / 260.0f;
    struggle.windowPos += dt * (0.55f + shake);
    if (struggle.windowPos > 1.15f) {
        // Промах: шум растёт, жертва вырывается ближе к освобождению.
        struggle.windowPos = 0;
        struggle.noiseAccum += 1;
        g_audio.emit2D(Sfx::Hit, 0.9f);
        addMom(-4);
    }
    if (in.pressed[Input::K_SPACE]) {
        f32 target = 0.5f;
        bool hit = std::fabs(struggle.windowPos - target) < struggle.windowWidth;
        if (hit) {
            g_audio.emit2D(Sfx::Confirm, 0.9f);
            struggle.stage++;
            struggle.windowPos = 0;
            struggle.stageT = 0;
            static const char* hints[] = {
                "Удержание: ПРОБЕЛ, чтобы приглушить крик",
                "Второй удар: точное нажатие",
                "Завершение: последнее нажатие",
            };
            if (struggle.stage <= 3) struggle.hintText = hints[struggle.stage - 1];
            if (struggle.stage >= Tune::QTE_STAGES) {
                resolveStruggle();
            }
        } else {
            struggle.noiseAccum += 1.5f;
            addMom(-6);
            g_audio.emit2D(Sfx::Grapple, 0.9f);
            // Провал стадии может освободить жертву (§12.2).
            if (struggle.noiseAccum > 5.5f) {
                struggle.failed = true;
                resolveStruggle();
            }
        }
    }
    // Прибытие ответчика прерывает QTE (§12.3).
    for (auto& n : g_npcs.all()) {
        if (!n.alive || n.mapId != p.mapId) continue;
        if (n.id == struggle.victimId) continue;
        if (n.task == Npc::Investigate && vdist(n.pos, p.pos) < TILE * 2.2f) {
            struggle.failed = true;
            struggle.hintText = "Тебя заметили!";
            resolveStruggle();
            break;
        }
    }
}

void Game::resolveStruggle() {
    Npc* v = g_npcs.byId(struggle.victimId);
    struggle.active = false;
    ui = UiMode::Field;
    if (struggle.failed && v) {
        // Попытка: жертва убегает.
        p.murderAttempt = true;
        v->wounds++;
        v->fleeingVictim = true;
        v->task = Npc::Flee;
        v->taskPos = v->homePos;
        v->wantMap = v->homeMap;
        recordWitnesses("нападение", true);
        addGlob(Tune::GS_DARK_DEED * 2);
        addMom(-25);
        message = "Жертва убежала. Последствия тяжёлы.";
        messageT = 3;
        // Побег → полицейский сценарий.
        checkPoliceScene();
        return;
    }
    if (v) {
        // Успех: жертва погибла (§12.5).
        v->alive = false;
        p.murderDone = true;
        p.floorStains.push_back(v->pos);
        p.stainMap = p.mapId;
        p.bodyClean = false;
        addGlob(Tune::GS_MURDER);
        p.momSan = 0;
        p.globSan = std::min(p.globSan, 12.0f);
        p.cityRep = 2;
        p.candlesAtMemorial = true;
        p.policePressure = 3;
        recordWitnesses("убийство", true);
        message = "Тишина после крика. Это только начало.";
        messageT = 3.5f;
        g_audio.emit2D(Sfx::Hit, 1.0f);
    }
}

void Game::onScream(Vec2 pos, f32 loudness) {
    g_audio.emitAt(Sfx::Scream, pos, p.mapId, loudness, 1.0f, 0);
}

void Game::checkPoliceScene() {
    // §12.4: независимые очевидцы Яна (кроме беглеца и отряда).
    Npc* v = g_npcs.byId(struggle.victimId);
    int witnesses = 0;
    for (auto& n : g_npcs.all()) {
        if (!n.alive) continue;
        if (v && n.id == v->id) continue;
        if (n.role == NpcRole::Officer) continue;
        if (n.mapId != p.mapId) continue;
        if (vdist(n.pos, p.pos) > TILE * 12) continue;
        if (p.hidden) continue;
        if (n.seesPlayer || n.alertLevel >= 1) witnesses++;
    }
    if (witnesses >= 2) {
        // Ян захвачен — экран поражения.
        novelReturn = UiMode::Defeat;
        startDialogue(Story::defeatScene());
        ui = UiMode::Novel;
    } else {
        // Меньше двух очевидцев: беглец освобождён и возвращается к обычной жизни.
        if (v) {
            v->fleeingVictim = false;
            v->task = Npc::GoHome;
        }
        message = "Беглец ушёл. Кажется, никто не понял.";
        messageT = 2.5f;
    }
}

void Game::recordWitnesses(const std::string& action, bool sawAction) {
    for (auto& n : g_npcs.all()) {
        if (!n.alive || n.mapId != p.mapId) continue;
        if (vdist(n.pos, p.pos) > TILE * 10) continue;
        WitnessFact w;
        w.npcId = n.id;
        w.action = action;
        w.day = p.day;
        w.minutes = nowMinutes();
        w.mapId = p.mapId;
        w.sawAction = sawAction && n.seesPlayer;
        w.sawPlace = g_world.lineOfSight(p.mapId, n.pos, p.pos);
        w.sawAftermath = !w.sawAction;
        if (w.sawAction || w.sawPlace || w.sawAftermath) p.witnesses.push_back(w);
    }
}

// ================= Сюжет (§2.6 сетка дней) =================

void Game::storyTick(f32 dt) {
    (void)dt;
    if (ui != UiMode::Field && ui != UiMode::Phone) return;
    if (dlg.active) return;

    // Пролог (день 0): сцена фиксированная — сразу переходим к дню 1 (§2.6).
    if (p.day == 0 && !p.prologue && p.minutes >= 10 * 60) {
        eveningCheck();
        return;
    }

    // День 1, вечер: коробка со старым телефоном.
    if (p.day == 1 && p.minutes >= 19 * 60 && !p.boxGivenDay1 && p.mapId == MAP_HOUSE) {
        p.boxGivenDay1 = true;
        p.inventory.push_back(Item::OldPhone);
        message = "Ты открываешь коробку со стола. Внутри — старый телефон.";
        messageT = 3.2f;
    }

    // День 4: первая встреча с Кайлом, если пути пересекаются.
    if (p.day == 4 && !p.kyleEncounterDone) {
        Npc* kyle = g_npcs.byRole(NpcRole::Kyle);
        if (kyle && kyle->mapId == p.mapId && vdist(kyle->pos, p.pos) < TILE * 10 &&
            g_world.lineOfSight(p.mapId, p.pos, kyle->pos)) {
            bool known = p.clues[CLUE_EMIL_MESSAGE] || p.clues[CLUE_PHOTO] || p.clues[CLUE_DIARY];
            startDialogue(Story::kyleFirst(known));
        }
    }

    // День 7, ~15:00: одноразовое пересечение (§2.6).
    if (p.day == 7 && p.minutes >= 15 * 60 && !p.oneTimeEvent7Done) {
        Npc* kyle = g_npcs.byRole(NpcRole::Kyle);
        if (kyle && kyle->mapId == p.mapId && vdist(kyle->pos, p.pos) < TILE * 12) {
            p.oneTimeEvent7Done = true;
            message = "Кайл мельком оборачивается. Эхо на секунду становится тише.";
            messageT = 3;
            addMom(6);
        }
    }

    // День 9: объявление об отъезде (утром).
    if (p.day == 9 && p.minutes >= 9 * 60 && !p.departureAnnounced) {
        Npc* mira = g_npcs.byRole(NpcRole::Mira);
        Npc* kyle = g_npcs.byRole(NpcRole::Kyle);
        bool near = (mira && mira->mapId == p.mapId && vdist(mira->pos, p.pos) < TILE * 10) ||
                    (kyle && kyle->mapId == p.mapId && vdist(kyle->pos, p.pos) < TILE * 10);
        if (near || p.minutes >= 15 * 60) startDialogue(Story::departure());
    }

    // Школа: присутствие определяется нахождением в школе в учебное время (§9).
    if (p.day >= 2 && p.mapId == MAP_SCHOOL && p.minutes >= 8 * 60 && p.minutes <= 15 * 60) {
        std::string att = fmt("attended_day%d", p.day);
        if (!triggerFired(att)) {
            markTrigger(att);
            p.schoolDaysAttended++;
            if (p.schoolDaysAttended > 0) p.schoolMissStreak = 0;
        }
    }

    // Три дня подряд без школы — арка Миры закрывается (§9).
    if (p.day >= 3 && p.schoolMissStreak >= Tune::MIRA_ARC_CLOSE_DAYS && !p.miraArcClosed) {
        startDialogue(Story::miraLetter());
    }

    // «Чистая жизнь»: мирные дни подряд (§7.3).
    if (p.stalkerActs == 0 && !p.murderDone && !p.murderAttempt) p.cleanDays++;
    else p.cleanDays = 0;

    // Финал дня 10.
    if (p.day == 10 && p.minutes >= 22 * 60 + 30) {
        finalCheck();
    }
}

void Game::morningScene() {
    p.morningsDone++;
    p.flowersMorning = false;
    p.flowersEvening = false;
    p.messagesToKyleToday = 0;
    // Автосохранение в начале дня (§14.2).
    saveTo((saveDir() + "/auto.sav").c_str());
    if (p.day >= 1 && p.day <= 10) {
        startDialogue(Story::morning(p.day));
    }
}

void Game::eveningCheck() {
    // Сон: завершение дня (§6.2). Без автоматической компенсации.
    if (ui != UiMode::Field && ui != UiMode::Novel) return;
    if (dlg.active && !dlg.isNovel()) return;
    if (p.day >= 10) {
        finalCheck();
        return;
    }
    // Отметки школы: пропуск дня (§9).
    std::string att = fmt("attended_day%d", p.day);
    if (p.day >= 2 && !triggerFired(att)) {
        p.schoolMissStreak++;
        if (p.schoolMissStreak >= Tune::MIRA_ARC_CLOSE_DAYS) p.miraArcClosed = true;
        addGlob(Tune::GS_SCHOOL_DEBT);
    } else {
        p.schoolMissStreak = 0;
    }
    // Спокойное время с Кайлом.
    if (p.kyleQuietDays > 0) addGlob(Tune::GS_KYLE_PEACE);
    // «Чистая жизнь» 3+ дня.
    if (p.cleanDays >= 3) addGlob(Tune::GS_CLEAN_LIVING);
    // Пропущенный сон копится, если моментальный рассудок упал до нуля ночью.
    if (p.momSan < 8) addMom(Tune::MS_MISSED_SLEEP);

    p.day++;
    p.minutes = 7 * 60 + 30;
    p.kyleQuietDays = 0;
    p.pos = Vec2{(f32)(28 * TILE), (f32)(116 * TILE)}; // своя кровать
    p.mapId = MAP_HOUSE;
    g_npcs.planDay(p.day, rng);
    morningScene();
}

void Game::finalCheck() {
    if (endingIndex >= 0) return;
    // Матрица концовок (§15.2), с учётом краевых случаев.
    std::string key;
    // Финальная позиция Кайла (§8.3) вычисляется из всей линии.
    if (p.kyleFear >= 60) p.kyleFinal = KyleFinal::Scared;
    else if (p.kyleCloseness >= 55 && p.kyleFear <= 45) p.kyleFinal = KyleFinal::Stayed;
    else if (p.kyleFear >= 45 || p.kyleDistance >= 3) p.kyleFinal = KyleFinal::Leaving;
    else p.kyleFinal = KyleFinal::Surprised;

    bool peacefulDeeds = !p.murderDone && !p.murderAttempt && p.stalkerActs == 0;

    if (p.murderDone || p.murderAttempt) {
        // Убийство перебивает обычную ветку (§15.1).
        if (p.globSan < 25 && p.kyleFinal != KyleFinal::Stayed) {
            key = "madness";
            p.depthsOpen = true;
        } else if (p.globSan < 25 && p.kyleFinal == KyleFinal::Stayed) {
            key = "verdict"; // краевой случай: Кайл может дать показание
        } else if (p.globSan >= 60 && p.kyleFinal == KyleFinal::Scared) {
            key = "alone";
        } else if (p.globSan >= 60) {
            key = "verdict";
        } else {
            key = p.kyleFinal == KyleFinal::Scared ? "alone" : "verdict";
        }
    } else if (!p.allClues()) {
        key = "loop"; // меньше девяти улик — «Петля»
    } else {
        // Все 9 улик.
        if (peacefulDeeds) {
            key = "stay"; // сцена адаптируется, даже если с Кайлом не говорили
        } else {
            // Сталкер.
            if (p.kyleKnowsTruth) key = "chance";
            else key = "zero";
        }
    }
    playEnding(key.c_str());
}

void Game::playEnding(const char* key) {
    endingKey = key;
    endingLog.push_back(key);
    endingIndex = 1;
    novelReturn = UiMode::Ending;
    startDialogue(Story::endingScene(key));
    ui = UiMode::Novel;
}
