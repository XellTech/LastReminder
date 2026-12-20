// NPC: определения персонажей, расписания, движение, восприятие, реакции.
#include "npc.h"
#include "audio.h"

NpcSystem g_npcs;

namespace {
// Точки-якоря задаются в тайлах, конвертируются в мир.
inline Vec2 tw(f32 tx, f32 ty) { return {tx * TILE + TILE / 2.0f, ty * TILE + TILE / 2.0f}; }

const Color SKIN1{232, 196, 168, 255}, SKIN2{214, 172, 140, 255}, SKIN3{188, 142, 112, 255};
const Color HAIR_DARK{48, 38, 34, 255}, HAIR_BROWN{96, 64, 42, 255}, HAIR_BLOND{196, 164, 96, 255};
const Color HAIR_RED{140, 72, 48, 255}, HAIR_GRAY{168, 168, 172, 255};
} // namespace

void NpcSystem::init() {
    defs.clear();
    npcs.clear();

    // --- Ключевые персонажи (расписания — §5.3) ---
    {
        NpcDef d{"Кайл", NpcRole::Kyle, NpcClass::Normal, SKIN1, HAIR_BROWN, {70, 88, 130, 255}, {52, 54, 66, 255}};
        d.anchors = {
            {MAP_KYLEHOUSE, 10, 8, 7 * 60, 9 * 60 + 30},
            {MAP_SCHOOL, 20, 8, 10 * 60, 13 * 60},
            {MAP_CENTER, 22, 15, 13 * 60 + 30, 16 * 60},
            {MAP_KYLEHOUSE, 10, 8, 17 * 60, 23 * 60},
        };
        defs.push_back(d);
    }
    {
        NpcDef d{"Мира", NpcRole::Mira, NpcClass::Bold, SKIN1, HAIR_DARK, {196, 84, 96, 255}, {64, 52, 74, 255}};
        d.anchors = {
            {MAP_SCHOOL, 10, 8, 8 * 60, 15 * 60},
            {MAP_LIBRARY, 18, 8, 15 * 60 + 30, 17 * 60},
            {MAP_DISTRICT, 20, 27, 17 * 60 + 30, 23 * 60},
        };
        defs.push_back(d);
    }
    {
        NpcDef d{"Вернер", NpcRole::Werner, NpcClass::Normal, SKIN2, HAIR_GRAY, {96, 84, 64, 255}, {56, 56, 60, 255}};
        d.anchors = {
            {MAP_LIBRARY, 20, 10, 9 * 60, 17 * 60},
        };
        defs.push_back(d);
    }
    {
        NpcDef d{"Томми", NpcRole::Tommy, NpcClass::Quiet, SKIN1, HAIR_DARK, {80, 120, 88, 255}, {60, 58, 52, 255}};
        d.anchors = {
            {MAP_DISTRICT, 22, 33, 7 * 60, 14 * 60 + 30},
            {MAP_CENTER, 6, 7, 15 * 60, 22 * 60},
        };
        defs.push_back(d);
    }
    {
        NpcDef d{"Рута", NpcRole::Ruta, NpcClass::Adult, SKIN2, HAIR_RED, {120, 148, 96, 255}, {66, 60, 52, 255}};
        d.anchors = {
            {MAP_CENTER, 20, 6, 9 * 60, 18 * 60},
        };
        defs.push_back(d);
    }
    {
        NpcDef d{"Мать", NpcRole::Mother, NpcClass::Normal, SKIN1, HAIR_BROWN, {140, 110, 150, 255}, {60, 56, 64, 255}};
        d.anchors = {
            {MAP_HOUSE, 6, 6, 7 * 60, 12 * 60},
            {MAP_CENTER, 34, 27, 12 * 60 + 30, 13 * 60 + 30},
            {MAP_HOUSE, 6, 6, 14 * 60, 23 * 60},
        };
        defs.push_back(d);
    }
    {
        NpcDef d{"Отец", NpcRole::Father, NpcClass::Normal, SKIN2, HAIR_DARK, {78, 86, 102, 255}, {52, 54, 60, 255}};
        d.anchors = {
            {MAP_HOUSE, 12, 8, 7 * 60, 8 * 60 + 30},
            {MAP_CENTER, 33, 28, 9 * 60, 18 * 60},
            {MAP_HOUSE, 12, 8, 19 * 60, 23 * 60},
        };
        defs.push_back(d);
    }
    {
        NpcDef d{"Офицер", NpcRole::Officer, NpcClass::Adult, SKIN1, HAIR_DARK, {60, 72, 110, 255}, {48, 52, 68, 255}};
        d.anchors = {
            {MAP_POLICE, 6, 8, 9 * 60, 15 * 60},
            {MAP_CENTER, 26, 22, 15 * 60 + 30, 16 * 60},
        };
        defs.push_back(d);
    }
    {
        NpcDef d{"Врач", NpcRole::Doctor, NpcClass::Normal, SKIN1, HAIR_GRAY, {220, 220, 224, 255}, {66, 66, 72, 255}};
        d.anchors = {
            {MAP_CLINIC, 21, 8, 9 * 60, 16 * 60},
        };
        defs.push_back(d);
    }
    {
        NpcDef d{"Мать Эмиля", NpcRole::EmilMother, NpcClass::Quiet, SKIN2, HAIR_BROWN, {120, 104, 116, 255}, {58, 54, 60, 255}};
        d.anchors = {
            {MAP_EMILHOUSE, 10, 13, 10 * 60, 16 * 60},
        };
        defs.push_back(d);
    }
    {
        NpcDef d{"Отец Эмиля", NpcRole::EmilFather, NpcClass::Quiet, SKIN2, HAIR_GRAY, {84, 88, 96, 255}, {56, 58, 62, 255}};
        d.anchors = {
            {MAP_EMILHOUSE, 14, 14, 10 * 60, 16 * 60},
        };
        defs.push_back(d);
    }
    {
        NpcDef d{"Пекарь", NpcRole::Baker, NpcClass::Adult, SKIN3, HAIR_DARK, {172, 120, 72, 255}, {62, 58, 50, 255}};
        d.anchors = {
            {MAP_CENTER, 33, 7, 6 * 60, 11 * 60},
            {MAP_CENTER, 18, 28, 11 * 60 + 30, 12 * 60},
            {MAP_CENTER, 33, 7, 12 * 60 + 30, 18 * 60},
        };
        defs.push_back(d);
    }
    {
        NpcDef d{"Учитель", NpcRole::Teacher, NpcClass::Adult, SKIN1, HAIR_GRAY, {110, 102, 92, 255}, {58, 56, 52, 255}};
        d.anchors = {
            {MAP_SCHOOL, 29, 6, 8 * 60, 15 * 60},
        };
        defs.push_back(d);
    }
    // Убийца: только Глубины (§1.5 / §4.2).
    {
        NpcDef d{"Мужчина в кепке", NpcRole::Killer, NpcClass::Bold, SKIN2, HAIR_DARK, {46, 48, 52, 255}, {40, 42, 46, 255}};
        d.anchors = {
            {MAP_DEPTHS, 32, 19, 0, 24 * 60},
        };
        defs.push_back(d);
    }

    // --- Фоновые жители ---
    struct Bg { const char* name; int mapA, ax, ay, aFrom, aTo; int mapB, bx, by, bFrom, bTo; NpcClass cls; Color hair; };
    static const Bg bgs[] = {
        {"Сосед", MAP_DISTRICT, 12, 16, 7 * 60, 9 * 60, MAP_CENTER, 20, 15, 9 * 60 + 30, 18 * 60, NpcClass::Normal, HAIR_DARK},
        {"Соседка", MAP_DISTRICT, 20, 15, 7 * 60, 10 * 60, MAP_PARK, 12, 15, 10 * 60 + 30, 17 * 60, NpcClass::Normal, HAIR_BROWN},
        {"Старик", MAP_DISTRICT, 15, 32, 8 * 60, 12 * 60, MAP_PARK, 20, 20, 12 * 60 + 30, 18 * 60, NpcClass::Quiet, HAIR_GRAY},
        {"Школьница", MAP_SCHOOL, 12, 8, 8 * 60, 15 * 60, MAP_CENTER, 18, 30, 15 * 60 + 30, 18 * 60, NpcClass::Bold, HAIR_BLOND},
        {"Школьник", MAP_SCHOOL, 16, 8, 8 * 60, 15 * 60, MAP_DISTRICT, 44, 30, 15 * 60 + 30, 20 * 60, NpcClass::Normal, HAIR_DARK},
        {"Уборщица", MAP_SCHOOL, 30, 15, 9 * 60, 14 * 60, MAP_DISTRICT, 8, 15, 14 * 60 + 30, 17 * 60, NpcClass::Quiet, HAIR_GRAY},
        {"Охранник", MAP_CENTER, 46, 16, 8 * 60, 20 * 60, MAP_CENTER, 10, 15, 20 * 60, 22 * 60, NpcClass::Adult, HAIR_DARK},
        {"Курьер", MAP_CENTER, 26, 17, 9 * 60, 18 * 60, MAP_DISTRICT, 33, 20, 18 * 60 + 30, 21 * 60, NpcClass::Bold, HAIR_BROWN},
        {"Продавщица", MAP_CENTER, 34, 28, 9 * 60, 18 * 60, MAP_DISTRICT, 22, 16, 18 * 60 + 30, 21 * 60, NpcClass::Normal, HAIR_RED},
        {"Пара", MAP_PARK, 24, 18, 16 * 60, 20 * 60, MAP_CENTER, 20, 30, 20 * 60 + 30, 22 * 60, NpcClass::Normal, HAIR_BLOND},
        {"Садовник", MAP_PARK, 8, 8, 8 * 60, 16 * 60, MAP_DISTRICT, 52, 35, 16 * 60 + 30, 19 * 60, NpcClass::Adult, HAIR_GRAY},
        {"Водитель", MAP_DISTRICT, 55, 36, 7 * 60, 10 * 60, MAP_CENTER, 42, 15, 10 * 60 + 30, 19 * 60, NpcClass::Normal, HAIR_DARK},
        {"Студент", MAP_LIBRARY, 18, 8, 10 * 60, 16 * 60, MAP_CENTER, 18, 30, 16 * 60 + 30, 20 * 60, NpcClass::Normal, HAIR_BROWN},
        {"Сосед-алкоголик", MAP_DISTRICT, 44, 32, 12 * 60, 22 * 60, MAP_DISTRICT, 20, 20, 22 * 60, 23 * 60, NpcClass::Quiet, HAIR_DARK},
        {"Девочка", MAP_DISTRICT, 54, 34, 10 * 60, 13 * 60, MAP_SCHOOL, 12, 18, 13 * 60 + 30, 15 * 60, NpcClass::Normal, HAIR_BLOND},
        {"Мужчина у ларька", MAP_CENTER, 8, 12, 9 * 60, 12 * 60, MAP_LINDEN, 16, 12, 12 * 60 + 30, 17 * 60, NpcClass::Normal, HAIR_DARK},
    };
    int id = (int)defs.size();
    for (const Bg& b : bgs) {
        NpcDef d;
        d.name = b.name;
        d.role = NpcRole::Background;
        d.cls = b.cls;
        d.skin = (id % 2) ? SKIN1 : SKIN2;
        d.hair = b.hair;
        d.shirt = {110, 110, 130, 255};
        d.pants = {60, 60, 66, 255};
        d.anchors = {
            {b.mapA, (f32)b.ax, (f32)b.ay, b.aFrom, b.aTo},
            {b.mapB, (f32)b.bx, (f32)b.by, b.bFrom, b.bTo},
        };
        defs.push_back(d);
        id++;
    }

    // Создаём NPC.
    for (int i = 0; i < (int)defs.size(); i++) {
        Npc n;
        n.id = i;
        n.name = defs[i].name;
        n.role = defs[i].role;
        n.cls = defs[i].cls;
        n.skin = defs[i].skin;
        n.hair = defs[i].hair;
        n.shirt = defs[i].shirt;
        n.pants = defs[i].pants;
        if (!defs[i].anchors.empty()) {
            n.mapId = defs[i].anchors[0].mapId;
            n.pos = tw(defs[i].anchors[0].x, defs[i].anchors[0].y);
            n.homeMap = n.mapId;
            n.homePos = n.pos;
        }
        n.speed = 38 + (i % 5) * 3.5f;
        npcs.push_back(n);
    }
}

