// Рендер: программный фреймбуфер, примитивы, процедурные спрайты, текст.
#define STB_TRUETYPE_IMPLEMENTATION
#include "../third_party/stb/stb_truetype.h"
#define STB_IMAGE_IMPLEMENTATION
#include "../third_party/stb/stb_image.h"

#include "render.h"
#include <fstream>
#include <unistd.h>

// ============================ Texture ============================

bool loadTexturePNG(Texture& out, const char* path, int targetW, int targetH, bool chromaKey) {
    int w = 0, h = 0, comp = 0;
    stbi_uc* data = stbi_load(path, &w, &h, &comp, 4);
    if (!data || w <= 0 || h <= 0) {
        if (data) stbi_image_free(data);
        return false;
    }
    int tw = targetW > 0 ? targetW : w;
    int th = targetH > 0 ? targetH : h;
    out.px.assign((size_t)tw * th, 0);
    out.w = tw;
    out.h = th;
    // Box-фильтр при уменьшении.
    for (int y = 0; y < th; y++) {
        int y0 = y * h / th, y1 = std::max(y0 + 1, (y + 1) * h / th);
        for (int x = 0; x < tw; x++) {
            int x0 = x * w / tw, x1 = std::max(x0 + 1, (x + 1) * w / tw);
            u32 r = 0, g = 0, b = 0, a = 0, n = 0;
            for (int sy = y0; sy < y1; sy++) {
                for (int sx = x0; sx < x1; sx++) {
                    const stbi_uc* p = data + ((size_t)sy * w + sx) * 4;
                    r += p[0]; g += p[1]; b += p[2]; a += p[3];
                    n++;
                }
            }
            r /= n; g /= n; b /= n; a /= n;
            if (chromaKey) {
                // Пурпурный фон → прозрачный; полупурпурные края → частичная альфа.
                int ms = (int)std::min(r, b) - (int)g;
                if (ms > 110) a = 0;
                else if (ms > 40) a = a * (110 - ms) / 70;
            }
            out.px[(size_t)y * tw + x] = (a << 24) | (r << 16) | (g << 8) | b;
        }
    }
    stbi_image_free(data);
    return true;
}

// ============================ Font ============================

