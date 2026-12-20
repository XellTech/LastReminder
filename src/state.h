// Игровое состояние: рассудок, улики, деяния, отношения, инвентарь, флаги.
// Структура соответствует разделу 16.2 геймдизайн-документа.
#pragma once
#include "common.h"

// --- Предметы ---
enum class Item {
    None = 0,
    Phone,        // смартфон Яна (часы, заметки, фото)
    OldPhone,     // старый телефон из коробки
    Knife, Bat, Bottle, Rope,   // предметы для действий
    Bucket, Mop,  // очищение
    Flowers,      // личное
    Photo, Diary, OfficerNote, DoctorNote, Article, EmilMessage, CameraShot, // материалы дела
    Uniform, Clothes, Food, HouseKeys, ArchiveKeys,
};

const char* itemName(Item it);
bool itemIsWeapon(Item it);
bool itemIsClue(Item it);

// --- Улики (девять осколков, раздел 10.1) ---
enum Clue : int {
    CLUE_EMIL_MESSAGE = 0, // 1. Сообщение Эмиля (старый телефон)
    CLUE_PHOTO,            // 2. Фото (сцена с матерью)
    CLUE_MEMORIAL,         // 3. Мемориал
    CLUE_DIARY,            // 4. Дневник Эмиля
    CLUE_TOMMY,            // 5. Слово Томми
    CLUE_OFFICER,          // 6. Записка офицера
    CLUE_MIRROR,           // 7. Зеркало (сцена с Кайлом)
    CLUE_DOCTOR,           // 8. Записка врача
    CLUE_ARTICLE,          // 9. Статья (архив библиотеки)
    CLUE_COUNT
};
const char* clueName(int c);

// --- Перемещение ---
enum class MoveMode { Walk, Run, Sneak, Observe, Hide };

// --- Внешность (раздел 7.5) ---
// Тир 5 — собранный вид ... тир 1 — предпаника.

// --- Моментальный рассудок: события (раздел 7.2) ---
namespace Tune {
    // Моментальный
    constexpr f32 MS_PANIC_SCENE = -50;
    constexpr f32 MS_KYLE_REJECT = -20;
    constexpr f32 MS_POLICE = -15;
    constexpr f32 MS_MISSED_SLEEP = -10;
    constexpr f32 MS_DARK_DEED = -10;
    constexpr f32 MS_WATCH_DECAY = -1.0f / 60.0f;  // в минуту
    constexpr f32 MS_CALM_REGEN = 2.0f / 10.0f;    // +2 за 10 игровых минут
    constexpr f32 MS_FLOWERS = 25;
    constexpr f32 MS_MIRA_JOY = 20;
    constexpr f32 MS_KYLE_CALM = 15;
    constexpr f32 MS_SUNRISE = 10;
    // Глобальный (раздел 7.3)
    constexpr f32 GS_DARK_DEED = -5;
    constexpr f32 GS_MURDER = -80;
    constexpr f32 GS_SCHOOL_DEBT = -2;
    constexpr f32 GS_SOCIAL_PROBLEM = -5;
    constexpr f32 GS_KYLE_PEACE = 3;
    constexpr f32 GS_CLEAN_LIVING = 4;
    constexpr f32 GS_CLINIC_LIE = 8;
    constexpr f32 GS_HONEST_HELP = 20;
    // Вода/очистка (раздел 11.2)
    constexpr int WATER_MAX = 100;
    constexpr int WATER_BODY = 20;
    constexpr int WATER_LAUNDRY = 20;
    constexpr int WATER_MOP = 20;
    // Одежда
    constexpr int WARDROBE_MAX = 2;
    constexpr int CLOTHES_PRICE = 25;
    // Ранения (раздел 11.5)
    constexpr int INJURY_DEFEAT = 5;
    // Школа (раздел 9)
    constexpr int MARKS_FOR_CALL = 3;
    constexpr int MIRA_ARC_CLOSE_DAYS = 3;
    // QTE (раздел 12.2)
    constexpr int QTE_STAGES = 4;
}

struct Note {
    int day = 0;
    int minutes = 0;
    std::string place;
    std::string who;
    std::string fact;
};

// Свидетель события (раздел 6.3).
struct WitnessFact {
    int npcId = -1;
    std::string action;   // "нападение", "фото", "дежурство", "кровь"
    int day = 0, minutes = 0;
    int mapId = 0;
    bool sawAction = false;   // видел само действие
    bool sawPlace = false;    // видел место события
    bool sawAftermath = false;// видел только последствия
};

// Финальная позиция Кайла (раздел 8.3).
enum class KyleFinal { Unknown, Stayed, Scared, Surprised, Leaving };

struct PlayerState {
    // Время
    int day = 0;              // 0 пролог ... 10 финал
    f32 minutes = 8 * 60;     // игровые минуты (0..1440)
    bool prologue = true;

