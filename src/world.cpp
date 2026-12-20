// Единая карта города: тайлы, здания (крыши/комнаты), пропы, зоны.
// География логична: север — колледж и парк, центр — главная улица,
// юг — жилой район, восток — Lindenstraße с ларьком и Глубинами.
#include "world.h"
#include "state.h"

static const TileProps kProps[T_COUNT] = {
    /*VOID*/        {true,  true,  0, "пусто"},
    /*GRASS*/       {false, false, 1, "трава"},
    /*FLOWERS*/     {false, false, 1, "цветы"},
    /*SIDEWALK*/    {false, false, 0, "тротуар"},
    /*ROAD*/        {false, false, 0, "дорога"},
    /*GRAVEL*/      {false, false, 2, "гравий"},
    /*DIRT*/        {false, false, 2, "грунт"},
    /*FLOOR_WOOD*/  {false, false, 0, "пол"},
    /*FLOOR_TILE*/  {false, false, 0, "плитка"},
    /*FLOOR_CARPET*/{false, false, 3, "ковёр"},
    /*FLOOR_CONC*/  {false, false, 0, "бетон"},
    /*PLANKS*/      {false, false, 0, "доски"},
    /*WALL*/        {true,  true,  0, "стена"},
    /*WALL_INNER*/  {true,  true,  0, "стена"},
    /*WALL_BRICK*/  {true,  true,  0, "кирпич"},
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
    /*BOARD*/       {true,  true,  0, "доска"},
    /*WARDROBE*/    {true,  true,  0, "гардероб"},
    /*TREE*/        {true,  true,  4, "дерево"},
    /*PINE*/        {true,  true,  4, "ель"},
    /*BUSH*/        {true,  true,  1, "куст"},
    /*BENCH*/       {true,  false, 0, "лавка"},
    /*LAMPPOST*/    {true,  false, 0, "фонарь"},
    /*MEMORIAL*/    {true,  true,  0, "мемориал"},
    /*KIOSK*/       {true,  true,  0, "ларёк"},
    /*FLOWERPOT*/   {false, false, 0, "кашпо"},
    /*STAIRS*/      {false, false, 0, "лестница"},
    /*RUG*/         {false, false, 3, "ковёр"},
    /*CAR*/         {true,  true,  0, "машина"},
    /*BIN*/         {true,  false, 0, "урна"},
    /*SIGN*/        {true,  false, 0, "указатель"},
    /*PUDDLE*/      {false, false, 2, "лужа"},
    /*CROSSWALK*/   {false, false, 0, "переход"},
    /*POND*/        {true,  true,  2, "вода"},
};

const TileProps& tileProps(u8 t) { return kProps[t < (u8)T_COUNT ? t : (u8)T_VOID]; }

World g_world;

namespace {

struct B {
    Map& m;
    void fill(int x, int y, int w, int h, u8 t) {
        for (int yy = y; yy < y + h; yy++)
            for (int xx = x; xx < x + w; xx++) m.set(xx, yy, t);
    }
    // Комната: пол + стены по периметру.
    void room(int x, int y, int w, int h, u8 floorT, u8 wallT) {
        fill(x, y, w, h, floorT);
        for (int xx = x; xx < x + w; xx++) { m.set(xx, y, wallT); m.set(xx, y + h - 1, wallT); }
        for (int yy = y; yy < y + h; yy++) { m.set(x, yy, wallT); m.set(x + w - 1, yy, wallT); }
    }
    void hline(int x, int y, int w, u8 t) { fill(x, y, w, 1, t); }
    void vline(int x, int y, int h, u8 t) { fill(x, y, 1, h, t); }
    void set(int x, int y, u8 t) { m.set(x, y, t); }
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
    void zone(const char* name, int x, int y, int w, int h) {
        m.zones.push_back({name, {x, y, w, h}});
    }
    void spawn(f32 x, f32 y) { m.spawns.push_back({x, y}); }
    void building(const char* name, int x, int y, int w, int h, int roof, int region,
                  int openDay = 0) {
        Building b;
        b.name = name; b.x = x; b.y = y; b.w = w; b.h = h;
        b.roof = roof; b.region = region; b.openDay = openDay;
        m.buildings.push_back(b);
    }
    void roomOf(int bi, const char* rn, int x, int y, int w, int h) {
        m.buildings[bi].rooms.push_back({rn, x, y, w, h});
    }
    // Деревья/кусты по периметру блока (не на дорогах/дворах).
    void greenNoise(int x0, int y0, int w, int h, int trees, int bushes, u32 seed) {
        u32 s = seed ? seed : 12345;
        auto rnd = [&s]() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; };
        for (int i = 0; i < trees; i++) {
            int x = x0 + (int)(rnd() % (u32)w), y = y0 + (int)(rnd() % (u32)h);
            if (m.at(x, y) == T_GRASS) m.set(x, y, (i % 3) ? T_TREE : T_PINE);
        }
        for (int i = 0; i < bushes; i++) {
            int x = x0 + (int)(rnd() % (u32)w), y = y0 + (int)(rnd() % (u32)h);
            if (m.at(x, y) == T_GRASS) m.set(x, y, T_BUSH);
        }
    }
};

} // namespace

