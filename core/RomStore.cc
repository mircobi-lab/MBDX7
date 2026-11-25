#include "RomStore.h"
#include <cstdio>
#include <cstring>

uint8_t mbdx7_firmware[16384] = {0};
uint8_t mbdx7_voices[32768] = {0};

namespace mbdx7 {
static bool fwOk = false, vcOk = false;
static int banks = 0;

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
    // voices.bin: da 1 a 8 banchi da 4096 byte (ROM1A, ROM1B, ... ROM4B). I banchi mancanti restano vuoti.
    std::memset (mbdx7_voices, 0, sizeof (mbdx7_voices));
    banks = 0;
    if (FILE* f = std::fopen ((folder + sep + "voices.bin").c_str(), "rb")) {
        long n = (long) std::fread (mbdx7_voices, 1, sizeof (mbdx7_voices), f);
        std::fclose (f);
        if (n > 0 && n % 4096 == 0) banks = (int) (n / 4096);
        else std::memset (mbdx7_voices, 0, sizeof (mbdx7_voices));
    }
    vcOk = banks > 0;
    return {};
}
bool firmwareLoaded() { return fwOk; }
bool voicesLoaded() { return vcOk; }
int voiceBanks() { return banks; }
}
