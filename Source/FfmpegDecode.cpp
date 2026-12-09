#include "FfmpegDecode.h"
#include "PackPath.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include <cstring>
using namespace juce;

namespace ffmpegx {

static File exeName()
{
#if JUCE_WINDOWS
    return File("ffmpeg.exe");
#else
    return File("ffmpeg");
#endif
}

File findBinary(const File& packDir)
{
    const auto name = exeName().getFileName();
    Array<File> cands;
    if (auto b = packpath::pluginBundle(); b.exists()) {
        cands.add(b.getChildFile("Contents").getChildFile("Resources").getChildFile("ffmpeg").getChildFile(name));
        cands.add(b.getChildFile("Contents").getChildFile("Resources").getChildFile(name));
        cands.add(b.getParentDirectory().getChildFile(name));
    }
    if (packDir.isDirectory()) {
        cands.add(packDir.getChildFile(name));
        cands.add(packDir.getParentDirectory().getChildFile(name));
    }
    for (auto& f : cands) if (f.existsAsFile()) return f;

    // last: whatever the process PATH already has (never required, never written)
#if JUCE_WINDOWS
    const char* cmd = "where ffmpeg.exe";
#else
    const char* cmd = "which ffmpeg";
#endif
    ChildProcess p;
    if (p.start(cmd)) {
        auto out = p.readAllProcessOutput().trim().upToFirstOccurrenceOf("\n", false, false).trim();
        if (out.isNotEmpty() && File(out).existsAsFile()) return File(out);
    }
    return {};
}

static File cacheDir()
{
    auto d = File::getSpecialLocation(File::userApplicationDataDirectory)
                 .getChildFile("Glinki Audio").getChildFile("Texturizer").getChildFile("cache");
    d.createDirectory();
    return d;
}

static String fileKey(const File& f)
{
    // cache key = path + size + mtime; no juce_cryptography dependency
    return String::toHexString((juce::int64) f.getFullPathName().hashCode64())
         + "-" + String(f.getSize())
         + "-" + String(f.getLastModificationTime().toMilliseconds());
}

bool decode(const File& src, AudioBuffer<float>& buf, double& sr, String* error)
{
    const auto exe = findBinary(src.getParentDirectory());
    if (exe == File()) { if (error) *error = "no ffmpeg"; return false; }
    const auto cache = cacheDir().getChildFile(fileKey(src) + ".wav");
    if (!cache.existsAsFile() || cache.getSize() < 64) {
        cache.deleteFile();
        StringArray cmd;
        cmd.add(exe.getFullPathName());
        cmd.add("-y"); cmd.add("-nostdin"); cmd.add("-hide_banner"); cmd.add("-loglevel"); cmd.add("error");
        cmd.add("-i"); cmd.add(src.getFullPathName());
        cmd.add("-ac"); cmd.add("2");
        cmd.add("-c:a"); cmd.add("pcm_f32le");
        cmd.add(cache.getFullPathName());
        ChildProcess p;
        if (!p.start(cmd)) { if (error) *error = "start"; return false; }
        if (!p.waitForProcessToFinish(120000) || p.getExitCode() != 0) {
            cache.deleteFile();
            if (error) *error = "ffmpeg failed: " + p.readAllProcessOutput();
            return false;
        }
    }
    AudioFormatManager fm; fm.registerBasicFormats();
    std::unique_ptr<AudioFormatReader> rd(fm.createReaderFor(cache));
    if (rd == nullptr || rd->lengthInSamples < 64) { if (error) *error = "cache"; cache.deleteFile(); return false; }
    const int len = (int) std::min<int64>(rd->lengthInSamples, (int64) (rd->sampleRate * 90.0));
    buf.setSize(2, len); buf.clear();
    if (!rd->read(&buf, 0, len, 0, true, true)) { if (error) *error = "read"; return false; }
    sr = rd->sampleRate;
    return true;
}

} // namespace ffmpegx
