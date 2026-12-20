// Мир: единая бесшовная карта города (§4), тайлы, здания (крыши/комнаты),
// коллизии, линия видимости, распространение звука, A*.
#pragma once
#include "common.h"

enum TileType : u8 {
    T_VOID = 0, T_GRASS, T_FLOWERS, T_SIDEWALK, T_ROAD, T_GRAVEL, T_DIRT,
    T_FLOOR_WOOD, T_FLOOR_TILE, T_FLOOR_CARPET, T_FLOOR_CONC, T_PLANKS,
    T_WALL, T_WALL_INNER, T_WALL_BRICK, T_FENCE, T_HEDGE,
    T_COUNTER, T_TABLE, T_CHAIR, T_BED, T_SHELF, T_SOFA, T_CABINET,
    T_SINK, T_FRIDGE, T_DESK, T_BOARD, T_WARDROBE,
    T_TREE, T_PINE, T_BUSH, T_BENCH, T_LAMPPOST, T_MEMORIAL, T_KIOSK, T_FLOWERPOT,
    T_STAIRS, T_RUG, T_CAR, T_BIN, T_SIGN, T_PUDDLE, T_CROSSWALK, T_POND,
    T_COUNT
};

struct TileProps {
    bool solid;
    bool opaque;
    u8 foot;        // 0 твёрдый, 1 трава/грунт, 2 вода/грязь, 3 ковёр, 4 дерево
    const char* name;
};

const TileProps& tileProps(u8 t);

enum class PropKind {
    Bed,            // сон
    Sink,           // вода: налить/помыть
    Shower,         // очистить тело
    WashingMachine, // стирка
    Board,          // доска улик (дом Яна)
    Mailbox,        // почта
    Charger,        // зарядка телефона
    OldPhone,       // старый телефон (коробка)
    PhotoBox,       // коробка со старыми фото (память)
    Memorial,       // мемориал
    KioskCam,       // камера ларька
    KioskDoor,      // вход в ларёк (место ЧП)
    ArchiveDoor,    // архив библиотеки (ключ от Вернера)
    StairsDown,     // лестница в Глубины
    ShopClothes,    // магазин одежды
    ShopFood,       // пекарня/кафе/лавка
    FlowerShop,     // «Лилии»
    DeskSchool,     // парта колледжа
    Locker,         // шкафчик
    Wardrobe,       // гардероб (макс. 2 комплекта)
    Window,         // окно (смотреть)
    BenchSitting,   // скамейка (сесть)
    GraveFlowers,   // цветы на балконе (ритуал)
    Piano,          // атмосфера
    CorpseSpot,     // место ЧП (флешбеки)
    Diary,          // дневник (дом на Lindenstraße)
    ItemPickup,     // предмет
    Generic,        // обычная точка интереса
};

struct Prop {
    PropKind kind = PropKind::Generic;
    int tx = 0, ty = 0;        // тайл-позиция (верхний левый)
    int tw = 1, th = 1;
    const char* label = "";
    const char* zone = "";
    bool solid = false;
    int item = 0;              // Item для PropKind::ItemPickup
};

// Спрайтовый объект (мебель, деревья, декор): рисуется спрайтом из
// assets/sprites/<sprite>.png, позиция — в тайлах. Объекты можно двигать.
struct Obj {
    const char* sprite = "";
    int tx = 0, ty = 0;
    int tw = 1, th = 1;
    bool solid = true;
    bool hideable = false;     // за этим можно спрятаться
    u8 layer = 0;              // 0 пол (ковры), 1 предметы, 2 над всем (кроны)
    Color tint = {255, 255, 255, 255};
};

// Здание: крыша, интерьер, комнаты (плавное раскрытие при входе).
struct Building {
    const char* name = "";
    int x = 0, y = 0, w = 0, h = 0;   // footprint в тайлах (со стенами)
    int roof = 0;                      // 0 двускатная, 1 плоская, 2 фальц, 3 навес
    bool noRoof = false;               // двор/навес
    int region = 0;                    // регион интерьера (MAP_*)
    int openDay = 0;                   // день, когда здесь начинается сюжет (вход всегда открыт)
    int doorX = -1, doorY = -1;        // тайл входа (фасад/дверь)
    const char* flavor = "";           // пояснение при первом входе вне сезона сюжета
    struct Room {
        const char* name = "";
        int x = 0, y = 0, w = 0, h = 0; // в тайлах
    };
    std::vector<Room> rooms;
    int tile(int tx, int ty) const { return (tx >= x && ty >= y && tx < x + w && ty < y + h) ? 1 : 0; }
};

