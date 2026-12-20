// Рендер: программный фреймбуфер, примитивы, спрайты, шрифт (stb_truetype).
#pragma once
#include "common.h"

// Логическое разрешение кадра (масштабируется в окно).
constexpr int VIEW_W = 1280;
constexpr int VIEW_H = 720;
// Зум камеры (пикселей экрана на мировую единицу).
constexpr int ZOOM = 3;

struct Glyph {
    int x, y, w, h;      // прямоугольник в атласе
    int advance;         // шаг курсора, в пикселях шрифта
    int xoff, yoff;      // смещение от базовой линии
};

class Font {
public:
    bool load(const char* path, int pixelSize);
    bool loadFromMemory(const u8* data, int size, int pixelSize);
    const Glyph* get(u32 cp) const;
    int lineHeight() const { return lineH; }
    int ascent() const { return asc; }
    int measure(const char* text, int* outLines = nullptr) const;
    // Перенос по словам; возвращает строки (указатели на копии в out).
    void wrap(const char* text, int maxWidth, std::vector<std::string>& out) const;
private:
    std::vector<u8> atlas;
    int atlasW = 0, atlasH = 0;
    int lineH = 0, asc = 0, pixSize = 0;
    std::vector<Glyph> glyphs;      // по коду < 0x600
    std::vector<std::pair<u32, Glyph>> extra; // типографские символы (—, …, «»)
    std::vector<u8> fontData;       // копия ttf (stb хранит указатели)
    void* stbInfo = nullptr;        // stbtt_fontinfo (heap)
    friend class Renderer;
};

struct Framebuffer {
    std::vector<u32> px;
    int w = VIEW_W, h = VIEW_H;
    u32& at(int x, int y) { return px[(size_t)y * w + x]; }
    u32 at(int x, int y) const { return px[(size_t)y * w + x]; }
};

// --- текстуры/спрайты (PNG через stb_image) ---
struct Texture {
    std::vector<u32> px; // pack(Color): a<<24|r<<16|g<<8|b
    int w = 0, h = 0;
    bool valid() const { return w > 0 && h > 0; }
};

// Загрузка PNG: масштабирование box-фильтром (targetW/H, 0 = оригинал),
// chromaKey — прозрачный фон по ярко-пурпурному (255,0,255).
bool loadTexturePNG(Texture& out, const char* path, int targetW = 0, int targetH = 0,
                    bool chromaKey = false);

class Renderer {
public:
    bool init();
    void shutdown();

    Framebuffer& fb() { return frame; }
    void clear(Color c);
    void present(); // копия кадра для платформы

    // --- примитивы (экранная система координат) ---
    void fillRect(int x, int y, int w, int h, Color c);
    void fillRectA(int x, int y, int w, int h, Color c); // с альфа-смешением
    void rect(int x, int y, int w, int h, Color c);
    void line(int x0, int y0, int x1, int y1, Color c);
    void fillCircle(int cx, int cy, int r, Color c);
    void fillCircleA(int cx, int cy, int r, Color c);
    void pixel(int x, int y, Color c);

    // --- текст ---
    Font& fontSmall() { return fSmall; }
    Font& fontMain() { return fMain; }
    Font& fontBig() { return fBig; }
    void text(Font& f, int x, int y, const char* s, Color c);
    void textCentered(Font& f, int cx, int y, const char* s, Color c);
    void textWrapped(Font& f, int x, int y, int maxW, const char* s, Color c);
    int textWidth(Font& f, const char* s) { return f.measure(s); }

    // --- камера мира ---
    void setCamera(Vec2 worldCenter, int mapW, int mapH);
    Vec2 worldToScreen(Vec2 w) const;
    Vec2 screenToWorld(Vec2 s) const;
    // Отрисовка тайла/спрайта с учётом камеры и зума (pixel-art масштаб).
    void drawWorldPixel(int wx, int wy, Color c);        // мировой пиксель (зум ZOOM)
    void drawWorldRect(f32 wx, f32 wy, f32 ww, f32 wh, Color c);
    void drawWorldRectA(f32 wx, f32 wy, f32 ww, f32 wh, Color c);
    void drawWorldCircle(f32 wx, f32 wy, f32 r, Color c);
    void drawWorldCircleA(f32 wx, f32 wy, f32 r, Color c);
    // Спрайт/текстура в мировых координатах (nearest, с альфой).
    // mod — множитель цвета/альфы (для фейдов крыш и оттенков).
    void drawWorldTexture(const Texture& t, f32 wx, f32 wy, f32 ww, f32 wh);
    void drawWorldTextureA(const Texture& t, f32 wx, f32 wy, f32 ww, f32 wh, Color mod);

    // --- персонаж (процедурный пиксель-арт) ---
    // pos — центр ног в мировых единицах, высота ~ 22 единицы.
    void drawHumanoid(Vec2 pos, Color skin, Color hair, Color shirt, Color pants,
                      int dir /*0 вниз,1 влево,2 вправо,3 вверх*/, f32 animPhase,
                      f32 scale = 1.0f, bool hide = false);

    // --- оверлеи ---
    // Слой темноты/освещения: lightMap — яркость 0..1 по клеткам экрана (lw*lh).
    void applyLighting(const std::vector<f32>& lightMap, int lw, int lh, Color ambient);
    void applyVignette(f32 strength, Color tint);
    void applyRain(f32 intensity, f32 t);
    void applyTremor(f32 amount); // микро-тряска кадра (низкий рассудок)
    void applyFade(f32 alpha, Color c);

    // Скриншот PPM (для отладки/самотеста).
    bool savePPM(const char* path) const;

private:
    Framebuffer frame;
    Font fSmall, fMain, fBig;
    Vec2 camOrigin; // мировые координаты левого верхнего угла экрана
    f32 zoom = (f32)ZOOM;
    void drawGlyphRun(Font& f, int x, int y, const char* s, Color c);
};

// Поиск файла ассетов: проверяет несколько стандартных путей.
std::string findAsset(const char* rel);
