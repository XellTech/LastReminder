// Программный микшер: процедурные SFX, позиционный звук, генеративная музыка.
#pragma once
#include "common.h"

enum class Sfx {
    Footstep, FootstepRun, FootstepSneak,
    Door, DoorLocked, Scream, Hit, Grapple,
    UI, Confirm, Phone, PhoneOld,
    Water, Birds, Thunder,
    Heartbeat, Breath, Panic,
    Fire, Camera, Pickup, Page,
};

struct SoundEvent {
    Sfx sfx;
    Vec2 pos;          // мировая позиция (для позиционирования)
    bool positional = true;
    f32 gain = 1.0f;
    f32 pitch = 1.0f;
    f32 occlusion = 0.0f; // 0..1 — сколько сигнала срезают стены (передаёт мир)
};

class Audio {
public:
    bool init();
    void shutdown();

    // Основной поток звука (вызывается из аудиопотока SDL).
    void mix(u8* stream, int bytes);

    // Потокобезопасная отправка события (копирует буфер в очередь).
    void emit(const SoundEvent& ev);
    // Удобные обёртки
    void emitAt(Sfx s, Vec2 pos, int mapId, f32 gain, f32 pitch, f32 occlusion);
    void emit2D(Sfx s, f32 gain, f32 pitch = 1.0f);

    void setListener(Vec2 pos, int mapId);
    void setVolumes(f32 master, f32 sfx, f32 music);
    void setMusicState(f32 calm, f32 tension, f32 echo, bool heartbeat);
    // Непрерывный дождь (0..1).
    void setRain(f32 intensity);

    bool ready() const { return initialized; }

private:
    struct Voice {
        std::vector<f32> samples;
        size_t pos = 0;
        f32 gl = 0, gr = 0;
        f32 lpf = 0, lpfA = 0.35f;
        bool loop = false;
        bool active = false;
    };
    struct PendingEvent {
        SoundEvent ev;
    };

    bool initialized = false;
    int sampleRate = 44100;

    std::vector<Voice> voices;
    std::vector<PendingEvent> queue;    // под защитой мьютекса
    void* mutex = nullptr;

    Vec2 listener{0, 0};
    int listenerMap = 0;
    f32 volMaster = 1, volSfx = 1, volMusic = 1;

    // Музыка: состояние слоёв.
    f32 mCalm = 1, mTension = 0, mEcho = 0.35f;
    bool mHeartbeat = false;
    f32 rainIntensity = 0;

    // Синтезированные буферы.
    std::vector<f32> sBuf[(int)Sfx::Page + 1];
    void synthAll();

    // Музыкальный секвенсор (вызывается из mix, частота кадров микса).
    f32 musicPhase = 0;
    int musicStep = 0;
    f32 musicTimer = 0;
    f32 echoBufL[44100] = {0}, echoBufR[44100] = {0};
    int echoPos = 0;
    f32 heartbeatTimer = 0;

    void startVoice(const std::vector<f32>& smp, f32 gl, f32 gr, f32 pitch, bool loop = false);
    void scheduleMusic(f32 dtSampleBlock);
    friend struct AudioAccess;
};

extern Audio g_audio;
