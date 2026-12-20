// Программный микшер и синтез звуков. Без внешних ассетов: всё генерируется.
#include "audio.h"
#include <mutex>
#include <chrono>

Audio g_audio;

namespace {

struct StdMutex {
    std::mutex m;
};
inline StdMutex* M(void* p) { return (StdMutex*)p; }

// Мелкий белый шум (xorshift), для синтеза.
struct Noise {
    u32 s;
    explicit Noise(u32 seed = 0x1234567u) : s(seed ? seed : 1) {}
    f32 next() {
        s ^= s << 13; s ^= s >> 17; s ^= s << 5;
        return ((s & 0xFFFFFF) / 8388608.0f) - 1.0f;
    }
};

} // namespace

bool Audio::init() {
    mutex = new StdMutex();
    synthAll();
    voices.resize(48);
    initialized = true;
    return true;
}

void Audio::shutdown() {
    if (mutex) { delete M(mutex); mutex = nullptr; }
    initialized = false;
}

void Audio::setListener(Vec2 pos, int mapId) {
    if (!initialized) return;
    std::lock_guard<std::mutex> lock(M(mutex)->m);
    listener = pos;
    listenerMap = mapId;
}

void Audio::setVolumes(f32 master, f32 sfx, f32 music) {
    volMaster = clampf(master, 0, 1.5f);
    volSfx = clampf(sfx, 0, 1.5f);
    volMusic = clampf(music, 0, 1.5f);
}

void Audio::setMusicState(f32 calm, f32 tension, f32 echo, bool heartbeat) {
    mCalm = calm; mTension = tension; mEcho = echo; mHeartbeat = heartbeat;
}

void Audio::setRain(f32 intensity) {
    rainIntensity = clampf(intensity, 0, 1);
}

void Audio::emit(const SoundEvent& ev) {
    if (!initialized) return;
    std::lock_guard<std::mutex> lock(M(mutex)->m);
    if (queue.size() < 128) queue.push_back({ev});
}

void Audio::emitAt(Sfx s, Vec2 pos, int mapId, f32 gain, f32 pitch, f32 occlusion) {
    SoundEvent ev;
    ev.sfx = s;
    ev.pos = pos;
    ev.gain = gain;
    ev.pitch = pitch;
    ev.occlusion = occlusion;
    ev.positional = true;
    (void)mapId;
    emit(ev);
}

void Audio::emit2D(Sfx s, f32 gain, f32 pitch) {
    SoundEvent ev;
    ev.sfx = s;
    ev.gain = gain;
    ev.pitch = pitch;
    ev.positional = false;
    emit(ev);
}

void Audio::startVoice(const std::vector<f32>& smp, f32 gl, f32 gr, f32 pitch, bool loop) {
    for (auto& v : voices) {
        if (v.active) continue;
        v.samples = smp;
        v.pos = 0;
        v.gl = gl; v.gr = gr;
        v.lpf = 0;
        v.lpfA = clampf(0.25f * pitch, 0.05f, 1.0f);
        v.loop = loop;
        v.active = true;
        (void)pitch;
        return;
    }
}

