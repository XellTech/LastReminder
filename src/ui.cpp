// Интерфейс и отрисовка: мир, HUD, диалоги, телефон, инвентарь, доска, меню.
#include "game.h"
#include "assets.h"

namespace {

// Процедурная отрисовка тайла.
// Текстурированный тайл земли/стены.
void drawTexTile(Renderer& r, const char* name, f32 x, f32 y, int tx, int ty) {
    const Texture& t = g_assets.tex(name);
    if (!t.valid()) { r.drawWorldRect(x, y, TILE, TILE, rgba(80, 80, 80)); return; }
    // Лёгкое разнообразие яркости, чтобы сетка не читалась.
    u32 n = (u32)(tx * 374761393 + ty * 668265263);
    n = (n ^ (n >> 13)) * 1274126177u;
    int v = 238 + (int)((n >> 8) % 30); // 238..267 → чуть темнее/светлее
    Color mod = rgba((u8)std::min(v, 255), (u8)std::min(v, 255), (u8)std::min(v, 255), 255);
    r.drawWorldTextureA(t, x, y, TILE, TILE, mod);
}

void drawTile(Renderer& r, int tx, int ty, u8 t, Vec2 cam) {
    f32 x = (f32)(tx * TILE), y = (f32)(ty * TILE);
    auto noise = [](int a, int b) {
        u32 n = (u32)(a * 374761393 + b * 668265263);
        n = (n ^ (n >> 13)) * 1274126177u;
        return (n >> 8) & 255;
    };
    switch (t) {
    case T_GRASS:
        drawTexTile(r, "grass", x, y, tx, ty);
        if (noise(tx, ty) > 224) r.drawWorldRect(x + 3, y + 5, 2, 3, rgba(96, 132, 76));
        break;
    case T_FLOWERS:
        drawTexTile(r, "grass", x, y, tx, ty);
        r.drawWorldRect(x + 3, y + 4, 3, 3, rgba(196, 96, 110));
        r.drawWorldRect(x + 9, y + 8, 3, 3, rgba(210, 180, 84));
        r.drawWorldRect(x + 6, y + 11, 2, 2, rgba(160, 120, 190));
        r.drawWorldRect(x + 11, y + 2, 2, 2, rgba(226, 214, 236));
        break;
    case T_SIDEWALK:
        drawTexTile(r, "sidewalk", x, y, tx, ty);
        break;
    case T_ROAD:
        drawTexTile(r, "asphalt", x, y, tx, ty);
        break;
    case T_CROSSWALK:
        drawTexTile(r, "asphalt", x, y, tx, ty);
        if (ty % 2 == 0) r.drawWorldRect(x, y + 3, TILE, 3, rgba(206, 206, 200));
        else r.drawWorldRect(x, y + 10, TILE, 3, rgba(206, 206, 200));
        break;
    case T_PUDDLE:
        drawTexTile(r, "asphalt", x, y, tx, ty);
        r.drawWorldCircle(x + 8, y + 9, 6, rgba(96, 110, 128, 200));
        r.drawWorldCircle(x + 8, y + 8, 4, rgba(128, 144, 164));
        r.drawWorldRect(x + 5, y + 7, 5, 1, rgba(168, 184, 202));
        break;
    case T_GRAVEL:
        drawTexTile(r, "gravel", x, y, tx, ty);
        break;
    case T_DIRT:
        drawTexTile(r, "dirt", x, y, tx, ty);
        break;
    case T_FLOOR_WOOD:
    case T_PLANKS:
        drawTexTile(r, "woodfloor", x, y, tx, ty);
        break;
    case T_FLOOR_TILE:
        drawTexTile(r, "tilefloor", x, y, tx, ty);
        break;
    case T_FLOOR_CARPET:
    case T_RUG:
        drawTexTile(r, "carpet", x, y, tx, ty);
        break;
    case T_FLOOR_CONC:
        drawTexTile(r, "concrete", x, y, tx, ty);
        break;
    case T_WALL:
    case T_WALL_INNER: {
        drawTexTile(r, "plaster", x, y, tx, ty);
        // Верхняя грань светлее, нижняя — тень + плинтус.
        r.drawWorldRect(x, y, TILE, 2, rgba(226, 218, 202));
        r.drawWorldRect(x, y + TILE - 3, TILE, 3, rgba(92, 82, 70, 150));
        r.drawWorldRect(x, y + TILE - 1, TILE, 1, rgba(70, 58, 48));
        break;
    }
    case T_WALL_BRICK:
        drawTexTile(r, "brick", x, y, tx, ty);
        r.drawWorldRect(x, y, TILE, 2, rgba(182, 172, 160));
        r.drawWorldRect(x, y + TILE - 3, TILE, 3, rgba(72, 42, 36, 140));
        break;
    case T_FENCE:
        drawTexTile(r, "grass", x, y, tx, ty);
        r.drawWorldRect(x + 1, y + 3, 3, 11, rgba(126, 104, 74));
        r.drawWorldRect(x + 11, y + 3, 3, 11, rgba(112, 92, 66));
        r.drawWorldRect(x, y + 5, TILE, 2, rgba(142, 118, 86));
        r.drawWorldRect(x, y + 10, TILE, 2, rgba(126, 104, 74));
        break;
    case T_HEDGE: {
        drawTexTile(r, "grass", x, y, tx, ty);
        r.drawWorldCircle(x + 8, y + 8, 9, rgba(52, 84, 48));
        r.drawWorldCircle(x + 4, y + 5, 5, rgba(66, 100, 58));
        r.drawWorldCircle(x + 12, y + 10, 5, rgba(44, 74, 42));
        break;
    }
    case T_STAIRS:
        drawTexTile(r, "concrete", x, y, tx, ty);
        for (int i = 0; i < 4; i++) {
            r.drawWorldRect(x, y + i * 4, TILE, 1, rgba(70, 70, 76));
            r.drawWorldRect(x, y + i * 4 + 1, TILE, 1, rgba(168, 168, 172));
        }
        break;
    case T_POND:
        drawTexTile(r, "water", x, y, tx, ty);
        if (noise(tx, ty) > 150) r.drawWorldRect(x + 3, y + 6, 9, 1, rgba(140, 176, 196));
        break;
    default:
        // Мебельные тайлы больше не используются (мир рисует объекты),
        // на всякий случай — обычный пол.
        drawTexTile(r, "concrete", x, y, tx, ty);
        break;
    }
    (void)cam;
}

// ======================= Спрайты объектов =======================
// Если PNG-спрайта нет — процедурная «живопись» с тенями и объёмом.

void objShadow(Renderer& r, f32 x, f32 y, f32 w, f32 h) {
    r.drawWorldRectA(x + w * 0.08f, y + h * 0.72f, w * 0.9f, h * 0.34f, rgba(10, 8, 12, 70));
}

void drawProcObj(Renderer& r, const char* name, f32 x, f32 y, f32 w, f32 h) {
    std::string s = name;
    if (s == "tree") {
        objShadow(r, x, y, w, h);
        r.drawWorldRect(x + w * 0.42f, y + h * 0.45f, w * 0.16f, h * 0.5f, rgba(104, 76, 52));
        r.drawWorldCircle(x + w * 0.5f, y + h * 0.34f, w * 0.52f, rgba(56, 92, 54));
        r.drawWorldCircle(x + w * 0.32f, y + h * 0.24f, w * 0.3f, rgba(70, 110, 62));
        r.drawWorldCircle(x + w * 0.68f, y + h * 0.3f, w * 0.26f, rgba(46, 80, 46));
        r.drawWorldCircle(x + w * 0.5f, y + h * 0.18f, w * 0.2f, rgba(88, 128, 72));
    } else if (s == "pine") {
        objShadow(r, x, y, w, h);
        r.drawWorldRect(x + w * 0.44f, y + h * 0.6f, w * 0.12f, h * 0.38f, rgba(96, 72, 50));
        r.drawWorldRect(x + w * 0.12f, y + h * 0.42f, w * 0.76f, h * 0.26f, rgba(40, 78, 50));
        r.drawWorldRect(x + w * 0.2f, y + h * 0.22f, w * 0.6f, h * 0.26f, rgba(48, 90, 56));
        r.drawWorldRect(x + w * 0.3f, y + h * 0.05f, w * 0.4f, h * 0.24f, rgba(56, 102, 62));
        r.drawWorldRect(x + w * 0.36f, y + h * 0.02f, w * 0.12f, h * 0.1f, rgba(220, 228, 236, 180));
    } else if (s == "bush") {
        objShadow(r, x, y, w, h);
        r.drawWorldCircle(x + w * 0.5f, y + h * 0.55f, w * 0.48f, rgba(58, 96, 54));
        r.drawWorldCircle(x + w * 0.32f, y + h * 0.42f, w * 0.3f, rgba(72, 112, 62));
        r.drawWorldCircle(x + w * 0.66f, y + h * 0.5f, w * 0.26f, rgba(48, 82, 46));
        if ((int)(x + y) % 3 == 0) r.drawWorldRect(x + w * 0.3f, y + h * 0.3f, 3, 3, rgba(196, 96, 110));
    } else if (s == "bed") {
        objShadow(r, x, y, w, h);
        r.drawWorldRect(x, y, w, h, rgba(112, 82, 62));                 // корпус
        r.drawWorldRect(x + w * 0.05f, y + h * 0.08f, w * 0.9f, h * 0.84f, rgba(208, 202, 210)); // одеяло
        r.drawWorldRect(x + w * 0.05f, y + h * 0.08f, w * 0.9f, h * 0.22f, rgba(238, 234, 240)); // подушки
        r.drawWorldRect(x + w * 0.08f, y + h * 0.1f, w * 0.36f, h * 0.16f, rgba(250, 248, 252));
        r.drawWorldRect(x + w * 0.56f, y + h * 0.1f, w * 0.36f, h * 0.16f, rgba(250, 248, 252));
        r.drawWorldRect(x + w * 0.05f, y + h * 0.42f, w * 0.9f, h * 0.06f, rgba(168, 132, 148)); // полоса одеяла
    } else if (s == "wardrobe") {
        objShadow(r, x, y, w, h);
        r.drawWorldRect(x, y, w, h, rgba(116, 88, 60));
        r.drawWorldRect(x + w * 0.08f, y + h * 0.08f, w * 0.84f, h * 0.84f, rgba(140, 108, 76));
        r.drawWorldRect(x + w * 0.48f, y + h * 0.1f, w * 0.04f, h * 0.8f, rgba(92, 68, 46));
        r.drawWorldRect(x + w * 0.38f, y + h * 0.44f, w * 0.08f, h * 0.12f, rgba(214, 188, 120)); // ручки
        r.drawWorldRect(x + w * 0.54f, y + h * 0.44f, w * 0.08f, h * 0.12f, rgba(214, 188, 120));
    } else if (s == "desk") {
        objShadow(r, x, y, w, h);
        r.drawWorldRect(x, y + h * 0.12f, w, h * 0.72f, rgba(132, 100, 68));
        r.drawWorldRect(x, y + h * 0.12f, w, h * 0.14f, rgba(158, 122, 86));
        r.drawWorldRect(x + w * 0.1f, y + h * 0.36f, w * 0.34f, h * 0.3f, rgba(112, 84, 56)); // ящик
        r.drawWorldRect(x + w * 0.2f, y + h * 0.48f, w * 0.12f, h * 0.05f, rgba(210, 190, 140));
    } else if (s == "chair") {
        r.drawWorldRect(x + w * 0.18f, y + h * 0.3f, w * 0.64f, h * 0.5f, rgba(138, 104, 70)); // сиденье
        r.drawWorldRect(x + w * 0.18f, y + h * 0.08f, w * 0.64f, h * 0.22f, rgba(120, 90, 60)); // спинка
        r.drawWorldRect(x + w * 0.22f, y + h * 0.78f, w * 0.1f, h * 0.16f, rgba(96, 72, 48));
        r.drawWorldRect(x + w * 0.68f, y + h * 0.78f, w * 0.1f, h * 0.16f, rgba(96, 72, 48));
    } else if (s == "table") {
        objShadow(r, x, y, w, h);
        r.drawWorldRect(x + w * 0.04f, y + h * 0.1f, w * 0.92f, h * 0.8f, rgba(140, 108, 76));
        r.drawWorldRect(x + w * 0.08f, y + h * 0.16f, w * 0.84f, h * 0.68f, rgba(158, 124, 88));
        r.drawWorldCircle(x + w * 0.5f, y + h * 0.5f, w * 0.16f, rgba(172, 138, 100));
    } else if (s == "sofa") {
        objShadow(r, x, y, w, h);
        r.drawWorldRect(x, y + h * 0.16f, w, h * 0.72f, rgba(84, 98, 128));
        r.drawWorldRect(x + w * 0.04f, y + h * 0.04f, w * 0.92f, h * 0.3f, rgba(102, 118, 152)); // спинка
        r.drawWorldRect(x + w * 0.06f, y + h * 0.4f, w * 0.88f, h * 0.42f, rgba(118, 134, 170)); // подушки
        r.drawWorldRect(x + w * 0.48f, y + h * 0.42f, w * 0.04f, h * 0.38f, rgba(84, 98, 128));
    } else if (s == "shelf") {
        objShadow(r, x, y, w, h);
        r.drawWorldRect(x, y, w, h, rgba(104, 78, 56));
        int rows = std::max(1, (int)(h / (TILE * 0.8f)));
        for (int i = 0; i < rows; i++) {
            f32 yy = y + h * (i + 0.12f) / rows;
            r.drawWorldRect(x + w * 0.06f, yy, w * 0.88f, h * 0.5f / rows, rgba(148, 112, 80));
            // Книги.
            int nb = std::max(2, (int)(w / 12));
            for (int k = 0; k < nb; k++) {
                static const u32 cols[] = {0xff8a5a52, 0xff52718a, 0xff718a52, 0xff8a7152, 0xff6a528a};
                u32 c = cols[(k + i) % 5];
                r.drawWorldRect(x + w * (0.1f + 0.8f * k / nb), yy + h * 0.06f / rows,
                                w * 0.5f / nb, h * 0.34f / rows,
                                rgba((u8)((c >> 16) & 255), (u8)((c >> 8) & 255), (u8)(c & 255)));
            }
        }
    } else if (s == "counter") {
        objShadow(r, x, y, w, h);
        r.drawWorldRect(x, y + h * 0.15f, w, h * 0.75f, rgba(96, 72, 52));
        r.drawWorldRect(x, y + h * 0.15f, w, h * 0.22f, rgba(168, 138, 104)); // столешница
        r.drawWorldRect(x, y + h * 0.37f, w, h * 0.05f, rgba(78, 58, 42));
    } else if (s == "fridge") {
        objShadow(r, x, y, w, h);
        r.drawWorldRect(x + w * 0.08f, y + h * 0.06f, w * 0.84f, h * 0.88f, rgba(208, 210, 216));
        r.drawWorldRect(x + w * 0.12f, y + h * 0.1f, w * 0.76f, h * 0.34f, rgba(228, 230, 236));
        r.drawWorldRect(x + w * 0.12f, y + h * 0.5f, w * 0.76f, h * 0.4f, rgba(196, 198, 206));
        r.drawWorldRect(x + w * 0.74f, y + h * 0.2f, w * 0.08f, h * 0.16f, rgba(120, 124, 132));
    } else if (s == "sink") {
        r.drawWorldRect(x + w * 0.1f, y + h * 0.14f, w * 0.8f, h * 0.72f, rgba(216, 218, 222));
        r.drawWorldCircle(x + w * 0.5f, y + h * 0.5f, w * 0.28f, rgba(168, 178, 188));
        r.drawWorldRect(x + w * 0.44f, y + h * 0.1f, w * 0.12f, h * 0.16f, rgba(150, 160, 172));
    } else if (s == "stove") {
        r.drawWorldRect(x + w * 0.08f, y + h * 0.1f, w * 0.84f, h * 0.8f, rgba(92, 94, 100));
        r.drawWorldCircle(x + w * 0.32f, y + h * 0.36f, w * 0.16f, rgba(48, 48, 52));
        r.drawWorldCircle(x + w * 0.68f, y + h * 0.36f, w * 0.16f, rgba(48, 48, 52));
        r.drawWorldCircle(x + w * 0.32f, y + h * 0.7f, w * 0.14f, rgba(48, 48, 52));
        r.drawWorldCircle(x + w * 0.68f, y + h * 0.7f, w * 0.14f, rgba(48, 48, 52));
    } else if (s == "washer") {
        objShadow(r, x, y, w, h);
        r.drawWorldRect(x + w * 0.1f, y + h * 0.1f, w * 0.8f, h * 0.8f, rgba(212, 214, 218));
        r.drawWorldCircle(x + w * 0.5f, y + h * 0.56f, w * 0.28f, rgba(120, 130, 142));
        r.drawWorldCircle(x + w * 0.5f, y + h * 0.56f, w * 0.18f, rgba(64, 84, 104));
        r.drawWorldRect(x + w * 0.2f, y + h * 0.16f, w * 0.6f, h * 0.12f, rgba(176, 180, 188));
    } else if (s == "piano") {
        objShadow(r, x, y, w, h);
        r.drawWorldRect(x, y + h * 0.1f, w, h * 0.8f, rgba(38, 34, 40));
        r.drawWorldRect(x + w * 0.08f, y + h * 0.24f, w * 0.84f, h * 0.3f, rgba(226, 222, 214)); // клавиши
        for (int k = 0; k < 12; k++)
            if (k % 7 != 2 && k % 7 != 6)
                r.drawWorldRect(x + w * (0.12f + k * 0.062f), y + h * 0.24f, w * 0.03f, h * 0.16f, rgba(28, 26, 30));
    } else if (s == "locker") {
        objShadow(r, x, y, w, h);
        r.drawWorldRect(x, y + h * 0.05f, w, h * 0.9f, rgba(96, 110, 124));
        int n = std::max(1, (int)(w / 18));
        for (int i = 0; i < n; i++) {
            r.drawWorldRect(x + w * (i + 0.08f) / n, y + h * 0.12f, w * 0.8f / n, h * 0.76f, rgba(116, 132, 148));
            r.drawWorldRect(x + w * (i + 0.3f) / n, y + h * 0.3f, w * 0.16f / n, h * 0.1f, rgba(210, 196, 140));
        }
    } else if (s == "cabinet") {
        objShadow(r, x, y, w, h);
        r.drawWorldRect(x + w * 0.06f, y + h * 0.05f, w * 0.88f, h * 0.9f, rgba(168, 172, 178));
        r.drawWorldRect(x + w * 0.12f, y + h * 0.12f, w * 0.76f, h * 0.36f, rgba(192, 196, 202));
        r.drawWorldRect(x + w * 0.12f, y + h * 0.54f, w * 0.76f, h * 0.34f, rgba(184, 188, 196));
    } else if (s == "nightstand") {
        objShadow(r, x, y, w, h);
        r.drawWorldRect(x + w * 0.1f, y + h * 0.15f, w * 0.8f, h * 0.72f, rgba(128, 96, 66));
        r.drawWorldRect(x + w * 0.16f, y + h * 0.28f, w * 0.68f, h * 0.22f, rgba(150, 116, 82));
        r.drawWorldRect(x + w * 0.42f, y + h * 0.36f, w * 0.16f, h * 0.05f, rgba(210, 190, 140));
    } else if (s == "tv") {
        r.drawWorldRect(x + w * 0.12f, y + h * 0.2f, w * 0.76f, h * 0.5f, rgba(30, 30, 36));
        r.drawWorldRect(x + w * 0.18f, y + h * 0.26f, w * 0.64f, h * 0.36f, rgba(64, 76, 96));
    } else if (s == "lamp") {
        r.drawWorldCircle(x + w * 0.5f, y + h * 0.18f, w * 0.34f, rgba(232, 214, 156));
        r.drawWorldRect(x + w * 0.46f, y + h * 0.18f, w * 0.08f, h * 0.6f, rgba(120, 110, 92));
        r.drawWorldCircle(x + w * 0.5f, y + h * 0.82f, w * 0.2f, rgba(104, 96, 82));
    } else if (s == "board") {
        objShadow(r, x, y, w, h);
        r.drawWorldRect(x + w * 0.06f, y + h * 0.08f, w * 0.88f, h * 0.8f, rgba(120, 92, 64));
        r.drawWorldRect(x + w * 0.12f, y + h * 0.16f, w * 0.76f, h * 0.64f, rgba(58, 82, 62));
        // Записки-улики.
        r.drawWorldRect(x + w * 0.2f, y + h * 0.26f, w * 0.2f, h * 0.2f, rgba(226, 218, 190));
        r.drawWorldRect(x + w * 0.52f, y + h * 0.34f, w * 0.22f, h * 0.24f, rgba(214, 206, 186));
        r.drawWorldRect(x + w * 0.32f, y + h * 0.58f, w * 0.18f, h * 0.16f, rgba(222, 212, 196));
    } else if (s == "plant") {
        r.drawWorldRect(x + w * 0.28f, y + h * 0.55f, w * 0.44f, h * 0.4f, rgba(158, 96, 72));
        r.drawWorldCircle(x + w * 0.5f, y + h * 0.35f, w * 0.34f, rgba(64, 112, 58));
        r.drawWorldCircle(x + w * 0.32f, y + h * 0.28f, w * 0.22f, rgba(82, 132, 68));
        r.drawWorldCircle(x + w * 0.68f, y + h * 0.32f, w * 0.2f, rgba(52, 96, 50));
    } else if (s == "flowers") {
        for (int i = 0; i < 5; i++) {
            f32 fx = x + w * (0.12f + 0.19f * i);
            r.drawWorldRect(fx, y + h * 0.5f, w * 0.06f, h * 0.42f, rgba(70, 110, 60));
            r.drawWorldCircle(fx + w * 0.03f, y + h * 0.42f, w * 0.09f,
                              i % 2 ? rgba(206, 96, 112) : rgba(224, 196, 96));
        }
    } else if (s == "bench") {
        objShadow(r, x, y, w, h);
        r.drawWorldRect(x + w * 0.02f, y + h * 0.24f, w * 0.96f, h * 0.22f, rgba(134, 102, 70)); // спинка
        r.drawWorldRect(x + w * 0.02f, y + h * 0.5f, w * 0.96f, h * 0.22f, rgba(148, 114, 80));  // сиденье
        r.drawWorldRect(x + w * 0.08f, y + h * 0.72f, w * 0.08f, h * 0.24f, rgba(72, 72, 78));
        r.drawWorldRect(x + w * 0.84f, y + h * 0.72f, w * 0.08f, h * 0.24f, rgba(72, 72, 78));
    } else if (s == "lamppost") {
        r.drawWorldCircle(x + w * 0.5f, y + h * 0.88f, w * 0.26f, rgba(20, 20, 24, 90));
        r.drawWorldRect(x + w * 0.42f, y + h * 0.18f, w * 0.16f, h * 0.72f, rgba(58, 62, 70));
        r.drawWorldRect(x + w * 0.28f, y + h * 0.04f, w * 0.44f, h * 0.2f, rgba(232, 216, 158));
        r.drawWorldRect(x + w * 0.32f, y + h * 0.08f, w * 0.36f, h * 0.12f, rgba(255, 246, 200));
    } else if (s == "car") {
        objShadow(r, x, y, w, h);
        r.drawWorldRect(x + w * 0.1f, y + h * 0.06f, w * 0.8f, h * 0.88f, rgba(88, 100, 132));
        r.drawWorldRect(x + w * 0.16f, y + h * 0.3f, w * 0.68f, h * 0.36f, rgba(150, 172, 196)); // стекло
        r.drawWorldRect(x + w * 0.14f, y + h * 0.1f, w * 0.72f, h * 0.14f, rgba(70, 82, 112));
        r.drawWorldRect(x + w * 0.14f, y + h * 0.74f, w * 0.72f, h * 0.14f, rgba(70, 82, 112));
    } else if (s == "mailbox") {
        r.drawWorldRect(x + w * 0.38f, y + h * 0.4f, w * 0.24f, h * 0.56f, rgba(88, 84, 92));
        r.drawWorldRect(x + w * 0.22f, y + h * 0.16f, w * 0.56f, h * 0.32f, rgba(158, 74, 62));
        r.drawWorldRect(x + w * 0.28f, y + h * 0.24f, w * 0.36f, h * 0.08f, rgba(220, 210, 190));
    } else if (s == "bin") {
        objShadow(r, x, y, w, h);
        r.drawWorldRect(x + w * 0.24f, y + h * 0.3f, w * 0.52f, h * 0.56f, rgba(66, 88, 68));
        r.drawWorldRect(x + w * 0.2f, y + h * 0.22f, w * 0.6f, h * 0.14f, rgba(84, 110, 86));
    } else if (s == "sign") {
        r.drawWorldRect(x + w * 0.42f, y + h * 0.4f, w * 0.16f, h * 0.56f, rgba(110, 96, 76));
        r.drawWorldRect(x + w * 0.1f, y + h * 0.12f, w * 0.8f, h * 0.36f, rgba(188, 176, 148));
        r.drawWorldRect(x + w * 0.18f, y + h * 0.22f, w * 0.64f, h * 0.06f, rgba(96, 88, 72));
    } else if (s == "memorial") {
        objShadow(r, x, y, w, h);
        r.drawWorldRect(x + w * 0.16f, y + h * 0.14f, w * 0.68f, h * 0.76f, rgba(148, 144, 140));
        r.drawWorldRect(x + w * 0.24f, y + h * 0.22f, w * 0.52f, h * 0.56f, rgba(178, 174, 168));
        r.drawWorldRect(x + w * 0.32f, y + h * 0.34f, w * 0.36f, h * 0.05f, rgba(96, 92, 88));
        r.drawWorldRect(x + w * 0.32f, y + h * 0.46f, w * 0.36f, h * 0.05f, rgba(96, 92, 88));
        r.drawWorldCircle(x + w * 0.5f, y + h * 0.12f, w * 0.2f, rgba(206, 96, 110, 220)); // венок
    } else if (s == "boxes") {
        objShadow(r, x, y, w, h);
        r.drawWorldRect(x + w * 0.08f, y + h * 0.42f, w * 0.5f, h * 0.5f, rgba(158, 128, 92));
        r.drawWorldRect(x + w * 0.48f, y + h * 0.16f, w * 0.44f, h * 0.42f, rgba(142, 112, 80));
        r.drawWorldRect(x + w * 0.2f, y + h * 0.54f, w * 0.26f, h * 0.06f, rgba(110, 86, 62));
    } else if (s == "rug") {
        r.drawWorldRectA(x, y, w, h, rgba(120, 78, 88, 235));
        r.drawWorldRectA(x + w * 0.08f, y + h * 0.12f, w * 0.84f, h * 0.76f, rgba(150, 104, 112, 220));
        r.drawWorldRectA(x + w * 0.16f, y + h * 0.24f, w * 0.68f, h * 0.52f, rgba(110, 70, 82, 220));
    } else if (s == "door") {
        r.drawWorldRect(x, y, w, h, rgba(120, 88, 58));
        r.drawWorldRect(x + w * 0.1f, y + h * 0.08f, w * 0.8f, h * 0.84f, rgba(148, 110, 72));
        r.drawWorldCircle(x + w * 0.78f, y + h * 0.52f, w * 0.08f, rgba(214, 188, 120));
    } else if (s == "window") {
        r.drawWorldRect(x, y, w, h, rgba(140, 128, 112));
        r.drawWorldRect(x + w * 0.12f, y + h * 0.12f, w * 0.76f, h * 0.76f, rgba(150, 182, 208));
        r.drawWorldRect(x + w * 0.16f, y + h * 0.16f, w * 0.3f, h * 0.3f, rgba(196, 220, 238));
        r.drawWorldRect(x + w * 0.48f, y + h * 0.12f, w * 0.05f, h * 0.76f, rgba(140, 128, 112));
        r.drawWorldRect(x + w * 0.12f, y + h * 0.48f, w * 0.76f, h * 0.05f, rgba(140, 128, 112));
    } else {
        r.drawWorldRect(x + w * 0.15f, y + h * 0.15f, w * 0.7f, h * 0.7f, rgba(120, 110, 100));
    }
}

void drawObj(Renderer& r, const Obj& o) {
    f32 x = (f32)(o.tx * TILE), y = (f32)(o.ty * TILE);
    f32 w = (f32)(o.tw * TILE), h = (f32)(o.th * TILE);
    if (const Texture* s = g_assets.sprite(o.sprite)) {
        r.drawWorldTextureA(*s, x, y, w, h, o.tint);
        return;
    }
    drawProcObj(r, o.sprite, x, y, w, h);
}

// Окно/дверь на фасаде здания.
void drawFacadeDetail(Renderer& r, const char* kind, f32 x, f32 y, f32 w, f32 h) {
    if (const Texture* s = g_assets.sprite(kind)) {
        r.drawWorldTexture(*s, x, y, w, h);
        return;
    }
    drawProcObj(r, kind, x, y, w, h);
}


// Название района по MAP_* (для миникарты).
std::string regionName(int r) {
    switch (r) {
    case MAP_HOSPITAL: return "Поликлиника";
    case MAP_SCHOOL: return "Колледж";
    case MAP_PARK: return "Парк";
    case MAP_LIBRARY: return "Библиотека";
    case MAP_POLICE: return "Участок";
    case MAP_EMILHOUSE: return "Дом друга";
    case MAP_KYLEHOUSE: return "Дом Кайла";
    case MAP_HOUSE: return "Дом Келлеров";
    case MAP_LINDEN: return "Lindenstraße";
    case MAP_DEPTHS: return "Глубины";
    case MAP_DISTRICT: return "Жилой район";
    default: return "Центр";
    }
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
    case Item::EmilMessage: return "Старое сообщение. Чужое. Знакомое.";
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

    // ---------- Мир (бесшовный) ----------
    const Map& m = g_world.map();
    Vec2 camCenter = p.pos;
    r.setCamera(camCenter, m.w, m.h);

    // Синхронизируем крыши и мягкую маску видимости.
    const Building* inside = m.buildingAt(p.pos.x, p.pos.y);
    {
        int nb = (int)m.buildings.size();
        if ((int)roofFade.size() != nb) roofFade.assign(nb, 1.0f);
        const f32 k = 0.22f;
        for (int i = 0; i < nb; i++) {
            f32 target = (inside == &m.buildings[i]) ? 0.0f : 1.0f;
            roofFade[i] += (target - roofFade[i]) * k;
            if (roofFade[i] < 0.004f) roofFade[i] = 0.0f;
        }
        // Маска видимости: в помещении светит только текущая комната,
        // граница мягко скользит за игроком. На улице маска распахивается.
        f32 tX, tY, tW, tH;
        if (inside) {
            const Building::Room* R = m.roomAt(p.pos.x, p.pos.y);
            if (R) {
                tX = (f32)(R->x * TILE); tY = (f32)(R->y * TILE);
                tW = (f32)(R->w * TILE); tH = (f32)(R->h * TILE);
            } else {
                tX = (f32)(inside->x * TILE); tY = (f32)(inside->y * TILE);
                tW = (f32)(inside->w * TILE); tH = (f32)(inside->h * TILE);
            }
        } else {
            tX = p.pos.x - 4000; tY = p.pos.y - 4000;
            tW = 8000; tH = 8000;
        }
        const f32 mk = 0.16f; // плавность скольжения маски
        if (maskW < 1) { maskX = tX; maskY = tY; maskW = tW; maskH = tH; }
        maskX += (tX - maskX) * mk;
        maskY += (tY - maskY) * mk;
        maskW += (tW - maskW) * mk;
        maskH += (tH - maskH) * mk;
    }

    // Видимые тайлы.
    Vec2 topLeft = r.screenToWorld({0, 0});
    int tx0 = (int)(topLeft.x / TILE) - 1, ty0 = (int)(topLeft.y / TILE) - 1;
    int tx1 = tx0 + VIEW_W / (TILE * ZOOM) + 3, ty1 = ty0 + VIEW_H / (TILE * ZOOM) + 3;
    for (int ty = ty0; ty <= ty1; ty++)
        for (int tx = tx0; tx <= tx1; tx++) {
            u8 t = m.at(tx, ty);
            drawTile(r, tx, ty, t, topLeft);
        }

    // Объекты нижнего слоя (ковры).
    for (auto& o : m.objects)
        if (o.layer == 0) drawObj(r, o);

    // Пятна крови (следы разделены с телом и одеждой).
    if (p.stainMap == p.mapId) {
        for (auto& s : p.floorStains) {
            r.drawWorldCircleA(s.x, s.y + 2, 7, rgba(110, 30, 34, 190));
            r.drawWorldCircleA(s.x + 5, s.y - 3, 3, rgba(120, 36, 40, 160));
        }
    }

    // Мебель и декор (спрайты объектов).
    for (auto& o : m.objects)
        if (o.layer == 1) drawObj(r, o);

    // NPC (весь мир живой: рисуем всех в поле зрения, крыши скрывают лишнее).
    for (auto& n : g_npcs.all()) {
        if (!n.alive) continue;
        Vec2 sp = r.worldToScreen(n.pos + Vec2{0, 8});
        if (sp.x < -60 || sp.x > VIEW_W + 60 || sp.y < -60 || sp.y > VIEW_H + 60) continue;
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

    // Верхний слой (кроны деревьев над головой).
    for (auto& o : m.objects)
        if (o.layer == 2) drawObj(r, o);

    // ---------- Фасады: входы и окна видны из-под крыши ----------
    {
        for (auto& b : m.buildings) {
            if (inside == &b) continue;
            f32 bx = (f32)(b.x * TILE), by = (f32)(b.y * TILE);
            f32 bw = (f32)(b.w * TILE), bh = (f32)(b.h * TILE);
            f32 fy = by + bh - 2 * TILE; // полоса фасада (2 нижних тайла)
            // Лицевая стена: чуть темнее, с тенью от свеса.
            r.drawWorldRect(bx, fy + TILE, bw, TILE, rgba(150, 118, 96));
            r.drawWorldRectA(bx, fy + TILE, bw, 4, rgba(72, 52, 42, 170));
            // Окна вдоль южной стены.
            for (int wx = b.x + 2; wx + 2 < b.x + b.w - 1; wx += 3) {
                bool isDoor = b.doorX >= 0 && wx >= b.doorX - 1 && wx <= b.doorX + 4;
                if (isDoor) continue;
                drawFacadeDetail(r, "window", (f32)(wx * TILE), fy + TILE + 3,
                                 2 * TILE, TILE - 6);
            }
            // Дверь (вход): косяки, ступень, коврик.
            if (b.doorX >= 0) {
                f32 dx = (f32)(b.doorX * TILE), dy = fy + TILE;
                drawFacadeDetail(r, "door", dx, dy, 2 * TILE, TILE);
                drawFacadeDetail(r, "door", dx + 2 * TILE, dy, 2 * TILE, TILE);
                r.drawWorldRect(dx - 4, dy + TILE - 2, 4 * TILE + 8, 6, rgba(96, 82, 66)); // порог
                r.drawWorldRect(dx + 6, dy + TILE + 4, 4 * TILE - 12, 10, rgba(88, 66, 58)); // коврик
            }
            // Табличка с названием над дверью.
            if (b.doorX >= 0 && b.name && *b.name) {
                Vec2 sp = r.worldToScreen({(f32)((b.doorX + 2) * TILE), fy + 2});
                r.textCentered(r.fontSmall(), (int)sp.x, (int)sp.y, b.name, rgba(232, 222, 196));
            }
        }
    }

    // ---------- Крыши (бесшовный переход: плавное исчезновение над игроком) ----------
    {
        auto drawRoof = [&r, &m](const Building& b, f32 alpha) {
            if (alpha <= 0.01f) return;
            u8 a = (u8)(alpha * 255.0f);
            f32 x = (f32)(b.x * TILE), y = (f32)(b.y * TILE);
            f32 w = (f32)(b.w * TILE), h = (f32)(b.h * TILE) - 2 * TILE; // фасад открыт
            Color tint;
            switch (b.roof) {
            case 1: tint = rgba(150, 158, 172, a); break;  // плоская
            case 2: tint = rgba(140, 158, 172, a); break;  // фальц
            case 3: tint = rgba(196, 158, 120, a); break;  // навес
            default: tint = rgba(190, 150, 138, a); break; // черепица
            }
            const Texture& rt = g_assets.tex("roof");
            if (rt.valid()) {
                // Тайлинг кровли (текстура повторяется, а не растягивается).
                int tx0 = (int)std::floor(x / TILE), tx1 = (int)std::ceil((x + w) / TILE);
                int ty0 = (int)std::floor(y / TILE), ty1 = (int)std::ceil((y + h) / TILE);
                for (int ty = ty0; ty < ty1; ty++) {
                    for (int tx = tx0; tx < tx1; tx++) {
                        f32 wx = std::max(x, (f32)tx * TILE), wy = std::max(y, (f32)ty * TILE);
                        f32 ww = std::min(x + w, (f32)(tx + 1) * TILE) - wx;
                        f32 wh = std::min(y + h, (f32)(ty + 1) * TILE) - wy;
                        Vec2 s0 = r.worldToScreen({wx, wy});
                        if (s0.x > (f32)VIEW_W || s0.y > (f32)VIEW_H) continue;
                        Vec2 s1 = r.worldToScreen({wx + ww, wy + wh});
                        if (s1.x < 0 || s1.y < 0) continue;
                        r.drawWorldTextureA(rt, wx, wy, ww, wh, tint);
                    }
                }
            } else r.drawWorldRect(x, y, w, h, tint);
            // Свес/тень к фасаду и конёк.
            r.drawWorldRectA(x, y, w, 7, rgba(255, 255, 255, (u8)(a * 0.32f)));
            r.drawWorldRectA(x, y + h - 9, w, 9, rgba(30, 18, 16, (u8)(a * 0.4f)));
            if (b.roof == 0) {
                r.drawWorldRectA(x, y + h * 0.44f, w, 9, rgba(255, 255, 255, (u8)(a * 0.22f)));
                r.drawWorldRectA(x, y + h * 0.44f + 9, w, 4, rgba(30, 18, 16, (u8)(a * 0.3f)));
            } else if (b.roof == 1) {
                r.drawWorldRectA(x + w * 0.2f, y + h * 0.3f, 36, 22, rgba(30, 30, 36, (u8)(a * 0.5f)));
                r.drawWorldRectA(x + w * 0.62f, y + h * 0.52f, 30, 18, rgba(30, 30, 36, (u8)(a * 0.5f)));
            } else if (b.roof == 2) {
                for (f32 sx = 0; sx < w; sx += 26)
                    r.drawWorldRectA(x + sx, y, 2, h, rgba(255, 255, 255, (u8)(a * 0.1f)));
            }
            // Труба и снежные шапки.
            r.drawWorldRect(x + w * 0.72f, y + h * 0.2f, 16, 14, rgba(112, 74, 60, a));
            r.drawWorldRectA(x + w * 0.72f, y + h * 0.2f, 16, 4, rgba(226, 230, 238, (u8)(a * 0.85f)));
            r.drawWorldRectA(x + w * 0.14f, y + h * 0.62f, 40, 10, rgba(226, 230, 238, (u8)(a * 0.6f)));
            r.drawWorldRectA(x + w * 0.5f, y + h * 0.78f, 26, 8, rgba(226, 230, 238, (u8)(a * 0.5f)));
        };
        // Чужие крыши — непрозрачные (мир за ними продолжает жить).
        for (size_t i = 0; i < m.buildings.size(); i++) {
            if (inside == &m.buildings[i]) continue;
            drawRoof(m.buildings[i], 1.0f);
        }
        // Своя крыша — плавно тает.
        if (inside) drawRoof(*inside, roofFade[(size_t)(inside - &m.buildings[0])]);
    }

    // ---------- Освещение ----------
    {
        int lw = VIEW_W / 26 + 1, lh = VIEW_H / 26 + 1;
        std::vector<f32> light((size_t)lw * lh, 0);
        f32 base = dayLight() * m.lightBase;
        if (inside) base = std::max(base, 0.82f); // интерьер освещён всегда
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

    // ---------- Маска видимости: светит только текущая комната, всё за ней
    // погружено во тьму. Граница мягкая и скользит за игроком. ----------
    {
        Vec2 a = r.worldToScreen({maskX, maskY});
        Vec2 b2 = r.worldToScreen({maskX + maskW, maskY + maskH});
        int x0 = (int)a.x, y0 = (int)a.y, x1 = (int)b2.x, y1 = (int)b2.y;
        int w = x1 - x0, h = y1 - y0;
        if (w < VIEW_W * 2 && h < VIEW_H * 2 && w > 8 && h > 8) {
            Color dark = rgba(6, 8, 12, 255);
            if (y0 > 0) r.fillRect(0, 0, VIEW_W, y0, dark);
            if (y1 < VIEW_H) r.fillRect(0, y1, VIEW_W, VIEW_H - y1, dark);
            if (x0 > 0) r.fillRect(0, y0, x0, h, dark);
            if (x1 < VIEW_W) r.fillRect(x1, y0, VIEW_W - x1, h, dark);
            // Мягкий край внутрь комнаты: четыре вложенные рамки.
            auto frame = [&r](int fx, int fy, int fw, int fh, int thick, u8 al) {
                if (fw <= 0 || fh <= 0) return;
                Color c = rgba(6, 8, 12, al);
                r.fillRectA(fx, fy, fw, thick, c);
                r.fillRectA(fx, fy + fh - thick, fw, thick, c);
                r.fillRectA(fx, fy + thick, thick, fh - 2 * thick, c);
                r.fillRectA(fx + fw - thick, fy + thick, thick, fh - 2 * thick, c);
            };
            frame(x0 - 2, y0 - 2, w + 4, h + 4, 26, 190);
            frame(x0 + 24, y0 + 24, w - 48, h - 48, 26, 148);
            frame(x0 + 50, y0 + 50, w - 100, h - 100, 26, 108);
            frame(x0 + 76, y0 + 76, w - 152, h - 152, 26, 72);
            frame(x0 + 102, y0 + 102, w - 204, h - 204, 26, 42);
            frame(x0 + 128, y0 + 128, w - 256, h - 256, 26, 20);
        }
    }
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
        const char* tabs[] = {"Часы", "Заметки", "Сообщения", "Фото", "Карта"};
        for (int i = 0; i < 5; i++) {
            Color c = i == phoneTab ? rgba(230, 228, 210) : rgba(110, 116, 132);
            r.text(r.fontSmall(), px + 20 + i * 88, py + 130, tabs[i], c);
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
                              "Сообщение (старый телефон): «Зайду в ларёк на пятнадцать минут. "
                              "Lindenstraße. Угол.»", rgba(200, 200, 210));
            } else {
                r.textWrapped(r.fontMain(), px + 30, yy, pw - 60,
                              "Сообщений нет. Старый телефон ещё не прочитан.",
                              rgba(150, 156, 172));
            }
        } else if (phoneTab == 3) {
            if (p.clues[CLUE_PHOTO]) {
                r.textWrapped(r.fontMain(), px + 30, yy, pw - 60,
                              "Фото: двое у стены. Один — ты. Второй — он. Снимок дрожит, как руки матери.",
                              rgba(190, 192, 204));
            } else {
                r.text(r.fontMain(), px + 30, yy, "Фото пока нет.", rgba(150, 156, 172));
            }
        } else {
            // Миникарта города (§14.5): крыши зданий, дороги, ты сам.
            {
                int mx = px + 30, my = yy - 10;
                int mw = pw - 60, mh = 330;
                r.fillRect(mx, my, mw, mh, rgba(30, 34, 30));
                f32 s = std::min((f32)mw / (200 * TILE), (f32)mh / (150 * TILE));
                auto toMapX = [&](f32 wx) { return mx + (int)(wx * s); };
                auto toMapY = [&](f32 wy) { return my + (int)(wy * s); };
                const Map& mm = g_world.map();
                // Районы: парк, Глубины, Lindenstraße.
                r.fillRect(toMapX(56 * TILE), toMapY(26 * TILE),
                           (int)(78 * TILE * s), (int)(32 * TILE * s), rgba(38, 56, 38));
                r.fillRect(toMapX(152 * TILE), toMapY(112 * TILE),
                           (int)(48 * TILE * s), (int)(38 * TILE * s), rgba(24, 24, 30));
                // Дороги и вода (лёгкая выборка тайлов).
                for (int ty = 0; ty < 150; ty += 2) {
                    for (int tx = 0; tx < 200; tx += 2) {
                        u8 t = mm.at(tx, ty);
                        Color c;
                        if (t == T_ROAD || t == T_CROSSWALK) c = rgba(58, 62, 70);
                        else if (t == T_SIDEWALK) c = rgba(72, 76, 74);
                        else if (t == T_POND) c = rgba(50, 82, 100);
                        else if (t == T_GRAVEL || t == T_DIRT) c = rgba(74, 70, 58);
                        else continue;
                        r.fillRect(toMapX((f32)tx * TILE), toMapY((f32)ty * TILE),
                                   std::max(1, (int)(2 * TILE * s)), std::max(1, (int)(2 * TILE * s)), c);
                    }
                }
                // Здания — крыши; текущее здание светлее.
                const Building* insideB = mm.buildingAt(p.pos.x, p.pos.y);
                for (auto& b : mm.buildings) {
                    bool ins = &b == insideB;
                    Color c = ins ? rgba(150, 130, 110) : rgba(96, 70, 62);
                    if (b.roof == 1) c = ins ? rgba(140, 144, 156) : rgba(84, 88, 98);
                    if (b.openDay > p.day) c = rgba(52, 50, 56); // ещё закрыто
                    r.fillRect(toMapX((f32)b.x * TILE), toMapY((f32)b.y * TILE),
                               std::max(2, (int)(b.w * TILE * s)), std::max(2, (int)(b.h * TILE * s)), c);
                }
                // Подписи крупных мест (мелкие не подписываем, чтобы не слипались).
                for (auto& b : mm.buildings) {
                    if (b.w < 18 && std::string(b.name) != "Ларёк") continue;
                    int lx = toMapX((f32)(b.x + b.w / 2) * TILE);
                    int ly = toMapY((f32)(b.y + b.h / 2) * TILE);
                    r.textCentered(r.fontSmall(), lx, ly, b.name,
                                   b.openDay > p.day ? rgba(110, 110, 120) : rgba(214, 210, 190));
                }
                // Мемориал и ты.
                r.fillRect(toMapX(160 * TILE), toMapY(100 * TILE), 4, 4, rgba(226, 210, 150));
                int pxm = toMapX(p.pos.x), pym = toMapY(p.pos.y);
                r.fillRect(pxm - 3, pym - 3, 7, 7, rgba(240, 240, 250));
                r.rect(pxm - 5, pym - 5, 11, 11, rgba(240, 240, 250));
                // Где ты есть (по ощущениям, не подсказка).
                r.textCentered(r.fontSmall(), mx + mw / 2, my + mh + 8,
                               regionName(g_world.regionAt(p.pos.x, p.pos.y)).c_str(), rgba(170, 176, 192));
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