bool Font::loadFromMemory(const u8* data, int size, int pixelSize) {
    fontData.assign(data, data + size);
    stbInfo = new stbtt_fontinfo();
    if (!stbtt_InitFont((stbtt_fontinfo*)stbInfo, fontData.data(),
                        stbtt_GetFontOffsetForIndex(fontData.data(), 0))) {
        delete (stbtt_fontinfo*)stbInfo;
        stbInfo = nullptr;
        return false;
    }
    pixSize = pixelSize;
    stbtt_fontinfo* fi = (stbtt_fontinfo*)stbInfo;
    f32 scale = stbtt_ScaleForPixelHeight(fi, (f32)pixelSize);
    int a, d, g;
    stbtt_GetFontVMetrics(fi, &a, &d, &g);
    asc = (int)(a * scale);
    lineH = (int)((a - d + g * 0.25f) * scale);
    if (lineH < pixelSize) lineH = pixelSize + 2;

    // Атлас: коды 0x20..0x5FF (латиница + кириллица + знаки) + типографские символы.
    const int FIRST = 0x20, LAST = 0x5FF;
    const u32 EXTRAS[] = {0x2013, 0x2014, 0x2018, 0x2019, 0x201C, 0x201D, 0x2026, 0x2032, 0x2033, 0x20AC, 0x00B0};
    const int NEXTRA = (int)(sizeof(EXTRAS) / sizeof(EXTRAS[0]));
    glyphs.assign(LAST + 1, Glyph{0, 0, 0, 0, 0, 0, 0});
    extra.clear();
    for (int i = 0; i < NEXTRA; i++) extra.push_back({EXTRAS[i], Glyph{0, 0, 0, 0, 0, 0, 0}});
    // Сначала измеряем.
    int maxW = 0, maxH = 0;
    auto measureCp = [&](u32 cp, Glyph& gl) {
        int x0, y0, x1, y1, adv, lsb;
        stbtt_GetCodepointBitmapBox(fi, cp, scale, scale, &x0, &y0, &x1, &y1);
        stbtt_GetCodepointHMetrics(fi, cp, &adv, &lsb);
        gl.w = x1 - x0; gl.h = y1 - y0;
        gl.advance = (int)(adv * scale);
        gl.xoff = x0; gl.yoff = y0;
        maxW = std::max(maxW, gl.w);
        maxH = std::max(maxH, gl.h);
    };
    for (int cp = FIRST; cp <= LAST; cp++) measureCp(cp, glyphs[cp]);
    for (auto& e : extra) measureCp(e.first, e.second);
    int cellW = maxW + 1, cellH = maxH + 1;
    int cols = 32;
    int total = (LAST - FIRST + 1) + NEXTRA;
    int rows = (total + cols - 1) / cols;
    atlasW = cols * cellW;
    atlasH = rows * cellH;
    atlas.assign((size_t)atlasW * atlasH, 0);

    auto renderCp = [&](u32 cp, Glyph& gl, int idx) {
        int cx = (idx % cols) * cellW, cy = (idx / cols) * cellH;
        if (gl.w > 0 && gl.h > 0) {
            std::vector<u8> bmp((size_t)gl.w * gl.h);
            stbtt_MakeCodepointBitmap(fi, bmp.data(), gl.w, gl.h, gl.w, scale, scale, cp);
            for (int y = 0; y < gl.h; y++)
                for (int x = 0; x < gl.w; x++)
                    atlas[(size_t)(cy + y) * atlasW + cx + x] = bmp[(size_t)y * gl.w + x];
        }
        gl.x = cx; gl.y = cy;
    };
    for (int cp = FIRST; cp <= LAST; cp++) renderCp(cp, glyphs[cp], cp - FIRST);
    for (int i = 0; i < NEXTRA; i++) renderCp(extra[i].first, extra[i].second, (LAST - FIRST + 1) + i);
    return true;
}

