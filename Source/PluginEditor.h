#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "MBStudioLookAndFeel.h"

// Tasto del pannello: manda "premuto" e "rilasciato" al firmware, come la membrana vera
class PanelKey : public juce::TextButton
{
public:
    PanelKey (MBDX7Processor& p, Message::CtrlID id, const juce::String& label)
        : juce::TextButton (label), proc (p), ctrl (id) {}
    void buttonStateChanged() override
    {
        const bool down = isDown();
        if (down != wasDown) { proc.pressButton (ctrl, down); wasDown = down; }
    }
private:
    MBDX7Processor& proc;
    Message::CtrlID ctrl;
    bool wasDown = false;
};

class MBDX7Editor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit MBDX7Editor (MBDX7Processor&);
    ~MBDX7Editor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void chooseRomFolder();
    void chooseCartridge();
    juce::String cartMessage;
    void paintSevenSeg (juce::Graphics&, juce::Rectangle<float>, uint8_t segBits);

    MBDX7Processor& proc;
    mbstudio::ui::HardwareLookAndFeel lnf;

    juce::TextButton romButton { "CARTELLA ROM" }, panicButton { "PANIC" }, syxButton { "CARICA .SYX" };
    juce::Slider volume, data;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> volumeAttach;
    juce::ComboBox bankBox, cartBox;
    juce::Label bankLabel, cartLabel;
    juce::OwnedArray<PanelKey> keys;      // 32 numerati + 8 a sinistra + NO/YES
    juce::StringArray leftNames;
    std::unique_ptr<juce::FileChooser> chooser;

    MBDX7Processor::Display shown;
    juce::String status;
    bool ok = false;
    int panicFlash = 0;

    juce::Rectangle<int> lcdArea, ledArea, leftKeysArea, numKeysArea, headerArea, bigAlgArea, algGridArea;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MBDX7Editor)
};