Npc* NpcSystem::byRole(NpcRole r) {
    for (auto& n : npcs) if (n.role == r) return &n;
    return nullptr;
}
Npc* NpcSystem::byId(int id) {
    if (id < 0 || id >= (int)npcs.size()) return nullptr;
    return &npcs[id];
}

void NpcSystem::planDay(int day, Rng& rng) {
    (void)day;
    for (int i = 0; i < (int)npcs.size(); i++) {
        Npc& n = npcs[i];
        const NpcDef& d = defs[i];
        n.plan.clear();
        n.planIdx = 0;
        n.path.clear();
        n.pathIdx = 0;
        n.task = Npc::Idle;
        for (int ai = 0; ai < (int)d.anchors.size(); ai++) {
            const auto& a = d.anchors[ai];
            int jitter = rng.range(-18, 18);
            Npc::PlanEntry e;
            e.minutes = clampi(a.fromMin + jitter, 6 * 60, 22 * 60 + 50);
            e.mapId = a.mapId;
            e.pos = tw(a.x, a.y);
            e.what = "якорь";
            // Привычные остановки между якорями (§5.3: 1–3 привычные остановки).
            if (ai > 0 && rng.chance(0.6f)) {
                Npc::PlanEntry h = e;
                h.minutes = (n.plan.empty() ? e.minutes : (n.plan.back().minutes + e.minutes) / 2) + rng.range(-10, 10);
                h.mapId = e.mapId;
                // Случайная точка рядом с маршрутом (слегка смещённая).
                h.pos = e.pos + Vec2{(f32)rng.range(-80, 80), (f32)rng.range(-80, 80)};
                h.what = "привычка";
                if (h.minutes < e.minutes) n.plan.push_back(h);
            }
            n.plan.push_back(e);
        }
        std::sort(n.plan.begin(), n.plan.end(),
                  [](const Npc::PlanEntry& a, const Npc::PlanEntry& b) { return a.minutes < b.minutes; });
    }
}

