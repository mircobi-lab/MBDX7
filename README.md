# MBDX7

Emulazione del DX7 a livello di circuito per lo studio MBStudio91. Uso personale.

Il plugin non imita il suono: fa girare il firmware originale su una CPU HD6303R emulata, con i due chip del suono (EGS per inviluppi e frequenze, OPS per gli operatori) e il filtro d'uscita. Display, LED del numero di memoria, menu, MIDI e SysEx sono quelli della macchina, perché è il firmware a gestirli.

Il motore è [VDX7](https://github.com/chiaccona/VDX7) di chiaccona, sotto GPL v3, adattato in `core/` per caricare il firmware da file e per compilare su Mac, Windows e Linux. Le modifiche sono segnate nel codice con `MBDX7:`.

## File da mettere sul computer

Il repository non contiene firmware né cartucce Yamaha. Il plugin li cerca in:

- Mac: `~/Documents/MBStudio91/MBDX7/`
- Windows: `Documenti\MBStudio91\MBDX7\`
- Linux: `~/Documents/MBStudio91/MBDX7/`

oppure nella cartella scelta col tasto CARTELLA ROM.

| File | Dimensione | Cosa è |
| --- | --- | --- |
| `firmware.bin` | 16384 byte | firmware del DX7 (v1.8, oppure Special Edition) |
| `voices.bin` | da 4096 a 32768 byte | da 1 a 8 banchi (ROM1A, ROM1B, … ROM4B) uno dopo l'altro, 4096 byte ciascuno, nel formato delle cartucce DX7; i banchi mancanti restano vuoti |

Senza `voices.bin` il DX7 parte lo stesso, con la memoria interna vuota.

## Pannello

- 32 tasti numerati, MODE SELECT a sinistra (con le lettere W X Y Z CHAR - . SP per scrivere i nomi), DATA ENTRY con NO -1 e YES +1: funzionano come sul pannello originale.
- BANCO IN MEMORIA copia un banco di fabbrica nella memoria interna. CARTUCCIA inserisce un banco come cartuccia.
- La memoria interna (32 voci e funzioni) viene salvata nel progetto della DAW.
- Qualsiasi canale MIDI in arrivo va sul canale di ricezione impostato nel DX7. La velocity passa dalla curva del firmware, che ha 32 gradini come l'originale.
- PANIC e i CC 120/123 spengono tutte le note.

## Compilazione

GitHub Actions compila a ogni push su `main` per Mac (universale), Windows e Linux, passa ogni VST3 da pluginval al livello 10 e pubblica i file nella pagina Releases.

Prova senza DAW: `mbdx7_render <cartella_rom> prova.wav [banco 0-7] [voce 0-31]` avvia il firmware, suona tre note e scrive un WAV.

## Licenze

- Codice: GPL v3 (vedi `LICENSE` e `core/COPYRIGHT`).
- libsamplerate: BSD 2, scaricata da CMake.
- Font Bebas Neue e Antonio: SIL Open Font License (`MBStudioUI/fonts/`).
- Yamaha e DX7 sono marchi di Yamaha Corporation. MBDX7 non è affiliato a Yamaha. Il firmware è proprietà di Yamaha: va usato solo quello di uno strumento che possiedi.
