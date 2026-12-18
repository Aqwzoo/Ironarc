#pragma once

#include "math_json.hpp"
#include "raylib.h"
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace ia {

class SynthAudio {
public:
    enum SfxId {
        CLASH_LIGHT = 0,
        CLASH_HEAVY,
        PARRY_RING,
        PLATE_DEFLECT,
        GAP_STRIKE,
        WOOD_THUD,
        WHOOSH,
        POSTURE_BREAK,
        FOOTSTEP,
        UI_TICK,
        VICTORY_CHORD,
        DEFEAT_DROP,
        SFX_COUNT
    };

    void init() {
        if (!IsAudioDeviceReady()) return;
        ready_ = true;
        Rng rng(0x5A17B0E1u);

        sounds_[CLASH_LIGHT]   = bakeSteelClash(rng, 0.24f, 1.0f);
        sounds_[CLASH_HEAVY]   = bakeSteelClash(rng, 0.42f, 0.78f);
        sounds_[PARRY_RING]    = bakeParryRing(0.65f);
        sounds_[PLATE_DEFLECT] = bakePlateDeflect(rng, 0.28f);
        sounds_[GAP_STRIKE]    = bakeGapStrike(rng, 0.20f);
        sounds_[WOOD_THUD]     = bakeWoodThud(rng, 0.14f);
        sounds_[WHOOSH]        = bakeWhoosh(rng, 0.22f);
        sounds_[POSTURE_BREAK] = bakePostureBreak(rng, 0.55f);
        sounds_[FOOTSTEP]      = bakeFootstep(rng, 0.08f);
        sounds_[UI_TICK]       = bakeUiTick(0.055f);
        sounds_[VICTORY_CHORD] = bakeChord(true, 0.90f);
        sounds_[DEFEAT_DROP]   = bakeChord(false, 0.75f);
    }

    void shutdown() {
        if (!ready_) return;
        for (auto& s : sounds_) {
            if (s.loaded) {
                UnloadSound(s.snd);
                s.loaded = false;
            }
        }
        ready_ = false;
    }

    void toggleMute() { muted_ = !muted_; }
    bool isMuted() const { return muted_; }

    void play(SfxId id, float volume = 0.75f, float pitch = 1.0f) {
        if (!ready_ || muted_ || id < 0 || id >= SFX_COUNT) return;
        if (!sounds_[id].loaded) return;
        SetSoundVolume(sounds_[id].snd, clampf(volume, 0.0f, 1.0f));
        SetSoundPitch(sounds_[id].snd, clampf(pitch, 0.45f, 1.85f));
        PlaySound(sounds_[id].snd);
    }

private:
    static constexpr int SR = 44100;

    struct Slot {
        Sound snd{};
        bool loaded = false;
    };

    std::array<Slot, SFX_COUNT> sounds_{};
    bool ready_ = false;
    bool muted_ = false;

    static Slot uploadPcm(const std::vector<float>& pcm) {
        Slot out{};
        if (pcm.empty()) return out;
        unsigned int bytes = static_cast<unsigned int>(pcm.size() * sizeof(int16_t));
        auto* buf = static_cast<int16_t*>(MemAlloc(bytes));
        if (!buf) return out;
        for (size_t i = 0; i < pcm.size(); ++i) {
            float s = clampf(pcm[i], -0.98f, 0.98f);
            buf[i] = static_cast<int16_t>(s * 32767.0f);
        }
        Wave w{};
        w.frameCount = static_cast<unsigned int>(pcm.size());
        w.sampleRate = SR;
        w.sampleSize = 16;
        w.channels = 1;
        w.data = buf;
        out.snd = LoadSoundFromWave(w);
        UnloadWave(w);
        out.loaded = true;
        return out;
    }

    static Slot bakeSteelClash(Rng& rng, float dur, float pitchScale) {
        size_t n = static_cast<size_t>(dur * SR);
        std::vector<float> pcm(n, 0.0f);
        const float freqs[] = {1120.0f, 1890.0f, 2740.0f, 3690.0f, 5120.0f};
        const float decays[] = {12.0f, 16.0f, 22.0f, 28.0f, 38.0f};
        const float amps[] = {0.30f, 0.24f, 0.18f, 0.12f, 0.08f};
        for (size_t i = 0; i < n; ++i) {
            float t = static_cast<float>(i) / SR;
            float sig = 0.0f;
            for (int k = 0; k < 5; ++k) {
                float fm = 18.0f * std::exp(-t * 45.0f) * std::sin(TAU_F * 630.0f * t);
                sig += amps[k] * std::sin(TAU_F * freqs[k] * pitchScale * t + fm) * std::exp(-decays[k] * t);
            }
            float transient = rng.range(-1.0f, 1.0f) * std::exp(-t * 140.0f) * 0.45f;
            pcm[i] = (sig + transient) * 0.85f;
        }
        return uploadPcm(pcm);
    }

    static Slot bakeParryRing(float dur) {
        size_t n = static_cast<size_t>(dur * SR);
        std::vector<float> pcm(n, 0.0f);
        for (size_t i = 0; i < n; ++i) {
            float t = static_cast<float>(i) / SR;
            float env = (1.0f - std::exp(-t * 220.0f)) * std::exp(-t * 5.2f);
            float s = 0.42f * std::sin(TAU_F * 1480.0f * t)
                    + 0.28f * std::sin(TAU_F * 2217.0f * t)
                    + 0.18f * std::sin(TAU_F * 3322.0f * t)
                    + 0.12f * std::sin(TAU_F * 4434.0f * t);
            pcm[i] = s * env * 0.72f;
        }
        return uploadPcm(pcm);
    }

    static Slot bakePlateDeflect(Rng& rng, float dur) {
        size_t n = static_cast<size_t>(dur * SR);
        std::vector<float> pcm(n, 0.0f);
        for (size_t i = 0; i < n; ++i) {
            float t = static_cast<float>(i) / SR;
            float f = 410.0f + 160.0f * std::exp(-t * 32.0f);
            float clang = 0.45f * std::sin(TAU_F * f * t) * std::exp(-t * 19.0f)
                        + 0.25f * std::sin(TAU_F * 985.0f * t) * std::exp(-t * 25.0f)
                        + 0.18f * rng.range(-1.0f, 1.0f) * std::exp(-t * 95.0f);
            pcm[i] = clang * 0.85f;
        }
        return uploadPcm(pcm);
    }

    static Slot bakeGapStrike(Rng& rng, float dur) {
        size_t n = static_cast<size_t>(dur * SR);
        std::vector<float> pcm(n, 0.0f);
        for (size_t i = 0; i < n; ++i) {
            float t = static_cast<float>(i) / SR;
            float body = std::sin(TAU_F * (135.0f - 65.0f * clampf(t * 7.0f, 0.0f, 1.0f)) * t) * std::exp(-t * 24.0f);
            float snap = rng.range(-1.0f, 1.0f) * std::exp(-t * 85.0f) * 0.35f;
            float chime = std::sin(TAU_F * 880.0f * t) * std::exp(-t * 16.0f) * 0.26f;
            pcm[i] = (body * 0.68f + snap + chime);
        }
        return uploadPcm(pcm);
    }

    static Slot bakeWoodThud(Rng& rng, float dur) {
        size_t n = static_cast<size_t>(dur * SR);
        std::vector<float> pcm(n, 0.0f);
        for (size_t i = 0; i < n; ++i) {
            float t = static_cast<float>(i) / SR;
            float tone = std::sin(TAU_F * 280.0f * t) * std::exp(-t * 36.0f)
                       + 0.45f * std::sin(TAU_F * 540.0f * t) * std::exp(-t * 50.0f);
            float click = rng.range(-1.0f, 1.0f) * std::exp(-t * 180.0f) * 0.25f;
            pcm[i] = (tone * 0.62f + click);
        }
        return uploadPcm(pcm);
    }

    static Slot bakeWhoosh(Rng& rng, float dur) {
        size_t n = static_cast<size_t>(dur * SR);
        std::vector<float> pcm(n, 0.0f);
        float lp = 0.0f;
        for (size_t i = 0; i < n; ++i) {
            float t = static_cast<float>(i) / SR;
            float u = t / dur;
            float env = std::sin(PI_F * u);
            float cutoff = 0.06f + 0.16f * env;
            float white = rng.range(-1.0f, 1.0f);
            lp += (white - lp) * cutoff;
            pcm[i] = lp * env * 1.4f;
        }
        return uploadPcm(pcm);
    }

    static Slot bakePostureBreak(Rng& rng, float dur) {
        size_t n = static_cast<size_t>(dur * SR);
        std::vector<float> pcm(n, 0.0f);
        for (size_t i = 0; i < n; ++i) {
            float t = static_cast<float>(i) / SR;
            float sub = std::sin(TAU_F * (105.0f * std::exp(-t * 2.4f) + 38.0f) * t) * std::exp(-t * 5.2f);
            float grit = rng.range(-1.0f, 1.0f) * std::exp(-t * 38.0f) * 0.30f;
            float bell = std::sin(TAU_F * 392.0f * t) * std::exp(-t * 6.5f) * 0.25f;
            pcm[i] = (sub * 0.72f + grit + bell);
        }
        return uploadPcm(pcm);
    }

    static Slot bakeFootstep(Rng& rng, float dur) {
        size_t n = static_cast<size_t>(dur * SR);
        std::vector<float> pcm(n, 0.0f);
        float lp = 0.0f;
        for (size_t i = 0; i < n; ++i) {
            float t = static_cast<float>(i) / SR;
            lp += (rng.range(-1.0f, 1.0f) - lp) * 0.14f;
            pcm[i] = lp * std::exp(-t * 48.0f) * 0.85f;
        }
        return uploadPcm(pcm);
    }

    static Slot bakeUiTick(float dur) {
        size_t n = static_cast<size_t>(dur * SR);
        std::vector<float> pcm(n, 0.0f);
        for (size_t i = 0; i < n; ++i) {
            float t = static_cast<float>(i) / SR;
            pcm[i] = std::sin(TAU_F * 1040.0f * t) * std::exp(-t * 85.0f) * 0.35f;
        }
        return uploadPcm(pcm);
    }

    static Slot bakeChord(bool victory, float dur) {
        size_t n = static_cast<size_t>(dur * SR);
        std::vector<float> pcm(n, 0.0f);
        const float notesWin[4] = {440.0f, 554.37f, 659.25f, 880.0f};
        const float notesLose[4] = {293.66f, 261.63f, 233.08f, 196.0f};
        const float* freqs = victory ? notesWin : notesLose;
        for (size_t i = 0; i < n; ++i) {
            float t = static_cast<float>(i) / SR;
            float sig = 0.0f;
            for (int k = 0; k < 4; ++k) {
                float onset = victory ? (k * 0.075f) : (k * 0.11f);
                if (t >= onset) {
                    float lt = t - onset;
                    float env = (1.0f - std::exp(-lt * 80.0f)) * std::exp(-lt * 3.2f);
                    sig += 0.24f * std::sin(TAU_F * freqs[k] * lt) * env;
                }
            }
            pcm[i] = sig;
        }
        return uploadPcm(pcm);
    }
};

} // namespace ia