void World::build() {
    maps.clear();
    Map m;
    m.name = "Город";
    m.w = 200; m.h = 150;
    m.tiles.assign((size_t)m.w * m.h, T_GRASS);
    m.outdoor = true;
    m.lightBase = 0.95f;
    maps.push_back(m);
    Map& M = maps[0];
    B b{M};

    // ============ ДОРОГИ ============
    // Горизонтальные: северная (20..23), главная (62..65), малая (104..107).
    b.fill(0, 20, 200, 4, T_ROAD);
    b.fill(0, 18, 200, 2, T_SIDEWALK); b.fill(0, 24, 200, 2, T_SIDEWALK);
    b.fill(0, 62, 200, 4, T_ROAD);
    b.fill(0, 60, 200, 2, T_SIDEWALK); b.fill(0, 66, 200, 2, T_SIDEWALK);
    b.fill(0, 104, 200, 4, T_ROAD);
    b.fill(0, 102, 200, 2, T_SIDEWALK); b.fill(0, 108, 200, 2, T_SIDEWALK);
    // Вертикальные: западный проспект (46..49), восточный (140..143), Lindenstraße (176..179).
    b.fill(46, 0, 4, 150, T_ROAD);
    b.fill(44, 0, 2, 150, T_SIDEWALK); b.fill(50, 0, 2, 150, T_SIDEWALK);
    b.fill(140, 0, 4, 150, T_ROAD);
    b.fill(138, 0, 2, 150, T_SIDEWALK); b.fill(144, 0, 2, 150, T_SIDEWALK);
    b.fill(176, 26, 4, 124, T_ROAD);
    b.fill(174, 26, 2, 124, T_SIDEWALK); b.fill(180, 26, 2, 124, T_SIDEWALK);
    // Пешеходные переходы.
    b.fill(46, 62, 4, 4, T_CROSSWALK); b.fill(140, 62, 4, 4, T_CROSSWALK);
    b.fill(176, 104, 4, 4, T_CROSSWALK); b.fill(46, 104, 4, 4, T_CROSSWALK);
    b.fill(20, 62, 3, 4, T_CROSSWALK); b.fill(100, 62, 3, 4, T_CROSSWALK);
    // Лужи.
    b.set(28, 63, T_PUDDLE); b.set(29, 64, T_PUDDLE); b.set(120, 105, T_PUDDLE);

    // ============ КОЛЛЕДЖ (северо-запад) ============
    b.building("Колледж", 6, 26, 36, 30, 1, MAP_SCHOOL, 2);
    b.room(6, 26, 36, 30, T_FLOOR_TILE, T_WALL_BRICK);
    // Внутренние стены: коридор y=40..42 через всё здание.
    b.fill(7, 40, 34, 3, T_FLOOR_TILE);
    b.fill(7, 39, 34, 1, T_WALL_INNER); // верх коридора... стена между классами и коридором
    b.fill(7, 43, 34, 1, T_WALL_INNER);
    // Проёмы в стенах коридора.
    for (int px : {12, 22, 32}) { b.fill(px, 39, 2, 1, T_FLOOR_TILE); b.fill(px, 43, 2, 1, T_FLOOR_TILE); }
    // Классы (север): перегородки x=20, x=30.
    b.fill(20, 27, 1, 12, T_WALL_INNER); b.fill(30, 27, 1, 12, T_WALL_INNER);
    b.roomOf(0, "класс 1", 7, 27, 13, 12);
    b.roomOf(0, "класс 2", 21, 27, 9, 12);
    b.roomOf(0, "столовая", 31, 27, 10, 12);
    b.roomOf(0, "коридор", 7, 40, 34, 3);
    b.roomOf(0, "фойе", 7, 44, 34, 11);
    // Мебель классов.
    for (int r = 0; r < 3; r++) for (int c = 0; c < 3; c++) {
        b.fill(8 + c * 4, 29 + r * 3, 2, 1, T_DESK); b.set(8 + c * 4, 30 + r * 3, T_CHAIR);
    }
    for (int r = 0; r < 2; r++) for (int c = 0; c < 2; c++) {
        b.fill(22 + c * 4, 30 + r * 3, 2, 1, T_DESK); b.set(22 + c * 4, 31 + r * 3, T_CHAIR);
    }
    b.prop(PropKind::DeskSchool, 8, 29, "Парта", "класс", 2, 1);
    b.prop(PropKind::DeskSchool, 22, 30, "Парта", "класс", 2, 1);
    b.fill(8, 27, 4, 1, T_COUNTER); // доска/стол преподавателя
    b.set(14, 28, T_BOARD);
    // Столовая.
    b.fill(32, 28, 6, 1, T_COUNTER);
    b.prop(PropKind::ShopFood, 32, 28, "Столовая", "столовая", 6, 1);
    b.fill(33, 32, 3, 2, T_TABLE); b.fill(33, 35, 3, 2, T_TABLE);
    // Фойе: шкафчики, лестница (второй этаж — атмосфера).
    b.fill(8, 46, 10, 1, T_CABINET);
    b.prop(PropKind::Locker, 8, 46, "Шкафчик", "фойе", 10, 1);
    b.fill(38, 44, 3, 4, T_STAIRS);
    // Выход: проём в южной стене (двор колледжа).
    b.fill(20, 55, 4, 1, T_FLOOR_TILE);
    b.zone("колледж", 6, 26, 36, 30);
    b.zone("двор колледжа", 10, 56, 26, 8);
    // Двор колледжа.
    b.fill(10, 56, 26, 8, T_GRAVEL);
    b.set(12, 58, T_BENCH); b.set(34, 58, T_BENCH);
    b.set(22, 60, T_SIGN); // вывеска «Колледж»
    b.greenNoise(2, 26, 4, 28, 6, 4, 77);

    // ============ ПАРК (северо-восток) ============
    b.zone("парк", 56, 26, 78, 32);
    // Дорожки.
    b.fill(56, 40, 78, 2, T_GRAVEL);
    b.fill(94, 26, 2, 32, T_GRAVEL);
    b.fill(120, 26, 2, 32, T_GRAVEL);
    // Пруд.
    b.fill(100, 32, 12, 6, T_POND);
    b.fill(101, 33, 10, 4, T_POND);
    // Лавки, фонари, деревья.
    b.set(70, 38, T_BENCH); b.set(82, 44, T_BENCH); b.set(110, 30, T_BENCH);
    b.set(128, 38, T_BENCH); b.set(132, 44, T_BENCH);
    b.prop(PropKind::BenchSitting, 70, 38, "Сесть на лавку", "парк");
    b.prop(PropKind::BenchSitting, 110, 30, "Сесть на лавку", "парк");
    b.set(66, 44, T_LAMPPOST); b.set(104, 28, T_LAMPPOST); b.set(126, 52, T_LAMPPOST);
    b.greenNoise(58, 26, 76, 30, 34, 18, 4242);
    // Цветы.
    b.fill(62, 30, 4, 2, T_FLOWERS); b.fill(130, 30, 4, 2, T_FLOWERS);

    // ============ БИБЛИОТЕКА (центр, северная сторона) ============
    b.building("Библиотека", 56, 34, 24, 18, 1, MAP_LIBRARY, 2);
    b.room(56, 34, 24, 18, T_FLOOR_WOOD, T_WALL_BRICK);
    b.roomOf(1, "читальный зал", 57, 35, 22, 9);
    b.roomOf(1, "архив", 57, 45, 12, 6);
    b.fill(57, 44, 22, 1, T_WALL_INNER); // стена архива
    b.fill(60, 44, 2, 1, T_FLOOR_WOOD);   // проём
    b.prop(PropKind::ArchiveDoor, 60, 44, "Дверь в архив", "архив", 2, 1);
    for (int i = 0; i < 4; i++) b.fill(58, 36 + i * 2, 7, 1, T_SHELF);
    b.fill(68, 38, 4, 2, T_TABLE); b.fill(74, 38, 4, 2, T_TABLE);
    b.set(68, 40, T_CHAIR); b.set(74, 40, T_CHAIR);
    b.prop(PropKind::Generic, 68, 38, "Читальный стол", "читальный зал", 4, 2);
    b.fill(58, 46, 9, 1, T_SHELF); b.fill(58, 48, 9, 1, T_SHELF);
    b.prop(PropKind::Generic, 58, 46, "Стеллажи архива", "архив", 9, 1);
    b.fill(62, 51, 4, 1, T_FLOOR_WOOD); // выход на улицу
    b.zone("библиотека", 56, 34, 24, 18);

    // ============ ПОЛИКЛИНИКА (центр) ============
    b.building("Поликлиника", 86, 34, 28, 18, 1, MAP_CLINIC);
    b.room(86, 34, 28, 18, T_FLOOR_TILE, T_WALL);
    b.roomOf(2, "приёмная", 87, 35, 12, 16);
    b.roomOf(2, "кабинет", 101, 35, 12, 16);
    b.roomOf(2, "палата", 87, 35, 6, 8); // пролог
    b.fill(99, 35, 2, 16, T_WALL_INNER);
    b.fill(99, 41, 2, 2, T_FLOOR_TILE); // проём
    b.fill(87, 43, 12, 1, T_WALL_INNER); // палата
    b.fill(91, 43, 2, 1, T_FLOOR_TILE);
    b.fill(90, 36, 4, 1, T_COUNTER);
    b.prop(PropKind::Generic, 90, 36, "Регистратура", "приёмная", 4, 1);
    b.fill(88, 39, 3, 2, T_BED); b.fill(88, 41, 2, 1, T_SOFA);
    b.prop(PropKind::Bed, 88, 39, "Кровать (пролог)", "палата", 3, 2);
    b.fill(103, 37, 5, 1, T_DESK);
    b.prop(PropKind::Generic, 103, 37, "Стол врача", "кабинет", 5, 1);
    b.set(104, 38, T_CHAIR);
    b.fill(105, 51, 4, 1, T_FLOOR_TILE); // выход
    b.zone("поликлиника", 86, 34, 28, 18);

    // ============ УЧАСТОК (центр) ============
    b.building("Участок", 120, 34, 18, 18, 1, MAP_POLICE, 2);
    b.room(120, 34, 18, 18, T_FLOOR_CONC, T_WALL);
    b.roomOf(3, "приёмная", 121, 35, 16, 8);
    b.roomOf(3, "кабинеты", 121, 44, 16, 7);
    b.fill(121, 43, 16, 1, T_WALL_INNER);
    b.fill(127, 43, 2, 1, T_FLOOR_CONC);
    b.fill(123, 36, 6, 1, T_COUNTER);
    b.prop(PropKind::Generic, 123, 36, "Приёмная", "приёмная", 6, 1);
    b.fill(124, 39, 3, 1, T_SOFA);
    b.fill(123, 46, 8, 1, T_DESK); b.fill(133, 46, 4, 1, T_SHELF);
    b.prop(PropKind::Generic, 123, 46, "Стол дежурного", "кабинеты", 8, 1);
    b.fill(126, 51, 4, 1, T_FLOOR_CONC); // выход
    b.zone("участок", 120, 34, 18, 18);

    // ============ ГЛАВНАЯ УЛИЦА: МАГАЗИНЫ (южная сторона) ============
    // «Лилии»
    b.building("«Лилии»", 8, 70, 16, 14, 2, MAP_CENTER, 1);
    b.room(8, 70, 16, 14, T_FLOOR_WOOD, T_WALL_BRICK);
    b.roomOf(4, "цветочный", 9, 71, 14, 12);
    b.fill(10, 72, 10, 1, T_FLOWERPOT);
    b.fill(10, 74, 3, 1, T_COUNTER);
    b.prop(PropKind::FlowerShop, 10, 72, "Цветочный «Лилии»", "цветочный", 10, 1);
    b.pickup((int)Item::Flowers, 12, 76, "Взять цветы", "цветочный");
    b.fill(14, 83, 4, 1, T_FLOOR_WOOD); // выход
    b.zone("«Лилии»", 8, 70, 16, 14);
    // Пекарня
    b.building("Пекарня", 28, 70, 16, 14, 2, MAP_CENTER, 1);
    b.room(28, 70, 16, 14, T_FLOOR_WOOD, T_WALL_BRICK);
    b.roomOf(5, "зал", 29, 71, 14, 12);
    b.fill(30, 72, 9, 1, T_COUNTER);
    b.prop(PropKind::ShopFood, 30, 72, "Пекарня", "зал", 9, 1);
    b.set(38, 72, T_SINK);
    b.fill(31, 77, 4, 2, T_TABLE); b.set(31, 79, T_CHAIR);
    b.pickup((int)Item::Rope, 33, 75, "Взять верёвку", "зал");
    b.fill(34, 83, 4, 1, T_FLOOR_WOOD);
    b.zone("пекарня", 28, 70, 16, 14);
    // Книжный
    b.building("Книжный", 56, 70, 14, 14, 2, MAP_CENTER, 1);
    b.room(56, 70, 14, 14, T_FLOOR_CARPET, T_WALL_BRICK);
    b.roomOf(6, "зал", 57, 71, 12, 12);
    b.fill(58, 72, 9, 1, T_SHELF); b.fill(58, 75, 9, 1, T_SHELF);
    b.prop(PropKind::Generic, 58, 72, "Книжные полки", "зал", 9, 1);
    b.fill(61, 83, 4, 1, T_FLOOR_CARPET);
    b.zone("книжный", 56, 70, 14, 14);
    // Кафе
    b.building("Кафе", 76, 70, 16, 14, 2, MAP_CENTER, 1);
    b.room(76, 70, 16, 14, T_FLOOR_TILE, T_WALL_BRICK);
    b.roomOf(7, "зал", 77, 71, 14, 12);
    b.fill(78, 72, 5, 1, T_COUNTER);
    b.prop(PropKind::ShopFood, 78, 72, "Кафе", "зал", 5, 1);
    b.fill(80, 76, 3, 2, T_TABLE); b.fill(85, 76, 3, 2, T_TABLE);
    b.set(80, 78, T_CHAIR); b.set(85, 78, T_CHAIR);
    b.prop(PropKind::Piano, 88, 80, "Рояль", "зал");
    b.fill(82, 83, 4, 1, T_FLOOR_TILE);
    b.zone("кафе", 76, 70, 16, 14);
    // Магазин одежды
    b.building("Магазин одежды", 96, 70, 16, 14, 2, MAP_CENTER, 1);
    b.room(96, 70, 16, 14, T_FLOOR_TILE, T_WALL_BRICK);
    b.roomOf(8, "зал", 97, 71, 14, 12);
    b.fill(98, 72, 10, 1, T_SHELF);
    b.prop(PropKind::ShopClothes, 98, 72, "Магазин одежды", "зал", 10, 1);
    b.fill(102, 83, 4, 1, T_FLOOR_TILE);
    b.zone("магазин одежды", 96, 70, 16, 14);
    b.set(118, 72, T_LAMPPOST); b.set(30, 68, T_LAMPPOST); b.set(90, 68, T_LAMPPOST);
    b.set(24, 60, T_BIN); b.set(84, 60, T_BIN);

    // ============ ЖИЛОЙ РАЙОН (юг): ДОМА ============
    b.zone("двор", 0, 110, 150, 40);
    // Дом Келлеров (дом Яна).
    b.building("Дом Келлеров", 14, 112, 20, 20, 0, MAP_HOUSE);
    b.room(14, 112, 20, 20, T_FLOOR_WOOD, T_WALL_BRICK);
    b.roomOf(9, "кухня", 15, 113, 11, 8);
    b.roomOf(9, "спальня", 27, 113, 6, 8);
    b.roomOf(9, "прихожая", 15, 123, 18, 8);
    b.roomOf(9, "балкон", 27, 123, 6, 8);
    // Перегородки.
    b.fill(26, 113, 1, 8, T_WALL_INNER);
    b.fill(27, 121, 6, 1, T_WALL_INNER); // низ спальни
    b.fill(15, 121, 11, 1, T_WALL_INNER); // низ кухни
    b.fill(19, 121, 2, 1, T_FLOOR_WOOD);  // проём кухня-прихожая
    b.fill(26, 116, 1, 2, T_FLOOR_WOOD);  // проём кухня-спальня
    // Кухня.
    b.fill(15, 113, 7, 1, T_COUNTER);
    b.set(17, 113, T_SINK); b.set(21, 113, T_FRIDGE);
    b.prop(PropKind::Sink, 17, 113, "Раковина", "кухня");
    b.fill(18, 117, 4, 2, T_TABLE);
    b.set(17, 118, T_CHAIR); b.set(22, 118, T_CHAIR);
    b.pickup((int)Item::Knife, 16, 113, "Взять кухонный нож", "кухня");
    // Спальня.
    b.fill(27, 113, 3, 3, T_BED);
    b.prop(PropKind::Bed, 27, 113, "Спать", "спальня", 3, 3);
    b.fill(27, 117, 2, 1, T_DESK);
    b.prop(PropKind::OldPhone, 27, 117, "Коробка со старым телефоном", "спальня");
    b.prop(PropKind::Charger, 29, 117, "Зарядка", "спальня");
    b.prop(PropKind::PhotoBox, 28, 117, "Коробка со старыми фото", "спальня");
    b.fill(31, 113, 1, 3, T_WARDROBE);
    b.prop(PropKind::Wardrobe, 31, 113, "Гардероб", "спальня", 1, 3);
    b.fill(27, 119, 3, 1, T_BOARD);
    b.prop(PropKind::Board, 27, 119, "Доска улик", "спальня", 3, 1);
    // Прихожая.
    b.prop(PropKind::Mailbox, 15, 124, "Почтовый ящик", "прихожая");
    b.pickup((int)Item::Mop, 16, 127, "Взять швабру", "прихожая");
    b.pickup((int)Item::Bucket, 17, 127, "Взять ведро", "прихожая");
    b.fill(15, 126, 2, 1, T_WARDROBE);
    // Ванная (в прихожей).
    b.fill(30, 124, 3, 3, T_FLOOR_TILE);
    b.fill(30, 123, 4, 1, T_WALL_INNER); b.fill(33, 123, 1, 4, T_WALL_INNER);
    b.fill(30, 123, 3, 1, T_FLOOR_TILE); // проём
    b.set(31, 125, T_SINK);
    b.prop(PropKind::Shower, 32, 125, "Душ", "ванная");
    b.prop(PropKind::WashingMachine, 31, 126, "Стиральная машина", "ванная");
    b.prop(PropKind::Sink, 31, 125, "Раковина", "ванная");
    // Балкон.
    b.fill(27, 123, 6, 1, T_FLOOR_CONC);
    b.set(28, 124, T_FLOWERPOT); b.set(30, 124, T_FLOWERPOT); b.set(32, 124, T_FLOWERPOT);
    b.prop(PropKind::GraveFlowers, 28, 124, "Полить цветы", "балкон", 5, 1);
    b.prop(PropKind::Window, 32, 112, "Окно", "спальня");
    // Выход — проём в южной стене.
    b.fill(22, 131, 4, 1, T_FLOOR_WOOD);
    b.zone("дом Келлеров", 14, 112, 20, 20);

    // Дом Эмиля.
    b.building("Дом друга", 56, 112, 20, 18, 0, MAP_EMILHOUSE, 3);
    b.room(56, 112, 20, 18, T_FLOOR_WOOD, T_WALL_BRICK);
    b.roomOf(10, "гостиная", 57, 113, 18, 7);
    b.roomOf(10, "комната Эмиля", 57, 121, 11, 8);
    b.fill(57, 120, 18, 1, T_WALL_INNER);
    b.fill(62, 120, 2, 1, T_FLOOR_WOOD); // проём
    b.fill(58, 114, 4, 1, T_SOFA); b.fill(66, 115, 4, 2, T_TABLE);
    b.set(66, 117, T_CHAIR); b.set(69, 117, T_CHAIR);
    b.fill(58, 122, 3, 3, T_BED);
    b.prop(PropKind::Bed, 58, 122, "Кровать Эмиля", "комната Эмиля", 3, 3);
    b.fill(63, 122, 3, 1, T_DESK);
    b.prop(PropKind::Diary, 63, 122, "Стол Эмиля", "комната Эмиля", 3, 1);
    b.fill(67, 122, 1, 4, T_SHELF);
    b.prop(PropKind::Generic, 67, 122, "Полки", "комната Эмиля", 1, 4);
    b.prop(PropKind::Window, 56, 117, "Окно", "гостиная");
    b.fill(64, 129, 4, 1, T_FLOOR_WOOD); // выход
    b.zone("дом Эмиля", 56, 112, 20, 18);

    // Дом Кайла.
    b.building("Дом Кайла", 92, 112, 20, 18, 0, MAP_KYLEHOUSE, 1);
    b.room(92, 112, 20, 18, T_FLOOR_WOOD, T_WALL_BRICK);
    b.roomOf(11, "гостиная", 93, 113, 9, 16);
    b.roomOf(11, "комната Кайла", 103, 113, 8, 16);
    b.fill(102, 113, 1, 16, T_WALL_INNER);
    b.fill(102, 118, 1, 2, T_FLOOR_WOOD); // проём
    b.fill(94, 115, 3, 1, T_SOFA); b.fill(96, 120, 3, 2, T_TABLE);
    b.fill(94, 113, 2, 1, T_SHELF);
    b.fill(104, 114, 3, 3, T_BED);
    b.prop(PropKind::Bed, 104, 114, "Кровать Кайла", "комната Кайла", 3, 3);
    b.fill(108, 116, 2, 1, T_DESK);
    b.prop(PropKind::Window, 110, 113, "Окно", "комната Кайла");
    b.fill(100, 129, 4, 1, T_FLOOR_WOOD); // выход
    b.zone("дом Кайла", 92, 112, 20, 18);

    // Фоновые дома (входные, обжитые).
    b.building("Дом на Малой", 14, 88, 16, 12, 0, MAP_DISTRICT, 1);
    b.room(14, 88, 16, 12, T_FLOOR_WOOD, T_WALL_BRICK);
    b.roomOf(12, "гостиная", 15, 89, 14, 10);
    b.fill(16, 90, 4, 1, T_SOFA); b.fill(24, 92, 3, 2, T_TABLE);
    b.fill(20, 99, 3, 1, T_FLOOR_WOOD); // выход
    b.building("Дом у проспекта", 56, 88, 16, 12, 0, MAP_DISTRICT, 1);
    b.room(56, 88, 16, 12, T_FLOOR_WOOD, T_WALL_BRICK);
    b.roomOf(13, "гостиная", 57, 89, 14, 10);
    b.fill(58, 90, 3, 1, T_BED); b.fill(64, 93, 3, 2, T_TABLE);
    b.fill(62, 99, 3, 1, T_FLOOR_WOOD);
    b.building("Дом с садом", 92, 88, 16, 12, 0, MAP_DISTRICT, 1);
    b.room(92, 88, 16, 12, T_FLOOR_WOOD, T_WALL_BRICK);
    b.roomOf(14, "гостиная", 93, 89, 14, 10);
    b.fill(94, 91, 4, 1, T_SHELF); b.fill(100, 94, 3, 2, T_TABLE);
    b.fill(98, 99, 3, 1, T_FLOOR_WOOD);
    // Сады и двор.
    b.greenNoise(0, 84, 150, 20, 16, 12, 900);
    b.greenNoise(0, 132, 150, 18, 14, 10, 901);
    b.set(38, 116, T_BENCH); b.set(78, 116, T_BENCH);
    b.set(38, 112, T_LAMPPOST); b.set(78, 112, T_LAMPPOST); b.set(120, 112, T_LAMPPOST);
    b.fill(112, 118, 8, 5, T_GRAVEL); // площадка
    b.set(113, 119, T_CAR); b.set(117, 119, T_CAR);
    b.pickup((int)Item::Bat, 114, 121, "Взять биту", "площадка");
    b.zone("площадка", 112, 118, 8, 5);

    // ============ LINDENSTRASSE: ЛАРЁК И МЕМОРИАЛ ============
    b.zone("Lindenstraße", 146, 26, 54, 124);
    b.building("Ларёк", 162, 92, 12, 10, 3, MAP_LINDEN, 4);
    b.room(162, 92, 12, 10, T_PLANKS, T_WALL_INNER);
    b.roomOf(15, "зал ларька", 163, 93, 10, 8);
    b.fill(164, 94, 7, 1, T_COUNTER);
    b.prop(PropKind::Generic, 164, 94, "Прилавок", "зал ларька", 7, 1);
    b.prop(PropKind::KioskCam, 166, 93, "Камера ларька", "зал ларька");
    b.prop(PropKind::CorpseSpot, 167, 97, "Место у прилавка", "зал ларька");
    b.set(171, 98, T_CABINET); // кладовая
    b.prop(PropKind::Generic, 171, 98, "Кладовая", "зал ларька");
    b.fill(166, 101, 3, 1, T_PLANKS); // выход
    b.zone("ларёк", 162, 92, 12, 10);
    // Мемориал у стены ларька.
    b.set(160, 100, T_MEMORIAL);
    b.prop(PropKind::Memorial, 160, 100, "Мемориал", "Lindenstraße");
    b.fill(158, 98, 2, 2, T_FLOWERS);
    b.set(159, 97, T_PINE);
    b.set(172, 90, T_BENCH);
    b.prop(PropKind::BenchSitting, 172, 90, "Сесть на лавку", "Lindenstraße");
    b.set(158, 88, T_LAMPPOST); b.set(158, 110, T_LAMPPOST);
    // Дом на Lindenstraße (второстепенный).
    b.building("Старый дом", 150, 60, 18, 14, 2, MAP_LINDEN, 3);
    b.room(150, 60, 18, 14, T_FLOOR_WOOD, T_WALL_BRICK);
    b.roomOf(16, "зал", 151, 61, 16, 12);
    b.fill(152, 62, 4, 1, T_SHELF); b.fill(158, 65, 4, 2, T_TABLE);
    b.fill(157, 73, 3, 1, T_FLOOR_WOOD); // выход
    // Пекарня-склад у Lindenstraße? — просто озеленение.
    b.greenNoise(146, 26, 28, 60, 12, 8, 555);
    b.greenNoise(182, 26, 18, 120, 12, 8, 556);

    // ============ ГЛУБИНЫ (юго-восток, старый квартал) ============
    b.zone("Глубины", 152, 112, 48, 38);
    // Ограда квартала с проходом.
    b.fill(152, 112, 48, 1, T_HEDGE);
    b.fill(152, 149, 48, 1, T_HEDGE);
    b.fill(152, 112, 1, 38, T_HEDGE);
    b.fill(199, 112, 1, 38, T_HEDGE);
    b.fill(168, 112, 3, 1, T_GRASS); // проход
    // Старые дома-полуразвалины.
    b.building("Старый дом 1", 156, 118, 14, 12, 0, MAP_DEPTHS, 6);
    b.room(156, 118, 14, 12, T_PLANKS, T_WALL_BRICK);
    b.roomOf(17, "тёмная комната", 157, 119, 12, 10);
    b.fill(158, 121, 4, 1, T_TABLE); b.fill(164, 124, 1, 3, T_SHELF);
    b.fill(161, 129, 3, 1, T_PLANKS); // выход
    b.building("Глубокий дом", 176, 118, 18, 14, 0, MAP_DEPTHS, 6);
    b.room(176, 118, 18, 14, T_FLOOR_CARPET, T_WALL);
    b.roomOf(18, "глубокий дом", 177, 119, 16, 12);
    b.fill(180, 122, 5, 2, T_TABLE);
    b.set(181, 124, T_CHAIR);
    b.prop(PropKind::Generic, 180, 122, "Стол", "глубокий дом", 5, 2);
    b.fill(183, 131, 3, 1, T_FLOOR_CARPET); // выход
    b.fill(158, 136, 12, 6, T_FLOOR_CONC); // яма-фундамент
    b.set(160, 140, T_STAIRS);
    b.prop(PropKind::StairsDown, 160, 140, "Лестница вниз", "Глубины");
    b.greenNoise(152, 112, 48, 38, 10, 14, 777);
    b.set(172, 142, T_PINE); b.set(190, 120, T_PINE);

    // ============ ПРОЧЕЕ ============
    b.set(8, 44, T_LAMPPOST); b.set(52, 44, T_LAMPPOST); b.set(148, 44, T_LAMPPOST);
    b.set(8, 128, T_BIN); b.set(134, 128, T_BIN); b.set(174, 80, T_BIN);
    b.fill(126, 26, 2, 2, T_FLOWERS);
    // Спавн игрока — спальня Яна.
    b.spawn(28 * TILE, 116 * TILE);
}

