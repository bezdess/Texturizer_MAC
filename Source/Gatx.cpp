#include "Gatx.h"
#include "third_party/monocypher.h"
#include <cstdint>
#include <vector>

namespace gatx {
using namespace juce;

#include "GatxKey.generated.h"

static void key(uint8_t k[32])
{
    for (int i = 0; i < 32; ++i)
        k[i] = (uint8_t) (kA[i] ^ kB[i] ^ kC[i] ^ ((0xA5 + 13 * i) & 0xFF));
}

static void randomBytes(uint8_t* p, size_t n)
{
    File ur("/dev/urandom");
    if (ur.existsAsFile()) {
        FileInputStream in(ur);
        if (in.openedOk() && in.read(p, (int) n) == (int) n) return;
    }
    Random r((int64) Time::getHighResolutionTicks() ^ (int64) (pointer_sized_int) p);
    for (size_t i = 0; i < n; ++i) p[i] = (uint8_t) r.nextInt(256);
}

static void put16(MemoryOutputStream& o, uint16 v) { o.writeShort((int16) v); }
static void put32(MemoryOutputStream& o, uint32 v) { o.writeInt((int32) v); }
static uint16 get16(const uint8*& p, const uint8* end) { if (p + 2 > end) return 0; uint16 v = (uint16) p[0] | ((uint16) p[1] << 8); p += 2; return v; }
static uint32 get32(const uint8*& p, const uint8* end) { if (p + 4 > end) return 0; uint32 v = (uint32) p[0] | ((uint32) p[1] << 8) | ((uint32) p[2] << 16) | ((uint32) p[3] << 24); p += 4; return v; }

static bool encodePlain(const Meta& m, const void* flac, size_t flacBytes, MemoryBlock& out)
{
    MemoryOutputStream o(out, false);
    auto putStr = [&](const String& s) {
        auto u = s.toUTF8(); const int n = (int) strlen(u);
        if (n > 65000) return false;
        put16(o, (uint16) n); o.write(u, (size_t) n); return true;
    };
    if (!putStr(m.name) || !putStr(m.category)) return false;
    o.writeByte((char) jlimit(0, 255, m.biome));
    o.writeByte((char) jlimit(1, 8, m.channels));
    o.writeDouble(m.srcRate);
    put32(o, (uint32) m.nframes);
    for (int i = 0; i < 16; ++i) o.writeFloat(m.profile[i]);
    o.writeFloat(m.centroid); o.writeFloat(m.rough);
    put32(o, (uint32) flacBytes);
    o.write(flac, flacBytes);
    o.flush();
    return true;
}

static bool decodePlain(const uint8* p, size_t n, Meta& m, MemoryBlock* flac)
{
    const uint8* end = p + n;
    auto getStr = [&](String& s) -> bool {
        const uint16 len = get16(p, end);
        if (p + len > end) return false;
        s = String::fromUTF8((const char*) p, (int) len); p += len; return true;
    };
    if (!getStr(m.name) || !getStr(m.category) || p + 1 + 1 + 8 + 4 + 16 * 4 + 8 + 4 > end) return false;
    m.biome = (uint8) *p++; m.channels = (uint8) *p++;
    memcpy(&m.srcRate, p, 8); p += 8; // little-endian IEEE written by writeDouble on this LE box and on Windows
    // writeDouble is native endian; JUCE writeDouble is little-endian. Good.
    m.nframes = (int) get32(p, end);
    for (int i = 0; i < 16; ++i) { memcpy(&m.profile[i], p, 4); p += 4; }
    memcpy(&m.centroid, p, 4); p += 4; memcpy(&m.rough, p, 4); p += 4;
    const uint32 fl = get32(p, end);
    if (p + fl != end) return false;
    if (flac) flac->replaceAll(p, fl);
    return m.name.isNotEmpty() && m.nframes > 0 && m.srcRate > 1000.0;
}

bool writeFile(const File& dest, const Meta& m, const void* flac, size_t flacBytes, String* error)
{
    MemoryBlock plain;
    if (!encodePlain(m, flac, flacBytes, plain)) { if (error) *error = "encode"; return false; }
    uint8_t k[32], nonce[24], mac[16];
    key(k); randomBytes(nonce, 24);
    std::vector<uint8_t> ct((size_t) plain.getSize());
    crypto_aead_lock(ct.data(), mac, k, nonce, nullptr, 0, (const uint8_t*) plain.getData(), (size_t) plain.getSize());
    crypto_wipe(k, 32);
    dest.getParentDirectory().createDirectory();
    dest.deleteFile();
    FileOutputStream os(dest);
    if (!os.openedOk()) { if (error) *error = "open"; return false; }
    os.write(kMagic, 4);
    os.writeShort((int16) kVersion);
    os.writeShort(0);
    os.write(nonce, 24);
    os.writeInt((int32) (ct.size() + 16));
    os.write(ct.data(), (int) ct.size());
    os.write(mac, 16);
    return os.getStatus().wasOk();
}

static bool decryptFile(const File& src, Meta& m, MemoryBlock* flac, String* error)
{
    FileInputStream in(src);
    if (!in.openedOk() || in.getTotalLength() < 4 + 2 + 2 + 24 + 4 + 16) { if (error) *error = "short"; return false; }
    char magic[4]; in.read(magic, 4);
    if (memcmp(magic, kMagic, 4) != 0) { if (error) *error = "magic"; return false; }
    const auto ver = (uint16) in.readShort();
    in.readShort();
    if (ver != kVersion) { if (error) *error = "version"; return false; }
    uint8_t nonce[24], mac[16]; in.read(nonce, 24);
    const uint32 ctPlus = (uint32) in.readInt();
    if (ctPlus < 16 || (int64) ctPlus > in.getTotalLength()) { if (error) *error = "length"; return false; }
    const uint32 ctLen = ctPlus - 16;
    MemoryBlock ct(ctLen);
    if (in.read(ct.getData(), (int) ctLen) != (int) ctLen || in.read(mac, 16) != 16) { if (error) *error = "truncated"; return false; }
    MemoryBlock plain(ctLen);
    uint8_t k[32]; key(k);
    const int ok = crypto_aead_unlock((uint8_t*) plain.getData(), mac, k, nonce, nullptr, 0, (const uint8_t*) ct.getData(), ctLen);
    crypto_wipe(k, 32);
    if (ok != 0) { if (error) *error = "mac"; return false; }
    if (!decodePlain((const uint8*) plain.getData(), (size_t) plain.getSize(), m, flac)) { if (error) *error = "plain"; return false; }
    return true;
}

bool readFile(const File& src, Meta& m, MemoryBlock& flac, String* error) { return decryptFile(src, m, &flac, error); }
bool readMeta(const File& src, Meta& m, String* error) { return decryptFile(src, m, nullptr, error); }

} // namespace gatx
