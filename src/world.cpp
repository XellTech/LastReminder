// Мир: свойства тайлов, построение карт, коллизии, LOS, звук, A*.
#include "world.h"
#include "state.h"

World g_world;

static const TileProps kProps[T_COUNT] = {
    /*VOID*/        {true,  true,  0, "пусто"},
    /*GRASS*/       {false, false, 1, "трава"},
    /*FLOWERS*/     {false, false, 1, "цветы"},
    /*SIDEWALK*/    {false, false, 0, "тротуар"},
    /*ROAD*/        {false, false, 0, "дорога"},
    /*GRAVEL*/      {false, false, 2, "гравий"},
    /*FLOOR_WOOD*/  {false, false, 0, "пол"},
    /*FLOOR_TILE*/  {false, false, 0, "плитка"},
    /*FLOOR_CARPET*/{false, false, 3, "ковёр"},
    /*FLOOR_CONC*/  {false, false, 0, "бетон"},
    /*WALL*/        {true,  true,  0, "стена"},
    /*WALL_INNER*/  {true,  true,  0, "стена"},
    /*FENCE*/       {true,  true,  0, "забор"},
    /*HEDGE*/       {true,  true,  1, "живая изгородь"},
    /*COUNTER*/     {true,  false, 0, "прилавок"},
    /*TABLE*/       {true,  false, 0, "стол"},
    /*CHAIR*/       {false, false, 0, "стул"},
    /*BED*/         {true,  false, 3, "кровать"},
    /*SHELF*/       {true,  true,  0, "стеллаж"},
    /*SOFA*/        {true,  false, 3, "диван"},
    /*CABINET*/     {true,  true,  0, "шкаф"},
    /*SINK*/        {true,  false, 0, "раковина"},
    /*FRIDGE*/      {true,  true,  0, "холодильник"},
    /*DESK*/        {true,  false, 0, "стол"},
    /*BOARD*/       {true,  false, 0, "доска"},
    /*WARDROBE*/    {true,  true,  0, "гардероб"},
    /*TREE*/        {true,  true,  1, "дерево"},
    /*BUSH*/        {false, true,  1, "куст"},
    /*BENCH*/       {true,  false, 0, "скамейка"},
    /*LAMPPOST*/    {true,  false, 0, "фонарь"},
    /*MEMORIAL*/    {true,  false, 0, "мемориал"},
    /*KIOSK*/       {true,  true,  0, "ларёк"},
    /*FLOWERPOT*/   {false, false, 0, "цветы"},
    /*STAIRS*/      {false, false, 0, "лестница"},
    /*RUG*/         {false, false, 3, "ковёр"},
    /*GRAVE*/       {true,  false, 0, "могила"},
    /*CAR*/         {true,  true,  0, "машина"},
    /*BIN*/         {true,  false, 0, "урна"},
    /*SIGN*/        {true,  false, 0, "вывеска"},
};

const TileProps& tileProps(u8 t) { return kProps[t < (u8)T_COUNT ? t : (u8)T_VOID]; }

// ------------------- Построение карт -------------------

namespace {

struct B {
    Map& m;
    void set(int x, int y, u8 t) { m.set(x, y, t); }
    void fill(int x, int y, int w, int h, u8 t) {
        for (int yy = y; yy < y + h; yy++)
            for (int xx = x; xx < x + w; xx++) m.set(xx, yy, t);
    }
    void room(int x, int y, int w, int h, u8 floorT, u8 wallT) {
        fill(x, y, w, h, floorT);
        for (int xx = x; xx < x + w; xx++) { m.set(xx, y, wallT); m.set(xx, y + h - 1, wallT); }
        for (int yy = y; yy < y + h; yy++) { m.set(x, yy, wallT); m.set(x + w - 1, yy, wallT); }
    }
    void hline(int x, int y, int w, u8 t) { fill(x, y, w, 1, t); }
    void vline(int x, int y, int h, u8 t) { fill(x, y, 1, h, t); }
    void prop(PropKind k, int tx, int ty, const char* label, const char* zone = "",
              int tw = 1, int th = 1) {
        Prop p;
        p.kind = k; p.tx = tx; p.ty = ty; p.tw = tw; p.th = th;
        p.label = label; p.zone = zone;
        m.props.push_back(p);
    }
    void pickup(int item, int tx, int ty, const char* label, const char* zone = "") {
        Prop p;
        p.kind = PropKind::ItemPickup;
        p.tx = tx; p.ty = ty;
        p.item = item;
        p.label = label; p.zone = zone;
        m.props.push_back(p);
    }
    void door(int tx, int ty, int targetMap, int targetX, int targetY, const char* label) {
        Prop p;
        p.kind = PropKind::Door;
        p.tx = tx; p.ty = ty;
        p.targetMap = targetMap; p.targetX = targetX; p.targetY = targetY;
        p.label = label;
        m.props.push_back(p);
        m.set(tx, ty, T_FLOOR_CONC);
    }
    void zone(const char* name, int x, int y, int w, int h) {
        m.zones.push_back({name, {x, y, w, h}});
    }
    void spawn(f32 x, f32 y) { m.spawns.push_back({x, y}); }
};

Map makeEmpty(const char* name, int w, int h, bool outdoor, f32 light) {
    Map m;
    m.name = name;
    m.w = w; m.h = h;
    m.tiles.assign((size_t)w * h, T_VOID);
    m.outdoor = outdoor;
    m.lightBase = light;
    return m;
}

} // namespace