void NpcSystem::ensurePath(Npc& n, Vec2 to) {
    n.path = g_world.findPath(n.mapId, n.pos, to);
    n.pathIdx = 0;
    n.target = to;
}

void NpcSystem::moveAlongPath(Npc& n, f32 dt) {
    if (n.pathIdx >= n.path.size()) return;
    Vec2 wp = n.path[n.pathIdx];
    Vec2 d = wp - n.pos;
    f32 dist = d.len();
    f32 step = n.speed * dt * (n.task == Npc::Flee ? 1.8f : (n.task == Npc::Investigate ? 1.15f : 1.0f));
    if (n.wounds > 0) step *= (1.0f - 0.12f * n.wounds);
    if (dist <= step || dist < 1.0f) {
        n.pos = wp;
        n.pathIdx++;
    } else {
        Vec2 dir = d.norm();
        Vec2 np = g_world.collide(n.mapId, n.pos, {10, 6}, dir * step);
        n.pos = np;
        n.facing = dir;
        n.lookDirAngle = std::atan2(dir.y, dir.x);
        n.animPhase += dt * 1.6f * (step / 30.0f);
    }
}

void NpcSystem::handleTask(Npc& n, f32 dt, int nowMin, Rng& rng) {
    (void)nowMin;
    switch (n.task) {
    case Npc::Investigate: {
        n.taskTimer -= dt;
        if (vdist(n.pos, n.taskPos) < TILE * 1.4f) {
            // Осмотр (10 сек), взгляд по сторонам.
            n.lookDirAngle += dt * 1.7f;
            n.animPhase += dt * 0.2f;
        }
        if (n.taskTimer <= 0) {
            n.task = Npc::GoTo;
            n.path.clear();
        }
        break;
    }
    case Npc::Flee: {
        n.taskTimer -= dt;
        if (vdist(n.pos, n.taskPos) < TILE * 1.2f || n.taskTimer <= 0) {
            n.task = Npc::GoHome;
            ensurePath(n, n.homePos);
            n.wantMap = n.homeMap;
        }
        break;
    }
    case Npc::GoHome: {
        if (n.pathIdx >= n.path.size()) n.task = Npc::Idle;
        break;
    }
    case Npc::Fight: {
        // Столкновение обрабатывается в Game (боевая сцена).
        break;
    }
    default: {
        // GoTo к следующей точке плана.
        if (n.planIdx < (int)n.plan.size()) {
            auto& e = n.plan[n.planIdx];
            if (e.mapId != n.mapId) {
                // Идём к двери на нужную карту.
                if (n.wantMap != e.mapId) {
                    n.wantMap = e.mapId;
                    // Ищем дверь, ведущую на карту e.mapId.
                    const Map& m = g_world.map(n.mapId);
                    Vec2 bestP = e.pos;
                    f32 bestD = 1e9f;
                    for (auto& p : m.props) {
                        if (p.kind != PropKind::Door || p.targetMap != e.mapId) continue;
                        Vec2 c{(p.tx + p.tw * 0.5f) * TILE, (p.ty + p.th * 0.5f) * TILE};
                        f32 dd = vdist2(c, n.pos);
                        if (dd < bestD) { bestD = dd; bestP = c; }
                    }
                    ensurePath(n, bestP);
                }
                if (vdist(n.pos, n.target) < TILE * 1.2f || n.path.empty()) {
                    // Телепорт через дверь.
                    n.mapId = e.mapId;
                    n.pos = e.pos;
                    n.path.clear();
                    n.pathIdx = 0;
                    n.wantMap = -1;
                }
            } else {
                if (n.path.empty() && vdist(n.pos, e.pos) > TILE * 1.2f) {
                    ensurePath(n, e.pos);
                    n.task = Npc::GoTo;
                }
                if (vdist(n.pos, e.pos) <= TILE * 1.4f) {
                    n.planIdx++;
                    n.path.clear();
                    n.task = Npc::Idle;
                }
            }
        } else if (rng.chance(dt * 0.06f)) {
            // Лёгкое брожение после выполнения плана.
            Vec2 wander = n.pos + Vec2{(f32)rng.range(-60, 60), (f32)rng.range(-60, 60)};
            if (!g_world.map(n.mapId).solidWorld(wander.x, wander.y)) {
                ensurePath(n, wander);
                n.task = Npc::GoTo;
            }
        }
        break;
    }
    }
}

