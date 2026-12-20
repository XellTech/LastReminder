// Интерфейс и отрисовка: мир, HUD, диалоги, телефон, инвентарь, доска, меню.
#include "game.h"

namespace {

// Процедурная отрисовка тайла.
void drawTile(Renderer& r, int tx, int ty, u8 t, Vec2 cam) {
    f32 x = (f32)(tx * TILE), y = (f32)(ty * TILE);
    auto noise = [](int a, int b) {
        u32 n = (u32)(a * 374761393 + b * 668265263);
        n = (n ^ (n >> 13)) * 1274126177u;
        return (n >> 8) & 255;
    };
    switch (t) {
    case T_GRASS: {
        Color c = mixc(rgba(74, 104, 62), rgba(88, 120, 70), noise(tx, ty) / 255.0f * 0.5f);
        r.drawWorldRect(x, y, TILE, TILE, c);
        if (noise(tx, ty) > 200) r.drawWorldRect(x + 3, y + 5, 2, 3, rgba(96, 132, 76));
        break;
    }
    case T_FLOWERS: {
        r.drawWorldRect(x, y, TILE, TILE, rgba(74, 104, 62));
        r.drawWorldRect(x + 3, y + 4, 3, 3, rgba(196, 96, 110));
        r.drawWorldRect(x + 9, y + 8, 3, 3, rgba(210, 180, 84));
        r.drawWorldRect(x + 6, y + 11, 2, 2, rgba(160, 120, 190));
        break;
    }
    case T_SIDEWALK: {
        Color c = mixc(rgba(140, 138, 132), rgba(150, 148, 142), noise(tx, ty) / 255.0f);
        r.drawWorldRect(x, y, TILE, TILE, c);
        r.drawWorldRect(x, y, TILE, 1, rgba(120, 118, 112));
        r.drawWorldRect(x, y, 1, TILE, rgba(120, 118, 112));
        break;
    }
    case T_ROAD: {
        Color c = mixc(rgba(64, 66, 72), rgba(72, 74, 80), noise(tx, ty) / 255.0f);
        r.drawWorldRect(x, y, TILE, TILE, c);
        break;
    }
    case T_GRAVEL: {
        Color c = mixc(rgba(120, 112, 96), rgba(134, 126, 110), noise(tx, ty) / 255.0f);
        r.drawWorldRect(x, y, TILE, TILE, c);
        break;
    }
    case T_FLOOR_WOOD:
        r.drawWorldRect(x, y, TILE, TILE, rgba(128, 96, 66));
        r.drawWorldRect(x, y + TILE - 1, TILE, 1, rgba(110, 82, 56));
        if (noise(tx, ty) > 128) r.drawWorldRect(x + 2, y + 6, 10, 1, rgba(118, 88, 60));
        break;
    case T_FLOOR_TILE:
        r.drawWorldRect(x, y, TILE, TILE, rgba(176, 176, 180));
        r.drawWorldRect(x, y, TILE, 1, rgba(156, 156, 162));
        r.drawWorldRect(x, y, 1, TILE, rgba(156, 156, 162));
        break;
    case T_FLOOR_CARPET:
        r.drawWorldRect(x, y, TILE, TILE, rgba(110, 76, 82));
        break;
    case T_FLOOR_CONC:
        r.drawWorldRect(x, y, TILE, TILE, mixc(rgba(128, 130, 134), rgba(138, 140, 144), noise(tx, ty) / 255.0f));
        break;
    case T_WALL:
    case T_WALL_INNER: {
        Color base = t == T_WALL ? rgba(96, 88, 84) : rgba(148, 138, 128);
        r.drawWorldRect(x, y, TILE, TILE, base);
        r.drawWorldRect(x, y, TILE, 3, mulc(base, 1.18f));
        r.drawWorldRect(x, y + TILE - 3, TILE, 3, mulc(base, 0.82f));
        break;
    }
    case T_FENCE:
        r.drawWorldRect(x, y, TILE, TILE, rgba(74, 104, 62));
        r.drawWorldRect(x + 2, y + 2, 3, 12, rgba(120, 100, 72));
        r.drawWorldRect(x + 10, y + 2, 3, 12, rgba(120, 100, 72));
        r.drawWorldRect(x, y + 5, TILE, 2, rgba(134, 112, 82));
        break;
    case T_HEDGE:
        r.drawWorldRect(x, y, TILE, TILE, rgba(52, 84, 48));
        r.drawWorldRect(x + 3, y + 3, 4, 4, rgba(66, 100, 58));
        r.drawWorldRect(x + 9, y + 8, 4, 4, rgba(66, 100, 58));
        break;
    case T_COUNTER:
        r.drawWorldRect(x, y, TILE, TILE, rgba(84, 66, 52));
        r.drawWorldRect(x, y, TILE, 4, rgba(150, 128, 104));
        break;
    case T_TABLE:
        r.drawWorldRect(x, y, TILE, TILE, rgba(140, 108, 76));
        r.drawWorldRect(x, y, TILE, 2, rgba(158, 124, 88));
        r.drawWorldRect(x, y + TILE - 2, TILE, 2, rgba(118, 90, 62));
        break;
    case T_CHAIR:
        r.drawWorldRect(x, y, TILE, TILE, rgba(128, 96, 66));
        r.drawWorldRect(x + 4, y + 3, 8, 10, rgba(120, 92, 64));
        r.drawWorldRect(x + 4, y + 3, 8, 2, rgba(140, 110, 78));
        break;
    case T_BED:
        r.drawWorldRect(x, y, TILE, TILE, rgba(96, 74, 62));
        r.drawWorldRect(x + 1, y + 1, TILE - 2, TILE - 2, rgba(196, 190, 198));
        r.drawWorldRect(x + 2, y + 2, TILE - 4, 5, rgba(226, 222, 228));
        break;
    case T_SHELF:
        r.drawWorldRect(x, y, TILE, TILE, rgba(90, 70, 54));
        for (int i = 0; i < 3; i++)
            r.drawWorldRect(x + 1, y + 2 + i * 5, TILE - 2, 3, rgba(140 + (noise(tx + i, ty) % 60), 96, 76));
        break;
    case T_SOFA:
        r.drawWorldRect(x, y, TILE, TILE, rgba(70, 80, 104));
        r.drawWorldRect(x + 1, y + 2, TILE - 2, TILE - 4, rgba(94, 106, 134));
        break;
    case T_CABINET:
    case T_WARDROBE:
        r.drawWorldRect(x, y, TILE, TILE, rgba(104, 82, 60));
        r.drawWorldRect(x + 2, y + 2, TILE - 4, TILE - 4, rgba(126, 100, 74));
        r.drawWorldRect(x + TILE / 2 - 1, y + 6, 2, 4, rgba(210, 190, 140));
        break;
    case T_SINK:
        r.drawWorldRect(x, y, TILE, TILE, rgba(176, 176, 180));
        r.drawWorldRect(x + 3, y + 3, 10, 8, rgba(220, 222, 226));
        r.drawWorldRect(x + 7, y + 1, 2, 4, rgba(150, 160, 170));
        break;
    case T_FRIDGE:
        r.drawWorldRect(x, y, TILE, TILE, rgba(196, 198, 202));
        r.drawWorldRect(x + 2, y + 2, TILE - 4, 6, rgba(176, 178, 184));
        break;
    case T_DESK:
        r.drawWorldRect(x, y, TILE, TILE, rgba(120, 92, 64));
        r.drawWorldRect(x, y, TILE, 3, rgba(140, 110, 78));
        break;
    case T_BOARD:
        r.drawWorldRect(x, y, TILE, TILE, rgba(120, 92, 64));
        r.drawWorldRect(x + 1, y + 1, TILE - 2, TILE - 2, rgba(86, 62, 44));
        r.drawWorldRect(x + 3, y + 3, 4, 4, rgba(220, 210, 180));
        r.drawWorldRect(x + 9, y + 5, 4, 4, rgba(200, 190, 170));
        break;
    case T_TREE:
        r.drawWorldRect(x, y, TILE, TILE, rgba(74, 104, 62));
        r.drawWorldRect(x + 6, y + 8, 4, 8, rgba(96, 72, 50));
        r.drawWorldCircle(x + TILE / 2, y + 6, 8, rgba(52, 92, 52));
        r.drawWorldCircle(x + TILE / 2 - 3, y + 4, 5, rgba(64, 108, 58));
        break;
    case T_BUSH:
        r.drawWorldRect(x, y, TILE, TILE, rgba(74, 104, 62));
        r.drawWorldCircle(x + TILE / 2, y + TILE / 2, 7, rgba(58, 96, 54));
        break;
    case T_BENCH:
        r.drawWorldRect(x, y, TILE, TILE, rgba(74, 104, 62));
        r.drawWorldRect(x + 1, y + 5, TILE - 2, 4, rgba(130, 100, 70));
        r.drawWorldRect(x + 1, y + 10, TILE - 2, 2, rgba(110, 84, 60));
        break;
    case T_LAMPPOST:
        r.drawWorldRect(x, y, TILE, TILE, rgba(74, 104, 62));
        r.drawWorldRect(x + 7, y + 2, 2, 12, rgba(70, 72, 78));
        r.drawWorldRect(x + 4, y, 8, 4, rgba(220, 210, 160));
        break;
    case T_MEMORIAL:
        r.drawWorldRect(x, y, TILE, TILE, rgba(120, 116, 112));
        r.drawWorldRect(x + 2, y + 1, TILE - 4, TILE - 2, rgba(162, 158, 154));
        r.drawWorldRect(x + 5, y + 4, 6, 2, rgba(90, 88, 86));
        break;
    case T_KIOSK:
        r.drawWorldRect(x, y, TILE, TILE, rgba(84, 70, 58));
        r.drawWorldRect(x + 1, y + 1, TILE - 2, TILE - 2, rgba(110, 92, 72));
        r.drawWorldRect(x + 2, y + 3, TILE - 4, 5, rgba(60, 52, 46));
        break;
    case T_FLOWERPOT:
        r.drawWorldRect(x, y, TILE, TILE, rgba(128, 96, 66));
        r.drawWorldCircle(x + TILE / 2, y + 6, 5, rgba(80, 120, 70));
        r.drawWorldCircle(x + TILE / 2, y + 4, 3, rgba(196, 96, 110));
        break;
    case T_STAIRS:
        r.drawWorldRect(x, y, TILE, TILE, rgba(120, 118, 112));
        for (int i = 0; i < 4; i++) r.drawWorldRect(x, y + i * 4, TILE, 2, rgba(140, 138, 132));
        break;
    case T_RUG:
        r.drawWorldRect(x, y, TILE, TILE, rgba(110, 76, 82));
        break;
    case T_GRAVE:
        r.drawWorldRect(x, y, TILE, TILE, rgba(74, 104, 62));
        r.drawWorldRect(x + 3, y + 3, 10, 12, rgba(130, 128, 126));
        break;
    case T_CAR:
        r.drawWorldRect(x, y, TILE, TILE, rgba(74, 104, 62));
        r.drawWorldRect(x + 1, y + 3, TILE - 2, 10, rgba(90, 100, 130));
        r.drawWorldRect(x + 3, y + 5, TILE - 6, 5, rgba(150, 170, 190));
        break;
    case T_BIN:
        r.drawWorldRect(x, y, TILE, TILE, rgba(74, 104, 62));
        r.drawWorldRect(x + 4, y + 4, 8, 10, rgba(70, 90, 70));
        break;
    case T_SIGN:
        r.drawWorldRect(x, y, TILE, TILE, rgba(74, 104, 62));
        r.drawWorldRect(x + 3, y + 2, 10, 8, rgba(180, 170, 140));
        r.drawWorldRect(x + 7, y + 10, 2, 5, rgba(90, 84, 70));
        break;
    default:
        r.drawWorldRect(x, y, TILE, TILE, rgba(30, 32, 36));
        break;
    }
    (void)cam;
}

const char* itemDesc(Item it) {
    switch (it) {
    case Item::Phone: return "Смартфон: часы, заметки, фото";
    case Item::OldPhone: return "Старый телефон. Чужой. Знакомый.";
    case Item::Knife: return "Нож. Тяжёлый.";
    case Item::Bat: return "Бита.";
    case Item::Bottle: return "Бутылка.";
    case Item::Rope: return "Верёвка.";
    case Item::Bucket: return "Ведро (вода)";
    case Item::Mop: return "Швабра.";
    case Item::Flowers: return "Цветы.";
    case Item::Photo: return "Фото.";
    case Item::Diary: return "Дневник Эмиля.";
    case Item::OfficerNote: return "Записка офицера.";
    case Item::DoctorNote: return "Записка врача.";
    case Item::Article: return "Статья о закрытом деле.";
    case Item::EmilMessage: return "Сообщение Эмиля.";
    case Item::CameraShot: return "Острый снимок.";
    case Item::Uniform: return "Форма.";
    case Item::Clothes: return "Комплект одежды.";
    case Item::Food: return "Еда.";
    case Item::HouseKeys: return "Ключи от дома.";
    case Item::ArchiveKeys: return "Ключ от архива.";
    default: return "";
    }
}

} // namespace