    // Положение
    int mapId = 1;            // MAP_HOUSE
    Vec2 pos{64, 200};
    Vec2 facing{0, 1};
    MoveMode mode = MoveMode::Walk;
    f32 speedMul = 1.0f;

    // Рассудок (внутренние 0..100; игроку числа не показываются)
    f32 momSan = 78;
    f32 globSan = 72;
    f32 panicCooldown = 0;    // минут игрового времени
    f32 panicTimer = 0;       // таймер кат-сцены паники (секунды)
    bool inPanic = false;

    // Тело и одежда (раздел 11.2/11.3): тело != одежда != пол
    bool bodyClean = true;
    bool clothesClean = true;
    int waterBucket = Tune::WATER_MAX;
    int waterShower = Tune::WATER_MAX;
    std::vector<Vec2> floorStains; // в текущей карте (мировые точки)
    int stainMap = -1;

    // Инвентарь
    std::vector<Item> inventory;
    Item held = Item::None;
    int money = 40;
    std::vector<Item> wardrobe; // запасные комплекты (макс. 2)
    int clothesSetsShop = 3;    // конечный запас магазина

    // Улики и доска
    std::array<bool, CLUE_COUNT> clues{};
    bool analysisDone = false;

    // Заметки
    std::vector<Note> notes;
    bool oldPhoneCharged = false;
    bool oldPhoneRead = false;

    // Деяния (раздел 16.2)
    int peacefulActs = 0;
    int stalkerActs = 0;
    bool murderDone = false;
    bool murderAttempt = false;
    bool victimEscaped = false;
    std::vector<WitnessFact> witnesses;

    // Кайл (раздел 8.3)
    f32 kyleCloseness = 12;
    f32 kyleFear = 6;
    bool kyleKnowsTruth = false;
    int kyleDistance = 1;      // 1 вежливая ... 4 блокировка
    KyleFinal kyleFinal = KyleFinal::Unknown;
    bool kyleMetToday = false;
    int kyleQuietDays = 0;     // дни без давления
    int messagesToKyleToday = 0;

    // Друзья (0..3)
    int mira = 1, werner = 0, tommy = 0;
    bool miraArcClosed = false;
    bool wernerKey = false;
    bool tommySpoke = false;
    bool tommyPathClosed = false;
    int tommyVisits = 0;

    // Школа (раздел 9)
    int schoolMarks = 0;
    int schoolMissStreak = 0;
    int schoolDaysAttended = 0;
    bool schoolCalledHome = false;

    // Семья
    bool parentsTalked = false;
    bool mailRead = false;
    bool photoSceneDone = false;
    bool gotPhoto = false;

    // Клиника
    int clinicVisits = 0;
    int clinicLies = 0;

    // Прочие узлы
    bool boxGivenDay1 = false;
    bool kyleEncounterDone = false;
    bool kyleApproachDone = false;
    bool departureAnnounced = false;
    bool oneTimeEvent7Done = false;
    int morningsDone = 0;

    // Цветы (ритуал: раз в слот утро/вечер)
    bool flowersMorning = false;
    bool flowersEvening = false;

    // Город (раздел 8.1)
    int cityRep = 0;           // 0 сострадание, 1 подозрительность, 2 открытый страх
    bool candlesAtMemorial = false;
    int policePressure = 0;    // 0..3
    bool policeVisited = false;

    // Глубины
    bool depthsOpen = false;

    // Скрытность/бой
    bool hidden = false;
    int injuries = 0;          // ранения Яна

    // Звук/погода
    f32 rain = 0;              // 0..1

    int cluesFound() const {
        int n = 0;
        for (bool c : clues) if (c) n++;
        return n;
    }
    bool allClues() const { return cluesFound() == CLUE_COUNT; }

    // «Чистая жизнь»: мирные дни подряд.
    int cleanDays = 0;

    // Тир внешности по моментальному рассудку (7.5).
    int appearanceTier() const {
        if (momSan >= 80) return 5;
        if (momSan >= 60) return 4;
        if (momSan >= 40) return 3;
        if (momSan >= 20) return 2;
        return 1;
    }
};

// Обрезка возможностей (раздел 7.4): что доступно по глобальному рассудку.
struct SanityGate {
    static bool helpAvailable(const PlayerState& p) { return p.globSan >= 40; }
    static bool helpStable(const PlayerState& p) { return p.globSan >= 70; }
    static bool darkOptions(const PlayerState& p) { return p.globSan <= 39; }
    static bool darkMenu(const PlayerState& p) { return p.globSan <= 19; }
    // «Нападение»: навязчивая мысль при <=60, устойчивая опция при <=40.
    static bool attackThought(const PlayerState& p) { return p.globSan <= 60; }
    static bool attackOption(const PlayerState& p) { return p.globSan <= 40; }
};
