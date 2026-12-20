// Сохранения: автосохранение дня + ручное (§14.2). Формат: строки key=value.
#include "game.h"
#include <fstream>
#include <sys/stat.h>
#include <cstdlib>

namespace {

std::string esc(const std::string& s) {
    std::string out;
    for (char c : s) {
        if (c == '\n') out += "\\n";
        else if (c == ' ') out += "\\s";
        else if (c == '\\' || c == '=') { out += '\\'; out += c; }
        else out += c;
    }
    return out;
}
std::string unesc(const std::string& s) {
    std::string out;
    for (size_t i = 0; i < s.size(); i++) {
        if (s[i] == '\\' && i + 1 < s.size()) {
            char n = s[++i];
            out += n == 'n' ? '\n' : (n == 's' ? ' ' : n);
        } else out += s[i];
    }
    return out;
}

} // namespace

std::string Game::saveDir() const {
    const char* home = getenv("HOME");
    std::string dir = home ? std::string(home) + "/.local/share/LastReminder" : "./saves";
    mkdir(dir.c_str(), 0755);
    return dir;
}

bool Game::saveTo(const char* path) const {
    std::ofstream f(path);
    if (!f) return false;
    f << "version 1\n";
    f << "day " << p.day << "\n";
    f << "minutes " << (int)p.minutes << "\n";
    f << "map " << p.mapId << "\n";
    f << "posx " << (int)p.pos.x << "\n";
    f << "posy " << (int)p.pos.y << "\n";
    f << "momsan " << (int)p.momSan << "\n";
    f << "globsan " << (int)p.globSan << "\n";
    f << "bodyclean " << p.bodyClean << "\n";
    f << "clothesclean " << p.clothesClean << "\n";
    f << "waterbucket " << p.waterBucket << "\n";
    f << "waterShower " << p.waterShower << "\n";
    f << "money " << p.money << "\n";
    f << "held " << (int)p.held << "\n";
    f << "clues";
    for (bool c : p.clues) f << " " << c;
    f << "\n";
    f << "inventory";
    for (Item it : p.inventory) f << " " << (int)it;
    f << "\n";
    f << "wardrobe";
    for (Item it : p.wardrobe) f << " " << (int)it;
    f << "\n";
    f << "notes " << p.notes.size() << "\n";
    for (auto& n : p.notes) {
        f << "note " << n.day << " " << n.minutes << " " << esc(n.place) << " " << esc(n.who) << " " << esc(n.fact) << "\n";
    }
    f << "kyleclos " << (int)p.kyleCloseness << "\n";
    f << "kylefear " << (int)p.kyleFear << "\n";
    f << "kyletruth " << p.kyleKnowsTruth << "\n";
    f << "kyledist " << p.kyleDistance << "\n";
    f << "mira " << p.mira << "\n";
    f << "werner " << p.werner << "\n";
    f << "tommy " << p.tommy << "\n";
    f << "wernerkey " << p.wernerKey << "\n";
    f << "tommyspoke " << p.tommySpoke << "\n";
    f << "tommypathclosed " << p.tommyPathClosed << "\n";
    f << "tommyvisits " << p.tommyVisits << "\n";
    f << "miraclosed " << p.miraArcClosed << "\n";
    f << "marks " << p.schoolMarks << "\n";
    f << "missstreak " << p.schoolMissStreak << "\n";
    f << "attended " << p.schoolDaysAttended << "\n";
    f << "parents " << p.parentsTalked << "\n";
    f << "mailread " << p.mailRead << "\n";
    f << "photoscene " << p.photoSceneDone << "\n";
    f << "clinicvisits " << p.clinicVisits << "\n";
    f << "boxday1 " << p.boxGivenDay1 << "\n";
    f << "kyleenc " << p.kyleEncounterDone << "\n";
    f << "kyleapp " << p.kyleApproachDone << "\n";
    f << "departure " << p.departureAnnounced << "\n";
    f << "event7 " << p.oneTimeEvent7Done << "\n";
    f << "analysis " << p.analysisDone << "\n";
    f << "peaceful " << p.peacefulActs << "\n";
    f << "stalker " << p.stalkerActs << "\n";
    f << "murder " << p.murderDone << "\n";
    f << "attempt " << p.murderAttempt << "\n";
    f << "cityrep " << p.cityRep << "\n";
    f << "police " << p.policePressure << "\n";
    f << "depths " << p.depthsOpen << "\n";
    f << "cleandays " << p.cleanDays << "\n";
    f << "oldcharged " << p.oldPhoneCharged << "\n";
    f << "oldread " << p.oldPhoneRead << "\n";
    f << "witnesses " << p.witnesses.size() << "\n";
    for (auto& w : p.witnesses) {
        f << "witness " << w.npcId << " " << w.day << " " << w.minutes << " " << esc(w.action) << "\n";
    }
    f << "triggers " << firedTriggers.size() << "\n";
    for (auto& t : firedTriggers) f << "trigger " << esc(t) << "\n";
    f << "stains " << p.floorStains.size() << " " << p.stainMap << "\n";
    for (auto& s : p.floorStains) f << "stain " << (int)s.x << " " << (int)s.y << "\n";
    // Состояние NPC (минимальное, согласованное восстановление).
    f << "npcs " << g_npcs.all().size() << "\n";
    for (auto& n : g_npcs.all()) {
        f << "npc " << n.id << " " << n.mapId << " " << (int)n.pos.x << " " << (int)n.pos.y
          << " " << n.alive << " " << n.wounds << "\n";
    }
    return true;
}