// ---------------- Синтез буферов SFX ----------------
void Audio::synthAll() {
    const int SR = sampleRate;
    Noise nz;
    auto silence = [&](int n) { return std::vector<f32>(n, 0.0f); };

    // Шаг: короткий шум с фильтром и «ударом».
    auto makeStep = [&](f32 low, f32 bright, f32 len) {
        int n = (int)(len * SR);
        std::vector<f32> b(n);
        f32 lp = 0;
        for (int i = 0; i < n; i++) {
            f32 s = nz.next();
            lp += (s - lp) * (0.12f + bright * 0.25f);
            f32 t = (f32)i / n;
            f32 e = std::exp(-t * 9.0f);
            b[i] = lp * e * low;
        }
        return b;
    };
    sBuf[(int)Sfx::Footstep] = makeStep(0.9f, 0.35f, 0.13f);
    sBuf[(int)Sfx::FootstepRun] = makeStep(1.2f, 0.55f, 0.11f);
    sBuf[(int)Sfx::FootstepSneak] = makeStep(0.5f, 0.12f, 0.16f);

    // Дверь: скрип + щелчок.
    {
        int n = (int)(0.55f * SR);
        std::vector<f32> b(n);
        f32 ph = 0;
        for (int i = 0; i < n; i++) {
            f32 t = (f32)i / n;
            f32 freq = 90 + 240 * t * t;
            ph += freq / SR;
            f32 e = std::sin(3.14159f * t) * (1 - t * 0.4f);
            b[i] = (std::sin(ph * 6.28318f) * 0.25f + nz.next() * 0.10f) * e;
            if (t > 0.86f) b[i] += nz.next() * 0.5f * std::exp(-(t - 0.86f) * 60);
        }
        sBuf[(int)Sfx::Door] = b;
        sBuf[(int)Sfx::DoorLocked] = makeStep(1.3f, 0.6f, 0.1f);
    }

    // Крик: грубый тон с вибрато и шумом.
    {
        int n = (int)(1.25f * SR);
        std::vector<f32> b(n);
        f32 ph = 0;
        for (int i = 0; i < n; i++) {
            f32 t = (f32)i / n;
            f32 freq = 300 - 130 * t + 28 * std::sin(t * 34);
            ph += freq / SR;
            f32 saw = 2.0f * (ph - std::floor(ph + 0.5f));
            f32 e = std::min(1.0f, t * 14.0f) * std::exp(-t * 2.2f);
            b[i] = (saw * 0.42f + nz.next() * 0.30f) * e * 0.85f;
        }
        sBuf[(int)Sfx::Scream] = b;
    }

    // Удар / борьба.
    {
        int n = (int)(0.35f * SR);
        std::vector<f32> b(n);
        f32 ph = 0;
        for (int i = 0; i < n; i++) {
            f32 t = (f32)i / n;
            ph += (68 - 30 * t) / SR;
            b[i] = (std::sin(ph * 6.28318f) * 0.9f + nz.next() * 0.55f) * std::exp(-t * 13.0f);
        }
        sBuf[(int)Sfx::Hit] = b;
        sBuf[(int)Sfx::Grapple] = makeStep(1.1f, 0.7f, 0.22f);
    }

    // UI / подтверждение / телефон.
    {
        auto tone = [&](f32 f0, f32 f1, f32 len, f32 vol) {
            int n = (int)(len * SR);
            std::vector<f32> b(n);
            f32 ph = 0;
            for (int i = 0; i < n; i++) {
                f32 t = (f32)i / n;
                f32 freq = lerpf(f0, f1, t);
                ph += freq / SR;
                b[i] = std::sin(ph * 6.28318f) * vol * std::min(1.0f, t * 30) * std::exp(-t * 6.5f);
            }
            return b;
        };
        sBuf[(int)Sfx::UI] = tone(620, 520, 0.07f, 0.35f);
        sBuf[(int)Sfx::Confirm] = tone(520, 880, 0.12f, 0.4f);
        sBuf[(int)Sfx::Phone] = tone(941, 1209, 0.16f, 0.3f);
        sBuf[(int)Sfx::PhoneOld] = tone(380, 380, 0.5f, 0.32f);
        sBuf[(int)Sfx::Pickup] = tone(440, 660, 0.1f, 0.32f);
        sBuf[(int)Sfx::Page] = makeStep(0.5f, 0.8f, 0.12f);
        sBuf[(int)Sfx::Camera] = tone(1800, 900, 0.06f, 0.28f);
    }

    // Вода / гром / огонь / птицы.
    {
        int n = (int)(0.7f * SR);
        std::vector<f32> b(n);
        f32 lp = 0;
        for (int i = 0; i < n; i++) {
            f32 t = (f32)i / n;
            lp += (nz.next() - lp) * 0.16f;
            b[i] = lp * std::exp(-t * 4.0f) * 1.1f;
        }
        sBuf[(int)Sfx::Water] = b;

        n = (int)(2.4f * SR);
        b.resize(n);
        lp = 0;
        f32 ph = 0;
        for (int i = 0; i < n; i++) {
            f32 t = (f32)i / n;
            lp += (nz.next() - lp) * (0.02f + 0.3f * t);
            ph += (36 + 26 * t) / SR;
            f32 rumble = std::sin(ph * 6.28318f) * std::exp(-t * 1.7f);
            b[i] = (lp * 0.7f + rumble * 0.75f) * std::min(1.0f, t * 8) * 0.9f;
        }
        sBuf[(int)Sfx::Thunder] = b;

        // Птицы: несколько чириков.
        n = (int)(0.9f * SR);
        b.assign(n, 0);
        for (int k = 0; k < 3; k++) {
            f32 p = 0;
            int off = k * (int)(0.22f * SR);
            f32 f0 = 2300 + k * 340;
            for (int i = 0; i < (int)(0.12f * SR) && off + i < n; i++) {
                f32 t = (f32)i / (0.12f * SR);
                f32 freq = f0 * (1 + 0.22f * std::sin(t * 22));
                p += freq / SR;
                b[off + i] += std::sin(p * 6.28318f) * 0.30f * std::sin(t * 3.14159f);
            }
        }
        sBuf[(int)Sfx::Birds] = b;

        n = (int)(1.6f * SR);
        b.assign(n, 0);
        for (int i = 0; i < n; i++) {
            f32 t = (f32)i / n;
            f32 crackle = (nz.next() > 0.86f) ? nz.next() * 0.7f : 0;
            b[i] = (nz.next() * 0.06f + crackle) * (0.6f + 0.4f * std::sin(t * 9));
        }
        sBuf[(int)Sfx::Fire] = b;
    }

    // Сердцебиение: «луб-дуб».
    {
        int n = (int)(0.85f * SR);
        std::vector<f32> b(n, 0);
        auto thump = [&](f32 at, f32 f, f32 vol) {
            int off = (int)(at * SR);
            f32 ph = 0;
            for (int i = 0; off + i < n && i < (int)(0.16f * SR); i++) {
                f32 t = (f32)i / (0.16f * SR);
                ph += (f * (1 - t * 0.35f)) / SR;
                b[off + i] += std::sin(ph * 6.28318f) * vol * std::exp(-t * 7);
            }
        };
        thump(0.0f, 58, 1.0f);
        thump(0.30f, 50, 0.72f);
        sBuf[(int)Sfx::Heartbeat] = b;
    }

    // Дыхание / паника.
    {
        int n = (int)(1.3f * SR);
        std::vector<f32> b(n);
        f32 lp = 0;
        for (int i = 0; i < n; i++) {
            f32 t = (f32)i / n;
            lp += (nz.next() - lp) * 0.09f;
            f32 e = std::sin(t * 3.14159f) * std::min(1.0f, t * 5);
            b[i] = lp * e * 0.7f;
        }
        sBuf[(int)Sfx::Breath] = b;
        sBuf[(int)Sfx::Panic] = sBuf[(int)Sfx::Breath];
    }

    // Резерв — тишина для неиспользуемых.
    for (int i = 0; i <= (int)Sfx::Page; i++)
        if (sBuf[i].empty()) sBuf[i] = silence(SR / 10);
}