void NpcSystem::update(f32 dtGameSec, int nowMin, int day, Rng& rng) {
    (void)day;
    for (auto& n : npcs) {
        if (!n.alive) continue;
        // Пересечение плана: если время следующего пункта прошло — двигаемся к нему.
        handleTask(n, dtGameSec, nowMin, rng);
        if (n.task == Npc::GoTo || n.task == Npc::GoHome || n.task == Npc::Flee)
            moveAlongPath(n, dtGameSec);
        else if (n.task == Npc::Investigate && vdist(n.pos, n.taskPos) > TILE * 1.5f)
            moveAlongPath(n, dtGameSec);
    }
}

void NpcSystem::updatePerception(Vec2 playerPos, int playerMap, MoveMode playerMode, bool playerHidden) {
    for (auto& n : npcs) {
        if (!n.alive) continue;
        n.seesPlayer = false;
        if (n.mapId != playerMap) { n.noticeLevel = std::max(0.0f, n.noticeLevel - 0.02f); continue; }
        f32 dist = vdist(n.pos, playerPos);
        // Дальность зрения зависит от режима и света.
        f32 range = 11.0f * TILE;
        if (playerMode == MoveMode::Sneak) range *= 0.65f;
        if (playerMode == MoveMode::Observe) range *= 0.8f;
        if (playerHidden) range *= 0.35f;
        if (dist > range) {
            n.noticeLevel = std::max(0.0f, n.noticeLevel - 0.02f);
            continue;
        }
        // Конус зрения ~120°.
        Vec2 toP = (playerPos - n.pos).norm();
        f32 facingAngle = n.lookDirAngle;
        f32 ang = std::atan2(toP.y, toP.x);
        f32 diff = std::fabs(ang - facingAngle);
        if (diff > 3.14159f) diff = 6.28318f - diff;
        bool inCone = diff < 1.05f;
        if (!inCone && dist < TILE * 1.8f) inCone = true; // вплотную видно и без конуса
        if (!inCone) {
            n.noticeLevel = std::max(0.0f, n.noticeLevel - 0.02f);
            continue;
        }
        if (!g_world.lineOfSight(n.mapId, n.pos, playerPos)) {
            n.noticeLevel = std::max(0.0f, n.noticeLevel - 0.02f);
            continue;
        }
        n.seesPlayer = true;
        f32 rate = 0.55f;
        if (playerMode == MoveMode::Sneak) rate = 0.22f;
        if (playerMode == MoveMode::Run) rate = 1.2f;
        if (playerHidden) rate = 0.12f;
        rate *= 1.0f - clampf(dist / range, 0, 1) * 0.5f;
        n.noticeLevel = clampf(n.noticeLevel + rate * 0.016f, 0, 1);
        if (n.noticeLevel > 0.75f) n.alertLevel = std::max(n.alertLevel, 2);
        else if (n.noticeLevel > 0.35f) n.alertLevel = std::max(n.alertLevel, 1);
    }
}

