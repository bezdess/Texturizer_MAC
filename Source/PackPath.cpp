#include "PackPath.h"
using namespace juce;

namespace packpath {

File settingsFile()
{
    return File::getSpecialLocation(File::userApplicationDataDirectory)
        .getChildFile("Glinki Audio").getChildFile("Texturizer").getChildFile("settings.json");
}

File pluginBundle()
{
    const File dll = File::getSpecialLocation(File::currentExecutableFile);
    File p = dll.getParentDirectory().getParentDirectory().getParentDirectory();
    if (p.hasFileExtension("vst3")) return p;
    return {};
}

File pluginNeighbour()
{
    const auto b = pluginBundle();
    return b.exists() ? b.getParentDirectory() : File();
}

File defaultPackFolder()
{
    const auto n = pluginNeighbour();
    return n.getFullPathName().isEmpty() ? File() : n.getChildFile(kDefaultFolderName);
}

static var readSettings()
{
    auto f = settingsFile();
    if (!f.existsAsFile()) return {};
    auto parsed = JSON::parse(f);
    return parsed.isObject() ? parsed : var();
}

File savedFolder()
{
    auto v = readSettings();
    if (auto* o = v.getDynamicObject()) {
        const auto s = o->getProperty("textureFolder").toString();
        if (s.isNotEmpty()) return File(s);
    }
    return {};
}

void saveFolder(const File& dir)
{
    auto f = settingsFile();
    f.getParentDirectory().createDirectory();
    auto o = new DynamicObject();
    o->setProperty("textureFolder", dir.getFullPathName());
    f.replaceWithText(JSON::toString(var(o), true));
}

File resolve(bool* missing)
{
    if (missing) *missing = false;
    if (auto* e = std::getenv("TEXTURIZER_TEXTURE_DIR")) {
        File f(e);
        if (f.isDirectory()) return f;
    }
    auto saved = savedFolder();
    if (saved.isDirectory()) return saved;
    auto def = defaultPackFolder();
    if (def.isDirectory()) return def;
    if (missing) *missing = true;
    return saved.exists() ? saved : def;    // the path we looked for (may be empty / missing)
}

} // namespace packpath
