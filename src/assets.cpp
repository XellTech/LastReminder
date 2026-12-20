// Процедурные текстуры (синтез шума) + загрузка PNG-ассетов с диска.
#include "assets.h"
#include <fstream>
#include <functional>

AssetDB g_assets;

namespace {

// Хэш-шум для синтеза текстур.
inline u32 hash2(int x, int y, u32 seed) {
    u32 n = (u32)(x * 374761393 + y * 668265263) + seed * 2246822519u;
    n = (n ^ (n >> 13)) * 1274126177u;
    return (n >> 8) & 255;
}
inline f32 smoothNoise(f32 x, f32 y, u32 seed) {
    int ix = (int)std::floor(x), iy = (int)std::floor(y);
    f32 fx = x - ix, fy = y - iy;
    auto v = [&](int dx, int dy) { return hash2(ix + dx, iy + dy, seed) / 255.0f; };
    f32 a = v(0, 0), b = v(1, 0), c = v(0, 1), d = v(1, 1);
    f32 ux = fx * fx * (3 - 2 * fx), uy = fy * fy * (3 - 2 * fy);
    return lerpf(lerpf(a, b, ux), lerpf(c, d, ux), uy);
}
inline f32 fbm(f32 x, f32 y, u32 seed) {
    return smoothNoise(x, y, seed) * 0.55f +
           smoothNoise(x * 2.1f, y * 2.1f, seed + 1) * 0.3f +
           smoothNoise(x * 4.3f, y * 4.3f, seed + 2) * 0.15f;
}

Texture makeTex(int size, std::function<void(Texture&, int, int, u32)> gen, u32 seed = 7) {
    Texture t;
    t.w = size;
    t.h = size;
    t.px.assign((size_t)size * size, 0);
    for (int y = 0; y < size; y++)
        for (int x = 0; x < size; x++)
            gen(t, x, y, seed);
    return t;
}
inline void put(Texture& t, int x, int y, Color c) {
    t.px[(size_t)y * t.w + x] = pack(c);
}

} // namespace