void World::build() {
    maps.clear();

    // ============ 0. БОЛЬНИЦА (пролог) ============
    {
        Map m = makeEmpty("Клиника · палата", 24, 15, false, 0.9f);
        B b{m};
        b.fill(0, 0, 24, 15, T_FLOOR_TILE);
        b.room(2, 2, 20, 11, T_FLOOR_TILE, T_WALL_INNER);
        b.fill(3, 3, 3, 2, T_BED);          // кровать Яна
        b.fill(17, 3, 3, 2, T_BED);
        b.fill(3, 9, 2, 1, T_CABINET);
        b.fill(12, 5, 4, 2, T_TABLE);
        b.set(11, 7, T_CHAIR); b.set(16, 7, T_CHAIR);
        b.fill(6, 2, 4, 1, T_VOID); // окно в стене
        b.fill(6, 2, 4, 1, T_WALL_INNER);
        b.door(12, 12, MAP_HOUSE, 5 * TILE, 10 * TILE, "Выйти (выписка)");
        b.prop(PropKind::Window, 6, 2, "Посмотреть в окно", "палата", 4, 1);
        b.zone("палата", 3, 3, 18, 9);
        maps.push_back(m);
    }

    // ============ 1. ДОМ КЕЛЛЕРОВ ============
    {
        Map m = makeEmpty("Дом Келлеров", 30, 20, false, 0.9f);
        B b{m};
        b.fill(0, 0, 30, 20, T_FLOOR_WOOD);
        // Перегородки
        b.vline(18, 0, 12, T_WALL_INNER);       // между кухней и спальней
        b.hline(18, 12, 12, T_WALL_INNER);      // низ спальни
        b.hline(0, 12, 18, T_WALL_INNER);       // между прихожей и кухней
        b.fill(18, 5, 1, 2, T_FLOOR_WOOD);      // дверной проём в спальню
        b.fill(9, 12, 2, 1, T_FLOOR_WOOD);      // проём кухня-прихожая
        // Прихожая (низ слева)
        b.zone("прихожая", 1, 13, 16, 6);
        b.prop(PropKind::Mailbox, 2, 13, "Почтовый ящик", "прихожая");
        b.pickup((int)Item::Mop, 3, 17, "Взять швабру", "прихожая");
        b.pickup((int)Item::Bucket, 4, 17, "Взять ведро", "прихожая");
        b.fill(1, 18, 2, 1, T_WARDROBE);
        b.door(2, 19, MAP_DISTRICT, 14 * TILE, 12 * TILE, "Выйти на улицу");
        // Кухня (верх слева)
        b.zone("кухня", 1, 1, 16, 10);
        b.fill(1, 1, 6, 1, T_COUNTER);
        b.set(3, 1, T_SINK);
        b.set(6, 1, T_FRIDGE);
        b.fill(8, 5, 3, 2, T_TABLE);
        b.set(7, 6, T_CHAIR); b.set(11, 6, T_CHAIR); b.set(9, 7, T_CHAIR);
        b.prop(PropKind::Sink, 3, 1, "Раковина", "кухня");
        b.pickup((int)Item::Knife, 2, 1, "Взять кухонный нож", "кухня");
        // Спальня (справа)
        b.zone("спальня", 19, 1, 10, 10);
        b.fill(19, 1, 3, 4, T_BED);
        b.prop(PropKind::Bed, 19, 1, "Спать", "спальня", 3, 4);
        b.fill(26, 1, 2, 3, T_WARDROBE);
        b.prop(PropKind::Wardrobe, 26, 1, "Гардероб", "спальня", 2, 3);
        b.fill(22, 6, 3, 1, T_DESK);
        b.prop(PropKind::OldPhone, 23, 6, "Коробка со старым телефоном", "спальня");
        b.prop(PropKind::Charger, 24, 6, "Зарядка", "спальня");
        b.fill(19, 9, 4, 1, T_BOARD);
        b.prop(PropKind::Board, 19, 9, "Доска улик", "спальня", 4, 1);
        // Балкон (верх справа)
        b.zone("балкон", 24, 1, 5, 4);
        b.fill(24, 1, 5, 1, T_FLOOR_CONC);
        b.fill(24, 4, 5, 1, T_FLOOR_CONC);
        b.set(25, 2, T_FLOWERPOT); b.set(27, 2, T_FLOWERPOT); b.set(29, 2, T_FLOWERPOT);
        b.prop(PropKind::GraveFlowers, 25, 2, "Полить цветы", "балкон", 5, 1);
        maps.push_back(m);
    }

    // ============ 2. РАЙОН ============
    {
        Map m = makeEmpty("Район", 64, 44, true, 0.95f);
        B b{m};
        b.fill(0, 0, 64, 44, T_GRASS);
        // Улицы
        b.fill(0, 18, 64, 6, T_ROAD);
        b.fill(0, 16, 64, 2, T_SIDEWALK);
        b.fill(0, 24, 64, 2, T_SIDEWALK);
        b.fill(30, 0, 6, 44, T_ROAD);
        b.fill(28, 0, 2, 44, T_SIDEWALK);
        b.fill(36, 0, 2, 44, T_SIDEWALK);
        // Дома (северная сторона)
        auto house = [&](int x, int y, int w, int h) {
            b.fill(x, y, w, h, T_FLOOR_WOOD);
            for (int xx = x; xx < x + w; xx++) { m.set(xx, y, T_WALL); m.set(xx, y + h - 1, T_WALL); }
            for (int yy = y; yy < y + h; yy++) { m.set(x, yy, T_WALL); m.set(x + w - 1, yy, T_WALL); }
        };
        house(4, 6, 10, 8);
        house(18, 5, 10, 8);
        house(42, 6, 10, 8);
        house(4, 28, 10, 8);
        house(18, 30, 10, 8);
        house(42, 28, 10, 8);
        // Двери домов
        b.door(8, 13, MAP_HOUSE, 4 * TILE, 18 * TILE, "Дом Келлеров");
        b.door(22, 12, MAP_EMILHOUSE, 14 * TILE, 16 * TILE, "Дом Эмиля");
        b.door(46, 13, MAP_KYLEHOUSE, 13 * TILE, 16 * TILE, "Дом Кайла");
        // Школа (западная калитка)
        b.fill(0, 28, 2, 6, T_SIDEWALK);
        b.door(0, 30, MAP_SCHOOL, 40 * TILE, 15 * TILE, "Школа");
        // Выходы
        b.door(63, 20, MAP_PARK, 2 * TILE, 18 * TILE, "В парк");
        b.door(32, 0, MAP_CENTER, 28 * TILE, 33 * TILE, "В центр");
        b.door(32, 43, MAP_CENTER, 28 * TILE, 3 * TILE, "В центр (юг)");
        // Двор, площадка, деревья, лавка
        b.fill(14, 14, 6, 4, T_GRAVEL);
        b.set(15, 15, T_BENCH); b.set(19, 15, T_BENCH);
        b.set(40, 15, T_BIN); b.set(52, 25, T_BIN);
        b.fill(52, 34, 6, 4, T_GRAVEL);
        b.set(53, 35, T_CAR); b.set(56, 35, T_CAR);
        b.pickup((int)Item::Bat, 53, 36, "Взять биту", "площадка");
        for (int i = 0; i < 14; i++) {
            int x = 2 + (i * 7) % 60, y = 2 + (i * 11) % 40;
            if (m.at(x, y) == T_GRASS) m.set(x, y, T_TREE);
        }
        for (int i = 0; i < 10; i++) {
            int x = 4 + (i * 13) % 56, y = 4 + (i * 17) % 36;
            if (m.at(x, y) == T_GRASS) m.set(x, y, T_BUSH);
        }
        b.set(20, 26, T_FLOWERS); b.set(21, 26, T_FLOWERS);
        b.set(44, 26, T_FLOWERS); b.set(45, 26, T_FLOWERS);
        b.set(10, 16, T_LAMPPOST); b.set(34, 16, T_LAMPPOST);
        b.set(10, 24, T_LAMPPOST); b.set(50, 24, T_LAMPPOST);
        b.zone("двор", 13, 13, 8, 6);
        b.zone("площадка", 51, 33, 8, 6);
        b.zone("улица", 0, 16, 64, 10);
        maps.push_back(m);
    }

    // ============ 3. ШКОЛА ============
    {
        Map m = makeEmpty("Школа", 44, 26, false, 0.88f);
        B b{m};
        b.fill(0, 0, 44, 26, T_FLOOR_CONC);
        b.room(2, 2, 40, 22, T_FLOOR_CONC, T_WALL_INNER);
        // Коридор
        b.fill(3, 12, 38, 3, T_FLOOR_TILE);
        b.zone("коридор", 3, 12, 38, 3);
        // Класс (верх)
        b.zone("класс", 4, 3, 20, 8);
        for (int r = 0; r < 3; r++)
            for (int c = 0; c < 5; c++) {
                b.fill(5 + c * 4, 4 + r * 2, 2, 1, T_DESK);
                b.set(5 + c * 4, 5 + r * 2, T_CHAIR);
            }
        b.fill(10, 3, 3, 1, T_COUNTER);
        b.prop(PropKind::DeskSchool, 5, 4, "Парта", "класс");
        // Учительская
        b.zone("учительская", 26, 3, 8, 8);
        b.room(26, 3, 8, 8, T_FLOOR_TILE, T_WALL_INNER);
        b.fill(26, 7, 1, 2, T_FLOOR_TILE); // дверь
        b.fill(28, 5, 3, 1, T_DESK);
        // Столовая (низ)
        b.zone("столовая", 4, 16, 16, 7);
        b.fill(4, 16, 16, 7, T_FLOOR_TILE);
        b.fill(4, 16, 1, 7, T_WALL_INNER);
        b.fill(4, 22, 16, 1, T_WALL_INNER);
        b.fill(4, 19, 1, 2, T_FLOOR_TILE);
        b.fill(6, 18, 4, 2, T_COUNTER);
        b.fill(12, 19, 2, 1, T_TABLE); b.fill(15, 19, 2, 1, T_TABLE);
        // Шкафчики
        b.fill(30, 17, 8, 1, T_CABINET);
        b.prop(PropKind::Locker, 30, 17, "Шкафчик", "коридор", 8, 1);
        // Выход
        b.door(41, 13, MAP_DISTRICT, 2 * TILE, 31 * TILE, "Выйти из школы");
        maps.push_back(m);
    }

    // ============ 4. ЦЕНТР ============
    {
        Map m = makeEmpty("Центр", 56, 36, true, 0.95f);
        B b{m};
        b.fill(0, 0, 56, 36, T_GRASS);
        b.fill(0, 15, 56, 7, T_ROAD);
        b.fill(0, 13, 56, 2, T_SIDEWALK);
        b.fill(0, 22, 56, 2, T_SIDEWALK);
        // Здания: ларёк, Лилии, пекарня, книжный, кафе, магазин одежды
        auto shop = [&](int x, int y, int w, int h, u8 floorT) {
            b.fill(x, y, w, h, floorT);
            for (int xx = x; xx < x + w; xx++) { m.set(xx, y, T_WALL); m.set(xx, y + h - 1, T_WALL); }
            for (int yy = y; yy < y + h; yy++) { m.set(x, yy, T_WALL); m.set(x + w - 1, yy, T_WALL); }
        };
        // Ларёк (северо-запад)
        shop(3, 3, 10, 8, T_FLOOR_CONC);
        b.fill(4, 6, 6, 1, T_COUNTER);
        b.set(5, 8, T_KIOSK); b.set(6, 8, T_KIOSK); b.set(7, 8, T_KIOSK);
        b.fill(4, 3, 4, 1, T_KIOSK);
        b.prop(PropKind::Generic, 5, 6, "Прилавок ларька", "ларёк", 6, 1);
        b.pickup((int)Item::Bottle, 5, 8, "Взять бутылку", "ларёк");
        b.fill(7, 10, 2, 1, T_FLOOR_CONC);
        // «Лилии» (северо-центр)
        shop(16, 3, 10, 8, T_FLOOR_WOOD);
        b.fill(17, 4, 8, 1, T_FLOWERPOT);
        b.fill(17, 6, 2, 1, T_COUNTER);
        b.prop(PropKind::FlowerShop, 17, 4, "Цветочный «Лилии»", "лилии", 8, 1);
        b.pickup((int)Item::Flowers, 18, 5, "Взять цветы", "лилии");
        b.fill(20, 10, 2, 1, T_FLOOR_WOOD);
        // Пекарня (северо-восток)
        shop(30, 3, 10, 8, T_FLOOR_WOOD);
        b.fill(31, 5, 8, 1, T_COUNTER);
        b.prop(PropKind::ShopFood, 31, 5, "Пекарня", "пекарня", 8, 1);
        b.pickup((int)Item::Rope, 32, 7, "Взять верёвку", "пекарня");
        b.set(34, 3, T_SINK);
        b.fill(34, 10, 2, 1, T_FLOOR_WOOD);
        // Книжный (юго-запад)
        shop(3, 25, 10, 8, T_FLOOR_WOOD);
        b.fill(4, 26, 8, 1, T_SHELF);
        b.fill(4, 28, 8, 1, T_SHELF);
        b.prop(PropKind::Generic, 4, 26, "Книжный магазин", "книжный", 8, 1);
        b.fill(7, 24, 2, 1, T_FLOOR_WOOD);
        // Кафе (юго-центр)
        shop(16, 25, 12, 8, T_FLOOR_TILE);
        b.fill(17, 27, 3, 1, T_COUNTER);
        b.prop(PropKind::ShopFood, 17, 27, "Кафе", "кафе", 3, 1);
        b.fill(18, 30, 2, 1, T_TABLE); b.fill(22, 30, 2, 1, T_TABLE);
        b.set(18, 31, T_CHAIR); b.set(22, 31, T_CHAIR);
        b.fill(21, 24, 2, 1, T_FLOOR_TILE);
        // Магазин одежды (юго-восток)
        shop(32, 25, 10, 8, T_FLOOR_TILE);
        b.fill(33, 26, 8, 1, T_SHELF);
        b.prop(PropKind::ShopClothes, 33, 26, "Магазин одежды", "магазин", 8, 1);
        b.fill(36, 24, 2, 1, T_FLOOR_TILE);
        // Переулок к участку / библиотеке / клинике (восточная стена)
        shop(46, 3, 8, 8, T_FLOOR_TILE);   // библиотека
        b.fill(46, 3, 8, 1, T_SHELF);
        b.fill(49, 10, 2, 1, T_FLOOR_TILE);
        shop(46, 25, 8, 8, T_FLOOR_CONC);  // участок
        b.fill(49, 25, 2, 1, T_FLOOR_CONC); // проём в верхней стене участка
        shop(46, 14, 8, 7, T_FLOOR_TILE);  // клиника
        b.fill(49, 20, 2, 1, T_FLOOR_TILE);
        // Двери
        b.door(49, 11, MAP_LIBRARY, 16 * TILE, 18 * TILE, "Библиотека");
        b.door(49, 23, MAP_POLICE, 15 * TILE, 16 * TILE, "Участок");
        b.door(49, 21, MAP_CLINIC, 15 * TILE, 16 * TILE, "Клиника");
        b.door(27, 0, MAP_DISTRICT, 33 * TILE, 3 * TILE, "В район");
        b.door(27, 35, MAP_DISTRICT, 33 * TILE, 40 * TILE, "В район (юг)");
        b.door(55, 18, MAP_LINDEN, 3 * TILE, 12 * TILE, "На Lindenstraße");
        b.door(55, 2, MAP_PARK, 45 * TILE, 3 * TILE, "В парк");
        // Декор
        b.set(10, 13, T_LAMPPOST); b.set(26, 13, T_LAMPPOST); b.set(42, 13, T_LAMPPOST);
        b.set(10, 22, T_LAMPPOST); b.set(26, 22, T_LAMPPOST); b.set(42, 22, T_LAMPPOST);
        b.set(14, 13, T_BIN); b.set(38, 22, T_BIN);
        b.set(4, 13, T_FLOWERS); b.set(44, 13, T_FLOWERS);
        b.zone("улица", 0, 13, 56, 11);
        b.zone("ларёк", 4, 4, 8, 6);
        b.zone("лилии", 17, 4, 8, 6);
        b.zone("пекарня", 31, 4, 8, 6);
        b.zone("кафе", 17, 26, 10, 6);
        b.zone("книжный", 4, 26, 8, 6);
        b.zone("магазин", 33, 26, 8, 6);
        maps.push_back(m);
    }

    // ============ 5. ПАРК ============
    {
        Map m = makeEmpty("Парк", 48, 36, true, 0.93f);
        B b{m};
        b.fill(0, 0, 48, 36, T_GRASS);
        // Дорожки
        b.fill(0, 16, 48, 3, T_GRAVEL);
        b.fill(22, 0, 3, 36, T_GRAVEL);
        b.fill(10, 6, 22, 2, T_GRAVEL);
        // Деревья, кусты, скамейки
        for (int i = 0; i < 26; i++) {
            int x = 2 + (i * 13) % 44, y = 2 + (i * 7) % 32;
            if (m.at(x, y) == T_GRASS) m.set(x, y, T_TREE);
        }
        for (int i = 0; i < 16; i++) {
            int x = 3 + (i * 11) % 42, y = 3 + (i * 17) % 30;
            if (m.at(x, y) == T_GRASS) m.set(x, y, T_BUSH);
        }
        b.set(8, 15, T_BENCH); b.set(16, 15, T_BENCH); b.set(30, 15, T_BENCH);
        b.set(38, 19, T_BENCH); b.set(20, 26, T_BENCH);
        b.set(23, 20, T_FLOWERS); b.set(24, 20, T_FLOWERS);
        b.set(12, 24, T_FLOWERS); b.set(13, 24, T_FLOWERS);
        b.set(6, 20, T_LAMPPOST); b.set(26, 17, T_LAMPPOST); b.set(40, 17, T_LAMPPOST);
        b.set(14, 10, T_BIN); b.set(34, 22, T_BIN);
        b.prop(PropKind::BenchSitting, 8, 15, "Скамейка", "парк");
        b.prop(PropKind::BenchSitting, 16, 15, "Скамейка", "парк");
        // Затенённые углы
        b.zone("затенённый угол", 2, 26, 10, 8);
        b.zone("затенённый угол", 36, 24, 10, 10);
        b.zone("дорожки", 0, 15, 48, 5);
        // Выходы
        b.door(0, 17, MAP_DISTRICT, 61 * TILE, 21 * TILE, "В район");
        b.door(23, 35, MAP_CENTER, 53 * TILE, 2 * TILE, "В центр");
        b.door(47, 17, MAP_LINDEN, 3 * TILE, 6 * TILE, "На Lindenstraße");
        maps.push_back(m);
    }

    // ============ 6. LINDENSTRASSE ============
    {
        Map m = makeEmpty("Lindenstraße", 42, 26, true, 0.9f);
        B b{m};
        b.fill(0, 0, 42, 26, T_GRASS);
        b.fill(0, 10, 42, 6, T_ROAD);
        b.fill(0, 8, 42, 2, T_SIDEWALK);
        b.fill(0, 16, 42, 2, T_SIDEWALK);
        // Мемориал
        b.fill(12, 4, 8, 3, T_GRAVEL);
        b.fill(14, 4, 4, 2, T_MEMORIAL);
        b.set(13, 6, T_FLOWERS); b.set(18, 6, T_FLOWERS); b.set(15, 7, T_FLOWERS); b.set(16, 7, T_FLOWERS);
        b.prop(PropKind::Memorial, 14, 4, "Мемориал", "мемориал", 4, 2);
        b.prop(PropKind::CorpseSpot, 10, 7, "Место на углу", "ларёк-угол");
        // Закрытый ларёк
        b.fill(26, 3, 8, 5, T_KIOSK);
        b.fill(27, 4, 6, 3, T_FLOOR_CONC);
        b.prop(PropKind::KioskCam, 27, 3, "Камера ларька", "закрытый ларёк", 6, 1);
        b.prop(PropKind::CorpseSpot, 28, 8, "Вход в ларёк", "ларёк-вход");
        // Дома, фонари
        b.fill(4, 19, 8, 6, T_FLOOR_WOOD);
        b.fill(4, 19, 8, 1, T_WALL); b.fill(4, 24, 8, 1, T_WALL);
        b.fill(4, 19, 1, 6, T_WALL); b.fill(11, 19, 1, 6, T_WALL);
        b.fill(30, 19, 8, 6, T_FLOOR_WOOD);
        b.fill(30, 19, 8, 1, T_WALL); b.fill(30, 24, 8, 1, T_WALL);
        b.fill(30, 19, 1, 6, T_WALL); b.fill(37, 19, 1, 6, T_WALL);
        b.set(6, 17, T_LAMPPOST); b.set(16, 17, T_LAMPPOST);
        b.set(26, 17, T_LAMPPOST); b.set(36, 17, T_LAMPPOST);
        b.set(20, 18, T_BENCH);
        for (int i = 0; i < 6; i++) {
            int x = 2 + i * 8;
            if (m.at(x, 3) == T_GRASS) m.set(x, 3, T_TREE);
        }
        b.zone("мемориал", 11, 3, 11, 5);
        b.zone("закрытый ларёк", 25, 2, 10, 7);
        // Выходы
        b.door(0, 12, MAP_CENTER, 54 * TILE, 18 * TILE, "В центр");
        b.door(20, 0, MAP_PARK, 45 * TILE, 18 * TILE, "В парк");
        b.door(41, 12, MAP_DEPTHS, 4 * TILE, 22 * TILE, "Вниз (Глубины)");
        maps.push_back(m);
    }

    // ============ 7. БИБЛИОТЕКА ============
    {
        Map m = makeEmpty("Библиотека", 32, 22, false, 0.85f);
        B b{m};
        b.fill(0, 0, 32, 22, T_FLOOR_WOOD);
        b.room(2, 2, 28, 18, T_FLOOR_WOOD, T_WALL_INNER);
        b.zone("читальный зал", 3, 3, 26, 10);
        // Стеллажи и столы
        for (int i = 0; i < 5; i++) b.fill(4, 3 + i * 2, 8, 1, T_SHELF);
        b.fill(16, 5, 3, 2, T_TABLE); b.fill(22, 5, 3, 2, T_TABLE);
        b.set(16, 7, T_CHAIR); b.set(22, 7, T_CHAIR);
        b.fill(16, 9, 3, 2, T_TABLE); b.set(16, 11, T_CHAIR);
        b.prop(PropKind::Generic, 16, 5, "Читальный стол", "читальный зал");
        // Архив
        b.room(4, 14, 12, 6, T_FLOOR_CARPET, T_WALL_INNER);
        b.fill(4, 17, 1, 2, T_FLOOR_CARPET); // дверь
        b.prop(PropKind::ArchiveDoor, 4, 17, "Дверь в архив", "архив");
        b.fill(6, 15, 8, 1, T_SHELF);
        b.fill(6, 17, 8, 1, T_SHELF);
        b.zone("архив", 5, 15, 10, 4);
        // Выход
        b.door(29, 10, MAP_CENTER, 50 * TILE, 7 * TILE, "Выйти в центр");
        maps.push_back(m);
    }

    // ============ 8. КЛИНИКА ============
    {
        Map m = makeEmpty("Клиника", 30, 20, false, 0.88f);
        B b{m};
        b.fill(0, 0, 30, 20, T_FLOOR_TILE);
        b.room(2, 2, 26, 16, T_FLOOR_TILE, T_WALL_INNER);
        b.zone("приёмная", 3, 3, 12, 13);
        b.fill(4, 8, 4, 1, T_COUNTER);
        b.prop(PropKind::Generic, 4, 8, "Регистратура", "приёмная");
        b.fill(4, 5, 2, 1, T_SOFA); b.fill(4, 12, 2, 1, T_SOFA);
        b.zone("кабинет", 17, 3, 10, 13);
        b.fill(17, 9, 1, 2, T_FLOOR_TILE); // дверь
        b.fill(20, 6, 4, 1, T_DESK);
        b.prop(PropKind::Generic, 20, 6, "Стол врача", "кабинет");
        b.set(21, 7, T_CHAIR);
        b.door(27, 10, MAP_CENTER, 50 * TILE, 18 * TILE, "Выйти в центр");
        maps.push_back(m);
    }

    // ============ 9. УЧАСТОК ============
    {
        Map m = makeEmpty("Участок", 30, 20, false, 0.86f);
        B b{m};
        b.fill(0, 0, 30, 20, T_FLOOR_CONC);
        b.room(2, 2, 26, 16, T_FLOOR_CONC, T_WALL_INNER);
        b.zone("приёмная", 3, 3, 12, 13);
        b.fill(4, 8, 5, 1, T_COUNTER);
        b.prop(PropKind::Generic, 4, 8, "Приёмная", "приёмная");
        b.fill(4, 5, 2, 1, T_SOFA);
        b.zone("архив", 17, 3, 10, 13);
        b.fill(17, 9, 1, 2, T_FLOOR_CONC);
        b.fill(19, 5, 8, 1, T_SHELF);
        b.fill(19, 7, 8, 1, T_SHELF);
        b.fill(21, 11, 3, 1, T_DESK);
        b.door(27, 10, MAP_CENTER, 50 * TILE, 26 * TILE, "Выйти в центр");
        maps.push_back(m);
    }

    // ============ 10. ДОМ РОДИТЕЛЕЙ ЭМИЛЯ ============
    {
        Map m = makeEmpty("Дом Эмиля", 28, 20, false, 0.88f);
        B b{m};
        b.fill(0, 0, 28, 20, T_FLOOR_WOOD);
        b.room(2, 2, 24, 16, T_FLOOR_WOOD, T_WALL_INNER);
        b.fill(2, 10, 24, 1, T_WALL_INNER);
        b.fill(14, 10, 2, 1, T_FLOOR_WOOD);
        b.zone("прихожая", 3, 11, 22, 6);
        b.fill(4, 12, 2, 1, T_SOFA);
        b.fill(8, 13, 4, 1, T_TABLE);
        b.set(8, 14, T_CHAIR); b.set(11, 14, T_CHAIR);
        b.zone("комната Эмиля", 3, 3, 22, 6);
        b.fill(4, 3, 3, 3, T_BED);
        b.fill(10, 3, 3, 1, T_DESK);
        b.prop(PropKind::Generic, 10, 3, "Стол Эмиля", "комната Эмиля");
        b.fill(16, 3, 4, 1, T_SHELF);
        b.prop(PropKind::Window, 20, 2, "Окно", "комната Эмиля");
        // Проём в нижней стене и выход (иначе дверь за перегородкой недостижима).
        b.fill(13, 17, 2, 1, T_FLOOR_WOOD);
        b.door(13, 18, MAP_DISTRICT, 23 * TILE, 13 * TILE, "Выйти в район");
        maps.push_back(m);
    }

    // ============ 11. ДОМ КАЙЛА ============
    {
        Map m = makeEmpty("Дом Кайла", 28, 20, false, 0.88f);
        B b{m};
        b.fill(0, 0, 28, 20, T_FLOOR_WOOD);
        b.room(2, 2, 24, 16, T_FLOOR_WOOD, T_WALL_INNER);
        b.fill(14, 2, 1, 16, T_WALL_INNER);
        b.fill(14, 8, 1, 2, T_FLOOR_WOOD);
        b.zone("гостиная", 3, 3, 10, 13);
        b.fill(4, 5, 3, 1, T_SOFA);
        b.fill(6, 9, 3, 2, T_TABLE);
        b.fill(4, 3, 2, 1, T_SHELF);
        b.zone("комната Кайла", 16, 3, 9, 13);
        b.fill(17, 3, 3, 3, T_BED);
        b.fill(21, 5, 3, 1, T_DESK);
        b.prop(PropKind::Window, 22, 2, "Окно", "комната Кайла");
        // Проём в нижней стене и выход (иначе дверь за перегородкой недостижима).
        b.fill(13, 17, 2, 1, T_FLOOR_WOOD);
        b.door(13, 18, MAP_DISTRICT, 47 * TILE, 14 * TILE, "Выйти в район");
        maps.push_back(m);
    }

    // ============ 12. ГЛУБИНЫ (секрет) ============
    {
        Map m = makeEmpty("Глубины", 44, 26, false, 0.42f);
        B b{m};
        b.fill(0, 0, 44, 26, T_FLOOR_CONC);
        b.room(2, 2, 40, 22, T_FLOOR_CONC, T_WALL);
        // Коридоры
        b.fill(3, 10, 38, 3, T_FLOOR_CONC);
        b.fill(20, 3, 3, 20, T_FLOOR_CONC);
        // Комнаты
        b.zone("коридор", 3, 10, 38, 3);
        b.zone("глубокий дом", 24, 14, 16, 8);
        b.fill(24, 14, 16, 8, T_FLOOR_CARPET);
        b.fill(24, 14, 16, 1, T_WALL_INNER);
        b.fill(24, 21, 16, 1, T_WALL_INNER);
        b.fill(24, 14, 1, 8, T_WALL_INNER);
        b.fill(24, 18, 1, 2, T_FLOOR_CARPET); // дверь
        b.fill(30, 17, 5, 2, T_TABLE);        // стол мужчины
        b.set(31, 19, T_CHAIR);
        b.prop(PropKind::Generic, 30, 17, "Стол", "глубокий дом", 5, 2);
        b.fill(4, 3, 12, 6, T_FLOOR_CONC);
        b.zone("старые комнаты", 4, 3, 12, 6);
        b.fill(5, 4, 4, 1, T_SHELF);
        b.fill(26, 3, 12, 6, T_FLOOR_CONC);
        b.zone("светлая комната", 26, 3, 12, 6);
        b.fill(30, 3, 4, 1, T_BED);
        b.door(3, 23, MAP_LINDEN, 39 * TILE, 13 * TILE, "Наверх");
        b.spawn(6 * TILE, 22 * TILE);
        maps.push_back(m);
    }

    for (int i = 0; i < (int)maps.size(); i++) {
        if (maps[i].spawns.empty()) {
            // Спавн по умолчанию: первая свободная точка.
            Map& m = maps[i];
            for (int y = 1; y < m.h - 1 && m.spawns.empty(); y++)
                for (int x = 1; x < m.w - 1; x++)
                    if (!m.solidAt(x, y)) { m.spawns.push_back({(f32)(x * TILE + TILE / 2), (f32)(y * TILE + TILE / 2)}); break; }
        }
    }
}