int World::regionAt(f32 x, f32 y) const {
    const Map& m = maps[0];
    // Интерьеры зданий определяют регион.
    if (const Building* b = m.buildingAt(x, y)) return b->region;
    int tx = (int)(x / TILE), ty = (int)(y / TILE);
    // Открытые области.
    if (tx >= 152 && ty >= 112) return MAP_DEPTHS;
    if (tx >= 146) return MAP_LINDEN;
    if (tx >= 56 && tx < 134 && ty >= 26 && ty < 58) return MAP_PARK;
    if (tx < 54 && ty < 26) return MAP_SCHOOL; // окрестности колледжа
    if (ty >= 108) return MAP_DISTRICT;
    return MAP_CENTER;
}

Vec2 World::collide(int mapId, Vec2 pos, Vec2 size, Vec2 delta) const {
    (void)mapId;
    const Map& m = maps[0];
    Vec2 np = pos + delta;
    // Ось X.
    {
        f32 minX = np.x - size.x * 0.5f, maxX = np.x + size.x * 0.5f;
        f32 minY = pos.y - size.y * 0.5f, maxY = pos.y + size.y * 0.5f;
        int tx0 = (int)(minX / TILE), tx1 = (int)(maxX / TILE);
        int ty0 = (int)(minY / TILE), ty1 = (int)(maxY / TILE);
        for (int ty = ty0; ty <= ty1; ty++)
            for (int tx = tx0; tx <= tx1; tx++)
                if (m.solidAt(tx, ty)) {
                    if (delta.x > 0) np.x = std::min(np.x, tx * TILE - size.x * 0.5f - 0.01f);
                    else if (delta.x < 0) np.x = std::max(np.x, (tx + 1) * TILE + size.x * 0.5f + 0.01f);
                }
    }
    // Ось Y.
    {
        f32 minX = np.x - size.x * 0.5f, maxX = np.x + size.x * 0.5f;
        f32 minY = np.y - size.y * 0.5f, maxY = np.y + size.y * 0.5f;
        int tx0 = (int)(minX / TILE), tx1 = (int)(maxX / TILE);
        int ty0 = (int)(minY / TILE), ty1 = (int)(maxY / TILE);
        for (int ty = ty0; ty <= ty1; ty++)
            for (int tx = tx0; tx <= tx1; tx++)
                if (m.solidAt(tx, ty)) {
                    if (delta.y > 0) np.y = std::min(np.y, ty * TILE - size.y * 0.5f - 0.01f);
                    else if (delta.y < 0) np.y = std::max(np.y, (ty + 1) * TILE + size.y * 0.5f + 0.01f);
                }
    }
    return np;
}

