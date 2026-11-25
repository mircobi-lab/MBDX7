// MBDX7 - prova del pannello senza scheda audio: fa girare il firmware per qualche secondo,
// manda un cambio di voce e salva un'immagine dell'editor.
// Uso: mbdx7_snapshot <uscita.png> [voce 0-31]
#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include "../Source/PluginProcessor.h"
#include "../Source/AlgorithmChart.h"
#include "MBStudioLookAndFeel.h"

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    if (argc > 2 && juce::String (argv[1]) == "--algoritmi")   // tavola di controllo dei 32 algoritmi in grande
    {
        juce::Image img (juce::Image::RGB, 8 * 190, 4 * 170, true);
        juce::Graphics g (img);
        mbstudio::ui::paintChassis (g, img.getBounds());
        for (int a = 0; a < 32; ++a)
        {
            juce::Rectangle<float> cell ((float) (a % 8) * 190.f, (float) (a / 8) * 170.f, 190.f, 170.f);
            mbstudio::ui::paintRecess (g, cell.reduced (4));
            mbdx7::paintAlgorithm (g, cell.reduced (12), a, false, true, 0x3F, -1);
        }
        juce::File out (juce::File::getCurrentWorkingDirectory().getChildFile (argv[2]));
        out.deleteFile();
        juce::FileOutputStream os (out);
        juce::PNGImageFormat().writeImageToStream (img, os);
        return 0;
    }
    MBDX7Processor proc;
    const double sr = 48000.0; const int block = 512;
    proc.setPlayConfigDetails (0, 2, sr, block);
    proc.prepareToPlay (sr, block);
    juce::AudioBuffer<float> buf (2, block);
    auto run = [&] (double seconds, juce::MidiBuffer midi)
    {
        for (int i = 0; i < (int) (seconds * sr / block); ++i)
        {
            proc.processBlock (buf, midi);
            midi.clear();
            juce::MessageManager::getInstance()->runDispatchLoopUntil (1);
        }
    };
    run (2.0, {});
    if (argc > 3)   // prova cartuccia: inserisce un .syx, preme MEMORY CRT e il tasto 1
    {
        auto err = proc.insertCartridgeFile (juce::File (argv[3]));
        std::printf ("cartuccia: %s\n", err.isEmpty() ? "inserita" : err.toRawUTF8());
        run (0.5, {});
        proc.pressButton (Message::CtrlID::b_dot, true); run (0.2, {}); proc.pressButton (Message::CtrlID::b_dot, false); run (0.3, {});
        proc.pressButton (Message::CtrlID::b_1, true); run (0.2, {}); proc.pressButton (Message::CtrlID::b_1, false); run (0.5, {});
        auto d = proc.getDisplay();
        std::printf ("display [%.16s] [%.16s]\n", d.line1, d.line2);
        return 0;
    }
    juce::MidiBuffer pc; pc.addEvent (juce::MidiMessage::programChange (1, argc > 2 ? std::atoi (argv[2]) : 0), 0);
    run (1.0, pc);
    std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
    juce::MessageManager::getInstance()->runDispatchLoopUntil (400);
    auto img = ed->createComponentSnapshot (ed->getLocalBounds());
    juce::File out (juce::File::getCurrentWorkingDirectory().getChildFile (argc > 1 ? argv[1] : "pannello.png"));
    out.deleteFile();
    juce::FileOutputStream os (out);
    juce::PNGImageFormat().writeImageToStream (img, os);
    auto d = proc.getDisplay();
    std::printf ("display [%.16s] [%.16s] algoritmo %d feedback %d operatori %02X\n", d.line1, d.line2, d.algorithm + 1, d.feedback, d.operatorsOn);
    ed.reset();
    return 0;
}
