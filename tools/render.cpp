// MBDX7 - prova offline: avvia il firmware, carica un banco, suona alcune note e salva un WAV.
// Uso: mbdx7_render <cartella_rom> <uscita.wav> [banco 0-7] [voce 0-31]
#include <cstdio>
#include <cstdlib>
#include <vector>
#include <cmath>
#include "RomStore.h"
#include "Synth.h"

static void writeWav (const char* path, const std::vector<float>& s, int sr) {
    FILE* f = std::fopen (path, "wb");
    auto u32 = [&] (uint32_t v) { std::fwrite (&v, 4, 1, f); };
    auto u16 = [&] (uint16_t v) { std::fwrite (&v, 2, 1, f); };
    uint32_t data = (uint32_t) s.size() * 2;
    std::fwrite ("RIFF", 1, 4, f); u32 (36 + data); std::fwrite ("WAVEfmt ", 1, 8, f);
    u32 (16); u16 (1); u16 (1); u32 (sr); u32 (sr * 2); u16 (2); u16 (16);
    std::fwrite ("data", 1, 4, f); u32 (data);
    for (float x : s) { int v = (int) std::lround (std::fmax (-1.f, std::fmin (1.f, x)) * 32767.f); u16 ((uint16_t) (int16_t) v); }
    std::fclose (f);
}

int main (int argc, char** argv) {
    if (argc < 3) { std::fprintf (stderr, "uso: %s cartella_rom out.wav [banco] [voce]\n", argv[0]); return 1; }
    std::string err = mbdx7::loadRoms (argv[1]);
    if (!err.empty()) { std::fprintf (stderr, "ROM: %s\n", err.c_str()); return 2; }
    int bank = argc > 3 ? std::atoi (argv[3]) : 4, voice = argc > 4 ? std::atoi (argv[4]) : 0;
    const int sr = 48000;
    DX7Synth synth (nullptr);
    App_ToSynth toSynth; App_ToGui toGui;          // code dei messaggi, come nel plugin
    synth.toSynth = &toSynth; synth.toGui = &toGui;
    synth.setSampleRate (sr);
    synth.start();
    synth.dx7.setBank (bank);
    std::vector<float> out;
    auto runSeconds = [&] (double sec) { int bufs = (int) (sec * sr / Synth::BufSize); for (int i = 0; i < bufs; ++i) { synth.run(); Message m; while (toGui.pop (m)) {} out.insert (out.end(), synth.outputBuffer, synth.outputBuffer + Synth::BufSize); } };
    runSeconds (1.5); // avvio del firmware
    uint8_t pc[2] = { 0xC0, (uint8_t) voice }; synth.queueMidiRx (2, pc);
    runSeconds (0.3);
    size_t start = out.size();
    int notes[3] = { 48, 55, 64 };
    for (int n : notes) { uint8_t on[3] = { 0x90, (uint8_t) n, 100 }; synth.queueMidiRx (3, on); runSeconds (0.6); }
    runSeconds (1.0);
    for (int n : notes) { uint8_t off[3] = { 0x80, (uint8_t) n, 0 }; synth.queueMidiRx (3, off); }
    runSeconds (2.0);
    float peak = 0; double rms = 0; size_t nans = 0;
    for (size_t i = start; i < out.size(); ++i) { float x = out[i]; if (std::isnan (x)) { ++nans; continue; } peak = std::fmax (peak, std::fabs (x)); rms += x * x; }
    rms = std::sqrt (rms / (out.size() - start));
    float boot = 0; for (size_t i = 0; i < start; ++i) boot = std::fmax (boot, std::fabs (out[i]));
    std::printf ("banco %d voce %d: picco %.3f  rms %.4f  NaN %zu  (picco durante l'avvio %.4f)\n", bank, voice, peak, rms, nans, boot);
    std::printf ("display: [%.16s] [%.16s]  led: %02X %02X\n", synth.dx7.lcd.line1, synth.dx7.lcd.line2, synth.dx7.P_LED2, synth.dx7.P_LED1);
    writeWav (argv[2], out, sr);
    return 0;
}
