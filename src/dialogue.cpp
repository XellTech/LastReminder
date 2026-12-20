// Движок диалогов и сюжетный текст на русском языке (§14.1: без английских заготовок).
#include "dialogue.h"
#include "world.h"
#include <deque>

// ================= Движок =================

bool DlgRunner::advance(PlayerState& p) {
    if (!active || !dlg) return false;
    justStarted = false;
    if (waitingChoice) return false;
    const DlgNode& n = dlg->nodes[node];
    line++;
    if (line < (int)n.lines.size()) return true;
    // Узел закончен: выбор или переход.
    if (!n.choices.empty()) {
        // Если доступен только один вариант без условий — всё равно показываем выбор.
        waitingChoice = true;
        return false;
    }
    if (n.next >= 0 && n.next < (int)dlg->nodes.size()) {
        node = n.next;
        line = 0;
        if (dlg->nodes[node].onEnter) dlg->nodes[node].onEnter(p);
        return true;
    }
    active = false;
    dlg = nullptr;
    return false;
}

void DlgRunner::choose(PlayerState& p, int idx) {
    if (!active || !dlg || !waitingChoice) return;
    const DlgNode& n = dlg->nodes[node];
    // Считаем только доступные варианты.
    int real = 0;
    for (auto& c : n.choices) {
        if (c.cond && !c.cond(p)) continue;
        if (real == idx) {
            if (c.fx) c.fx(p);
            waitingChoice = false;
            if (c.next >= 0 && c.next < (int)dlg->nodes.size()) {
                node = c.next;
                line = 0;
                if (dlg->nodes[node].onEnter) dlg->nodes[node].onEnter(p);
            } else {
                active = false;
                dlg = nullptr;
            }
            return;
        }
        real++;
    }
}

// ================= Построители =================

namespace {

struct DB {
    Dialogue d;
    DB(const char* id, const char* title, bool novel = false) {
        d.id = id;
        d.title = title;
        d.novelStyle = novel;
    }
    DB& node() { d.nodes.push_back({}); return *this; }
    DB& L(const char* who, const char* text) {
        d.nodes.back().lines.push_back({who, text});
        return *this;
    }
    DB& N(const char* text) {
        d.nodes.back().lines.push_back({"", text});
        return *this;
    }
    DB& C(const char* text, int next,
           std::function<bool(const PlayerState&)> cond = nullptr,
           std::function<void(PlayerState&)> fx = nullptr) {
        DlgChoice c;
        c.text = text;
        c.next = next;
        c.cond = cond;
        c.fx = fx;
        d.nodes.back().choices.push_back(c);
        return *this;
    }
    DB& go(int next) { d.nodes.back().next = next; return *this; }
    DB& enter(std::function<void(PlayerState&)> fx) { d.nodes.back().onEnter = fx; return *this; }
    Dialogue build() { return d; }
};

// --- Эффекты ---
using FX = std::function<void(PlayerState&)>;
using Cond = std::function<bool(const PlayerState&)>;

FX mom(f32 v) { return [v](PlayerState& p) { p.momSan = clampf(p.momSan + v, 0, 100); }; }
FX glob(f32 v) { return [v](PlayerState& p) { p.globSan = clampf(p.globSan + v, 0, 100); }; }
FX kyleC(f32 v) { return [v](PlayerState& p) { p.kyleCloseness = clampf(p.kyleCloseness + v, 0, 100); }; }
FX kyleF(f32 v) { return [v](PlayerState& p) { p.kyleFear = clampf(p.kyleFear + v, 0, 100); }; }
FX miraFx(int v) { return [v](PlayerState& p) { p.mira = clampi(p.mira + v, 0, 3); }; }
FX wernerFx(int v) { return [v](PlayerState& p) { p.werner = clampi(p.werner + v, 0, 3); }; }
FX tommyFx(int v) { return [v](PlayerState& p) { p.tommy = clampi(p.tommy + v, 0, 3); }; }
FX clueFx(int c) { return [c](PlayerState& p) {
    if (!p.clues[c]) { p.clues[c] = true; }
}; }
FX peaceful() { return [](PlayerState& p) { p.peacefulActs++; }; }
FX stalkerFx(int v) { return [v](PlayerState& p) { p.stalkerActs += v; }; }
FX combine(FX a, FX b) {
    return [a, b](PlayerState& p) { if (a) a(p); if (b) b(p); };
}

// --- Условия ---
Cond always = nullptr;
Cond globAtLeast(f32 v) { return [v](const PlayerState& p) { return p.globSan >= v; }; }
Cond globAtMost(f32 v) { return [v](const PlayerState& p) { return p.globSan <= v; }; }
Cond kyleClosAtLeast(f32 v) { return [v](const PlayerState& p) { return p.kyleCloseness >= v; }; }
Cond knowsName = [](const PlayerState& p) {
    return p.clues[CLUE_EMIL_MESSAGE] || p.clues[CLUE_PHOTO] || p.clues[CLUE_DIARY];
};

// Кэш построенных диалогов. deque — ссылки не инвалидируются при росте
// (важно: DlgRunner хранит указатель на диалог).
struct Cache {
    std::deque<std::pair<std::string, Dialogue>> items;
    Dialogue& get(const std::string& id, std::function<Dialogue()> make) {
        for (auto& it : items)
            if (it.first == id) return it.second;
        items.push_back({id, make()});
        return items.back().second;
    }
};
Cache g_cache;

} // namespace

// ================= Сцены =================