// ---------------- Микс ----------------
void Audio::mix(u8* stream, int bytes) {
    f32* out = (f32*)stream;
    int frames = bytes / (int)(sizeof(f32) * 2);
    if (!initialized) {
        memset(stream, 0, bytes);
        return;
    }

    // Забираем очередь.
    std::vector<PendingEvent> evs;
    {
        std::lock_guard<std::mutex> lock(M(mutex)->m);
        evs.swap(queue);
    }

    for (auto& e : evs) {
        const SoundEvent& ev = e.ev;
        const std::vector<f32>& smp = sBuf[(int)ev.sfx];
        f32 gl = 0, gr = 0;
        f32 occ = 1.0f - clampf(ev.occlusion, 0, 1);
        if (ev.positional) {
            Vec2 d = ev.pos - listener;
            f32 dist = d.len();
            f32 atten = 1.0f / (1.0f + dist * dist * 0.0022f);
            f32 pan = clampf(d.x / 26.0f, -1, 1);
            gl = atten * (1 - clampf(pan, 0, 1)) * 0.85f + atten * 0.15f;
            gr = atten * (1 + clampf(pan, -1, 0)) * 0.85f + atten * 0.15f;
            gl *= occ; gr *= occ;
        } else {
            gl = gr = 0.85f;
        }
        f32 g = ev.gain * volSfx;
        startVoice(smp, gl * g, gr * g, ev.pitch, false);
    }

    // Дождь — постоянный голос, держим занятым индексом 0 (отдельно).
    static int rainVoice = -1;
    if (rainIntensity > 0.01f) {
        if (rainVoice < 0) {
            for (int i = 0; i < (int)voices.size(); i++)
                if (!voices[i].active) {
                    rainVoice = i;
                    voices[i].samples.assign(22050, 0);
                    // Непрерывный шум дождя.
                    Noise rn(999);
                    f32 lp = 0;
                    for (int j = 0; j < 22050; j++) {
                        lp += (rn.next() - lp) * 0.22f;
                        voices[i].samples[j] = lp * 0.4f;
                    }
                    voices[i].loop = true;
                    voices[i].active = true;
                    voices[i].pos = 0;
                    break;
                }
        }
        if (rainVoice >= 0) {
            voices[rainVoice].gl = rainIntensity * 0.5f * volSfx;
            voices[rainVoice].gr = rainIntensity * 0.5f * volSfx;
        }
    } else if (rainVoice >= 0) {
        voices[rainVoice].active = false;
        rainVoice = -1;
    }

    // Музыкальный секвенсор: продвигаем время.
    scheduleMusic((f32)frames / sampleRate);

    // Основной цикл микса.
    f32 echoSend = mEcho * 0.55f;
    for (int i = 0; i < frames; i++) {
        f32 l = 0, r = 0;
        for (auto& v : voices) {
            if (!v.active || v.samples.empty()) continue;
            if (v.pos >= v.samples.size()) {
                if (v.loop) v.pos = 0;
                else { v.active = false; continue; }
            }
            f32 s = v.samples[v.pos++];
            // Простой НЧ-фильтр для «мягкости».
            v.lpf += (s - v.lpf) * v.lpfA;
            l += v.lpf * v.gl;
            r += v.lpf * v.gr;
        }
        // Эхо (музыкальный слой добавляется ниже по громкости).
        f32 el = echoBufL[echoPos], er = echoBufR[echoPos];
        echoBufL[echoPos] = l * echoSend + el * (0.38f + mEcho * 0.25f);
        echoBufR[echoPos] = r * echoSend + er * (0.38f + mEcho * 0.25f);
        echoPos = (echoPos + 1) % 44100;
        l += el * 0.6f;
        r += er * 0.6f;

        l *= volMaster;
        r *= volMaster;
        out[i * 2] = clampf(l, -1, 1);
        out[i * 2 + 1] = clampf(r, -1, 1);
    }
}