// ================= Отрисовка мира =================

void Game::draw(Renderer& r) {
    r.clear(rgba(12, 13, 17));

    if (ui == UiMode::Title) {
        // Титульный экран.
        r.fillRect(0, 0, VIEW_W, VIEW_H, rgba(16, 18, 24));
        r.textCentered(r.fontBig(), VIEW_W / 2, 190, "LAST REMINDER", rgba(226, 228, 238));
        r.textCentered(r.fontMain(), VIEW_W / 2, 250, "«ЭХО»", rgba(150, 160, 185));
        const char* items[] = {"Новая игра", "Продолжить", "Выход"};
        for (int i = 0; i < 3; i++) {
            Color c = i == titleMenuSel ? rgba(240, 236, 210) : rgba(130, 136, 152);
            if (i == titleMenuSel) r.textCentered(r.fontMain(), VIEW_W / 2, 360 + i * 52, ">", c);
            r.textCentered(r.fontMain(), VIEW_W / 2 + 20, 360 + i * 52, items[i], c);
        }
        r.textCentered(r.fontSmall(), VIEW_W / 2, VIEW_H - 60,
                       "Психологический триллер. 2D. Десять дней.", rgba(100, 106, 122));
        return;
    }

    if (ui == UiMode::Warning) {
        r.fillRect(0, 0, VIEW_W, VIEW_H, rgba(14, 12, 14));
        if (warningPage == 0) {
            r.textCentered(r.fontBig(), VIEW_W / 2, 200, "ПРЕДУПРЕЖДЕНИЕ", rgba(210, 200, 190));
            r.textWrapped(r.fontMain(), VIEW_W / 2 - 420, 290, 840,
                          "Игра содержит психологическое насилие, сталкинг, насилие над людьми, "
                          "тяжёлые семейные и школьные конфликты, а также суицидальную финальную сцену.",
                          rgba(190, 184, 178));
        } else {
            r.textCentered(r.fontMain(), VIEW_W / 2, 240, "Управление:", rgba(210, 200, 190));
            r.textWrapped(r.fontMain(), VIEW_W / 2 - 420, 300, 840,
                          "WASD/стрелки — ходьба · Shift — бег · Ctrl — тихая ходьба · O — наблюдение · "
                          "E — взаимодействие · I/Tab — инвентарь · N — телефон и заметки · F — атака · "
                          "Space — QTE · H — скрыться · C — крик о помощи · P — сохранение · Esc — пауза",
                          rgba(170, 172, 186));
        }
        r.textCentered(r.fontSmall(), VIEW_W / 2, VIEW_H - 70, "Нажмите Enter", rgba(120, 126, 140));
        return;
    }

    // ---------- Мир ----------
    const Map& m = g_world.map(p.mapId);
    Vec2 camCenter = p.pos;
    r.setCamera(camCenter, m.w, m.h);

    // Видимые тайлы.
    Vec2 topLeft = r.screenToWorld({0, 0});
    int tx0 = (int)(topLeft.x / TILE) - 1, ty0 = (int)(topLeft.y / TILE) - 1;
    int tx1 = tx0 + VIEW_W / (TILE * ZOOM) + 3, ty1 = ty0 + VIEW_H / (TILE * ZOOM) + 3;
    for (int ty = ty0; ty <= ty1; ty++)
        for (int tx = tx0; tx <= tx1; tx++) {
            u8 t = m.at(tx, ty);
            drawTile(r, tx, ty, t, topLeft);
        }

    // Пятна крови (следы разделены с телом и одеждой).
    if (p.stainMap == p.mapId) {
        for (auto& s : p.floorStains) {
            r.drawWorldCircleA(s.x, s.y + 2, 7, rgba(110, 30, 34, 190));
            r.drawWorldCircleA(s.x + 5, s.y - 3, 3, rgba(120, 36, 40, 160));
        }
    }

    // NPC.
    for (auto& n : g_npcs.all()) {
        if (!n.alive || n.mapId != p.mapId) continue;
        Vec2 feet = n.pos + Vec2{0, 8};
        int dir = 0;
        if (std::fabs(n.facing.x) > std::fabs(n.facing.y)) dir = n.facing.x > 0 ? 2 : 1;
        else dir = n.facing.y > 0 ? 0 : 3;
        r.drawHumanoid(feet, n.skin, n.hair, n.shirt, n.pants, dir, n.animPhase);
        // Индикатор тревоги (мгновенная обратная связь, не подсказка).
        if (n.alertLevel >= 2) {
            Vec2 hp = r.worldToScreen(feet + Vec2{0, -30});
            r.textCentered(r.fontSmall(), (int)hp.x, (int)hp.y, "!", rgba(230, 200, 120));
        }
    }

    // Игрок.
    {
        Vec2 feet = p.pos + Vec2{0, 8};
        int dir = 0;
        if (std::fabs(p.facing.x) > std::fabs(p.facing.y)) dir = p.facing.x > 0 ? 2 : 1;
        else dir = p.facing.y > 0 ? 0 : 3;
        // Внешность по тиру (§7.5): растрёпанность, сгорбленность.
        Color shirt = p.clothesClean ? rgba(70, 90, 130) : rgba(88, 92, 104);
        Color pants = rgba(52, 54, 64);
        f32 phase = (p.mode == MoveMode::Walk || p.mode == MoveMode::Run) ? stepT : 0;
        r.drawHumanoid(feet, rgba(232, 196, 168), rgba(56, 44, 38), shirt, pants, dir, phase,
                       1.0f, p.hidden);
    }

    // ---------- Освещение ----------
    {
        int lw = VIEW_W / 26 + 1, lh = VIEW_H / 26 + 1;
        std::vector<f32> light((size_t)lw * lh, 0);
        f32 base = dayLight() * m.lightBase;
        for (int gy = 0; gy < lh; gy++) {
            for (int gx = 0; gx < lw; gx++) {
                Vec2 w = r.screenToWorld({(f32)(gx * 26), (f32)(gy * 26)});
                f32 l = base;
                // Фонари и свет из окон.
                int tx = (int)(w.x / TILE), ty = (int)(w.y / TILE);
                for (int dy = -6; dy <= 6; dy++) {
                    for (int dx = -6; dx <= 6; dx++) {
                        u8 t = m.at(tx + dx, ty + dy);
                        if (t == T_LAMPPOST || (p.day == 12 && t == T_KIOSK)) {
                            f32 d = std::sqrt((f32)(dx * dx + dy * dy));
                            l += clampf(0.9f - d * 0.16f, 0, 0.9f) * (1.0f - base * 0.55f);
                        }
                    }
                }
                light[(size_t)gy * lw + gx] = clampf(l, 0.28f, 1.0f);
            }
        }
        Color ambient = rgba((u8)(18 * (1.2f - base)), (u8)(20 * (1.2f - base)), (u8)(30 * (1.35f - base)));
        r.applyLighting(light, lw, lh, ambient);
    }

    // ---------- Эффекты ----------
    f32 vig = 0.18f + (100 - p.globSan) / 220.0f + (p.inPanic ? 0.5f : 0);
    r.applyVignette(clampf(vig, 0, 1.1f), rgba(20, 10, 24));
    if (p.rain > 0.01f) r.applyRain(p.rain, (f32)nowMinutes());
    if (p.momSan < 30) r.applyTremor((30 - p.momSan) / 22.0f);
    if (fade > 0) r.applyFade(fade, rgba(8, 8, 12));

    // ---------- HUD / оверлеи ----------
    if (ui == UiMode::Field && !dlg.active) {
        // Подсказка взаимодействия (допустима, §5.5).
        if (!promptText.empty() && promptT > 0) {
            r.textCentered(r.fontMain(), VIEW_W / 2, VIEW_H - 120, promptText.c_str(), rgba(220, 220, 210));
        }
        // Режим скрытия/наблюдения — тихий индикатор.
        if (p.hidden) r.text(r.fontSmall(), 18, 26, "(скрыт)", rgba(150, 170, 150));
        if (p.mode == MoveMode::Observe) r.text(r.fontSmall(), 18, 26, "(наблюдение)", rgba(160, 170, 190));
        if (p.held != Item::None) {
            r.text(r.fontSmall(), 18, VIEW_H - 24, itemName(p.held), rgba(190, 190, 180));
        }
        if (messageT > 0) {
            r.textCentered(r.fontMain(), VIEW_W / 2, 90, message.c_str(), rgba(226, 222, 206));
        }
    }

    // Диалоги (поле).
    if (dlg.active && ui == UiMode::Field) {
        const DlgNode& n = dlg.cur();
        int bx = 60, by = VIEW_H - 250, bw = VIEW_W - 120;
        r.fillRectA(bx, by, bw, 210, rgba(14, 15, 20, 226));
        r.rect(bx, by, bw, 210, rgba(90, 92, 110));
        int yy = by + 30;
        // Текущая строка.
        if (!dlg.waitingChoice && dlg.line < (int)n.lines.size()) {
            const DlgLine& l = n.lines[dlg.line];
            if (!l.who.empty()) {
                r.text(r.fontMain(), bx + 26, yy, (l.who + ":").c_str(), rgba(232, 206, 150));
                yy += 34;
            }
            r.textWrapped(r.fontMain(), bx + 26, yy, bw - 52, l.text.c_str(), rgba(226, 226, 232));
        }
        if (dlg.waitingChoice) {
            int sel = (int)lastQteHint, avail = 0;
            int cy = by + 26;
            for (auto& c : n.choices) {
                if (c.cond && !c.cond(p)) continue;
                Color col = avail == sel ? rgba(240, 236, 210) : rgba(166, 170, 188);
                r.text(r.fontMain(), bx + 40, cy, c.text.c_str(), col);
                cy += 34;
                avail++;
            }
        } else {
            r.text(r.fontSmall(), bx + bw - 150, by + 186, "[E] — далее", rgba(120, 126, 142));
        }
    }

    // Новелла (полный экран).
    if ((ui == UiMode::Novel || ui == UiMode::Panic) && dlg.active) {
        r.fillRect(0, 0, VIEW_W, VIEW_H, rgba(13, 14, 19));
        const DlgNode& n = dlg.cur();
        r.textCentered(r.fontSmall(), VIEW_W / 2, 46, dlg.dlg->title.c_str(), rgba(110, 118, 138));
        int yy = 130;
        if (!dlg.waitingChoice) {
            // Показываем строки до текущей включительно.
            for (int i = 0; i <= dlg.line && i < (int)n.lines.size(); i++) {
                const DlgLine& l = n.lines[i];
                if (!l.who.empty()) {
                    r.textCentered(r.fontMain(), VIEW_W / 2, yy, l.who.c_str(), rgba(232, 206, 150));
                    yy += 36;
                }
                std::vector<std::string> lines;
                r.fontMain().wrap(l.text.c_str(), VIEW_W - 360, lines);
                for (auto& sl : lines) {
                    r.textCentered(r.fontMain(), VIEW_W / 2, yy, sl.c_str(), rgba(222, 222, 230));
                    yy += 32;
                }
                yy += 16;
            }
            r.textCentered(r.fontSmall(), VIEW_W / 2, VIEW_H - 60, "[E] — далее", rgba(110, 116, 132));
        } else {
            int sel = (int)lastQteHint, avail = 0;
            yy = 300;
            for (auto& c : n.choices) {
                if (c.cond && !c.cond(p)) continue;
                Color col = avail == sel ? rgba(240, 236, 210) : rgba(150, 156, 176);
                r.textCentered(r.fontMain(), VIEW_W / 2, yy, c.text.c_str(), col);
                yy += 46;
                avail++;
            }
        }
    }

    // QTE борьба.
    if (ui == UiMode::QTE) {
        r.fillRectA(0, 0, VIEW_W, VIEW_H, rgba(10, 8, 10, 150));
        r.textCentered(r.fontBig(), VIEW_W / 2, 160, "БОРЬБА", rgba(220, 190, 170));
        r.textCentered(r.fontMain(), VIEW_W / 2, 230, struggle.hintText.c_str(), rgba(210, 210, 216));
        // Полоса-«окно».
        int bx = VIEW_W / 2 - 300, by = 330, bw = 600;
        r.fillRect(bx, by, bw, 18, rgba(50, 50, 60));
        int wx = bx + (int)((0.5f - struggle.windowWidth) * bw);
        int ww = (int)(struggle.windowWidth * 2 * bw);
        r.fillRect(wx, by, ww, 18, rgba(120, 170, 120));
        int px = bx + (int)(clampf(struggle.windowPos, 0, 1) * bw);
        r.fillRect(px - 3, by - 8, 6, 34, rgba(235, 225, 190));
        // Стадии.
        const char* stages[] = {"1. Захват", "2. Удержание", "3. Второй удар", "4. Завершение"};
        for (int i = 0; i < 4; i++) {
            Color c = i < struggle.stage ? rgba(120, 190, 130) : (i == struggle.stage ? rgba(235, 225, 190) : rgba(110, 112, 126));
            r.textCentered(r.fontSmall(), VIEW_W / 2 - 330 + i * 220, 400, stages[i], c);
        }
        r.textCentered(r.fontSmall(), VIEW_W / 2, 470, "Пробел — в момент", rgba(150, 152, 168));
    }

    // Телефон.
    if (ui == UiMode::Phone) {
        r.fillRectA(0, 0, VIEW_W, VIEW_H, rgba(8, 9, 12, 170));
        int px = VIEW_W / 2 - 230, py = 70, pw = 460, ph = VIEW_H - 140;
        r.fillRect(px, py, pw, ph, rgba(24, 26, 34));
        r.rect(px, py, pw, ph, rgba(80, 86, 104));
        // Часы (§14.1: часы в телефоне).
        r.textCentered(r.fontBig(), px + pw / 2, py + 34, clockStr().c_str(), rgba(220, 224, 236));
        r.textCentered(r.fontSmall(), px + pw / 2, py + 96,
                       fmt("День %d из 10", p.day).c_str(), rgba(130, 138, 158));
        const char* tabs[] = {"Часы", "Заметки", "Сообщения", "Фото"};
        for (int i = 0; i < 4; i++) {
            Color c = i == phoneTab ? rgba(230, 228, 210) : rgba(110, 116, 132);
            r.text(r.fontSmall(), px + 30 + i * 110, py + 130, tabs[i], c);
        }
        r.fillRect(px + 20, py + 150, pw - 40, 1, rgba(80, 86, 104));
        int yy = py + 180;
        if (phoneTab == 0) {
            r.textWrapped(r.fontMain(), px + 30, yy, pw - 60,
                          "Время идёт. Игра не напоминает о встречах и дедлайнах. "
                          "Знание приходит через наблюдение.", rgba(170, 176, 192));
        } else if (phoneTab == 1) {
            r.text(r.fontSmall(), px + 30, yy, "[E] — новая заметка (время/место/факт)", rgba(130, 138, 156));
            yy += 34;
            for (auto& n : p.notes) {
                std::string line = fmt("День %d %s · %s · %s", n.day, minutesToClock(n.minutes).c_str(),
                                       n.place.c_str(), n.fact.c_str());
                r.textWrapped(r.fontSmall(), px + 30, yy, pw - 60, line.c_str(), rgba(180, 184, 200));
                yy += 28;
                if (yy > py + ph - 60) break;
            }
            if (p.notes.empty()) {
                r.text(r.fontSmall(), px + 30, yy, "Заметок пока нет.", rgba(110, 116, 132));
            }
        } else if (phoneTab == 2) {
            if (p.oldPhoneRead) {
                r.textWrapped(r.fontMain(), px + 30, yy, pw - 60,
                              "Сообщение Эмиля (старый телефон): «Зайду в ларёк на пятнадцать минут. "
                              "Lindenstraße. Угол.»", rgba(200, 200, 210));
            } else {
                r.textWrapped(r.fontMain(), px + 30, yy, pw - 60,
                              "Сообщений нет. Старый телефон ещё не прочитан.",
                              rgba(150, 156, 172));
            }
        } else {
            if (p.clues[CLUE_PHOTO]) {
                r.textWrapped(r.fontMain(), px + 30, yy, pw - 60,
                              "Фото: двое у стены. Один — ты. Второй — он. Снимок дрожит, как руки матери.",
                              rgba(190, 192, 204));
            } else {
                r.text(r.fontMain(), px + 30, yy, "Фото пока нет.", rgba(150, 156, 172));
            }
        }
    }

    // Инвентарь.
    if (ui == UiMode::Inventory) {
        r.fillRectA(0, 0, VIEW_W, VIEW_H, rgba(8, 9, 12, 170));
        int px = VIEW_W / 2 - 300, py = 90, pw = 600, ph = VIEW_H - 180;
        r.fillRect(px, py, pw, ph, rgba(24, 26, 34));
        r.rect(px, py, pw, ph, rgba(80, 86, 104));
        r.textCentered(r.fontMain(), px + pw / 2, py + 22, "Инвентарь", rgba(220, 222, 234));
        int yy = py + 80;
        for (int i = 0; i < (int)p.inventory.size(); i++) {
            Color c = i == invSel ? rgba(238, 234, 210) : rgba(150, 156, 174);
            std::string line = std::string(i == invSel ? "> " : "  ") + itemName(p.inventory[i]);
            if (p.held == p.inventory[i]) line += "  [в руке]";
            r.text(r.fontMain(), px + 40, yy, line.c_str(), c);
            yy += 38;
        }
        r.textWrapped(r.fontSmall(), px + 40, py + ph - 88, pw - 80,
                      itemDesc(invSel < (int)p.inventory.size() ? p.inventory[invSel] : Item::None),
                      rgba(130, 138, 158));
        r.text(r.fontSmall(), px + 40, py + ph - 46,
               fmt("Одежда: %s · Тело: %s · Вода: %d", p.clothesClean ? "чистая" : "грязная",
                   p.bodyClean ? "чистое" : "грязное", p.waterBucket).c_str(),
               rgba(140, 148, 168));
        r.text(r.fontSmall(), px + 40, py + ph - 26, "E — взять в руки · I/Esc — закрыть", rgba(110, 116, 132));
    }

    // Доска улик.
    if (ui == UiMode::Board) {
        r.fillRectA(0, 0, VIEW_W, VIEW_H, rgba(8, 9, 12, 170));
        int px = 90, py = 60, pw = VIEW_W - 180, ph = VIEW_H - 120;
        r.fillRect(px, py, pw, ph, rgba(60, 46, 38));
        r.rect(px, py, pw, ph, rgba(110, 88, 66));
        r.textCentered(r.fontMain(), px + pw / 2, py + 20, "Доска улик — девять осколков", rgba(228, 220, 200));
        for (int i = 0; i < CLUE_COUNT; i++) {
            int cx = px + 60 + (i % 3) * (pw / 3);
            int cy = py + 90 + (i / 3) * 150;
            bool has = p.clues[i];
            r.fillRect(cx, cy, pw / 3 - 100, 110, has ? rgba(196, 186, 160) : rgba(40, 34, 30));
            r.rect(cx, cy, pw / 3 - 100, 110, has ? rgba(120, 104, 80) : rgba(70, 60, 52));
            r.textWrapped(r.fontSmall(), cx + 12, cy + 14, pw / 3 - 124,
                          has ? clueName(i) : "— пусто —",
                          has ? rgba(50, 42, 34) : rgba(110, 100, 92));
        }
        r.textCentered(r.fontSmall(), px + pw / 2, py + ph - 40,
                       p.allClues() && !p.analysisDone ? "Enter — начать разбор" : "Esc — закрыть",
                       rgba(210, 200, 180));
    }

    // Пауза.
    if (ui == UiMode::Pause) {
        r.fillRectA(0, 0, VIEW_W, VIEW_H, rgba(6, 7, 10, 200));
        r.textCentered(r.fontBig(), VIEW_W / 2, 180, "Пауза", rgba(220, 222, 234));
        const char* items[] = {"Продолжить", "Сохранить", "Загрузить", "Выйти в меню"};
        for (int i = 0; i < 4; i++) {
            Color c = i == pauseSel ? rgba(238, 234, 210) : rgba(140, 146, 164);
            r.textCentered(r.fontMain(), VIEW_W / 2, 300 + i * 50, items[i], c);
        }
    }

    // Финалы и поражение.
    if (ui == UiMode::Ending || ui == UiMode::Defeat || ui == UiMode::Analysis) {
        r.fillRectA(0, 0, VIEW_W, VIEW_H, rgba(8, 8, 12, 120));
    }

    // Краткое сообщение (обратная связь действия — не напоминание).
    if (messageT > 0 && ui != UiMode::Field) {
        r.textCentered(r.fontMain(), VIEW_W / 2, VIEW_H - 110, message.c_str(), rgba(220, 216, 200));
    }
}