// ------------------- Коллизии и LOS -------------------

Vec2 World::collide(int mapId, Vec2 pos, Vec2 size, Vec2 delta) const {
    const Map& m = map(mapId);
    Vec2 half = size * 0.5f;
    // Движение по осям со слайдингом.
    Vec2 p = pos;
    p.x += delta.x;
    {
        int tx0 = (int)((p.x - half.x) / TILE), tx1 = (int)((p.x + half.x) / TILE);
        int ty0 = (int)((pos.y - half.y) / TILE), ty1 = (int)((pos.y + half.y) / TILE);
        for (int ty = ty0; ty <= ty1; ty++)
            for (int tx = tx0; tx <= tx1; tx++)
                if (m.solidAt(tx, ty)) {
                    if (delta.x > 0) p.x = tx * TILE - half.x - 0.01f;
                    else if (delta.x < 0) p.x = (tx + 1) * TILE + half.x + 0.01f;
                    goto doY;
                }
    }
doY:
    p.y += delta.y;
    {
        int tx0 = (int)((p.x - half.x) / TILE), tx1 = (int)((p.x + half.x) / TILE);
        int ty0 = (int)((p.y - half.y) / TILE), ty1 = (int)((p.y + half.y) / TILE);
        for (int ty = ty0; ty <= ty1; ty++)
            for (int tx = tx0; tx <= tx1; tx++)
                if (m.solidAt(tx, ty)) {
                    if (delta.y > 0) p.y = ty * TILE - half.y - 0.01f;
                    else if (delta.y < 0) p.y = (ty + 1) * TILE + half.y + 0.01f;
                    return p;
                }
    }
    return p;
}