namespace Story {

const Dialogue& prologue() {
    return g_cache.get("prologue", [] {
        DB b("prologue", "Пролог", true);
        b.node()
            .N("Белый потолок. Запах хлорки. Гул аппаратов где-то слева.")
            .N("Четыре месяца. Столько говорят голоса, пока ты не можешь открыть глаза.")
            .L("Врач", "Ян? Ян, вы меня слышите? Потихоньку, не торопитесь.")
            .L("Ян", "...")
            .N("Слова приходят рвано, как станции ночью. Кома. Амнезия. Травма головы.")
            .go(1);
        b.node()
            .L("Врач", "Вы были в коме четыре месяца. Часть памяти не вернётся — сразу и целиком. Это нормально.")
            .L("Ян", "Что... случилось? Со мной?")
            .L("Врач", "Вы упали и ударились головой. Так сказано в заключении. Медкомиссия ограничила разглашение деталей — ваше состояние нестабильно.")
            .L("Врач", "Не ворошите прошлое, пока тело не окрепло. Вы просто упали. Этого достаточно.")
            .N("«Просто упал». Фраза ровная, чистая — как больничный пол. Ты услышишь её ещё не раз. От разных людей. С разным страхом в глазах.")
            .go(2);
        b.node()
            .N("Коридор. Родители. Мать держит бумажный стаканчик, рука дрожит.")
            .L("Мать", "Ян. Слава богу. Мы забираем тебя домой.")
            .L("Ян", "Мам... что со мной было? Мне говорят — я упал.")
            .L("Мать", "Ты просто упал, Ян. Зимой. Ударился головой. Не думай об этом.")
            .N("Она отводит взгляд. Отец ставит руку ей на плечо — чуть раньше, чем нужно.")
            .L("Отец", "Всё вернётся. Просто дай себе время.")
            .L("Ян", "У меня... дыра. Я не помню, кто я.")
            .L("Мать", "Ты — наш сын. Этого достаточно на сегодня.")
            .enter(combine(mom(-6), [](PlayerState& p) { p.prologue = true; }))
            .go(3);
        b.node()
            .N("Дом. Своя комната. На балконе — цветы. Руки сами тянутся к лейке, будто помнят больше, чем голова.")
            .N("На столе — чужая коробка. Ты не помнишь, чтобы она была твоей. Город за окном молчит — тишина, в которой что-то спрятано.")
            .N("«Просто упал», — звенит в ушах. И почему-то не успокаивает.")
            .enter([](PlayerState& p) {
                p.prologue = false;
                p.mapId = MAP_HOUSE;
                p.pos = Vec2{(f32)(28 * TILE), (f32)(116 * TILE)};
                p.momSan = 70;
                p.globSan = 72;
            })
            .go(-1);
        return b.build();
    });
}

const Dialogue& morning(int day) {
    static std::deque<std::pair<int, Dialogue>> cache;
    for (auto& it : cache)
        if (it.first == day) return it.second;
    DB b(fmt("morning_%d", day).c_str(), "Утро", true);
    switch (day) {
    case 1:
        b.node()
            .N("Первое утро дома. За окном — зимний двор, и он тебе не знаком. Знакомо только дыхание за стеной: кто-то встал раньше тебя и не скрипнул половицей.")
            .N("Мать ставит чай. Рука дрожит — она убирает её под стол раньше, чем ты успеваешь спросить.")
            .N("На балконе ждут цветы. Ты не помнишь, чтобы кто-то просил их поливать. Но лейка уже в руках.")
            .go(-1);
        break;
    case 2:
        b.node()
            .N("Второе утро. Город сегодня кажется больше вчерашнего: где-то за перекрёстком — колледж, дальше — парк, а на востоке уходит длинная улица, имя которой ты забыл.")
            .N("Тело помнят дороги лучше тебя. Ступни сами поворачивают не туда, куда ты хотел.")
            .go(-1);
        break;
    case 3:
        b.node()
            .N("Третий день начинается с чужого сна: угол, ларёк, снег в фонаре. Кто-то говорит «вернусь через пятнадцать минут».")
            .N("Ты просыпаешься с этим голосом в ухе — и с ощущением, что спал не весь сон.")
            .go(-1);
        break;
    case 4:
        b.node()
            .N("Четвёртое утро. За завтраком отец раскладывает вилку по тарелке так, будто от этого зависит что-то важное. Мать молчит. Молчание здесь — не пауза. Это стена.")
            .N("Но у стен есть двери. И ключи часто лежат в самых обычных вещах.")
            .go(-1);
        break;
    case 5:
        b.node()
            .N("Пятое утро. Половина пути — если считать от пробуждения до разгадки. Если считать от конца — осталось меньше.")
            .N("В доме напротив кто-то открывает окно. Запах чая с корицей — твой? чужой? — держится в воздухе дольше, чем нужно.")
            .go(-1);
        break;
    case 6:
    case 7:
    case 8:
        b.node()
            .N("Город живёт своим расписанием. Пекарь выставляет поднос позже обычного. В парке старик кормит пустую лавку. Кто-то замолкает, когда ты проходишь мимо.")
            .N("Ты помнишь лица лучше, чем имена. Это начало — или предел?")
            .go(-1);
        break;
    case 9:
        b.node()
            .N("Девятый день. В пятницу Кайл уезжает. Это знают все, кроме тебя — значит, это важно.")
            .N("Ты смотришь на доску улик. Осколки либо сложатся в окно, либо останутся стеклом.")
            .go(-1);
        break;
    case 10:
        b.node()
            .N("Последнее утро. Оно начинается как все: чай, окно, чужие шаги за стеной. Но сегодня каждый звук — как стрелка весов.")
            .N("Вечером будет разбор. Ты смотришь на свои руки: они помнят цветы, лейку и ещё что-то — чему ты, может, сегодня узнаешь имя.")
            .go(-1);
        break;
    default:
        b.node()
            .N("Утро без имени. Город просыпается, и ты вместе с ним.")
            .go(-1);
        break;
    }
    cache.push_back({day, b.build()});
    return cache.back().second;
}

const Dialogue& motherPhoto() {
    return g_cache.get("mother_photo", [] {
        DB b("mother_photo", "Фото");
        b.node()
            .N("В старом конверте — фотография. Два мальчика у стены с граффити. Лето, которого нет в твоей памяти.")
            .L("Ян", "Мам. Кто это? Я не узнаю никого. Даже... даже себя.")
            .L("Мать", "...")
            .N("Она смотрит на снимок дольше, чем нужно. Палец ложится на край — туда, где стоит вторая фигура.")
            .go(1);
        b.node()
            .C("Мягко: «Кто рядом со мной?»", 2, always, combine(clueFx(CLUE_PHOTO), combine(mom(5), peaceful())))
            .C("Резко: «Почему вы всё это скрываете?!»", 3, always, mom(-12))
            .C("Молчать", 4, always, nullptr);
        b.node()
            .L("Мать", "Друг. Твой... друг детства. Вы снимались у этой стены каждое лето.")
            .L("Мать", "Он... был рядом. Всегда рядом. Этого на сегодня достаточно, Ян.")
            .L("Мать", "Вот. Забери фото. Аккуратно.")
            .N("На обороте — дата и чьи-то инициалы, стёртые пальцем до дыры в бумаге. Кто-то не хотел, чтобы их прочитали.")
            .N("Ты прячешь снимок за пазуху. Тело вдруг помнит что-то: запах нагретого камня, чей-то смех сбоку. Потом — тишина.")
            .enter([](PlayerState& p) { p.photoSceneDone = true; p.gotPhoto = true; })
            .go(-1);
        b.node()
            .L("Мать", "Не сейчас. Не так.")
            .N("Она убирает конверт. Сцена закрыта — на сегодня, а может, навсегда.")
            .enter([](PlayerState& p) { p.photoSceneDone = true; })
            .go(-1);
        b.node()
            .N("Молчание. Мать молча убирает конверт обратно. Но ты видел: там что-то есть.")
            .enter([](PlayerState& p) { p.photoSceneDone = true; })
            .go(-1);
        return b.build();
    });
}

const Dialogue& parentsTalk() {
    return g_cache.get("parents_talk", [] {
        DB b("parents_talk", "Разговор с родителями");
        b.node()
            .L("Ян", "Мне нужно знать. Правду.")
            .L("Отец", "Знать? Знать нечего. Ты упал и ударился головой. Зимой. Так сказали врачи.")
            .L("Мать", "Просто упал, Ян. Мы это уже проходили — сто раз.")
            .N("Они говорят это уверенно. Слишком уверенно — как репетировали.")
            .go(1);
        b.node()
            .C("«Тогда кто такой Эмиль?»", 2, knowsName, nullptr)
            .C("«Почему вы боитесь говорить?»", 3, always, nullptr)
            .C("Замолчать", 4, always, nullptr);
        b.node()
            .L("Мать", "Откуда ты... Где ты услышал это имя?")
            .N("Тишина ломается, как лёд в марте. Отец садится. Впервые — он выглядит старше.")
            .L("Отец", "Он был твоим другом. С детства. Зимой с ним... произошло несчастье. Он погиб, Ян.")
            .L("Отец", "Мы не хотели, чтобы ты узнал об этом так. Рано. Пока ты сам не вспомнил.")
            .L("Мать", "Это всё. Больше здесь ничего нет. Прошу.")
            .N("«Погиб». Слово встаёт на место в памяти — как вбитый гвоздь. Место есть. Крючка пока нет.")
            .enter(combine([](PlayerState& p) { p.parentsTalked = true; p.mailRead = true; }, combine(mom(6), glob(6))))
            .go(-1);
        b.node()
            .L("Мать", "Мы не боимся. Мы бережём. Ты просто упал — и этого достаточно.")
            .L("Отец", "Когда будешь готов — поговорим. Не сегодня, но поговорим.")
            .N("Они повторяют это, как молитву. «Просто упал». Стена. За стеной — коридор.")
            .enter([](PlayerState& p) { p.parentsTalked = true; })
            .go(-1);
        b.node()
            .N("Тишина. Но она уже другая — в ней есть место для вопроса.")
            .enter([](PlayerState& p) { p.parentsTalked = true; })
            .go(-1);
        return b.build();
    });
}

const Dialogue& mailRead() {
    return g_cache.get("mail_read", [] {
        DB b("mail_read", "Почта");
        b.node()
            .N("Неоткрытые письма. Повестки. Одно — из школы: «Ждём». Другое — счёт за цветы.")
            .N("Квитанция из цветочного. Дата — зима. Ты смотришь на цифры долго, ничего не вспоминая.")
            .L("Ян", "Цветы... я заказывал цветы?")
            .N("Привычка сильнее памяти. Ты всегда покупал одно и то же. Почему-то — «чтобы дома кто-то ждал».")
            .enter([](PlayerState& p) { p.mailRead = true; })
            .go(-1);
        return b.build();
    });
}

const Dialogue& phoneMessage() {
    return g_cache.get("phone_message", [] {
        DB b("phone_message", "Старый телефон", true);
        b.node()
            .N("Телефон оживает. Зарядка идёт — и экран просыпается, как аквариум ночью.")
            .N("Один непрочитанный чат. Контакт без имени — просто иконка, стёртая до узнаваемости.")
            .L("Сообщение", "«Захожу в ларёк на пятнадцать минут. Не жди. Уже стемнеет.»")
            .N("Дата — зима. Зима, которой нет в твоей памяти. Под сообщением — адрес: Lindenstraße. Угол.")
            .N("Ты не знаешь, кто это написал. Но руки сжимают телефон так, будто он всё ещё тёплый.")
            .enter(combine(clueFx(CLUE_EMIL_MESSAGE), mom(-6)))
            .go(-1);
        return b.build();
    });
}

const Dialogue& memorialScene(bool knowsName) {
    return g_cache.get(knowsName ? "memorial_named" : "memorial_plain", [knowsName] {
        DB b(knowsName ? "memorial_named" : "memorial_plain", "Lindenstraße", true);
        if (knowsName) {
            b.node()
                .N("У ларька — цветы. Маленькая плита у стены, свежий венок, опавшие иглы ели.")
                .N("Теперь ты видишь то, что было на камне всегда: имя. Эмиль. И зимняя дата — та самая, из телефона.")
                .N("Имя из дневника теперь имеет не почерк, а могилу. Город не просто молчит. Город оплакивает.")
                .enter(combine(clueFx(CLUE_MEMORIAL), mom(-8)))
                .go(-1);
        } else {
            b.node()
                .N("У ларька на углу — цветы у стены. Маленькая плита, свежий венок, опавшие иглы ели.")
                .N("Надпись на камне закрыта венком и инеем. Ты видишь только зимнюю дату — и она царапает изнутри.")
                .N("Руки дрожат. И голос внутри — без слов, без имени — делает что-то вроде поклона.")
                .enter(combine(clueFx(CLUE_MEMORIAL), mom(-4)))
                .go(-1);
        }
        return b.build();
    });
}

const Dialogue& kyleFirst(bool knowsName) {
    return g_cache.get(knowsName ? "kyle_first_named" : "kyle_first_plain", [knowsName] {
        DB b(knowsName ? "kyle_first_named" : "kyle_first_plain", "Встреча");
        if (knowsName) {
            b.node()
                .N("Угол улицы. Силуэт. Стрижка. Манера наклонять голову, когда слушает.")
                .N("Психика щёлкает: «Эмиль». Но это не Эмиль.")
                .L("Ян", "(Не дышать. Не сейчас.)")
                .go(1);
        } else {
            b.node()
                .N("Угол улицы. Силуэт. Стрижка. Манера наклонять голову, когда слушает.")
                .N("Лицо, которому ты не можешь подобрать имени. Но тело вздрагивает раньше, чем голова успевает понять.")
                .L("Ян", "(Кто это? Почему я не могу пошевелиться?)")
                .go(1);
        }
        b.node()
            .N("Он оборачивается. Зрительный контакт. Звук обрывается — как будто город нажал паузу.")
            .N("Белая точка в поле зрения. Ты убегаешь.")
            .enter(combine([](PlayerState& p) {
                p.kyleEncounterDone = true;
                p.kyleFear = clampf(p.kyleFear + 6, 0, 100);
            }, mom(-10)))
            .go(-1);
        return b.build();
    });
}

const Dialogue& kyleApproach() {
    return g_cache.get("kyle_approach", [] {
        DB b("kyle_approach", "Разговор с Кайлом");
        b.node()
            .N("Кайл стоит у стены, в руках — сумка. Он замечает тебя и вздрагивает — почти незаметно.")
            .L("Кайл", "Ян. Это... правда хорошо, что ты в порядке.")
            .go(1);
        b.node()
            .C("«Я тебя знаю?»", 2, always, [](PlayerState& p) {
                p.kyleCloseness = clampf(p.kyleCloseness + 4, 0, 100);
                p.kyleApproachDone = true;
            })
            .C("«Наверное, знаю»", 3, always, [](PlayerState& p) {
                p.kyleCloseness = clampf(p.kyleCloseness + 8, 0, 100);
                p.kyleApproachDone = true;
            })
            .C("Молчание", 4, always, [](PlayerState& p) {
                p.kyleFear = clampf(p.kyleFear + 8, 0, 100);
                p.kyleApproachDone = true;
            });
        b.node()
            .L("Кайл", "Мы... пересекались. В городе. Ты не обязан помнить.")
            .L("Кайл", "Мне просто важно знать, что ты в порядке. Это всё.")
            .L("Ян", "(Он выглядит как тот, кого я не помню. И почему-то — доверяю.)")
            .go(-1);
        b.node()
            .L("Кайл", "«Наверное» — это честно. Спасибо, что не притворяешься.")
            .L("Кайл", "Если захочешь — просто поговорить. Без всего этого... прошлого.")
            .enter(peaceful())
            .go(-1);
        b.node()
            .L("Кайл", "...")
            .L("Кайл", "Ладно. Я не буду давить. Но... если что — я рядом.")
            .N("Он отходит. Ты слышишь его шаги ещё долго — или это эхо.")
            .go(-1);
        return b.build();
    });
}

const Dialogue& kyleMirror() {
    return g_cache.get("kyle_mirror", [] {
        DB b("kyle_mirror", "Зеркало");
        b.node()
            .L("Ян", "Ты знаешь, почему я на тебя смотрю?")
            .L("Кайл", "Да. Я слышал городскую версию. Говорят, что-то было у ларька зимой... что ты нашёл его и упал в кому.")
            .L("Кайл", "Не знаю, правда ли. Город говорит много. Я не видел того, что случилось. Я не свидетель.")
            .go(1);
        b.node()
            .L("Ян", "Ты похож на него. Силуэт. Улыбка. Это не твоя вина.")
            .L("Кайл", "Он — он, а я — я. Я не могу никого заменять.")
            .L("Кайл", "Но я могу быть рядом. Как человек. Не как... эхо.")
            .go(2);
        b.node()
            .C("«Спасибо. Это правда честно.»", 3, always, combine(clueFx(CLUE_MIRROR), combine(kyleC(12), combine(glob(10), peaceful()))))
            .C("«Ты всё равно не понимаешь.»", 4, always, combine(kyleF(14), combine(mom(-8), glob(-3))));
        b.node()
            .L("Кайл", "Тогда давай просто... будем. Без объяснений.")
            .N("Впервые за дни голос в голове замолкает не от страха, а от покоя.")
            .enter([](PlayerState& p) { p.kyleKnowsTruth = true; })
            .go(-1);
        b.node()
            .L("Кайл", "Может быть. Но я пытаюсь.")
            .N("Он отводит взгляд. Дистанция выросла на шаг — и это уже не вежливость, а граница.")
            .enter([](PlayerState& p) { p.kyleDistance = clampi(p.kyleDistance + 1, 1, 4); })
            .go(-1);
        return b.build();
    });
}

const Dialogue& kyleTalk() {
    return g_cache.get("kyle_talk", [] {
        DB b("kyle_talk", "Кайл");
        b.node()
            .C("Спокойно поговорить", 1, globAtLeast(40), combine(kyleC(7), combine(kyleF(-6), mom(10))))
            .C("«Можно просто побыть рядом?»", 2, kyleClosAtLeast(30), combine(kyleC(5), mom(8)))
            .C("Помолчать вместе", 3, always, combine(kyleC(3), mom(6)))
            .C("Подарить цветы", 5, globAtLeast(40), combine(kyleC(4), [](PlayerState& p) { p.peacefulActs++; }))
            .C("Фотографировать (без спроса)", 6, globAtMost(60), [](PlayerState& p) {
                p.kyleFear = clampf(p.kyleFear + 14, 0, 100);
                p.stalkerActs++;
            })
            .C("Уйти", -1, always, nullptr);
        b.node()
            .L("Кайл", "Знаешь, сегодня пекарь опоздал. И весь город обсуждает это, как важное событие.")
            .L("Ян", "Смешно.")
            .L("Кайл", "Город живёт. Просто иногда это замечаешь.")
            .enter([](PlayerState& p) { p.kyleQuietDays++; })
            .go(-1);
        b.node()
            .L("Кайл", "Конечно. Садись.")
            .N("Тишина между вами не требует слов. И это — тоже редкий дар.")
            .enter([](PlayerState& p) { p.kyleQuietDays++; })
            .go(-1);
        b.node()
            .N("Вы молчите. Фонарь мигает. Где-то лает собака. Мир не идеален — но он есть.")
            .enter([](PlayerState& p) { p.kyleQuietDays++; })
            .go(-1);
        b.node()
            .L("Кайл", "О... спасибо. Правда.")
            .N("Он улыбается — и на секунду мир становится чуть теплее.")
            .enter([](PlayerState& p) { p.kyleQuietDays++; })
            .go(-1);
        b.node()
            .N("Ты поднимаешь телефон, пока он отвернулся. Камера щёлкает.")
            .L("Кайл", "...Ты что, снимаешь? Нет. Нет, Ян, так нельзя.")
            .N("Он отступает на шаг. Страх — вещь заразительная.")
            .enter(combine(stalkerFx(1), combine(mom(-8), glob(-4))))
            .go(-1);
        return b.build();
    });
}

const Dialogue& miraSchool() {
    return g_cache.get("mira_school", [] {
        DB b("mira_school", "Школа");
        b.node()
            .N("Школа. Коридор замирает. Кто-то всхлипывает во втором ряду. Бывший сосед по парте вздрагивает от твоего имени.")
            .L("Мира", "Ян, ты вернулся.")
            .go(1);
        b.node()
            .C("«Да. Вернулся.»", 2, always, combine(miraFx(1), combine(mom(8), peaceful())))
            .C("«Пока не совсем.»", 3, always, mom(2))
            .C("Кивнуть и пройти", 4, always, nullptr);
        b.node()
            .L("Мира", "Значит, сидим вместе. Как раньше. И не выдумывай, что всё страшно.")
            .L("Мира", "Если что — говори. Я не из тех, кто отводит глаза.")
            .enter(combine([](PlayerState& p) { p.schoolDaysAttended++; }, mom(6)))
            .go(-1);
        b.node()
            .L("Мира", "Ничего. Мы подождём. Главное — ты здесь.")
            .enter([](PlayerState& p) { p.schoolDaysAttended++; })
            .go(-1);
        b.node()
            .N("Ты проходишь мимо. Но чувствуешь её взгляд — тёплый, настойчивый, живой.")
            .enter([](PlayerState& p) { p.schoolDaysAttended++; })
            .go(-1);
        return b.build();
    });
}

const Dialogue& miraLunch() {
    return g_cache.get("mira_lunch", [] {
        DB b("mira_lunch", "Обед с Мирой");
        b.node()
            .L("Мира", "Слышала, Кайл уезжает учиться. В пятницу.")
            .L("Мира", "Он нормальный, кстати. Просто... осторожный. С него хватит.")
            .go(1);
        b.node()
            .C("«Он похож на Эмиля.»", 2, knowsName, combine(miraFx(1), mom(4)))
            .C("«Расскажи про Кайла.»", 3, always, combine(miraFx(1), kyleC(3)))
            .C("Молчать", 4, always, nullptr);
        b.node()
            .L("Мира", "Я знаю. И я знаю, что он — не он. Это разные люди, Ян.")
            .L("Мира", "И это нормально — скучать по первому и дружить со вторым.")
            .go(-1);
        b.node()
            .L("Мира", "Тихий. Учится. Боится, что за ним следят — ну, то есть, следят некоторые.")
            .L("Мира", "Только не становись одним из «некоторых».")
            .enter([](PlayerState& p) { p.kyleFear = clampf(p.kyleFear - 3, 0, 100); })
            .go(-1);
        b.node()
            .N("Вы едите в тишине. Она не давит — и за это ты благодарен.")
            .go(-1);
        return b.build();
    });
}

const Dialogue& miraLetter() {
    return g_cache.get("mira_letter", [] {
        DB b("mira_letter", "Письмо", true);
        b.node()
            .N("Письмо в почтовом ящике. Почерк Миры — ровный, злой, с надрывом.")
            .L("Мира (письмо)", "Я думала, тебе не нужны друзья. Три раза подряд. Я ошибалась — и больше не буду.")
            .enter(combine([](PlayerState& p) { p.miraArcClosed = true; }, mom(-10)))
            .go(-1);
        return b.build();
    });
}

const Dialogue& wernerTrust(bool knowsName) {
    return g_cache.get(knowsName ? "werner_trust_named" : "werner_trust_plain", [knowsName] {
        DB b(knowsName ? "werner_trust_named" : "werner_trust_plain", "Вернер");
        if (knowsName) {
            b.node()
                .L("Вернер", "А, коматозник. Слышал про тебя. Весь город слышал — и весь город молчит.")
                .L("Ян", "Вы тоже?")
                .L("Вернер", "Я на похоронах стоял и молчал. Вина — штука тяжёлая. Садись.")
                .go(1);
            b.node()
                .C("«Почему вы молчали?»", 2, globAtLeast(40), combine(wernerFx(1), peaceful()))
                .C("«Мне нужна правда.»", 3, globAtLeast(60), wernerFx(1))
                .C("Молчать рядом", 4, always, wernerFx(1));
            b.node()
                .L("Вернер", "Потому что все молчали. Это не заговор — это инерция. Молчание передаётся, как насморк.")
                .L("Вернер", "Я старый трус. Но я могу стать хотя бы полезным трусом.")
                .go(-1);
            b.node()
                .L("Вернер", "Правда — в архиве. Статья о закрытом деле. Но архив заперт.")
                .L("Вернер", "Ключ... ну, ты заслужил. Не одним разговором — но заслужил.")
                .enter([](PlayerState& p) { p.wernerKey = true; })
                .go(-1);
            b.node()
                .L("Вернер", "Иногда присутствие важнее слов.")
                .L("Вернер", "Ладно. Возьми ключ от архива. Только тихо там.")
                .enter([](PlayerState& p) { p.wernerKey = true; })
                .go(-1);
        } else {
            b.node()
                .L("Вернер", "А, коматозник. Слышал про тебя. Весь город слышал — и весь город молчит.")
                .L("Ян", "Вы тоже будете молчать?")
                .L("Вернер", "У нас тут... нет. Не буду. Просто не сегодня, юноша.")
                .go(1);
            b.node()
                .C("«Здесь что-то произошло. Я это чувствую.»", 2, always, wernerFx(1))
                .C("«Все отводят глаза. Почему?»", 3, always, wernerFx(1))
                .C("Молчать рядом", 4, always, wernerFx(1));
            b.node()
                .L("Вернер", "Чувствуешь. Ну-ну. Чувства — плохой архивист. Они всё путают.")
                .L("Вернер", "Сначала узнай, что именно ты ищешь. А уж потом приходи с вопросами.")
                .go(-1);
            b.node()
                .L("Вернер", "Люди молчат по разным причинам. Стыд, страх, усталость. Это не заговор.")
                .L("Вернер", "Когда поймёшь, о чём вопрос, — приходи. Может, я заговорю.")
                .go(-1);
            b.node()
                .L("Вернер", "Иногда присутствие важнее слов.")
                .L("Вернер", "Сиди. Помолчи со старым ворчуном. Это тоже лечит.")
                .go(-1);
        }
        return b.build();
    });
}

const Dialogue& wernerArchive() {
    return g_cache.get("werner_archive", [] {
        DB b("werner_archive", "Архив");
        b.node()
            .N("Пыль, папки, папки, пыль. Статья из местной газеты: «Дело закрыто за отсутствием улик».")
            .N("В статье — твоё имя. Имя рядом вычеркнуто так, что бумага порвана. И фраза на полях карандашом: «свидетель слышал».")
            .L("Ян", "Слышал. Но не видел.")
            .enter(clueFx(CLUE_ARTICLE))
            .go(-1);
        return b.build();
    });
}

const Dialogue& tommyVisit(int n, bool knowsName) {
    if (n <= 1) {
        return g_cache.get(knowsName ? "tommy_1_named" : "tommy_1_plain", [knowsName] {
            DB b(knowsName ? "tommy_1_named" : "tommy_1_plain", "Ларёк · первый визит");
            if (knowsName) {
                b.node()
                    .N("Ларёк на углу. За прилавком — подросток. Он вздрагивает, когда ты называешь имя Эмиля.")
                    .L("Томми", "Я... я не могу. Не сегодня.")
                    .go(1);
            } else {
                b.node()
                    .N("Ларёк на углу. За прилавком — подросток. Ты спрашиваешь про зиму — про этот угол, про этот вечер.")
                    .L("Томми", "Какую зиму? Я... я не могу. Не сегодня.")
                    .go(1);
            }
            b.node()
                .C("«Хорошо. Я подожду.»", 2, always, combine(tommyFx(1), peaceful()))
                .C("«Ты был там той зимой?»", 3, always, tommyFx(-1))
                .C("Уйти", -1, always, nullptr);
            b.node()
                .L("Томми", "...Спасибо. Что не давишь. Мало кто так умеет.")
                .enter([](PlayerState& p) { p.tommyVisits++; })
                .go(-1);
            b.node()
                .L("Томми", "Не надо. Пожалуйста.")
                .N("Он прячет лицо. Дверь в кладовую закрывается — как тогда.")
                .enter([](PlayerState& p) { p.tommyVisits++; })
                .go(-1);
            return b.build();
        });
    }
    return g_cache.get("tommy_2", [] {
        DB b("tommy_2", "Ларёк · второй визит");
        b.node()
            .N("Томми выглядит так, будто не спал третью ночь. Смена — 15:00–22:00, как всегда.")
            .L("Томми", "Ты снова пришёл. И снова ничего не требуешь.")
            .go(1);
        b.node()
            .C("«Ты можешь говорить, когда будешь готов.»", 2, globAtLeast(40), combine(tommyFx(2), combine(peaceful(), glob(8))))
            .C("«Говорят, той зимой ты запирался в кладовой.»", 3, always, nullptr);
        b.node()
            .L("Томми", "Тот вечер. Я слышал крик. И не вышел. Я заперся — и слушал, как всё кончается.")
            .L("Томми", "Я никого не видел. Примет нет. Но я слышал. И я это помню каждую ночь.")
            .N("Крик. Зимний вечер. Эта комната. Обрывки складываются — но ещё не в картину.")
            .enter(combine(clueFx(CLUE_TOMMY), [](PlayerState& p) { p.tommySpoke = true; p.tommyVisits++; }))
            .go(-1);
        b.node()
            .L("Томми", "Да. И я ненавижу себя за это.")
            .L("Томми", "Подожди... ладно. Я скажу. Но потом — отпусти.")
            .L("Томми", "Я слышал крик. Не вышел. Кто-то ушёл — я слышал дверь. Больше ничего.")
            .N("Крик. Зимний вечер. Эта комната. Обрывки складываются — но ещё не в картину.")
            .enter(combine(clueFx(CLUE_TOMMY), [](PlayerState& p) { p.tommySpoke = true; p.tommyVisits++; }))
            .go(-1);
        return b.build();
    });
}

const Dialogue& tommyPressure() {
    return g_cache.get("tommy_pressure", [] {
        DB b("tommy_pressure", "Ларёк · давление");
        b.node()
            .L("Ян", "Ты обязан мне сказать! Ты обязан!")
            .L("Томми", "Нет. Нет-нет-нет.")
            .N("Страх замыкает его. Дверь кладовой — снова между вами. Теперь навсегда.")
            .enter([](PlayerState& p) { p.tommyPathClosed = true; })
            .go(-1);
        return b.build();
    });
}

const Dialogue& officerNote() {
    return g_cache.get("officer_note", [] {
        DB b("officer_note", "Участок");
        b.node()
            .L("Офицер", "Дежурный. Да, я помню то дело. Закрыли за отсутствием улик.")
            .L("Офицер", "Свидетель слышал, но не видел. Примет нет, следа нет. Классика.")
            .go(1);
        b.node()
            .C("«Можно копию записи?»", 2, [](const PlayerState& p) { return p.clues[CLUE_TOMMY]; }, nullptr)
            .C("«Что вы помните?»", 3, always, nullptr);
        // Условие с уликой Томми — плюсом к полноте (§10.1: «проще и полнее с уликой 5»).
        b.node()
            .L("Офицер", "Раз уж твой парень из ларька заговорил... да, возьми выписку.")
            .L("Офицер", "Только не устраивай тут цирк. Город и так на грани.")
            .enter(clueFx(CLUE_OFFICER))
            .go(-1);
        b.node()
            .L("Офицер", "Помню то, что в деле. Дело — пустое. Это и есть ответ.")
            .L("Офицер", "Если появятся слова — появится и запись. А пока — извини.")
            .go(-1);
        return b.build();
    });
}

const Dialogue& doctorVisit(int n) {
    if (n <= 1) {
        return g_cache.get("doctor_1", [] {
            DB b("doctor_1", "Клиника · первый приём");
            b.node()
                .L("Врач", "Садись. Как голова? Головокружения? Провалы?")
                .L("Ян", "Провалы — это всё, что у меня есть.")
                .L("Врач", "Это ожидаемо. Медкомиссия ограничила детали — но я вижу, ты готов.")
                .enter([](PlayerState& p) { p.clinicVisits++; })
                .go(-1);
            return b.build();
        });
    }
    return g_cache.get("doctor_2", [] {
        DB b("doctor_2", "Клиника · повторный приём");
        b.node()
            .L("Врач", "Второй визит. Значит, правда нужна сильнее, чем покой.")
            .L("Врач", "Вот моя записка из архива комиссии. Не для прессы — для тебя.")
            .N("В записке — медицинские формулировки и одна человеческая строка: «пациент утверждал, что слышал крик».")
            .enter(combine(clueFx(CLUE_DOCTOR), [](PlayerState& p) { p.clinicVisits++; }))
            .go(-1);
        return b.build();
    });
}

const Dialogue& emilParents(int step) {
    static std::deque<std::pair<int, Dialogue>> cache;
    for (auto& it : cache)
        if (it.first == step) return it.second;
    DB b(fmt("emil_parents_%d", step).c_str(), "Дом друга");
    if (step <= 1) {
        b.node()
            .N("Дверь открывается не сразу. Хозяйка смотрит на тебя так, будто видит двоих.")
            .L("Мать друга", "Ян... Боже. Ты похож на него. На... того вечера.")
            .L("Ян", "Я не помню почти ничего. Но я пытаюсь.")
            .enter([](PlayerState& p) { p.momSan = clampf(p.momSan - 4, 0, 100); })
            .go(-1);
    } else if (step == 2) {
        b.node()
            .L("Отец друга", "Зачем пришёл? Что ты хочешь от нас?")
            .C("«Я хочу помнить его.»", 1, globAtLeast(50), peaceful())
            .C("«Мне нужен его дневник.»", 1, globAtLeast(40), nullptr)
            .C("Уйти", -1, always, nullptr);
    } else {
        b.node()
            .L("Мать друга", "Он вёл дневник. После... того мы не могли его открыть.")
            .L("Мать друга", "Возьми. Ты... имеешь право знать, кем был твой друг.")
            .N("Ты открываешь дневник. Первые страницы — обычные: школа, погода, чей-то размашистый почерк.")
            .N("А потом — имя на полях, обведённое автором, когда тот скучал: Эмиль. Эмиль. Эмиль.")
            .go(1);
        b.node()
            .N("Мир схлопывается. Тело вспоминает раньше головы: вкус чая с корицей, ладонь на плече, «ну давай, трус» — голос, смеющийся сбоку.")
            .N("Колени подгибаются. Имя падает в пустоту памяти — и пустота откликается лицом. Оно пока расплывчато. Но оно есть.")
            .L("Ян", "(Эмиль...)")
            .enter(combine(clueFx(CLUE_DIARY), mom(-8)))
            .go(-1);
    }
    cache.push_back({step, b.build()});
    return cache.back().second;
}

const Dialogue& rutaFlowers() {
    return g_cache.get("ruta_flowers", [] {
        DB b("ruta_flowers", "«Лилии»");
        b.node()
            .L("Рута", "О, мой постоянный. Ты всегда покупал одно и то же... чтобы дома кто-то ждал.")
            .L("Ян", "Я не помню этого.")
            .L("Рута", "А твои руки помнят. Это даже важнее.")
            .go(1);
        b.node()
            .C("«Почему я это делал?»", 2, always, mom(6))
            .C("«Кто ждал?»", 3, always, mom(3));
        b.node()
            .L("Рута", "Ты говорил — привычка. Но я видела твоё лицо, когда выбирал их. Это не привычка.")
            .L("Рута", "Забирай свои. Свежие.")
            .enter(peaceful())
            .go(-1);
        b.node()
            .L("Рута", "Кто-то, кто стоит у окна. Или ждёт в дверях. Я не знаю больше, Ян.")
            .L("Рута", "Но цветы — это твой язык. Не теряй его.")
            .go(-1);
        return b.build();
    });
}

const Dialogue& departure() {
    return g_cache.get("departure", [] {
        DB b("departure", "Об отъезде", true);
        b.node()
            .N("Девятый день. Вечер. Мира (или сам Кайл — если вы сблизились) останавливает тебя.")
            .L("Мира", "Кайл уезжает учиться. В пятницу. Он просил сказать — или не просил, но ты должен знать.")
            .L("Ян", "Пятница...")
            .L("Мира", "Дедлайн не сдвигается. Время — твоё. Только твоё.")
            .enter([](PlayerState& p) { p.departureAnnounced = true; })
            .go(-1);
        return b.build();
    });
}

const Dialogue& boardAnalysis() {
    return g_cache.get("board_analysis", [] {
        DB b("board_analysis", "Разбор", true);
        b.node()
            .N("Девять карточек на доске. Нитки между ними — как вены. Ты выключаешь свет в комнате и смотришь долго.")
            .N("Сообщение из телефона. Фото. Мемориал. Дневник. Слово Томми. Записка офицера. Зеркало. Записка врача. Статья.")
            .N("Имя. Зимняя дата. Ларёк. Крик. Закрытое дело. Каждый осколок — осколок тебя самого.")
            .go(1);
        b.node()
            .N("Начало. Эмиль — лучший друг с детства. Тот, кто приносил цветы, потому что ты забывал о них, а они — нет.")
            .N("Он написал: «Захожу в ларёк на пятнадцать минут». Захожу — и не выходит.")
            .N("Ограбление. Человек в кепке. Крик — его слышал Томми, запертый в кладовой, и не вышел.")
            .go(2);
        b.node()
            .N("Дальше — то, чего нет ни в одном протоколе. Ты подходил к телу. Твой друг лежал на полу ларька.")
            .N("Убийца видел тебя. Ты успел уйти. И где-то между телом и домом — тебя догнали или ты упал сам.")
            .N("Через десять минут тебя нашли без сознания. С травмой головы. Не во дворе — в том же зимнем вечере, рядом с ним.")
            .go(3);
        b.node()
            .N("«Ты просто упал», — сказал врач. «Просто упал», — повторила мать. Город промолчал в ответ.")
            .N("Это была неправда. Не злая — трусливая. Кома забрала не только память: она избавила всех от разговора.")
            .N("Теперь ясно: ты упал не во дворе. Ты упал в тот вечер — после того, как увидел его. Отсюда — дыра. Отсюда — цветы.")
            .go(4);
        b.node()
            .N("Зеркало: Кайл — не Эмиль. «Он — он, а я — я». Больше не нужно прятаться за чужое лицо.")
            .N("Следствие закрыто за отсутствием улик. Человек в кепке не исчез — он просто не появляется на свету.")
            .N("Память вернулась не волшебным моментом — её принесли люди, места и твоё собственное тело. Теперь это не дыра. Это история.")
            .enter([](PlayerState& p) { p.analysisDone = true; p.kyleKnowsTruth = true; })
            .go(-1);
        return b.build();
    });
}

const Dialogue& panicScene() {
    return g_cache.get("panic", [] {
        DB b("panic", "Паника", true);
        b.node()
            .N("Стены сходятся. Звук обрывается в ушах. Тело дрожит — мелко, предательски.")
            .N("Ты не можешь дышать. Ты не можешь думать. Сколько это длится — секунды или годы?")
            .N("Когда всё возвращается — время уже ушло. И кто-то, возможно, видел.")
            .go(-1);
        return b.build();
    });
}

const Dialogue& defeatScene() {
    return g_cache.get("defeat", [] {
        DB b("defeat", "Поражение", true);
        b.node()
            .N("Руки за спиной. Голоса сверху. Форма, синие огни, чей-то чужой плач.")
            .N("Тебя увели. Город смотрит вслед — и на этот раз не отводит глаза.")
            .go(-1);
        return b.build();
    });
}

// ================= Финалы =================

const Dialogue& endingScene(const char* key) {
    std::string id = std::string("end_") + key;
    return g_cache.get(id, [key] {
        DB b((std::string("end_") + key).c_str(), "Финал", true);
        std::string k = key;
        if (k == "stay") {
            b.node()
                .N("«Остаться»")
                .N("Ты говоришь Кайлу правду. Всю — про зеркало, про страх, про то, как привык прятаться за его лицо.")
                .L("Ян", "Я достаточно знаю тебя, чтобы не хотеть, чтобы ты уходил. Но решать тебе.")
                .L("Кайл", "Он — он, а я — я. И я остаюсь. Не вместо него. Просто — здесь.")
                .N("Эмиль не возвращается. Никто не возвращается. Меняется только способность жить с памятью.")
                .go(1);
            b.node()
                .N("Близкие приходят. Мира. Вернер. Даже Томми — молча, в дверях.")
                .N("Цветы на балконе доживают до второй недели. И дольше.")
                .go(-1);
        } else if (k == "chance") {
            b.node()
                .N("«Второй шанс»")
                .L("Ян", "Я не хочу иметь дела с тем, что ты делал. Но я тебя знаю. Один шанс дам.")
                .L("Кайл", "Я знаю правду. Я не убегу. Но и не буду делать вид, что ничего не было.")
                .N("Он остаётся на дистанции. Шанс есть. Он не равен прощению — и это честно.")
                .go(1);
            b.node()
                .N("Город снова учится говорить. Медленно, через слово, через паузу.")
                .go(-1);
        } else if (k == "zero") {
            b.node()
                .N("«Ноль»")
                .N("Кайл понимает зеркало. Но о деяниях он узнаёт только сейчас — из твоих слов и твоего двора.")
                .N("Ты сжигаешь заметки, фотографии и распечатки во дворе. Пламя жадно и тихо.")
                .L("Ян", "Я это делал. Но больше не буду.")
                .N("Это не гарантия исцеления. Это попытка начать заново.")
                .go(-1);
        } else if (k == "alone") {
            b.node()
                .N("«Один»")
                .N("Кайл стоит по ту сторону стекла и отводит глаза. Он боится тебя — и он прав.")
                .N("Суд. Зал. Стол подсудимых. Наказание строгое: близость не отменяет поступок.")
                .N("Голоса свидетелей звучат, как эхо в пустой комнате. Ты слушаешь до конца.")
                .go(-1);
        } else if (k == "verdict") {
            b.node()
                .N("«Приговор»")
                .N("Суд учитывает травму, амнезию, четыре месяца комы. Но не стирает ответственность.")
                .L("Кайл", "Мне страшно. Но если сможешь — шанс дам.")
                .N("Это более мягкая концовка. Но не счастливая. Счастье здесь вообще не при чём.")
                .go(-1);
        } else if (k == "madness") {
            b.node()
                .N("«Безумие»")
                .N("Суд признаёт невменяемость. Условное освобождение. Монтаж психбольницы: белые стены, чужие голоса.")
                .N("Ты собираешь заметки, «атлас города» и острый снимок камеры ларька. Глубины открываются.")
                .go(1);
            b.node()
                .N("Старые полуподвальные кварталы. Туман, который не рассеивается. Глубокий дом. Мужчина за столом.")
                .L("Человек в кепке", "Знатно ты шуму наделал. Не думал, что он был так для тебя важен.")
                .N("Он говорит это ровно, как говорят о погоде. Это страшнее любого крика.")
                .go(2);
            b.node()
                .N("Дальше — сдержанная финальная сцена. Без натурализма. Без оправданий.")
                .N("Дело Lindenstraße закрыли по его словам. Цветы на балконе дожили до второй недели.")
                .go(-1);
        } else if (k == "loop") {
            b.node()
                .N("«Петля»")
                .N("Кайл уезжает продолжать учёбу. Поезд уходит в пятницу. Город снова замолкает.")
                .N("Ты остаёшься один со своими мыслями. И никто — даже ты сам — не знает, зачем всё это было нужно.")
                .go(-1);
        } else {
            // Убийство → суд.
            b.node()
                .N("«Суд»")
                .N("Убийство перебило обычную ветку истории. Теперь её пишут протоколы и свидетельские показания.")
                .N("Город отворачивается. Полиция приходит за тобой. Кайл смотрит — или не смотрит.")
                .N("История Эмиля остаётся незакрытой. А твоя — закрыта слишком рано.")
                .go(-1);
        }
        return b.build();
    });
}

const Dialogue& byId(const std::string& id) {
    if (id == "mother_photo") return motherPhoto();
    if (id == "parents_talk") return parentsTalk();
    if (id == "mail_read") return mailRead();
    if (id == "phone_message") return phoneMessage();
    if (id == "memorial_named") return memorialScene(true);
    if (id == "memorial_plain") return memorialScene(false);
    if (id == "kyle_first") return kyleFirst(true);
    if (id == "kyle_first_plain") return kyleFirst(false);
    if (id == "kyle_approach") return kyleApproach();
    if (id == "kyle_mirror") return kyleMirror();
    if (id == "kyle_talk") return kyleTalk();
    if (id == "mira_school") return miraSchool();
    if (id == "mira_lunch") return miraLunch();
    if (id == "mira_letter") return miraLetter();
    if (id == "werner_trust") return wernerTrust(true);
    if (id == "werner_trust_plain") return wernerTrust(false);
    if (id == "werner_archive") return wernerArchive();
    if (id == "tommy_1") return tommyVisit(1, true);
    if (id == "tommy_1_plain") return tommyVisit(1, false);
    if (id == "tommy_2") return tommyVisit(2, true);
    if (id == "tommy_pressure") return tommyPressure();
    if (id == "officer_note") return officerNote();
    if (id == "doctor_1") return doctorVisit(1);
    if (id == "doctor_2") return doctorVisit(2);
    if (id == "ruta_flowers") return rutaFlowers();
    if (id == "departure") return departure();
    if (id == "board_analysis") return boardAnalysis();
    if (id == "panic") return panicScene();
    if (id == "defeat") return defeatScene();
    return prologue();
}

} // namespace Story
