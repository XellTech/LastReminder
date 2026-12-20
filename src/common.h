// LAST REMINDER / «ЭХО» — общие типы, математика, UTF-8, RNG.
// Часть игры (не инструмент сборки). Лицензия проекта — GPLv3.
#pragma once
#include <cstdint>
#include <cstring>
#include <cstdlib>
#include <cstdio>
#include <cmath>
#include <cstdarg>
#include <string>
#include <vector>
#include <array>
#include <algorithm>

using u8 = uint8_t;
using u16 = uint16_t;
using u32 = uint32_t;
using u64 = uint64_t;
using i8 = int8_t;
using i16 = int16_t;
using i32 = int32_t;
using i64 = int64_t;
using f32 = float;

// Размер тайла в мировых единицах (пикселях арта).
constexpr int TILE = 16;

struct Vec2 {
    f32 x = 0, y = 0;
    Vec2() = default;
    Vec2(f32 x_, f32 y_) : x(x_), y(y_) {}
    Vec2 operator+(Vec2 o) const { return {x + o.x, y + o.y}; }
    Vec2 operator-(Vec2 o) const { return {x - o.x, y - o.y}; }
    Vec2 operator*(f32 s) const { return {x * s, y * s}; }
    Vec2& operator+=(Vec2 o) { x += o.x; y += o.y; return *this; }
    f32 len() const { return std::sqrt(x * x + y * y); }
    f32 len2() const { return x * x + y * y; }
    Vec2 norm() const { f32 l = len(); return l > 1e-6f ? Vec2{x / l, y / l} : Vec2{0, 0}; }
};

inline f32 vdist(Vec2 a, Vec2 b) { return (a - b).len(); }
inline f32 vdist2(Vec2 a, Vec2 b) { return (a - b).len2(); }
inline f32 clampf(f32 v, f32 a, f32 b) { return v < a ? a : (v > b ? b : v); }
inline f32 lerpf(f32 a, f32 b, f32 t) { return a + (b - a) * t; }
inline int clampi(int v, int a, int b) { return v < a ? a : (v > b ? b : v); }
inline int roundi(f32 v) { return (int)std::lround(v); }

// Детерминированный RNG (xorshift64*) — для расписаний, погоды, QTE.
struct Rng {
    u64 s;
    explicit Rng(u64 seed = 0x9E3779B97F4A7C15ull) : s(seed ? seed : 1) {}
    u64 next() {
        s ^= s >> 12; s ^= s << 25; s ^= s >> 27;
        return s * 0x2545F4914F6CDD1Dull;
    }
    u32 next32() { return (u32)(next() >> 32); }
    // [0,1)
    f32 f01() { return (next32() >> 8) * (1.0f / 16777216.0f); }
    // [a,b]
    int range(int a, int b) { if (b <= a) return a; return a + (int)(next32() % (u32)(b - a + 1)); }
    f32 frange(f32 a, f32 b) { return a + (b - a) * f01(); }
    bool chance(f32 p) { return f01() < p; }
    // Нормальное приблизительно (сумма равномерных)
    f32 gauss() { return (f01() + f01() + f01() + f01() - 2.0f); }
};

// --- UTF-8 ---
// Декодирует один символ; возвращает количество байт (0 — конец строки).
inline int utf8Next(const char* s, u32& cp) {
    const u8* p = (const u8*)s;
    if (!p[0]) { cp = 0; return 0; }
    if (p[0] < 0x80) { cp = p[0]; return 1; }
    if ((p[0] & 0xE0) == 0xC0 && (p[1] & 0xC0) == 0x80) {
        cp = ((p[0] & 0x1Fu) << 6) | (p[1] & 0x3Fu); return 2;
    }
    if ((p[0] & 0xF0) == 0xE0 && (p[1] & 0xC0) == 0x80 && (p[2] & 0xC0) == 0x80) {
        cp = ((p[0] & 0x0Fu) << 12) | ((p[1] & 0x3Fu) << 6) | (p[2] & 0x3Fu); return 3;
    }
    if ((p[0] & 0xF8) == 0xF0 && (p[1] & 0xC0) == 0x80 && (p[2] & 0xC0) == 0x80 && (p[3] & 0xC0) == 0x80) {
        cp = ((p[0] & 0x07u) << 18) | ((p[1] & 0x3Fu) << 12) | ((p[2] & 0x3Fu) << 6) | (p[3] & 0x3Fu); return 4;
    }
    cp = '?'; return 1;
}

inline int utf8Encode(char* out, u32 cp) {
    if (cp < 0x80) { out[0] = (char)cp; return 1; }
    if (cp < 0x800) {
        out[0] = (char)(0xC0 | (cp >> 6));
        out[1] = (char)(0x80 | (cp & 0x3F));
        return 2;
    }
    if (cp < 0x10000) {
        out[0] = (char)(0xE0 | (cp >> 12));
        out[1] = (char)(0x80 | ((cp >> 6) & 0x3F));
        out[2] = (char)(0x80 | (cp & 0x3F));
        return 3;
    }
    out[0] = (char)(0xF0 | (cp >> 18));
    out[1] = (char)(0x80 | ((cp >> 12) & 0x3F));
    out[2] = (char)(0x80 | ((cp >> 6) & 0x3F));
    out[3] = (char)(0x80 | (cp & 0x3F));
    return 4;
}

// Количество символов в UTF-8 строке.
inline int utf8Len(const char* s) {
    int n = 0; u32 cp;
    while (int k = utf8Next(s, cp)) { s += k; n++; }
    return n;
}

// Цвет RGBA (компоненты 0..255).
struct Color {
    u8 r, g, b, a;
};
inline Color rgba(u8 r, u8 g, u8 b, u8 a = 255) { return {r, g, b, a}; }
inline u32 pack(Color c) {
    return ((u32)c.a << 24) | ((u32)c.r << 16) | ((u32)c.g << 8) | (u32)c.b;
}
inline Color unpack(u32 p) {
    return {(u8)((p >> 16) & 255), (u8)((p >> 8) & 255), (u8)(p & 255), (u8)((p >> 24) & 255)};
}
inline Color mixc(Color a, Color b, f32 t) {
    t = clampf(t, 0, 1);
    return {(u8)lerpf(a.r, b.r, t), (u8)lerpf(a.g, b.g, t), (u8)lerpf(a.b, b.b, t), (u8)lerpf(a.a, b.a, t)};
}
inline Color mulc(Color c, f32 s) {
    return {(u8)clampf(c.r * s, 0, 255), (u8)clampf(c.g * s, 0, 255), (u8)clampf(c.b * s, 0, 255), c.a};
}

struct RectI {
    int x, y, w, h;
    bool contains(int px, int py) const { return px >= x && py >= y && px < x + w && py < y + h; }
};

// Форматирование простых строк (для отладки и часов).
inline std::string fmt(const char* f, ...) {
    char buf[512];
    va_list ap;
    va_start(ap, f);
    vsnprintf(buf, sizeof(buf), f, ap);
    va_end(ap);
    return std::string(buf);
}

// Время суток в строку «ЧЧ:ММ».
inline std::string minutesToClock(int minutes) {
    int h = minutes / 60, m = minutes % 60;
    return fmt("%02d:%02d", h, m);
}