std::vector<int> NpcSystem::propagateSound(const WorldSound& snd) {
    std::vector<int> heard;
    for (auto& n : npcs) {
        if (!n.alive) continue;
        if (n.mapId != snd.mapId) continue;
        f32 dist = vdist(n.pos, snd.pos);
        f32 maxR = snd.radius * TILE;
        if (dist > maxR) continue;
        f32 trans = g_world.soundTransmission(snd.mapId, snd.pos, n.pos);
        f32 level = snd.loudness * trans / (1.0f + dist / (maxR * 0.55f));
        if (level < 0.08f) continue;
        heard.push_back(n.id);

        // Реакция (§12.3).
        f32 respondP = 0.0f;
        switch (n.cls) {
        case NpcClass::Bold: respondP = 0.80f; break;
        case NpcClass::Adult: respondP = 0.85f; break;
        case NpcClass::Normal: respondP = 0.15f; break;
        case NpcClass::Quiet: respondP = 0.03f; break;
        }
        if (snd.kind == WorldSound::Fight || snd.kind == WorldSound::Impact) respondP += 0.25f;
        if (snd.kind == WorldSound::Steps || snd.kind == WorldSound::Run) respondP *= 0.25f;
        respondP *= clampf(level * 2.2f, 0.15f, 1.0f);

        if (n.task == Npc::Idle || n.task == Npc::GoTo) {
            Rng rng((u64)(n.id * 7919 + (int)dist * 13 + snd.kind * 31));
            if (rng.chance(respondP)) {
                if (snd.kind == WorldSound::Scream && n.cls == NpcClass::Quiet) {
                    n.alertLevel = 2;
                    n.task = Npc::Freeze;
                    n.taskTimer = 8.0f;
                } else if (snd.kind == WorldSound::Fight && (n.cls == NpcClass::Bold || n.cls == NpcClass::Adult)) {
                    n.task = Npc::Investigate;
                    n.taskPos = snd.pos;
                    n.taskTimer = 22.0f;
                    ensurePath(n, snd.pos);
                    n.alertLevel = 2;
                } else {
                    n.task = Npc::Investigate;
                    n.taskPos = snd.pos;
                    n.taskTimer = 18.0f;
                    ensurePath(n, snd.pos);
                    n.alertLevel = std::max(n.alertLevel, 1);
                }
            }
        }
    }
    return heard;
}

int NpcSystem::countWitnessesAt(int mapId, Vec2 pos, f32 radius, int excludeA, int excludeB) const {
    int count = 0;
    for (auto& n : npcs) {
        if (!n.alive) continue;
        if (n.id == excludeA || n.id == excludeB) continue;
        if (n.mapId != mapId) continue;
        if (vdist(n.pos, pos) > radius) continue;
        count++;
    }
    return count;
}
