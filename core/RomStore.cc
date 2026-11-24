#include "RomStore.h"
#include <cstdio>
#include <cstring>

uint8_t mbdx7_firmware[16384] = {0};
uint8_t mbdx7_voices[32768] = {0};

namespace mbdx7 {
static bool fwOk = false, vcOk = false;

static long readExact (const std::string& path, uint8_t* dst, long size) {
    FILE* f = std::fopen (path.c_str(), "rb");
    if (!f) return -1;
    std::fseek (f, 0, SEEK_END); long n = std::ftell (f); std::fseek (f, 0, SEEK_SET);
    if (n != size) { std::fclose (f); return n; }
    long r = (long) std::fread (dst, 1, (size_t) size, f);
    std::fclose (f);
    return r;
}

std::string loadRoms (const std::string& folder) {
    std::string sep = (!folder.empty() && (folder.back() == '/' || folder.back() == '\\')) ? "" : "/";
    long n = readExact (folder + sep + "firmware.bin", mbdx7_firmware, 16384);
    fwOk = (n == 16384);
    if (!fwOk) return n < 0 ? "firmware.bin non trovato" : "firmware.bin: dimensione " + std::to_string (n) + " invece di 16384 byte";
    vcOk = (readExact (folder + sep + "voices.bin", mbdx7_voices, 32768) == 32768);
    if (!vcOk) std::memset (mbdx7_voices, 0, sizeof (mbdx7_voices));
    return {};
}
bool firmwareLoaded() { return fwOk; }
bool voicesLoaded() { return vcOk; }
}