bool World::lineOfSight(int mapId, Vec2 a, Vec2 b) const {
    const Map& m = map(mapId);
    Vec2 d = b - a;
    f32 dist = d.len();
    int steps = (int)(dist / (TILE * 0.34f)) + 1;
    for (int i = 1; i < steps; i++) {
        Vec2 p = a + d * ((f32)i / steps);
        if (m.opaqueAt((int)(p.x / TILE), (int)(p.y / TILE))) return false;
    }
    return true;
}

f32 World::soundTransmission(int mapId, Vec2 a, Vec2 b) const {
    const Map& m = map(mapId);
    Vec2 d = b - a;
    f32 dist = d.len();
    int steps = (int)(dist / (TILE * 0.5f)) + 1;
    f32 energy = 1.0f;
    for (int i = 1; i < steps; i++) {
        Vec2 p = a + d * ((f32)i / steps);
        if (m.opaqueAt((int)(p.x / TILE), (int)(p.y / TILE))) energy *= 0.55f;
    }
    return energy;
}

// ------------------- A* -------------------

std::vector<Vec2> World::findPath(int mapId, Vec2 from, Vec2 to) const {
    const Map& m = map(mapId);
    int sx = (int)(from.x / TILE), sy = (int)(from.y / TILE);
    int gx = (int)(to.x / TILE), gy = (int)(to.y / TILE);
    struct Node { int x, y; f32 g, f; int parent; };
    std::vector<Node> open;
    auto idx = [&](int x, int y) { return y * m.w + x; };
    std::vector<f32> best((size_t)m.w * m.h, 1e9f);
    std::vector<u8> closed((size_t)m.w * m.h, 0);
    std::vector<int> parents((size_t)m.w * m.h, -1);
    if (sx == gx && sy == gy) return {};
    if (m.solidAt(gx, gy)) {
        // Ищем ближайшую свободную клетку.
        for (int r = 1; r < 6; r++) {
            bool done = false;
            for (int dy = -r; dy <= r && !done; dy++)
                for (int dx = -r; dx <= r; dx++) {
                    if (!m.solidAt(gx + dx, gy + dy)) { gx += dx; gy += dy; done = true; break; }
                }
            if (done) break;
        }
    }
    open.push_back({sx, sy, 0, 0, -1});
    best[idx(sx, sy)] = 0;
    int found = -1;
    int iters = 0;
    const int DX[8] = {1, -1, 0, 0, 1, 1, -1, -1};
    const int DY[8] = {0, 0, 1, -1, 1, -1, 1, -1};
    while (!open.empty() && iters++ < 6000) {
        // Выбираем минимальный f (простой линейный поиск — карты небольшие).
        int bi = 0;
        for (int i = 1; i < (int)open.size(); i++)
            if (open[i].f < open[bi].f) bi = i;
        Node cur = open[bi];
        open[bi] = open.back();
        open.pop_back();
        if (closed[idx(cur.x, cur.y)]) continue;
        closed[idx(cur.x, cur.y)] = 1;
        if (cur.x == gx && cur.y == gy) {
            // Восстанавливаем: индекс в отдельном массиве предков.
            found = 1;
            // Собираем путь через повторный проход по parent-указаниям.
            // Храним узлы в векторе.
            break;
        }
        for (int k = 0; k < 8; k++) {
            int nx = cur.x + DX[k], ny = cur.y + DY[k];
            if (nx < 0 || ny < 0 || nx >= m.w || ny >= m.h) continue;
            if (m.solidAt(nx, ny)) continue;
            if (k >= 4) { // диагонали — не режем углы
                if (m.solidAt(cur.x + DX[k], cur.y) || m.solidAt(cur.x, cur.y + DY[k])) continue;
            }
            f32 step = (k >= 4) ? 1.41421f : 1.0f;
            f32 ng = cur.g + step;
            if (ng >= best[idx(nx, ny)]) continue;
            best[idx(nx, ny)] = ng;
            f32 h = std::abs(nx - gx) + std::abs(ny - gy);
            open.push_back({nx, ny, ng, ng + h * 1.01f, 0});
            parents[idx(nx, ny)] = idx(cur.x, cur.y);
        }
    }
    (void)found;
    // Восстановление пути.
    std::vector<Vec2> path;
    int ci = idx(gx, gy);
    if (best[ci] > 1e8f) return path; // нет пути
    int startI = idx(sx, sy);
    int guard = 0;
    while (ci != startI && guard++ < 5000) {
        int x = ci % m.w, y = ci / m.w;
        path.push_back({x * TILE + TILE / 2.0f, y * TILE + TILE / 2.0f});
        if (parents[ci] < 0 || parents[ci] == ci) break;
        ci = parents[ci];
    }
    std::reverse(path.begin(), path.end());
    return path;
}

const Prop* World::doorNear(int mapId, Vec2 pos, f32 radius) const {
    const Map& m = map(mapId);
    const Prop* best = nullptr;
    f32 bestD = radius * radius;
    for (auto& p : m.props) {
        if (p.kind != PropKind::Door) continue;
        Vec2 c{(p.tx + p.tw * 0.5f) * TILE, (p.ty + p.th * 0.5f) * TILE};
        f32 d = vdist2(c, pos);
        if (d < bestD) { bestD = d; best = &p; }
    }
    return best;
}