// Музыка: тихая арпеджио-петля с басом и слоями напряжения/сердцебиения.
void Audio::scheduleMusic(f32 dt) {
    // Темп ~ 68 BPM.
    f32 spb = 60.0f / 68.0f;
    f32 stepDur = spb / 4.0f;

    // Слои напряжения — непрерывный дрон (добавляем голосами редко).
    static f32 droneTimer = 0;
    droneTimer -= dt;
    if (droneTimer <= 0) {
        droneTimer = 2.6f;
        // Дрон: две расстроенные синусоиды, громкость = tension.
        if (mTension > 0.03f || mCalm > 0.03f) {
            for (auto& v : voices) {
                if (v.active) continue;
                int n = (int)(2.8f * sampleRate);
                v.samples.resize(n);
                f32 ph1 = 0, ph2 = 0;
                f32 vol = (0.05f * mCalm + 0.11f * mTension) * volMusic;
                for (int i = 0; i < n; i++) {
                    f32 t = (f32)i / n;
                    ph1 += 55.0f / sampleRate;
                    ph2 += 55.6f / sampleRate;
                    f32 e = std::min(1.0f, t * 3) * std::min(1.0f, (1 - t) * 3);
                    v.samples[i] = (std::sin(ph1 * 6.28318f) + std::sin(ph2 * 6.28318f)) * 0.5f * e * vol;
                }
                v.pos = 0;
                v.gl = v.gr = 1.0f;
                v.lpfA = 0.12f;
                v.loop = false;
                v.active = true;
                break;
            }
        }
    }

    musicTimer -= dt;
    while (musicTimer <= 0) {
        musicTimer += stepDur;
        // Гармония: Am - F - C - G по 4 такта.
        static const int chords[4][3] = {{57, 60, 64}, {53, 57, 60}, {48, 52, 55}, {55, 59, 62}};
        int bar = (musicStep / 16) % 4;
        int stepInBar = musicStep % 16;
        auto noteFreq = [](int midi) { return 440.0f * std::pow(2.0f, (midi - 69) / 12.0f); };

        // Арпеджио (тихое, только при спокойной музыке).
        if (mCalm > 0.03f && (stepInBar % 2 == 0)) {
            int idx = (stepInBar / 2) % 4;
            int note = chords[bar][idx % 3] + (idx == 3 ? 12 : 0);
            for (auto& v : voices) {
                if (v.active) continue;
                int n = (int)(stepDur * 2.2f * sampleRate);
                v.samples.resize(n);
                f32 ph = 0, f = noteFreq(note);
                f32 vol = 0.10f * mCalm * volMusic;
                for (int i = 0; i < n; i++) {
                    f32 t = (f32)i / n;
                    ph += f / sampleRate;
                    f32 sine = std::sin(ph * 6.28318f);
                    f32 tri = 2.0f * std::fabs(2.0f * (ph - std::floor(ph + 0.5f))) - 1.0f;
                    v.samples[i] = (sine * 0.7f + tri * 0.3f) * std::exp(-t * 5.5f) * vol;
                }
                v.pos = 0;
                v.gl = 0.9f; v.gr = 1.0f;
                v.lpfA = 0.55f;
                v.active = true;
                break;
            }
        }
        // Бас на границе такта.
        if (stepInBar == 0) {
            for (auto& v : voices) {
                if (v.active) continue;
                int n = (int)(spb * 2.2f * sampleRate);
                v.samples.resize(n);
                f32 ph = 0, f = noteFreq(chords[bar][0] - 24);
                f32 vol = (0.09f + 0.10f * mTension) * volMusic;
                for (int i = 0; i < n; i++) {
                    f32 t = (f32)i / n;
                    ph += f / sampleRate;
                    v.samples[i] = std::sin(ph * 6.28318f) * std::exp(-t * 1.9f) * vol;
                }
                v.pos = 0;
                v.gl = v.gr = 1.0f;
                v.lpfA = 0.2f;
                v.active = true;
                break;
            }
        }
        musicStep++;
    }

    // Сердцебиение — отдельный слой при низком моментальном рассудке.
    if (mHeartbeat) {
        heartbeatTimer -= dt;
        if (heartbeatTimer <= 0) {
            heartbeatTimer = 0.92f;
            for (auto& v : voices) {
                if (v.active) continue;
                v.samples = sBuf[(int)Sfx::Heartbeat];
                v.pos = 0;
                v.gl = v.gr = 0.55f * volSfx;
                v.lpfA = 0.4f;
                v.active = true;
                break;
            }
        }
    }
}
