// Ядро игры: время, движение, действия, рассудок, насилие/QTE, свидетели.
#pragma once
#include "world.h"
#include "npc.h"
#include "dialogue.h"
#include "render.h"
#include "audio.h"
#include "platform.h"
#include <memory>

// Режим интерфейса.
enum class UiMode {
    Title, Warning, Field, Novel, Phone, Inventory, Board,
    Pause, QTE, Panic, Ending, Defeat, Analysis
};

// Состояние борьбы (§12.2: четыре стадии QTE).
struct Struggle {
    bool active = false;
    int stage = 0;          // 0 захват, 1 удержание, 2 второй удар, 3 завершение
    f32 windowPos = 0;      // положение «окна» 0..1
    f32 windowWidth = 0.22f;// зависит от моментального рассудка
    f32 stageT = 0;
    bool awaitingPress = false;
    bool success = false;
    bool failed = false;
    int victimId = -1;
    f32 noiseAccum = 0;
    std::string hintText;
};

class Game {
public:
    // --- Жизненный цикл ---
    void init(bool freshStart);
    void update(f32 dt, const Input& in);
    void draw(Renderer& r);
    void startNewDay(int day);

    // --- Данные ---
    PlayerState p;
    Rng rng{20260521};
    DlgRunner dlg;
    UiMode ui = UiMode::Title;
    int titleMenuSel = 0;
    int warningPage = 0;
    int phoneTab = 0;       // 0 часы, 1 заметки, 2 сообщения, 3 фото
    int invSel = 0;
    int pauseSel = 0;
    int endingIndex = -1;
    std::string endingKey;
    UiMode novelReturn = UiMode::Field; // куда вернуться после новеллы

    // --- Время ---
    void advanceTime(f32 gameMinutes);
    int nowMinutes() const { return (int)p.minutes; }
    std::string clockStr() const { return minutesToClock((int)p.minutes); }

    // --- Рассудок (§7) ---
    void addMom(f32 v);
    void addGlob(f32 v);
    void triggerPanic();

    // --- Действия (§6.2) ---
    void tryInteract();
    void tryAttack();
    void tryCryForHelp();
    void toggleHide();
    void useHeldItem();
    void waterFlowers();
    void doCleaning(PropKind kind);
    void talkTo(Npc& n);
    void observeArea();

    // --- Насилие (§12) ---
    void startStruggle(int victimId);
    void updateStruggle(f32 dt, const Input& in);
    void resolveStruggle();
    void onScream(Vec2 pos, f32 loudness);
    void checkPoliceScene();

    // --- Свидетели (§6.3) ---
    void recordWitnesses(const std::string& action, bool sawAction);

    // --- Сюжет ---
    void storyTick(f32 dt);
    void morningScene();
    void eveningCheck();
    void finalCheck();
    void playEnding(const char* key);
    void startDialogue(const Dialogue& d);
    bool sceneBusy() const;

    // --- Сохранение ---
    bool saveTo(const char* path) const;
    bool loadFrom(const char* path);
    std::string saveDir() const;

    // --- Вспомогательное ---
    bool isNight() const { return p.minutes >= 20 * 60 || p.minutes < 6 * 60 + 30; }
    f32 dayLight() const;
    void emitFootstep();
    Vec2 playerPos() const { return p.pos; }
    int playerMap() const { return p.mapId; }

    // Внутреннее состояние кадра
    f32 fade = 0;
    std::string fadeCmd;
    f32 promptT = 0;
    std::string promptText;
    Struggle struggle;
    f32 observeT = 0;
    f32 hiddenT = 0;
    f32 stepT = 0;
    f32 musicCalm = 1, musicTension = 0;
    bool paused = false;
    std::string message;    // краткая строка-обратная связь (не напоминание!)
    f32 messageT = 0;
    int day7HourDone = 0;
    bool kyleWasNear = false;
    f32 lastQteHint = 0;
    std::vector<std::string> endingLog;

    // Триггеры сюжета срабатывают один раз
    std::vector<std::string> firedTriggers;
    bool triggerFired(const std::string& id) const;
    void markTrigger(const std::string& id);

    // Бесшовный мир: плавные переходы (крыши и маска видимости комнаты)
    std::vector<f32> roofFade;                 // 1 = крыша видна, 0 = игрок внутри
    f32 maskX = 0, maskY = 0, maskW = 0, maskH = 0; // скользящая маска комнаты
    Vec2 walkVel{0, 0};                        // сглаженная скорость ходьбы
    const void* lastBuilding = nullptr;        // где были в прошлом кадре (флейворы)
};

extern Game g_game;
