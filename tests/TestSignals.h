// Shared by the offline tools: test signal synthesis and a 24-bit WAV writer.
#pragma once
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <random>
#include <string>
#include <vector>

namespace ts {

inline void writeWav(const std::string& path, const std::vector<float>& L, const std::vector<float>& R, int sr)
{
    FILE* f = std::fopen(path.c_str(), "wb");
    if (!f) return;
    uint32_t n = (uint32_t) L.size(), data = n * 2 * 3;
    auto w32 = [&](uint32_t v) { std::fwrite(&v, 4, 1, f); };
    auto w16 = [&](uint16_t v) { std::fwrite(&v, 2, 1, f); };
    std::fwrite("RIFF", 1, 4, f); w32(36 + data); std::fwrite("WAVEfmt ", 1, 8, f);
    w32(16); w16(1); w16(2); w32((uint32_t) sr); w32((uint32_t) sr * 6); w16(6); w16(24);
    std::fwrite("data", 1, 4, f); w32(data);
    for (uint32_t i = 0; i < n; ++i)
        for (int c = 0; c < 2; ++c) {
            float x = c ? R[i] : L[i];
            x = std::fmax(-1.f, std::fmin(1.f, x));
            int32_t v = (int32_t) std::lrint(x * 8388607.0);
            uint8_t b[3] = { (uint8_t) (v & 255), (uint8_t) ((v >> 8) & 255), (uint8_t) ((v >> 16) & 255) };
            std::fwrite(b, 1, 3, f);
        }
    std::fclose(f);
}

// 8 s at 120 BPM (4 bars): bar 1 drums, bar 2 plucked notes, bars 3-4 both.
inline void drumsAndPluck(std::vector<float>& L, std::vector<float>& R, int sr, double seconds = 8.0)
{
    const size_t N = (size_t) (seconds * sr);
    L.assign(N, 0.f); R.assign(N, 0.f);
    std::mt19937 rng(12345);
    std::normal_distribution<float> nd(0.f, 1.f);
    const double beat = 0.5;   // 120 BPM
    auto add = [&](double t0, const std::vector<float>& s, float gl, float gr) {
        size_t i0 = (size_t) (t0 * sr);
        for (size_t i = 0; i < s.size() && i0 + i < N; ++i) { L[i0 + i] += s[i] * gl; R[i0 + i] += s[i] * gr; }
    };
    auto kick = [&] {
        std::vector<float> s((size_t) (0.45 * sr)); double ph = 0;
        for (size_t i = 0; i < s.size(); ++i) {
            double t = (double) i / sr, fr = 45.0 + 110.0 * std::exp(-t * 28.0);
            ph += 2 * M_PI * fr / sr;
            s[i] = (float) (std::sin(ph) * std::exp(-t * 9.0) * 0.9 + (t < 0.004 ? 0.4 * nd(rng) * (1 - t / 0.004) : 0.0));
        }
        return s;
    };
    auto snare = [&] {
        std::vector<float> s((size_t) (0.35 * sr)); float lp = 0, hp = 0, prev = 0;
        for (size_t i = 0; i < s.size(); ++i) {
            double t = (double) i / sr; float w = nd(rng);
            lp += 0.5f * (w - lp); hp = 0.9f * (hp + lp - prev); prev = lp;
            s[i] = (float) (hp * 0.35 * std::exp(-t * 16.0) + std::sin(2 * M_PI * 185.0 * t) * 0.5 * std::exp(-t * 28.0));
        }
        return s;
    };
    auto hat = [&](float open) {
        std::vector<float> s((size_t) ((open > 0.5f ? 0.20 : 0.05) * sr)); float prev = 0, hp = 0;
        for (size_t i = 0; i < s.size(); ++i) {
            double t = (double) i / sr; float w = nd(rng);
            hp = 0.97f * (hp + w - prev); prev = w;
            s[i] = (float) (hp * 0.16 * std::exp(-t * (open > 0.5f ? 14.0 : 70.0)));
        }
        return s;
    };
    auto pluck = [&](double f0, double len) {
        const int P = (int) std::lround(sr / f0);
        std::vector<float> delay((size_t) P), s((size_t) (len * sr));
        for (auto& d : delay) d = nd(rng) * 0.5f;
        float lp = 0; size_t k = 0;
        for (size_t i = 0; i < s.size(); ++i) {
            float y = delay[k]; lp = 0.5f * (y + lp);
            delay[k] = 0.4975f * (y + delay[(k + 1) % (size_t) P]) * 1.0f + 0.0f;
            s[i] = y * 0.7f; k = (k + 1) % (size_t) P;
        }
        return s;
    };
    const double bar = 4 * beat;
    for (int b = 0; b < 4; ++b) {
        const double t0 = b * bar;
        if (b != 1) {
            add(t0 + 0 * beat, kick(), 1.f, 1.f); add(t0 + 1.0 * beat, snare(), 0.9f, 0.8f);
            add(t0 + 2.0 * beat, kick(), 1.f, 1.f); add(t0 + 2.5 * beat, kick(), 0.7f, 0.7f); add(t0 + 3.0 * beat, snare(), 0.9f, 0.8f);
            for (int h = 0; h < 8; ++h) add(t0 + h * 0.5 * beat, hat(h == 7 ? 1.f : 0.f), 0.6f, 0.9f);
        }
        if (b >= 1) {
            const double notes[8] = { 110.0, 164.81, 196.0, 220.0, 146.83, 196.0, 293.66, 246.94 };
            for (int n = 0; n < 8; ++n) add(t0 + n * 0.5 * beat, pluck(notes[n], 0.9), n % 2 ? 0.5f : 0.8f, n % 2 ? 0.8f : 0.5f);
        }
    }
    float pk = 0; for (size_t i = 0; i < N; ++i) pk = std::fmax(pk, std::fmax(std::fabs(L[i]), std::fabs(R[i])));
    if (pk > 0.f) for (size_t i = 0; i < N; ++i) { L[i] *= 0.8f / pk; R[i] *= 0.8f / pk; }
}

} // namespace ts
