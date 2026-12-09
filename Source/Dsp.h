// Texturizer DSP core. No JUCE dependency: plain C++17, so the offline tools and the plugin share one engine.
//
// Signal flow (per channel, zero latency, no look-ahead):
//
//   texture (looped, resampled by Pitch) -> filter (24 dB Butterworth  <->  Burier-style resonant 12 dB SVF)
//        -> [broadband path: x envelope(input)]  +  [spectral path: 24-band vocoder-style follower of the input]
//        -> x Texture volume  --+
//   input ------- x Dry --------+--> x Output
#pragma once
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace tx {

constexpr double kPi = 3.14159265358979323846;
constexpr int kMaxCh = 2;
constexpr int kChunk = 8;        // control-rate: filter coefficients refresh every 8 samples
constexpr int kBands = 24;       // spectral follower bands (60 Hz .. ~14 kHz, 1/3 octave)

inline float sanitize(float x) { return std::isfinite(x) ? x : 0.0f; }
inline float flushDenorm(float x) { return std::fabs(x) < 1e-18f ? 0.0f : x; }
inline float dbToGain(float db) { return std::pow(10.0f, db * 0.05f); }

// ------------------------------------------------------------------------------------------------
// Parameters as plain values (already de-normalised). The engine smooths them internally.
// ------------------------------------------------------------------------------------------------
enum FilterType { LP = 0, HP = 1, BP = 2 };

struct Params {
    float volumeDb = 6.f;        // texture level; <= -59.9 means off
    float pitchSemi = 0.f;       // texture playback pitch (resampling)
    int   filterType = LP;
    float cutoffHz = 8000.f;
    bool  resOn = false;         // false: 24 dB/oct Butterworth, no resonance.  true: Burier-style resonant SVF
    float resAmount = 0.30f;     // 0..1
    float bpWidthOct = 2.5f;     // band-pass width in octaves (Butterworth mode)
    float filterEnv = 0.f;       // -1..1: input envelope -> cutoff (+-4 octaves)
    float follow = 1.f;          // 0..1: how strictly the texture follows the input dynamics
    float spectral = 0.6f;       // 0..1: broadband envelope -> 24-band spectral follower
    float attackMs = 1.f;
    float releaseMs = 120.f;
    float dryDb = 0.f;           // <= -59.9 means off
    float mix = 0.5f;            // dry/wet: 0 = dry only, 0.5 = dry + texture both at full level (v1 sound), 1 = texture only
    float texWidth = 1.f;        // 0 = mono (L=R=(L+R)/2), 1 = bit-transparent, 2 = Vitalizer-style widen (mids/highs)
    float outDb = 0.f;
    int   texture = 0;
};

// ------------------------------------------------------------------------------------------------
// Textures: looping stereo buffers, RMS-normalised to 1.0 so the Volume knob means the same thing for every texture.
// ------------------------------------------------------------------------------------------------
struct Texture {
    std::string name;
    std::string group, tag;                   // category / sub-folder, optional [tag] from the file name (biome hint)
    std::string path;                         // source file (empty for procedural)
    double srcRate = 48000.0;                 // sample rate the data was recorded at (playback ratio = srcRate / hostRate)
    bool procedural = false;
    bool fromPack = false;
    int biomeHint = -1;                       // >= 0: stored in a pack file, skip keyword resolve
    // samples are filled on a background thread; the audio thread only reads them after isReady()
    mutable std::vector<float> ch[2];
    mutable std::atomic<bool> ready { false };
    bool isReady() const { return ready.load(std::memory_order_acquire) && ch[0].size() >= 8; }
    // character analysis for the UI glyphs (filled by analyseTexture, or read from a pack header)
    float profile[16] = {};                   // band energy 40 Hz .. 13.5 kHz, 0..1 (relative to the loudest band)
    float centroid = 1000.f;                  // spectral centroid, Hz
    float rough = 0.f;                        // 0..1 temporal roughness (crackle high, steady noise low)
    int length() const { return (int) ch[0].size(); }
};
using TexturePtr = std::shared_ptr<Texture>;

struct TextureBank {
    std::vector<TexturePtr> items;
    double hostRate = 48000.0;
    int size() const { return (int) items.size(); }
};

// Built-in procedural textures. Index 0 is always white noise.
TexturePtr makeWhiteNoise(double sr);
TexturePtr makePinkNoise(double sr);
TexturePtr makeCrackle(double sr);
void normaliseRms(Texture& t);
// Level used for every texture: RMS kTexRmsRef (-12 dBFS), but never more than kTexPeakRef (0 dBFS) at the sample
// peak, so a crackly / peaky file keeps its own waveform and the texture can never exceed full scale by itself.
// (v6 used RMS 1.0 = up to +20 dBFS peaks, which together with the clipped pack caused the distortion.)
constexpr float kTexRmsRef = 0.25f;
constexpr float kTexPeakRef = 1.f;
void normaliseTexture(Texture& t);
void scaleToPeak(Texture& t, float peak);   // storage helper (pack builder): exact peak, no clipping in 24-bit FLAC
void analyseTexture(Texture& t);

// ------------------------------------------------------------------------------------------------
// Visualiser bridge (audio thread writes, UI thread reads; benign races on float data, atomics for indices)
// ------------------------------------------------------------------------------------------------
struct VisBridge {
    static constexpr int ringN = 8192;        // sample ring for the FFTs
    static constexpr int histN = 1024;        // hop history for the scrolling ribbon
    float inRing[ringN] = {};
    float texRing[ringN] = {};
    std::atomic<uint32_t> wpos { 0 };
    float histIn[histN] = {};                 // input envelope (linear), per hop
    float histTexMin[histN] = {};             // texture signal min/max per hop (what is actually added)
    float histTexMax[histN] = {};
    std::atomic<uint32_t> hpos { 0 };
    std::atomic<float> envDb { -100.f };      // current input envelope, dB
    std::atomic<float> texDb { -100.f };      // current texture level, dB
    std::atomic<float> outPeak { 0.f };
    std::atomic<uint32_t> onsetCount { 0 };    // transient counter (input), for the water ripples
    std::atomic<float> onsetLevel { 0.f };
    std::atomic<int> hopSize { 128 };
    std::atomic<float> sampleRate { 48000.f };
};

// ------------------------------------------------------------------------------------------------
// Building blocks
// ------------------------------------------------------------------------------------------------

// One-pole parameter smoother (control-rate or audio-rate depending on how often step() is called).
struct Smooth {
    float v = 0.f, t = 0.f, a = 0.f;
    void setTime(double ms, double rate) { a = (float) (1.0 - std::exp(-1.0 / (0.001 * ms * rate))); }
    void snap(float x) { v = t = x; }
    // snaps once within 1e-6 (-120 dB) or when float precision stalls the approach (a*(t-v) below half an ulp)
    float step() { const float nv = v + a * (t - v); v = (std::fabs(t - nv) < 1e-6f || !(std::fabs(nv - v) > 0.f)) ? t : nv; return v; }
};

// Topology-preserving-transform state variable filter (Zavalishin / Cytomic form). Stable for any g > 0, k > 0.
struct Svf {
    float ic1 = 0.f, ic2 = 0.f;
    float g = 0.f, k = 1.4142f, a1 = 0.f, a2 = 0.f, a3 = 0.f;
    void setCoefs(float gIn, float kIn) { g = gIn; k = kIn; a1 = 1.f / (1.f + g * (g + k)); a2 = g * a1; a3 = g * a2; }
    void reset() { ic1 = ic2 = 0.f; }
    struct Out { float low, band, high; };
    inline Out tick(float v0) {
        const float v3 = v0 - ic2;
        const float v1 = a1 * ic1 + a2 * v3;
        const float v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2.f * v1 - ic1;
        ic2 = 2.f * v2 - ic2;
        return { v2, v1, v0 - k * v1 - v2 };
    }
};

inline float warp(float hz, double sr) {
    const float f = std::min(std::max(hz, 5.f), (float) (0.49 * sr));
    return std::tan((float) (kPi * f / sr));
}

// Analytic magnitude (dB) of the current filter setting, for the visualiser's response curve.
float filterResponseDb(const Params& p, float freqHz);
// Resonance amount (0..1) -> Q of the resonant SVF. 0 = 0.707 (Butterworth-like), default 0.30 ~ 1.4, 1 = ~30.
float resonanceToQ(float amount);

// ------------------------------------------------------------------------------------------------
// Engine
// ------------------------------------------------------------------------------------------------
class Engine {
public:
    void prepare(double sampleRate);
    void reset();
    void setBank(const TextureBank* b) { bank = b; }
    void setParams(const Params& p);
    void snapSmoothers();                                        // jump smoothers to the current targets (offline use)
    void process(float* const* io, int numCh, int numSamples, VisBridge* vis = nullptr);   // in place
    double getSampleRate() const { return sr; }
    float getInputEnvDb(int ch) const { return 20.f * std::log10(std::max(envOut[ch], 1e-6f)); }

private:
    struct Reader {
        const Texture* tex = nullptr;
        double pos[2] = { 0.0, 0.0 };
        float read(int ch, double step);
        void start(const Texture* t) { tex = t; pos[0] = pos[1] = 0.0; }
    };
    struct Biquad2 { Svf s[2]; };   // 4th order = two cascaded SVF sections

    void updateControl(int chunkLen);
    void updateFilterCoefs(int numCh);
    int chunkLeft = 0;
    float processFilters(int ch, float x);

    double sr = 48000.0;
    const TextureBank* bank = nullptr;
    Params p, last;
    bool havePrev = false;

    // smoothers (control rate unless noted)
    Smooth sCut, sRes, sWidth, sPitch, sSpectral, sFollow, sEnvMod, sResMix;   // control-rate
    Smooth sVol, sDry, sOut, sMix, sTexWidth;                                  // audio-rate

    // texture playback
    Reader cur, prev;
    int curIndex = -1;
    float xfade = 1.f, xfadeInc = 0.f;   // 0 -> only prev, 1 -> only cur

    // envelope followers
    float envIn[kMaxCh] = {}, envOut[kMaxCh] = {}, envRaw[kMaxCh] = {};
    float specPwBB[kMaxCh] = {}, specPwSp[kMaxCh] = {}, specMatchCoef = 0.f;   // spectral path loudness match (slow, ~300 ms)
    float attackCoef = 0.f, releaseCoef = 0.f, envSmoothCoef = 0.f;   // 2-stage detector: peak attack/release, then a short smoother (no audio-rate ripple)

    // Butterworth filter (per channel): LP/HP use sec[0], BP uses sec[0] (HP4) + sec[1] (LP4)
    Biquad2 bw[kMaxCh][2];
    // Resonant SVF (per channel), 12 dB/oct
    Svf rs[kMaxCh];
    bool resActive = false, bwActive = true;
    float resCompGain = 1.f;

    // spectral follower
    Svf anaBand[kMaxCh][kBands], synBand[kMaxCh][kBands];
    float bandEnv[kMaxCh][kBands] = {};
    float bandFreq[kBands] = {}, bandK[kBands] = {}, bandAtk[kBands] = {}, bandRel[kBands] = {};
    float bandKq = 0.f;
    bool vocActive = false;
    float cutMod[kMaxCh] = { 0.f, 0.f };

    // per-chunk derived values
    float curCutoff = 8000.f, curQ = 1.4f, curWidth = 2.5f, curSpec = 0.f, curGamma = 1.f, curPitchRatio = 1.f, curEnvMod = 0.f, curResMix = 0.f;
    int visHopCount = 0;
    float hopIn = 0.f, hopMin = 0.f, hopMax = 0.f;
    float onFast = 0.f, onSlow = 0.f; int onHold = 0;

    // texture stereo width: Butterworth 2-pole high-pass of the Side at 200 Hz (extra width only)
    Svf sideHp;
};

} // namespace tx
