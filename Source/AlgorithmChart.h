// MBDX7 - schema dei 32 algoritmi del DX7, come la tabella stampata sul pannello originale,
// ridisegnato nello stile MBStudio91. Il grafo e' ricavato dalla tabella a bus dell'MSFA
// (google/music-synthesizer-for-android, Apache 2.0), la stessa usata da Dexed e da ICX7.
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <array>

namespace mbdx7
{
struct AlgorithmGraph
{
    std::array<uint8_t, 7> modulators {};   // [op 1..6] bit m = OPm modula OP op
    uint8_t carriers = 0;                   // bit n = OPn e' un portante
    int fbFrom = 0, fbTo = 0;               // anello di feedback: dall'uscita di fbFrom all'ingresso di fbTo
    std::array<int, 7> level {};            // 0 = portanti, poi verso l'alto
    std::array<float, 7> column {};
    int columns = 1, levels = 1;
};

const AlgorithmGraph& algorithmGraph (int index /* 0..31 */);

// Disegna un algoritmo dentro un'area. small = versione per la tabella dei 32.
void paintAlgorithm (juce::Graphics&, juce::Rectangle<float> area, int index, bool small, bool active,
                     uint8_t operatorsOn /* bit5 = OP1 ... bit0 = OP6 */, int feedback);
}