bool Font::load(const char* path, int pixelSize) {
    std::ifstream f(path, std::ios::binary);
    if (!f) return false;
    std::vector<u8> data((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    if (data.empty()) return false;
    return loadFromMemory(data.data(), (int)data.size(), pixelSize);
}

const Glyph* Font::get(u32 cp) const {
    if (cp < glyphs.size()) {
        const Glyph& g = glyphs[cp];
        if (g.w || g.advance) return &g;
    }
    for (auto& e : extra)
        if (e.first == cp && (e.second.w || e.second.advance)) return &e.second;
    return &glyphs['?'];
}

int Font::measure(const char* text, int* outLines) const {
    int x = 0, maxW = 0, lines = 1;
    u32 cp;
    while (int k = utf8Next(text, cp)) {
        if (cp == '\n') { maxW = std::max(maxW, x); x = 0; lines++; text += k; continue; }
        x += get(cp)->advance;
        text += k;
    }
    maxW = std::max(maxW, x);
    if (outLines) *outLines = lines;
    return maxW;
}

void Font::wrap(const char* text, int maxWidth, std::vector<std::string>& out) const {
    out.clear();
    std::string line, word;
    auto flushWord = [&]() {
        if (word.empty()) return;
        std::string cand = line.empty() ? word : line + " " + word;
        if (measure(cand.c_str()) > maxWidth && !line.empty()) {
            out.push_back(line);
            line = word;
        } else {
            line = cand;
        }
        word.clear();
    };
    u32 cp;
    const char* p = text;
    while (int k = utf8Next(p, cp)) {
        if (cp == '\n') { flushWord(); out.push_back(line); line.clear(); }
        else if (cp == ' ' || cp == '\t') flushWord();
        else {
            char buf[8];
            int n = utf8Encode(buf, cp);
            word.append(buf, n);
        }
        p += k;
    }
    flushWord();
    if (!line.empty() || out.empty()) out.push_back(line);
}

// ============================ Renderer ============================

bool Renderer::init() {
    frame.px.assign((size_t)frame.w * frame.h, 0);
    std::string fontPath = findAsset("assets/fonts/JetBrainsMono-Regular.ttf");
    bool ok = false;
    if (!fontPath.empty()) {
        ok = fSmall.load(fontPath.c_str(), 17) &&
             fMain.load(fontPath.c_str(), 24) &&
             fBig.load(fontPath.c_str(), 42);
    }
    return ok;
}

void Renderer::shutdown() {}

void Renderer::clear(Color c) {
    u32 p = pack(c);
    std::fill(frame.px.begin(), frame.px.end(), p);
}

void Renderer::present() {
    // Кадр уже в frame; платформа сама читает fb().
}

void Renderer::pixel(int x, int y, Color c) {
    if (x < 0 || y < 0 || x >= frame.w || y >= frame.h) return;
    frame.at(x, y) = pack(c);
}

void Renderer::fillRect(int x, int y, int w, int h, Color c) {
    int x0 = std::max(0, x), y0 = std::max(0, y);
    int x1 = std::min(frame.w, x + w), y1 = std::min(frame.h, y + h);
    u32 p = pack(c);
    for (int yy = y0; yy < y1; yy++) {
        u32* row = &frame.at(x0, yy);
        for (int xx = x0; xx < x1; xx++) row[xx - x0] = p;
    }
}

void Renderer::fillRectA(int x, int y, int w, int h, Color c) {
    if (c.a == 255) { fillRect(x, y, w, h, c); return; }
    int x0 = std::max(0, x), y0 = std::max(0, y);
    int x1 = std::min(frame.w, x + w), y1 = std::min(frame.h, y + h);
    f32 a = c.a / 255.0f, ia = 1.0f - a;
    for (int yy = y0; yy < y1; yy++) {
        for (int xx = x0; xx < x1; xx++) {
            u32 d = frame.at(xx, yy);
            Color dc = unpack(d);
            Color r{(u8)(c.r * a + dc.r * ia), (u8)(c.g * a + dc.g * ia),
                    (u8)(c.b * a + dc.b * ia), 255};
            frame.at(xx, yy) = pack(r);
        }
    }
}

void Renderer::rect(int x, int y, int w, int h, Color c) {
    fillRect(x, y, w, 1, c);
    fillRect(x, y + h - 1, w, 1, c);
    fillRect(x, y, 1, h, c);
    fillRect(x + w - 1, y, 1, h, c);
}

void Renderer::line(int x0, int y0, int x1, int y1, Color c) {
    int dx = std::abs(x1 - x0), dy = -std::abs(y1 - y0);
    int sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1;
    int err = dx + dy;
    while (true) {
        pixel(x0, y0, c);
        if (x0 == x1 && y0 == y1) break;
        int e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}

void Renderer::fillCircle(int cx, int cy, int r, Color c) {
    for (int y = -r; y <= r; y++) {
        int w = (int)std::sqrt((f32)(r * r - y * y));
        fillRect(cx - w, cy + y, 2 * w + 1, 1, c);
    }
}

void Renderer::fillCircleA(int cx, int cy, int r, Color c) {
    for (int y = -r; y <= r; y++) {
        int w = (int)std::sqrt((f32)(r * r - y * y));
        fillRectA(cx - w, cy + y, 2 * w + 1, 1, c);
    }
}

void Renderer::drawGlyphRun(Font& f, int x, int y, const char* s, Color c) {
    u32 cp;
    while (int k = utf8Next(s, cp)) {
        if (cp == '\n') break;
        const Glyph* g = f.get(cp);
        // Блендинг по альфе глифа.
        for (int gy = 0; gy < g->h; gy++) {
            for (int gx = 0; gx < g->w; gx++) {
                u8 av = f.atlas[(size_t)(g->y + gy) * f.atlasW + (g->x + gx)];
                if (!av) continue;
                int px = x + g->xoff + gx, py = y + g->yoff + gy;
                if (px < 0 || py < 0 || px >= frame.w || py >= frame.h) continue;
                f32 a = av / 255.0f;
                u32 d = frame.at(px, py);
                Color dc = unpack(d);
                Color r{(u8)(c.r * a + dc.r * (1 - a)), (u8)(c.g * a + dc.g * (1 - a)),
                        (u8)(c.b * a + dc.b * (1 - a)), 255};
                frame.at(px, py) = pack(r);
            }
        }
        x += g->advance;
        s += k;
    }
}

void Renderer::text(Font& f, int x, int y, const char* s, Color c) {
    // y — базовая линия.
    drawGlyphRun(f, x, y + f.ascent(), s, c);
}

void Renderer::textCentered(Font& f, int cx, int y, const char* s, Color c) {
    text(f, cx - f.measure(s) / 2, y, s, c);
}

void Renderer::textWrapped(Font& f, int x, int y, int maxW, const char* s, Color c) {
    std::vector<std::string> lines;
    f.wrap(s, maxW, lines);
    int yy = y;
    for (auto& l : lines) {
        text(f, x, yy, l.c_str(), c);
        yy += f.lineHeight();
    }
}

// --- камера ---

void Renderer::setCamera(Vec2 worldCenter, int mapW, int mapH) {
    f32 zw = frame.w / zoom, zh = frame.h / zoom;
    Vec2 o{worldCenter.x - zw * 0.5f, worldCenter.y - zh * 0.5f};
    if (mapW * (f32)TILE > zw) o.x = clampf(o.x, 0, mapW * (f32)TILE - zw);
    else o.x = (mapW * (f32)TILE - zw) * 0.5f;
    if (mapH * (f32)TILE > zh) o.y = clampf(o.y, 0, mapH * (f32)TILE - zh);
    else o.y = (mapH * (f32)TILE - zh) * 0.5f;
    camOrigin = o;
}

Vec2 Renderer::worldToScreen(Vec2 w) const {
    return {(w.x - camOrigin.x) * zoom, (w.y - camOrigin.y) * zoom};
}

Vec2 Renderer::screenToWorld(Vec2 s) const {
    return {s.x / zoom + camOrigin.x, s.y / zoom + camOrigin.y};
}

void Renderer::drawWorldPixel(int wx, int wy, Color c) {
    pixel(wx, wy, c);
}

void Renderer::drawWorldRect(f32 wx, f32 wy, f32 ww, f32 wh, Color c) {
    Vec2 a = worldToScreen({wx, wy});
    int x = (int)a.x, y = (int)a.y;
    int w = (int)(ww * zoom + 0.5f), h = (int)(wh * zoom + 0.5f);
    if (w < 1) w = 1;
    if (h < 1) h = 1;
    fillRect(x, y, w, h, c);
}

void Renderer::drawWorldRectA(f32 wx, f32 wy, f32 ww, f32 wh, Color c) {
    Vec2 a = worldToScreen({wx, wy});
    int x = (int)a.x, y = (int)a.y;
    int w = (int)(ww * zoom + 0.5f), h = (int)(wh * zoom + 0.5f);
    if (w < 1) w = 1;
    if (h < 1) h = 1;
    fillRectA(x, y, w, h, c);
}

void Renderer::drawWorldCircle(f32 wx, f32 wy, f32 r, Color c) {
    Vec2 a = worldToScreen({wx, wy});
    fillCircle((int)a.x, (int)a.y, (int)(r * zoom), c);
}

void Renderer::drawWorldCircleA(f32 wx, f32 wy, f32 r, Color c) {
    Vec2 a = worldToScreen({wx, wy});
    fillCircleA((int)a.x, (int)a.y, (int)(r * zoom), c);
}

void Renderer::drawWorldTexture(const Texture& t, f32 wx, f32 wy, f32 ww, f32 wh) {
    drawWorldTextureA(t, wx, wy, ww, wh, rgba(255, 255, 255, 255));
}

void Renderer::drawWorldTextureA(const Texture& t, f32 wx, f32 wy, f32 ww, f32 wh, Color mod) {
    if (!t.valid()) return;
    Vec2 a = worldToScreen({wx, wy});
    int x0 = (int)a.x, y0 = (int)a.y;
    int w = (int)(ww * zoom + 0.5f), h = (int)(wh * zoom + 0.5f);
    if (w < 1) w = 1;
    if (h < 1) h = 1;
    int sx0 = std::max(0, -x0), sy0 = std::max(0, -y0);
    int sx1 = std::min(w, frame.w - x0), sy1 = std::min(h, frame.h - y0);
    if (sx0 >= sx1 || sy0 >= sy1) return;
    const u32 modA = mod.a;
    for (int yy = sy0; yy < sy1; yy++) {
        int ty = (int)((i64)yy * t.h / h);
        if (ty >= t.h) ty = t.h - 1;
        u32* row = &frame.px[(size_t)(y0 + yy) * frame.w + (x0 + sx0)];
        const u32* trow = &t.px[(size_t)ty * t.w];
        for (int xx = sx0; xx < sx1; xx++, row++) {
            int tx = (int)((i64)xx * t.w / w);
            if (tx >= t.w) tx = t.w - 1;
            u32 sp = trow[tx];
            u32 sa = (sp >> 24) & 255;
            if (!sa) continue;
            if (modA != 255) sa = sa * modA / 255;
            if (!sa) continue;
            if (sa == 255 && mod.r == 255 && mod.g == 255 && mod.b == 255) {
                *row = sp;
                continue;
            }
            u32 dp = *row;
            u32 sr = (((sp >> 16) & 255) * mod.r / 255) * sa / 255;
            u32 sg = (((sp >> 8) & 255) * mod.g / 255) * sa / 255;
            u32 sb = ((sp & 255) * mod.b / 255) * sa / 255;
            u32 inv = 255 - sa;
            u32 dr = ((dp >> 16) & 255) * inv / 255;
            u32 dg = ((dp >> 8) & 255) * inv / 255;
            u32 db = (dp & 255) * inv / 255;
            *row = (255u << 24) | ((sr + dr) << 16) | ((sg + dg) << 8) | (sb + db);
        }
    }
}

// --- персонаж ---
// Рисуем пиксельными блоками: каждая «единица» спрайта = ZOOM пикселей.
void Renderer::drawHumanoid(Vec2 pos, Color skin, Color hair, Color shirt, Color pants,
                            int dir, f32 animPhase, f32 scale, bool hide) {
    // pos — точка «ног» (низ спрайта, центр).
    f32 px = pos.x, py = pos.y;
    auto dp = [&](f32 x, f32 y, f32 w, f32 h, Color c) {
        drawWorldRect(px + x * scale, py + y * scale, w * scale, h * scale, c);
    };
    if (hide) {
        // Полупрозрачное укрытие.
        Color ghost = mixc(shirt, rgba(20, 24, 30), 0.45f);
        ghost.a = 150;
        drawWorldRectA(px - 5 * scale, py - 21 * scale, 10 * scale, 21 * scale, ghost);
        return;
    }
    f32 sw = std::sin(animPhase * 3.14159f * 2.f);
    // Ноги
    Color pc = mixc(pants, rgba(0, 0, 0), 0.15f);
    if (dir == 1 || dir == 2) {
        dp(-3.2f, -8, 2.6f, 8, pc);
        dp(0.6f + sw * 1.2f, -8, 2.6f, 8 - std::abs(sw) * 1.0f, pc);
    } else {
        dp(-3.4f + sw * 1.1f, -8, 2.8f, 8, pc);
        dp(0.6f - sw * 1.1f, -8, 2.8f, 8, pc);
    }
    // Туловище
    dp(-4.2f, -17, 8.4f, 9.4f, shirt);
    // Руки
    Color sleeve = mixc(shirt, rgba(0, 0, 0), 0.12f);
    f32 armSway = sw * 1.4f;
    dp(-6.0f, -16.5f + armSway * 0.2f, 2.0f, 8.0f, sleeve);
    dp(4.0f, -16.5f - armSway * 0.2f, 2.0f, 8.0f, sleeve);
    dp(-6.0f, -9.0f + armSway * 0.2f, 2.0f, 2.2f, skin);   // кисти
    dp(4.0f, -9.0f - armSway * 0.2f, 2.0f, 2.2f, skin);
    // Голова
    dp(-3.4f, -25, 6.8f, 8.0f, skin);
    // Волосы
    if (dir == 3) {
        dp(-3.6f, -25.6f, 7.2f, 7.2f, hair); // затылок
    } else {
        dp(-3.6f, -25.6f, 7.2f, 3.0f, hair);
        if (dir == 1) dp(-3.6f, -25.6f, 1.6f, 6.2f, hair);
        if (dir == 2) dp(2.0f, -25.6f, 1.6f, 6.2f, hair);
    }
    // Глаза (только при взгляде вниз/бок)
    if (dir != 3) {
        Color eye = rgba(28, 26, 30);
        if (dir == 0) {
            dp(-1.9f, -21.8f, 1.1f, 1.3f, eye);
            dp(0.9f, -21.8f, 1.1f, 1.3f, eye);
        } else if (dir == 1) {
            dp(-2.6f, -21.8f, 1.1f, 1.3f, eye);
        } else {
            dp(1.6f, -21.8f, 1.1f, 1.3f, eye);
        }
    }
}

// --- оверлеи ---

void Renderer::applyLighting(const std::vector<f32>& lightMap, int lw, int lh, Color ambient) {
    // Билинейная выборка карты света на пиксель, затемнение до ambient.
    if (lw <= 0 || lh <= 0) return;
    for (int y = 0; y < frame.h; y++) {
        f32 gy = (f32)(y + 0.5f) / frame.h * (lh - 1);
        int y0 = (int)gy;
        f32 fy = gy - y0;
        int y1 = std::min(y0 + 1, lh - 1);
        for (int x = 0; x < frame.w; x++) {
            f32 gx = (f32)(x + 0.5f) / frame.w * (lw - 1);
            int x0 = (int)gx;
            f32 fx = gx - x0;
            int x1 = std::min(x0 + 1, lw - 1);
            f32 l = lerpf(lerpf(lightMap[(size_t)y0 * lw + x0], lightMap[(size_t)y0 * lw + x1], fx),
                          lerpf(lightMap[(size_t)y1 * lw + x0], lightMap[(size_t)y1 * lw + x1], fx), fy);
            l = clampf(l, 0, 1);
            // Итоговый цвет пикселя: mix(ambient, pixel, l)
            u32 d = frame.at(x, y);
            Color dc = unpack(d);
            Color r{(u8)(dc.r * l + ambient.r * (1 - l)), (u8)(dc.g * l + ambient.g * (1 - l)),
                    (u8)(dc.b * l + ambient.b * (1 - l)), 255};
            frame.at(x, y) = pack(r);
        }
    }
}

void Renderer::applyVignette(f32 strength, Color tint) {
    if (strength <= 0.01f) return;
    f32 cx = frame.w * 0.5f, cy = frame.h * 0.5f;
    f32 maxR = std::sqrt(cx * cx + cy * cy);
    for (int y = 0; y < frame.h; y++) {
        f32 dy = y - cy;
        for (int x = 0; x < frame.w; x++) {
            f32 dx = x - cx;
            f32 r = std::sqrt(dx * dx + dy * dy) / maxR;
            f32 a = clampf((r - 0.55f) / 0.45f, 0, 1);
            a = a * a * strength;
            if (a < 0.01f) continue;
            u32 d = frame.at(x, y);
            Color dc = unpack(d);
            Color rr{(u8)(dc.r * (1 - a) + tint.r * a), (u8)(dc.g * (1 - a) + tint.g * a),
                     (u8)(dc.b * (1 - a) + tint.b * a), 255};
            frame.at(x, y) = pack(rr);
        }
    }
}

void Renderer::applyRain(f32 intensity, f32 t) {
    if (intensity <= 0.01f) return;
    int count = (int)(intensity * 240);
    Rng rng((u64)(t * 60.0f) * 2654435761ull + 12345);
    for (int i = 0; i < count; i++) {
        int x = rng.range(0, frame.w);
        int y = rng.range(0, frame.h);
        int len = rng.range(10, 22);
        line(x, y, x - 3, y + len, rgba(160, 180, 210, 60));
    }
}

void Renderer::applyTremor(f32 amount) {
    if (amount < 0.5f) return;
    static Rng rng(777);
    int dx = (int)(rng.gauss() * amount), dy = (int)(rng.gauss() * amount);
    if (!dx && !dy) return;
    std::vector<u32> copy = frame.px;
    std::fill(frame.px.begin(), frame.px.end(), 0);
    for (int y = 0; y < frame.h; y++) {
        int sy = y - dy;
        if (sy < 0 || sy >= frame.h) continue;
        for (int x = 0; x < frame.w; x++) {
            int sx = x - dx;
            if (sx < 0 || sx >= frame.w) continue;
            frame.at(x, y) = copy[(size_t)sy * frame.w + sx];
        }
    }
}

void Renderer::applyFade(f32 alpha, Color c) {
    fillRectA(0, 0, frame.w, frame.h, rgba(c.r, c.g, c.b, (u8)(clampf(alpha, 0, 1) * 255)));
}

bool Renderer::savePPM(const char* path) const {
    FILE* f = fopen(path, "wb");
    if (!f) return false;
    fprintf(f, "P6\n%d %d\n255\n", frame.w, frame.h);
    for (int y = 0; y < frame.h; y++) {
        for (int x = 0; x < frame.w; x++) {
            u32 p = frame.at(x, y);
            unsigned char rgb[3] = {(unsigned char)((p >> 16) & 255),
                                    (unsigned char)((p >> 8) & 255),
                                    (unsigned char)(p & 255)};
            fwrite(rgb, 1, 3, f);
        }
    }
    fclose(f);
    return true;
}

// ============================ Ассеты ============================

std::string findAsset(const char* rel) {
    std::vector<std::string> prefixes;
    const char* env = getenv("LASTREMINDER_HOME");
    if (env) prefixes.push_back(std::string(env) + "/");
    prefixes.push_back("./");
    // Каталог исполняемого файла.
    {
        char buf[4096];
        ssize_t n = readlink("/proc/self/exe", buf, sizeof(buf) - 1);
        if (n > 0) {
            buf[n] = 0;
            std::string p(buf);
            auto slash = p.find_last_of('/');
            if (slash != std::string::npos) {
                std::string dir = p.substr(0, slash);
                prefixes.push_back(dir + "/");
                prefixes.push_back(dir + "/../");
            }
        }
    }
    prefixes.push_back("/usr/share/lastreminder/");
    prefixes.push_back("/usr/local/share/lastreminder/");
    for (auto& pre : prefixes) {
        std::string full = pre + rel;
        FILE* f = fopen(full.c_str(), "rb");
        if (f) { fclose(f); return full; }
    }
    return "";
}