bool World::lineOfSight(int mapId, Vec2 a, Vec2 b) const {
    (void)mapId;
    const Map& m = maps[0];
    f32 d = vdist(a, b);
    int steps = (int)(d / (TILE * 0.34f)) + 1;
    for (int i = 1; i < steps; i++) {
        f32 t = (f32)i / steps;
        Vec2 p = a + (b - a) * t;
        if (m.opaqueAt((int)(p.x / TILE), (int)(p.y / TILE))) return false;
    }
    return true;
}

f32 World::soundTransmission(int mapId, Vec2 a, Vec2 b) const {
    (void)mapId;
    const Map& m = maps[0];
    f32 d = vdist(a, b);
    int steps = (int)(d / (TILE * 0.5f)) + 1;
    f32 trans = 1.0f;
    for (int i = 1; i < steps; i++) {
        f32 t = (f32)i / steps;
        Vec2 p = a + (b - a) * t;
        if (m.opaqueAt((int)(p.x / TILE), (int)(p.y / TILE))) trans *= 0.72f;
    }
    return trans;
}

std::vector<Vec2> World::findPath(int mapId, Vec2 from, Vec2 to) const {
    (void)mapId;
    const Map& m = maps[0];
    int sx = (int)(from.x / TILE), sy = (int)(from.y / TILE);
    int gx = (int)(to.x / TILE), gy = (int)(to.y / TILE);
    if (sx == gx && sy == gy) return {};
    // Классический A* по 8-связной сетке с запретом угловых срезов.
    struct N { int x, y; f32 g, f; int px, py; };
    std::vector<int> came((size_t)m.w * m.h, -1);
    std::vector<f32> gScore((size_t)m.w * m.h, 1e9f);
    auto idx = [&](int x, int y) { return (size_t)y * m.w + x; };
    auto walkable = [&](int x, int y) {
        return x >= 0 && y >= 0 && x < m.w && y < m.h && !m.solidAt(x, y);
    };
    if (!walkable(gx, gy)) {
        // Ищем ближайшую проходимую клетку к цели.
        f32 best = 1e9f;
        for (int r = 1; r < 8; r++)
            for (int dy = -r; dy <= r; dy++)
                for (int dx = -r; dx <= r; dx++) {
                    int x = gx + dx, y = gy + dy;
                    if (!walkable(x, y)) continue;
                    f32 dd = (f32)(dx * dx + dy * dy);
                    if (dd < best) { best = dd; gx = x; gy = y; }
                }
    }
    if (!walkable(sx, sy)) {
        for (int r = 1; r < 8 && !walkable(sx, sy); r++)
            for (int dy = -r; dy <= r && !walkable(sx, sy); dy++)
                for (int dx = -r; dx <= r; dx++)
                    if (walkable(sx + dx, sy + dy)) { sx += dx; sy += dy; break; }
    }
    if (!walkable(sx, sy) || !walkable(gx, gy)) return {};
    std::vector<std::pair<f32, std::pair<int, int>>> open;
    gScore[idx(sx, sy)] = 0;
    open.push_back({0, {sx, sy}});
    const int DX[8] = {1, -1, 0, 0, 1, 1, -1, -1};
    const int DY[8] = {0, 0, 1, -1, 1, -1, 1, -1};
    bool found = false;
    while (!open.empty()) {
        std::pop_heap(open.begin(), open.end(), [](auto& a, auto& b) { return a.first > b.first; });
        auto [f, xy] = open.back();
        open.pop_back();
        int x = xy.first, y = xy.second;
        if (x == gx && y == gy) { found = true; break; }
        f32 g0 = gScore[idx(x, y)];
        for (int k = 0; k < 8; k++) {
            int nx = x + DX[k], ny = y + DY[k];
            if (!walkable(nx, ny)) continue;
            if (k >= 4 && (!walkable(x + DX[k], y) || !walkable(x, y + DY[k]))) continue;
            f32 cost = (k >= 4) ? 1.41421f : 1.0f;
            f32 g = g0 + cost;
            if (g < gScore[idx(nx, ny)]) {
                gScore[idx(nx, ny)] = g;
                came[idx(nx, ny)] = idx(x, y);
                f32 h = std::sqrt((f32)((nx - gx) * (nx - gx) + (ny - gy) * (ny - gy)));
                open.push_back({g + h, {nx, ny}});
                std::push_heap(open.begin(), open.end(), [](auto& a, auto& b) { return a.first > b.first; });
            }
        }
    }
    if (!found) return {};
    // Восстановление.
    std::vector<Vec2> path;
    int cx = gx, cy = gy;
    while (!(cx == sx && cy == sy)) {
        path.push_back(Vec2{(f32)(cx * TILE + TILE / 2), (f32)(cy * TILE + TILE / 2)});
        int prev = came[idx(cx, cy)];
        if (prev < 0) break;
        cx = prev % m.w;
        cy = prev / m.w;
    }
    std::reverse(path.begin(), path.end());
    return path;
}