void AssetDB::init() {
    textures.clear();
    sprites.clear();

    // ---- Процедурные текстуры (96x96, tileable по построению шума) ----
    const int S = 96;
    textures["grass"] = makeTex(S, [](Texture& t, int x, int y, u32) {
        f32 n = fbm(x * 0.11f, y * 0.11f, 11);
        f32 n2 = fbm(x * 0.31f, y * 0.31f, 23);
        int r = (int)(62 + n * 38 + n2 * 12);
        int g = (int)(88 + n * 42 + n2 * 14);
        int b = (int)(52 + n * 26 + n2 * 8);
        // Сухие проплешины.
        f32 dry = fbm(x * 0.05f, y * 0.05f, 77);
        if (dry > 0.62f) { r += 28; g += 10; b -= 8; }
        // Стебельки.
        if (hash2(x, y, 5) > 246) { r += 26; g += 34; b += 6; }
        put(t, x, y, rgba((u8)r, (u8)g, (u8)b));
    });
    textures["asphalt"] = makeTex(S, [](Texture& t, int x, int y, u32) {
        f32 n = fbm(x * 0.1f, y * 0.1f, 31);
        f32 g = fbm(x * 0.5f, y * 0.5f, 41);
        int v = (int)(58 + n * 11 + g * 7);
        // Трещины.
        f32 crack = fbm(x * 0.07f, y * 0.02f, 55) + fbm(x * 0.02f, y * 0.07f, 56);
        if (crack > 1.2f) v -= 12;
        put(t, x, y, rgba((u8)v, (u8)(v + 2), (u8)(v + 7)));
    });
    textures["sidewalk"] = makeTex(S, [](Texture& t, int x, int y, u32) {
        f32 n = fbm(x * 0.16f, y * 0.16f, 61);
        int v = (int)(122 + n * 22);
        // Швы плит.
        if (x % 48 < 1 || y % 48 < 1) v -= 26;
        if (x % 48 == 1 || y % 48 == 1) v += 10;
        // Пятна.
        if (fbm(x * 0.06f, y * 0.06f, 67) > 0.68f) v -= 12;
        put(t, x, y, rgba((u8)v, (u8)(v - 2), (u8)(v - 8)));
    });
    textures["woodfloor"] = makeTex(S, [](Texture& t, int x, int y, u32) {
        int plank = y / 16;
        f32 grain = fbm(x * 0.05f + plank * 3.7f, y * 0.5f, 71 + plank);
        int r = (int)(122 + grain * 42);
        int g = (int)(88 + grain * 30);
        int b = (int)(58 + grain * 22);
        if (y % 16 == 0) { r -= 30; g -= 24; b -= 16; }  // шов доски
        if (y % 16 == 15) { r += 10; g += 8; b += 5; }
        put(t, x, y, rgba((u8)r, (u8)g, (u8)b));
    });
    textures["tilefloor"] = makeTex(S, [](Texture& t, int x, int y, u32) {
        f32 n = fbm(x * 0.2f, y * 0.2f, 81);
        int v = (int)(158 + n * 16);
        if (x % 32 < 1 || y % 32 < 1) v -= 22;
        put(t, x, y, rgba((u8)v, (u8)v, (u8)(v + 4)));
    });
    textures["carpet"] = makeTex(S, [](Texture& t, int x, int y, u32) {
        f32 n = fbm(x * 0.22f, y * 0.22f, 91);
        int weave = ((x / 3 + y / 3) % 2) * 8;
        int r = (int)(96 + n * 22 + weave);
        int g = (int)(52 + n * 14 + weave / 2);
        int b = (int)(58 + n * 16 + weave / 2);
        put(t, x, y, rgba((u8)r, (u8)g, (u8)b));
    });
    textures["brick"] = makeTex(S, [](Texture& t, int x, int y, u32) {
        int row = y / 12;
        int off = (row % 2) * 24;
        int bx = (x + off) % 48, by = y % 12;
        f32 n = fbm(x * 0.2f, y * 0.2f, 101 + row);
        int r = (int)(118 + n * 26), g = (int)(66 + n * 18), b = (int)(56 + n * 14);
        if (bx < 2 || by < 2) { r = 168; g = 158; b = 146; } // раствор
        put(t, x, y, rgba((u8)r, (u8)g, (u8)b));
    });
    textures["plaster"] = makeTex(S, [](Texture& t, int x, int y, u32) {
        f32 n = fbm(x * 0.12f, y * 0.12f, 111);
        f32 scuff = fbm(x * 0.04f, y * 0.04f, 113);
        int v = (int)(172 + n * 16 - (scuff > 0.72f ? 14 : 0));
        put(t, x, y, rgba((u8)v, (u8)(v - 8), (u8)(v - 22)));
    });
    textures["roof"] = makeTex(S, [](Texture& t, int x, int y, u32) {
        int row = y / 12;
        int off = (row % 2) * 16;
        int bx = (x + off) % 32, by = y % 12;
        f32 n = fbm(x * 0.18f, y * 0.18f, 121 + row);
        int r = (int)(146 + n * 20), g = (int)(112 + n * 14), b = (int)(102 + n * 12);
        if (by < 2) { r = (int)(r * 0.84f); g = (int)(g * 0.84f); b = (int)(b * 0.84f); }
        if (bx < 1) { r = (int)(r * 0.78f); g = (int)(g * 0.78f); b = (int)(b * 0.78f); }
        put(t, x, y, rgba((u8)r, (u8)g, (u8)b));
    });
    textures["gravel"] = makeTex(S, [](Texture& t, int x, int y, u32) {
        f32 n = fbm(x * 0.3f, y * 0.3f, 131);
        f32 s = fbm(x * 0.9f, y * 0.9f, 133);
        int v = (int)(104 + n * 30 + s * 22);
        put(t, x, y, rgba((u8)v, (u8)(v - 6), (u8)(v - 16)));
    });
    textures["dirt"] = makeTex(S, [](Texture& t, int x, int y, u32) {
        f32 n = fbm(x * 0.14f, y * 0.14f, 141);
        int r = (int)(104 + n * 30), g = (int)(82 + n * 24), b = (int)(58 + n * 16);
        put(t, x, y, rgba((u8)r, (u8)g, (u8)b));
    });
    textures["concrete"] = makeTex(S, [](Texture& t, int x, int y, u32) {
        f32 n = fbm(x * 0.1f, y * 0.1f, 151);
        int v = (int)(118 + n * 20);
        if (fbm(x * 0.05f, y * 0.05f, 153) > 0.74f) v -= 10;
        put(t, x, y, rgba((u8)v, (u8)v, (u8)(v + 3)));
    });
    textures["water"] = makeTex(S, [](Texture& t, int x, int y, u32) {
        f32 w = fbm(x * 0.08f + y * 0.02f, y * 0.16f, 161);
        int r = (int)(48 + w * 22), g = (int)(84 + w * 30), b = (int)(108 + w * 34);
        put(t, x, y, rgba((u8)r, (u8)g, (u8)b));
    });

    loadOverrides();
}

void AssetDB::loadOverrides() {
    // PNG-текстуры/спрайты из репозитория заменяют процедурные.
    static const char* texNames[] = {
        "grass", "asphalt", "sidewalk", "woodfloor", "tilefloor", "carpet",
        "brick", "plaster", "roof", "gravel", "dirt", "concrete", "water",
    };
    for (const char* n : texNames) {
        std::string p = findAsset((std::string("assets/textures/") + n + ".png").c_str());
        if (p.empty()) continue;
        Texture t;
        if (loadTexturePNG(t, p.c_str(), 96, 96, false)) textures[n] = std::move(t);
    }
    static const char* spriteNames[] = {
        "bed", "wardrobe", "desk", "chair", "table", "sofa", "shelf", "counter",
        "fridge", "sink", "stove", "washer", "piano", "locker", "cabinet",
        "plant", "flowers", "tree", "pine", "bush", "bench", "lamppost", "car",
        "mailbox", "bin", "sign", "memorial", "boxes", "rug", "lamp", "tv",
        "nightstand", "board", "door", "window",
    };
    for (const char* n : spriteNames) {
        std::string p = findAsset((std::string("assets/sprites/") + n + ".png").c_str());
        if (p.empty()) continue;
        Texture t;
        if (loadTexturePNG(t, p.c_str(), 0, 0, true)) sprites[n] = std::move(t);
    }
}

const Texture& AssetDB::tex(const char* name) const {
    static Texture empty;
    auto it = textures.find(name);
    return it != textures.end() ? it->second : empty;
}

const Texture* AssetDB::sprite(const char* name) const {
    auto it = sprites.find(name);
    return it != sprites.end() ? &it->second : nullptr;
}
