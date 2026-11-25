// MBDX7 - emulazione a livello hardware del DX7 per lo studio MBStudio91 (uso personale).
// Il motore e' VDX7 di chiaccona (GPL v3): CPU HD6303R, chip EGS e OPS, firmware originale.
// Il firmware e le cartucce NON sono inclusi: si caricano dai file dell'utente.
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <atomic>
#include <memory>
#include "Synth.h"

class MBDX7Processor : public juce::AudioProcessor, private juce::Timer
{
public:
    MBDX7Processor();
    ~MBDX7Processor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "MBDX7"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return true; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 2.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // ROM
    static juce::File defaultRomFolder();
    juce::String loadRomFolder (const juce::File& folder);   // vuota se tutto bene
    juce::File getRomFolder() const { return romFolder; }
    bool isRunning() const { return running.load(); }
    juce::String getRomStatus() const { const juce::SpinLock::ScopedLockType l (statusLock); return romStatus; }

    // Pannello (thread dei messaggi)
    void pressButton (Message::CtrlID id, bool down);
    void setDataSlider (int value);                           // 0-127
    void loadFactoryBankIntoMemory (int bank);                // 0-7 = ROM1A..ROM4B nella memoria interna
    void insertFactoryCartridge (int bank);                   // 0-7 come cartuccia
    juce::String insertCartridgeFile (const juce::File& syx); // banco DX7 da 32 voci (.syx, 4104 byte) come cartuccia
    void requestPanic() { panicRequested = true; }

    // Stato letto dal pannello
    struct Display { char line1[17] {}; char line2[17] {}; uint8_t led1 = 0xFF, led2 = 0xFF; int algorithm = 0, feedback = 0; uint8_t operatorsOn = 0x3F; };
    Display getDisplay() const { const juce::SpinLock::ScopedLockType l (displayLock); return display; }

    juce::AudioProcessorValueTreeState params;

private:
    void timerCallback() override;
    void sendPanic();
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    std::unique_ptr<DX7Synth> synth;
    App_ToSynth toSynth;
    App_ToGui toGui;
    juce::CriticalSection synthLock;         // creazione/distruzione del motore e scambio della RAM
    std::atomic<bool> running { false };
    std::atomic<bool> panicRequested { false };
    std::atomic<int> pendingBank { -1 };
    double sampleRate = 48000.0;
    int boffset = Synth::BufSize;

    juce::File romFolder;
    juce::String romStatus;
    juce::SpinLock statusLock, displayLock;
    Display display;
    juce::MemoryBlock pendingRam;            // RAM delle voci salvata nel progetto della DAW
    std::atomic<float>* volumeParam = nullptr;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MBDX7Processor)
};
