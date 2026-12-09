// Offline render: runs a drum + plucked-string test signal through the real plugin processor (APVTS, processBlock)
// and writes 24-bit stereo WAVs.   TexturizerRender <out-dir> [sampleRate] [blockSize]
#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"
#include "TestSignals.h"

static void setParam(TexturizerProcessor& p, const char* id, float plainValue)
{
    auto* prm = p.apvts.getParameter(id);
    prm->setValueNotifyingHost(prm->convertTo0to1(plainValue));
}

struct Preset { const char* file; std::vector<std::pair<const char*, float>> values; };

int main(int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    const std::string dir = argc > 1 ? argv[1] : ".";
    const int sr = argc > 2 ? std::atoi(argv[2]) : 48000;
    const int bs = argc > 3 ? std::atoi(argv[3]) : 512;

    std::vector<float> L, R;
    ts::drumsAndPluck(L, R, sr);
    ts::writeWav(dir + "/Texturizer-v1-test-dry.wav", L, R, sr);

    const std::vector<Preset> presets = {
        // defaults: white noise, -8 dB, LP 8 kHz 24 dB Butterworth, spectral 60 %, follow 100 %
        { "Texturizer-v1-test-default.wav", {} },
        // Resonance ON: Burier-style resonant SVF, band-pass at 1.8 kHz, amount 75 %, filter cutoff follows the input envelope
        { "Texturizer-v1-test-resonance.wav", { { "volume", -6.f }, { "ftype", 2.f }, { "cutoff", 1800.f }, { "resOn", 1.f }, { "resAmt", 75.f }, { "filterEnv", 35.f } } },
        // texture only (dry = -inf), to hear the texture and how it follows the dynamics
        { "Texturizer-v1-test-texture-only.wav", { { "dry", -60.f }, { "volume", 0.f } } },
        // HP 24 dB Butterworth, pink noise-like darker texture, pitched down: shows pitch + filter
        { "Texturizer-v1-test-hp-pitch-down.wav", { { "ftype", 1.f }, { "cutoff", 900.f }, { "pitch", -7.f }, { "volume", -4.f }, { "texture", 1.f } } },
    };

    for (auto& pr : presets) {
        TexturizerProcessor proc;
        proc.setPlayConfigDetails(2, 2, sr, bs);
        proc.prepareToPlay(sr, bs);
        for (auto& v : pr.values) setParam(proc, v.first, v.second);
        std::vector<float> oL = L, oR = R;
        juce::AudioBuffer<float> buf(2, bs); juce::MidiBuffer mb;
        double peak = 0;
        for (size_t i = 0; i < L.size(); i += (size_t) bs) {
            const int n = (int) std::min<size_t>((size_t) bs, L.size() - i);
            for (int k = 0; k < n; ++k) { buf.setSample(0, k, L[i + (size_t) k]); buf.setSample(1, k, R[i + (size_t) k]); }
            juce::AudioBuffer<float> view(buf.getArrayOfWritePointers(), 2, n);
            proc.processBlock(view, mb);
            for (int k = 0; k < n; ++k) {
                oL[i + (size_t) k] = view.getSample(0, k); oR[i + (size_t) k] = view.getSample(1, k);
                peak = std::max(peak, (double) std::max(std::abs(oL[i + (size_t) k]), std::abs(oR[i + (size_t) k])));
            }
        }
        ts::writeWav(dir + "/" + pr.file, oL, oR, sr);
        std::printf("%-44s peak %.3f (%.1f dBFS)  latency %d samples\n", pr.file, peak, 20 * std::log10(std::max(peak, 1e-9)), proc.getLatencySamples());
    }
    return 0;
}
