// NPC: расписания, поиск пути, восприятие (зрение/слух), реакции.
#pragma once
#include "world.h"
#include "state.h"

enum class NpcClass : u8 { Bold, Adult, Normal, Quiet }; // §12.3
enum class NpcRole : u8 {
    Background, Kyle, Mira, Werner, Tommy, Ruta,
    Mother, Father, Officer, Doctor, EmilMother, EmilFather,
    Baker, Killer, Teacher
};

struct NpcDef {
    const char* name;
    NpcRole role;
    NpcClass cls;
    Color skin, hair, shirt, pants;
    struct Anchor { int mapId; f32 x, y; int fromMin, toMin; };
    std::vector<Anchor> anchors;
};

struct Npc {
    int id = 0;
    std::string name;
    NpcRole role = NpcRole::Background;
    NpcClass cls = NpcClass::Normal;
    Color skin, hair, shirt, pants;
    int mapId = 0;
    Vec2 pos{0, 0};
    Vec2 facing{0, 1};
    f32 animPhase = 0;
    f32 speed = 42;

    // План дня
    struct PlanEntry {
        int minutes = 0;
        int mapId = 0;
        Vec2 pos{0, 0};
        std::string what;
    };
    std::vector<PlanEntry> plan;
    int planIdx = 0;

    // Навигация
    std::vector<Vec2> path;
    size_t pathIdx = 0;
    Vec2 target{0, 0};
    int wantMap = -1;       // цель на другой карте

    // Задача
    enum Task : u8 { Idle, GoTo, Investigate, Flee, Fight, GoHome, Freeze };
    Task task = Idle;
    f32 taskTimer = 0;
    Vec2 taskPos{0, 0};

    // Восприятие
    bool seesPlayer = false;
    f32 noticeLevel = 0;     // 0..1, накопление взгляда
    int alertLevel = 0;      // 0 спокоен, 1 насторожен, 2 тревога
    f32 lookDirAngle = 0;    // радианы, куда смотрит

    // Социальное
    f32 mood = 0.5f;         // 0..1
    int knowledge = 0;       // биты фактов (о смерти Эмиля и пр.)

    bool alive = true;
    bool isVictim = false;
    int wounds = 0;
    bool fleeingVictim = false;

    Vec2 homePos{0, 0};
    int homeMap = 0;

    // Кэш скорости движения
    f32 moveTimer = 0;
};

// Событие звука в мире (для слуха NPC и аудио).
struct WorldSound {
    Vec2 pos;
    int mapId = 0;
    f32 radius = 0;        // базовый радиус (в тайлах)
    f32 loudness = 1.0f;
    enum Kind : u8 { Scream, Steps, Run, Door, Fight, Impact, Alarm, Call } kind = Steps;
};

class NpcSystem {
public:
    void init();                     // создать NPC из определений
    void planDay(int day, Rng& rng); // утренний план
    void update(f32 dtGameSec, int nowMin, int day, Rng& rng);
    std::vector<Npc>& all() { return npcs; }
    Npc* byRole(NpcRole r);
    Npc* byId(int id);

    // Восприятие: считает, кто видит игрока (вызывается из Game).
    void updatePerception(Vec2 playerPos, int playerMap, MoveMode playerMode, bool playerHidden);
    // Распространение звука: кто слышал и как реагирует.
    // Возвращает список id NPC, которые услышали.
    std::vector<int> propagateSound(const WorldSound& snd);

    // Независимые очевидцы Яна в текущем месте (для §12.4).
    int countWitnessesAt(int mapId, Vec2 pos, f32 radius, int excludeA, int excludeB) const;

    const NpcDef& def(int i) const { return defs[i]; }
    int defCount() const { return (int)defs.size(); }

private:
    std::vector<Npc> npcs;
    std::vector<NpcDef> defs;
    void moveAlongPath(Npc& n, f32 dt);
    void ensurePath(Npc& n, Vec2 to);
    void handleTask(Npc& n, f32 dt, int nowMin, Rng& rng);
};

extern NpcSystem g_npcs;