bool Game::loadFrom(const char* path) {
    std::ifstream f(path);
    if (!f) return false;
    p = PlayerState();
    firedTriggers.clear();
    std::string key;
    std::vector<std::string> toks;
    auto nextLine = [&](std::vector<std::string>& out) -> bool {
        std::string line;
        if (!std::getline(f, line)) return false;
        out.clear();
        std::string cur;
        for (size_t i = 0; i < line.size(); i++) {
            if (line[i] == '\\' && i + 1 < line.size()) { cur += line[i]; cur += line[i + 1]; i++; }
            else if (line[i] == ' ') { if (!cur.empty()) { out.push_back(cur); cur.clear(); } }
            else cur += line[i];
        }
        if (!cur.empty()) out.push_back(cur);
        return true;
    };
    auto vi = [&](const std::string& s) { return atoi(s.c_str()); };
    while (nextLine(toks)) {
        if (toks.size() < 2) continue; // обрезанная/пустая строка
        const std::string& k = toks[0];
        if (k == "day") p.day = vi(toks[1]);
        else if (k == "minutes") p.minutes = (f32)vi(toks[1]);
        else if (k == "map") p.mapId = vi(toks[1]);
        else if (k == "posx") p.pos.x = (f32)vi(toks[1]);
        else if (k == "posy") p.pos.y = (f32)vi(toks[1]);
        else if (k == "momsan") p.momSan = (f32)vi(toks[1]);
        else if (k == "globsan") p.globSan = (f32)vi(toks[1]);
        else if (k == "bodyclean") p.bodyClean = vi(toks[1]) != 0;
        else if (k == "clothesclean") p.clothesClean = vi(toks[1]) != 0;
        else if (k == "waterbucket") p.waterBucket = vi(toks[1]);
        else if (k == "waterShower") p.waterShower = vi(toks[1]);
        else if (k == "money") p.money = vi(toks[1]);
        else if (k == "held") p.held = (Item)vi(toks[1]);
        else if (k == "clues") {
            for (int i = 0; i < CLUE_COUNT && i + 1 < (int)toks.size(); i++) p.clues[i] = vi(toks[1 + i]) != 0;
        } else if (k == "inventory") {
            p.inventory.clear();
            for (size_t i = 1; i < toks.size(); i++) p.inventory.push_back((Item)vi(toks[i]));
        } else if (k == "wardrobe") {
            p.wardrobe.clear();
            for (size_t i = 1; i < toks.size(); i++) p.wardrobe.push_back((Item)vi(toks[i]));
        } else if (k == "note") {
            if (toks.size() < 6) continue;
            Note n;
            n.day = vi(toks[1]);
            n.minutes = vi(toks[2]);
            n.place = unesc(toks[3]);
            n.who = unesc(toks[4]);
            n.fact = unesc(toks[5]);
            p.notes.push_back(n);
        } else if (k == "kyleclos") p.kyleCloseness = (f32)vi(toks[1]);
        else if (k == "kylefear") p.kyleFear = (f32)vi(toks[1]);
        else if (k == "kyletruth") p.kyleKnowsTruth = vi(toks[1]) != 0;
        else if (k == "kyledist") p.kyleDistance = vi(toks[1]);
        else if (k == "mira") p.mira = vi(toks[1]);
        else if (k == "werner") p.werner = vi(toks[1]);
        else if (k == "tommy") p.tommy = vi(toks[1]);
        else if (k == "wernerkey") p.wernerKey = vi(toks[1]) != 0;
        else if (k == "tommyspoke") p.tommySpoke = vi(toks[1]) != 0;
        else if (k == "tommypathclosed") p.tommyPathClosed = vi(toks[1]) != 0;
        else if (k == "tommyvisits") p.tommyVisits = vi(toks[1]);
        else if (k == "miraclosed") p.miraArcClosed = vi(toks[1]) != 0;
        else if (k == "marks") p.schoolMarks = vi(toks[1]);
        else if (k == "missstreak") p.schoolMissStreak = vi(toks[1]);
        else if (k == "attended") p.schoolDaysAttended = vi(toks[1]);
        else if (k == "parents") p.parentsTalked = vi(toks[1]) != 0;
        else if (k == "mailread") p.mailRead = vi(toks[1]) != 0;
        else if (k == "photoscene") p.photoSceneDone = vi(toks[1]) != 0;
        else if (k == "clinicvisits") p.clinicVisits = vi(toks[1]);
        else if (k == "boxday1") p.boxGivenDay1 = vi(toks[1]) != 0;
        else if (k == "kyleenc") p.kyleEncounterDone = vi(toks[1]) != 0;
        else if (k == "kyleapp") p.kyleApproachDone = vi(toks[1]) != 0;
        else if (k == "departure") p.departureAnnounced = vi(toks[1]) != 0;
        else if (k == "event7") p.oneTimeEvent7Done = vi(toks[1]) != 0;
        else if (k == "analysis") p.analysisDone = vi(toks[1]) != 0;
        else if (k == "peaceful") p.peacefulActs = vi(toks[1]);
        else if (k == "stalker") p.stalkerActs = vi(toks[1]);
        else if (k == "murder") p.murderDone = vi(toks[1]) != 0;
        else if (k == "attempt") p.murderAttempt = vi(toks[1]) != 0;
        else if (k == "cityrep") p.cityRep = vi(toks[1]);
        else if (k == "police") p.policePressure = vi(toks[1]);
        else if (k == "depths") p.depthsOpen = vi(toks[1]) != 0;
        else if (k == "cleandays") p.cleanDays = vi(toks[1]);
        else if (k == "oldcharged") p.oldPhoneCharged = vi(toks[1]) != 0;
        else if (k == "oldread") p.oldPhoneRead = vi(toks[1]) != 0;
        else if (k == "witness") {
            if (toks.size() < 5) continue;
            WitnessFact w;
            w.npcId = vi(toks[1]);
            w.day = vi(toks[2]);
            w.minutes = vi(toks[3]);
            w.action = unesc(toks[4]);
            p.witnesses.push_back(w);
        } else if (k == "trigger") {
            firedTriggers.push_back(unesc(toks[1]));
        } else if (k == "stain") {
            if (toks.size() < 3) continue;
            p.floorStains.push_back(Vec2{(f32)vi(toks[1]), (f32)vi(toks[2])});
        } else if (k == "stains") {
            if (toks.size() < 3) continue;
            p.stainMap = vi(toks[2]);
        } else if (k == "npc") {
            if (toks.size() < 7) continue;
            int id = vi(toks[1]);
            Npc* n = g_npcs.byId(id);
            if (n) {
                n->mapId = vi(toks[2]);
                n->pos = Vec2{(f32)vi(toks[3]), (f32)vi(toks[4])};
                n->alive = vi(toks[5]) != 0;
                n->wounds = vi(toks[6]);
                n->task = Npc::Idle;
                n->path.clear();
            }
        }
    }
    // Согласованность: никаких «залипших» задач, криков и свидетелей из чужого момента (§14.2).
    struggle = Struggle();
    p.inPanic = false;
    p.hidden = false;
    dlg.active = false;
    ui = UiMode::Field;
    return true;
}
