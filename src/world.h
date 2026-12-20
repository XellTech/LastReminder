// Мир: тайлы, карты локаций, коллизии, линия видимости, распространение звука.
#pragma once
#include "common.h"

enum TileType : u8 {
    T_VOID = 0, T_GRASS, T_FLOWERS, T_SIDEWALK, T_ROAD, T_GRAVEL,
    T_FLOOR_WOOD, T_FLOOR_TILE, T_FLOOR_CARPET, T_FLOOR_CONC,
    T_WALL, T_WALL_INNER, T_FENCE, T_HEDGE,
    T_COUNTER, T_TABLE, T_CHAIR, T_BED, T_SHELF, T_SOFA, T_CABINET,
    T_SINK, T_FRIDGE, T_DESK, T_BOARD, T_WARDROBE,
    T_TREE, T_BUSH, T_BENCH, T_LAMPPOST, T_MEMORIAL, T_KIOSK, T_FLOWERPOT,
    T_STAIRS, T_RUG, T_GRAVE, T_CAR, T_BIN, T_SIGN,
    T_COUNT
};

struct TileProps {
    bool solid;
    bool opaque;
    u8 foot;        // 0 твёрдый, 1 трава, 2 вода/грязь, 3 ковёр
    const char* name;
};

const TileProps& tileProps(u8 t);

enum class PropKind {
    Door,           // переход на другую карту
    Bed,            // сон
    Sink,           // вода: налить/помыть
    Shower,         // очистить тело
    WashingMachine, // стирка
    Board,          // доска улик (спальня)
    Mailbox,        // почта
    Charger,        // зарядка телефона
    OldPhone,       // старый телефон (коробка)
    Memorial,       // мемориал
    KioskCam,       // камера ларька (острый снимок)
    ArchiveDoor,    // архив библиотеки (нужен ключ)
    ShopClothes,    // магазин одежды
    ShopFood,       // пекарня/кафе/лавка
    FlowerShop,     // «Лилии»
    DeskSchool,     // парта
    Locker,         // шкафчик
    Wardrobe,       // гардероб (одежда, максимум 2 комплекта)
    Bucket,         // ведро (вода 100)
    Window,         // окно (смотреть)
    BenchSitting,   // скамейка (сесть)
    GraveFlowers,   // цветы (полить?)
    Piano,          // рояль/атмосфера
    CorpseSpot,     // место ЧП (воспоминания)
    ItemPickup,     // предмет (нож, бутылка, бита...)
    Generic,        // обычная точка интереса (осмотреть)
};

struct Prop {
    PropKind kind = PropKind::Generic;
    int tx = 0, ty = 0;        // тайл-позиция (верхний левый)
    int tw = 1, th = 1;
    int targetMap = -1, targetX = 0, targetY = 0; // для Door
    const char* label = "";    // подсказка действия
    const char* zone = "";     // зона (для сюжетных проверок)
    bool solid = false;
    int item = 0;              // Item для PropKind::ItemPickup
};

struct Map {
    std::string name;
    int w = 0, h = 0;
    std::vector<u8> tiles;
    std::vector<Prop> props;
    std::vector<Vec2> spawns;
    bool outdoor = false;
    // Базовый свет: 0..1 (вечером и ночью уменьшается глобально).
    f32 lightBase = 0.92f;
    // Именованные зоны для сюжета: "кухня", "класс", "спальня"...
    struct Zone { std::string name; RectI r; };
    std::vector<Zone> zones;

    u8 at(int tx, int ty) const {
        if (tx < 0 || ty < 0 || tx >= w || ty >= h) return T_WALL;
        return tiles[(size_t)ty * w + tx];
    }
    void set(int tx, int ty, u8 t) {
        if (tx < 0 || ty < 0 || tx >= w || ty >= h) return;
        tiles[(size_t)ty * w + tx] = t;
    }
    bool solidAt(int tx, int ty) const { return tileProps(at(tx, ty)).solid; }
    bool opaqueAt(int tx, int ty) const { return tileProps(at(tx, ty)).opaque; }
    bool solidWorld(f32 x, f32 y) const {
        return solidAt((int)(x / TILE), (int)(y / TILE));
    }
    // Зона по мировой точке (пустая строка — вне зон).
    const char* zoneAt(f32 x, f32 y) const {
        int tx = (int)(x / TILE), ty = (int)(y / TILE);
        for (auto& z : zones)
            if (z.r.contains(tx, ty)) return z.name.c_str();
        return "";
    }
};

class World {
public:
    void build();
    Map& map(int id) { return maps[id]; }
    const Map& map(int id) const { return maps[id]; }
    int count() const { return (int)maps.size(); }

    // Коллизия AABB (в мировых единицах) со слайдингом: возвращает скорректированную позицию.
    Vec2 collide(int mapId, Vec2 pos, Vec2 size, Vec2 delta) const;

    // Линия видимости: true, если между точками нет непрозрачных тайлов.
    bool lineOfSight(int mapId, Vec2 a, Vec2 b) const;

    // Потеря энергии звука на пути (0..1 — доля, дошедшая до цели).
    f32 soundTransmission(int mapId, Vec2 a, Vec2 b) const;

    // Поиск пути A* (в тайлах), результат — мировые точки.
    std::vector<Vec2> findPath(int mapId, Vec2 from, Vec2 to) const;

    // Вход/выход: ближайший проп входа рядом с точкой.
    const Prop* doorNear(int mapId, Vec2 pos, f32 radius) const;

private:
    std::vector<Map> maps;
};

extern World g_world;

// ID карт.
enum {
    MAP_HOSPITAL = 0, MAP_HOUSE, MAP_DISTRICT, MAP_SCHOOL, MAP_CENTER,
    MAP_PARK, MAP_LINDEN, MAP_LIBRARY, MAP_CLINIC, MAP_POLICE,
    MAP_EMILHOUSE, MAP_KYLEHOUSE, MAP_DEPTHS, MAP_COUNT
};
