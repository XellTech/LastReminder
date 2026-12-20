// Движок диалогов и весь текстовый контент (на русском, см. §14.1).
#pragma once
#include "state.h"
#include <functional>

struct DlgChoice {
    std::string text;
    int next = -1;                                  // индекс узла; -1 — завершить
    std::function<bool(const PlayerState&)> cond;   // доступность варианта
    std::function<void(PlayerState&)> fx;           // эффект выбора
    std::string hint;                               // необязательная пометка
};

struct DlgLine {
    std::string who;   // пусто — нарратор
    std::string text;
};

struct DlgNode {
    std::vector<DlgLine> lines;
    std::vector<DlgChoice> choices;
    int next = -1;
    std::function<void(PlayerState&)> onEnter;
};

struct Dialogue {
    std::string id;
    std::string title;
    std::vector<DlgNode> nodes;
    bool novelStyle = false; // полный экран (пролог, финалы, утренние сцены)
};

// Состояние проигрывания диалога.
struct DlgRunner {
    const Dialogue* dlg = nullptr;
    int node = 0;
    int line = 0;
    bool waitingChoice = false;
    bool active = false;
    bool justStarted = false;

    void start(const Dialogue& d, PlayerState& p) {
        dlg = &d;
        node = 0;
        line = 0;
        active = true;
        waitingChoice = false;
        justStarted = true;
        if (!d.nodes.empty() && d.nodes[0].onEnter) d.nodes[0].onEnter(p);
    }
    const DlgNode& cur() const { return dlg->nodes[node]; }
    // Следующая строка. Возвращает false, если диалог ждёт выбора или закончен.
    bool advance(PlayerState& p);
    void choose(PlayerState& p, int idx);
    bool isNovel() const { return dlg && dlg->novelStyle; }
};

// --- Каталог диалогов ---
namespace Story {
    const Dialogue& prologue();
    const Dialogue& morning(int day);
    const Dialogue& byId(const std::string& id);
    // Именованные сцены (детали раскрываются постепенно: Ян узнаёт правду сам, §2):
    const Dialogue& motherPhoto();     // улика 2
    const Dialogue& parentsTalk();
    const Dialogue& mailRead();
    const Dialogue& phoneMessage();    // улика 1: сообщение из старого телефона
    const Dialogue& memorialScene(bool knowsName); // улика 3
    const Dialogue& kyleFirst(bool knowsName);     // день 3
    const Dialogue& kyleApproach();    // день 5+
    const Dialogue& kyleMirror();      // улика 7
    const Dialogue& kyleTalk();
    const Dialogue& miraSchool();      // день 2
    const Dialogue& miraLunch();
    const Dialogue& miraLetter();      // письмо при закрытии арки
    const Dialogue& wernerTrust(bool knowsName);
    const Dialogue& wernerArchive();   // улика 9
    const Dialogue& tommyVisit(int n, bool knowsName); // визит 1..2
    const Dialogue& tommyPressure();
    const Dialogue& officerNote();     // улика 6
    const Dialogue& doctorVisit(int n);// улика 8
    const Dialogue& emilParents(int step);
    const Dialogue& rutaFlowers();
    const Dialogue& departure();       // день 9
    const Dialogue& boardAnalysis();   // разбор 9 улик = развязка
    const Dialogue& endingScene(const char* key); // "stay","chance","zero","alone","verdict","madness","loop","murder_court"
    const Dialogue& panicScene();
    const Dialogue& defeatScene();
}
