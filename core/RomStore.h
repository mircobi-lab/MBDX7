// MBDX7 - caricamento del firmware e delle cartucce dai file dell'utente.
// Nessun dato Yamaha e' incluso nel codice o nel repository.
#pragma once
#include <cstdint>
#include <string>

namespace mbdx7 {
// Legge firmware.bin (16384 byte) e, se presente, voices.bin (32768 byte, 8 banchi ROM1A..ROM4B)
// dalla cartella indicata. Ritorna una stringa vuota se tutto e' a posto, altrimenti il motivo.
std::string loadRoms (const std::string& folder);
bool firmwareLoaded();
bool voicesLoaded();
int voiceBanks();   // quanti banchi da 4096 byte ha voices.bin (0-8)
}