// Регионы карты (прежние «локации» — теперь области единого города).
enum {
    MAP_HOSPITAL = 0, MAP_HOUSE, MAP_DISTRICT, MAP_SCHOOL, MAP_CENTER,
    MAP_PARK, MAP_LINDEN, MAP_LIBRARY, MAP_CLINIC, MAP_POLICE,
    MAP_EMILHOUSE, MAP_KYLEHOUSE, MAP_DEPTHS, MAP_COUNT
};

struct Map {
    std::string name;
    int w = 0, h = 0;
    std::vector<u8> tiles;
    std::vector<u8> objSolid;          // твёрдые объекты (1 на тайл)
    std::vector<Prop> props;
    std::vector<Obj> objects;
    std::vector<Building> buildings;
    std::vector<Vec2> spawns;
    bool outdoor = true;
    f32 lightBase = 0.92f;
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
    void addObj(const Obj& o) {
        objects.push_back(o);
        if (o.solid)
            for (int y = o.ty; y < o.ty + o.th; y++)
                for (int x = o.tx; x < o.tx + o.tw; x++)
                    if (x >= 0 && y >= 0 && x < w && y < h)
                        objSolid[(size_t)y * w + x] = 1;
    }
    bool solidAt(int tx, int ty) const {
        if (tileProps(at(tx, ty)).solid) return true;
        if (tx < 0 || ty < 0 || tx >= w || ty >= h) return true;
        return objSolid[(size_t)ty * w + tx] != 0;
    }
    bool opaqueAt(int tx, int ty) const { return tileProps(at(tx, ty)).opaque; }
    bool solidWorld(f32 x, f32 y) const {
        return solidAt((int)(x / TILE), (int)(y / TILE));
    }
    const char* zoneAt(f32 x, f32 y) const {
        int tx = (int)(x / TILE), ty = (int)(y / TILE);
        for (auto& z : zones)
            if (z.r.contains(tx, ty)) return z.name.c_str();
        return "";
    }
    // Здание, в котором находится точка (nullptr — вне зданий).
    const Building* buildingAt(f32 x, f32 y) const {
        int tx = (int)(x / TILE), ty = (int)(y / TILE);
        for (auto& b : buildings)
            if (b.tile(tx, ty)) return &b;
        return nullptr;
    }
    // Комната (nullptr — вне комнат).
    const Building::Room* roomAt(f32 x, f32 y) const {
        int tx = (int)(x / TILE), ty = (int)(y / TILE);
        for (auto& b : buildings)
            for (auto& r : b.rooms)
                if (tx >= r.x && ty >= r.y && tx < r.x + r.w && ty < r.y + r.h) return &r;
        return nullptr;
    }
};

class World {
public:
    void build();
    Map& map(int id = 0) { return maps[0]; }
    const Map& map(int id = 0) const { return maps[0]; }
    int count() const { return (int)maps.size(); }

    // Регион (прежняя «локация») по мировой точке.
    int regionAt(f32 x, f32 y) const;

    // Коллизия AABB со слайдингом.
    Vec2 collide(int mapId, Vec2 pos, Vec2 size, Vec2 delta) const;

    // Линия видимости: true, если между точками нет непрозрачных тайлов.
    bool lineOfSight(int mapId, Vec2 a, Vec2 b) const;

    // Потеря энергии звука на пути (0..1 — доля, дошедшая до цели).
    f32 soundTransmission(int mapId, Vec2 a, Vec2 b) const;

    // Поиск пути A* (в тайлах), результат — мировые точки.
    std::vector<Vec2> findPath(int mapId, Vec2 from, Vec2 to) const;

private:
    std::vector<Map> maps;
};

extern World g_world;
