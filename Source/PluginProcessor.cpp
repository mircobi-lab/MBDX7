#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "RomStore.h"
#include <cmath>
#include <algorithm>

namespace
{
constexpr int ramStart = 0x1000;   // memoria delle voci interne e delle funzioni del DX7
constexpr int ramSize  = 6144;
}

juce::AudioProcessorValueTreeState::ParameterLayout MBDX7Processor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    // Come il cursore VOLUME del pannello: 96/127 = 75% all'accensione
    l.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "volume", 1 }, "Volume",
                                                          juce::NormalisableRange<float> (0.f, 1.f), 96.f / 127.f));
    return l;
}

MBDX7Processor::MBDX7Processor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      params (*this, nullptr, "MBDX7", createLayout())
{
    volumeParam = params.getRawParameterValue ("volume");
    romFolder = defaultRomFolder();
    loadRomFolder (romFolder);
    startTimerHz (30);
}

MBDX7Processor::~MBDX7Processor()
{
    stopTimer();
    const juce::ScopedLock l (synthLock);
    synth.reset();
}

juce::File MBDX7Processor::defaultRomFolder()
{
    return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
        .getChildFile ("MBStudio91").getChildFile ("MBDX7");
}

juce::String MBDX7Processor::loadRomFolder (const juce::File& folder)
{
    romFolder = folder;
    auto err = juce::String (mbdx7::loadRoms (folder.getFullPathName().toStdString()));

    const juce::ScopedLock l (synthLock);
    running = false;
    synth.reset();
    if (err.isEmpty())
    {
        synth = std::make_unique<DX7Synth> (nullptr);   // copia il firmware nella memoria della CPU
        synth->toSynth = &toSynth;
        synth->toGui = &toGui;
        synth->setSampleRate (sampleRate);
        synth->start();                                   // senza file di RAM: memoria pulita, A440
        if (pendingRam.getSize() == (size_t) ramSize)
            std::memcpy (synth->dx7.memory + ramStart, pendingRam.getData(), ramSize);
        else
            for (int b = 0; b < mbdx7::voiceBanks(); ++b) // primo banco non vuoto nella memoria interna
                if (std::any_of (mbdx7_voices + b * 4096, mbdx7_voices + (b + 1) * 4096, [] (uint8_t v) { return v != 0; }))
                {
                    synth->dx7.setBank (b);
                    break;
                }
        boffset = Synth::BufSize;
        running = true;
    }

    const juce::SpinLock::ScopedLockType sl (statusLock);
    romStatus = err.isEmpty() ? (mbdx7::voicesLoaded() ? "FIRMWARE OK, BANCHI " + juce::String (mbdx7::voiceBanks()) + "/8" : "FIRMWARE OK, VOICES.BIN ASSENTE")
                              : err.toUpperCase();
    return err;
}

void MBDX7Processor::prepareToPlay (double sr, int)
{
    sampleRate = sr;
    const juce::ScopedLock l (synthLock);
    if (synth) synth->setSampleRate (sr);
    boffset = Synth::BufSize;
}

bool MBDX7Processor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::stereo() || out == juce::AudioChannelSet::mono();
}

void MBDX7Processor::sendPanic()
{
    // Il DX7 non ha un "tutto spento": pedale su, poi note off su tutti i tasti del canale ricevuto
    synth->dx7.sustain (false);
    const uint8_t ch = (uint8_t) (synth->dx7.getMidiRxChannel() & 0x0F);
    for (int n = 0; n < 128; ++n)
    {
        const uint8_t off[3] { (uint8_t) (0x80 | ch), (uint8_t) n, 0 };
        synth->queueMidiRx (3, off);
    }
}

void MBDX7Processor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals nd;
    const int n = buffer.getNumSamples();
    const juce::ScopedTryLock tl (synthLock);
    if (! tl.isLocked() || ! synth || ! running.load())
    {
        buffer.clear();
        midi.clear();
        return;
    }

    synth->volume = (float) (std::pow (2.0, (double) volumeParam->load()) - 1.0);

    if (panicRequested.exchange (false)) sendPanic();
    const int bank = pendingBank.exchange (-1);
    if (bank >= 0 && bank < mbdx7::voiceBanks()) synth->dx7.setBank (bank);

    float* out = buffer.getWritePointer (0);
    int written = 0;
    auto renderTo = [&] (int until)
    {
        while (written < until)
        {
            if (boffset >= Synth::BufSize) { synth->run(); boffset = 0; }
            const int k = juce::jmin (until - written, Synth::BufSize - boffset);
            std::memcpy (out + written, synth->outputBuffer + boffset, (size_t) k * sizeof (float));
            written += k;
            boffset += k;
        }
    };

    const uint8_t rxCh = (uint8_t) (synth->dx7.getMidiRxChannel() & 0x0F);
    for (const auto meta : midi)
    {
        renderTo (juce::jlimit (0, n, meta.samplePosition));
        const auto m = meta.getMessage();
        if (m.isController() && (m.getControllerNumber() == 120 || m.getControllerNumber() == 123))
        {
            sendPanic();
            continue;
        }
        const auto* raw = m.getRawData();
        const int size = m.getRawDataSize();
        if (m.isSysEx())
            synth->queueMidiRx ((uint32_t) size, raw);
        else if (size >= 1 && size <= 3 && raw[0] >= 0x80 && raw[0] < 0xF0)
        {
            // Qualsiasi canale in arrivo va sul canale di ricezione impostato nel DX7
            uint8_t b[3] { (uint8_t) ((raw[0] & 0xF0) | rxCh), size > 1 ? raw[1] : (uint8_t) 0, size > 2 ? raw[2] : (uint8_t) 0 };
            synth->queueMidiRx ((uint32_t) size, b);
        }
    }
    renderTo (n);

    for (int c = 1; c < buffer.getNumChannels(); ++c)
        buffer.copyFrom (c, 0, buffer, 0, 0, n);

    // Uscita MIDI del DX7 (per esempio i dump SysEx chiesti da un editor)
    midi.clear();
    uint32_t sz = 0;
    uint8_t* data = nullptr;
    while (synth->queueMidiTx (sz, data))
        if (sz > 0) midi.addEvent (data, (int) sz, juce::jmax (0, n - 1));
}

void MBDX7Processor::pressButton (Message::CtrlID id, bool down)
{
    if (down) toSynth.buttondown (id); else toSynth.buttonup (id);
}

void MBDX7Processor::setDataSlider (int value)
{
    toSynth.analog (Message::CtrlID::data, (uint8_t) juce::jlimit (0, 127, value));
}

void MBDX7Processor::loadFactoryBankIntoMemory (int bank) { pendingBank = juce::jlimit (0, 7, bank); }
void MBDX7Processor::insertFactoryCartridge (int bank)    { toSynth.load_cartridge_num ((uint8_t) juce::jlimit (0, 7, bank)); }

juce::String MBDX7Processor::insertCartridgeFile (const juce::File& syx)
{
    // Controllo qui il formato, poi il firmware legge il file come una cartuccia inserita
    juce::MemoryBlock mb;
    if (! syx.loadFileAsData (mb)) return "FILE NON LEGGIBILE";
    const auto* d = static_cast<const uint8_t*> (mb.getData());
    if (mb.getSize() != 4104 || d[0] != 0xF0 || d[1] != 0x43 || d[3] != 0x09 || d[4] != 0x20 || d[5] != 0x00)
        return "NON E' UN BANCO DX7 DA 32 VOCI (.SYX 4104 BYTE)";
    const auto path = syx.getFullPathName().toStdString();
    if (path.size() > 250) return "PERCORSO TROPPO LUNGO";
    toSynth.cartridge (true);
    toSynth.cartridge_file (reinterpret_cast<const uint8_t*> (path.data()), (uint8_t) path.size());
    return {};
}

void MBDX7Processor::timerCallback()
{
    // I messaggi per la GUI di VDX7 non servono qui: si svuota la coda e si legge lo stato
    Message m;
    while (toGui.pop (m)) {}

    Display d;
    {
        const juce::ScopedTryLock l (synthLock);
        if (! l.isLocked()) return;
        if (synth && running.load())
        {
            std::memcpy (d.line1, synth->dx7.lcd.line1, 16);
            std::memcpy (d.line2, synth->dx7.lcd.line2, 16);
            d.led1 = synth->dx7.P_LED1;
            d.led2 = synth->dx7.P_LED2;
            // Voce in modifica nella RAM del firmware v1.8 (disassemblato di ajxs):
            // 0x2000 + 134 algoritmo, + 135 feedback; 0x209B operatori accesi (bit 5 = OP1 ... bit 0 = OP6)
            const uint8_t* mem = synth->dx7.memory;
            d.algorithm = mem[0x2000 + 134] & 31;
            d.feedback = mem[0x2000 + 135] & 7;
            d.operatorsOn = mem[0x209B] & 0x3F;
        }
    }
    const juce::SpinLock::ScopedLockType l (displayLock);
    display = d;
}

void MBDX7Processor::getStateInformation (juce::MemoryBlock& dest)
{
    auto state = params.copyState();
    juce::XmlElement xml ("MBDX7");
    xml.addChildElement (state.createXml().release());
    xml.setAttribute ("romFolder", romFolder.getFullPathName());
    {
        const juce::ScopedLock l (synthLock);
        if (synth && running.load())
            xml.setAttribute ("ram", juce::Base64::toBase64 (synth->dx7.memory + ramStart, ramSize));
        else if (pendingRam.getSize() == (size_t) ramSize)
            xml.setAttribute ("ram", juce::Base64::toBase64 (pendingRam.getData(), ramSize));
    }
    copyXmlToBinary (xml, dest);
}

void MBDX7Processor::setStateInformation (const void* data, int size)
{
    auto xml = getXmlFromBinary (data, size);
    if (xml == nullptr || ! xml->hasTagName ("MBDX7")) return;
    if (auto* p = xml->getChildByName (params.state.getType()))
        params.replaceState (juce::ValueTree::fromXml (*p));

    juce::MemoryOutputStream ram;
    if (juce::Base64::convertFromBase64 (ram, xml->getStringAttribute ("ram")) && ram.getDataSize() == (size_t) ramSize)
        pendingRam = ram.getMemoryBlock();

    const juce::File folder (xml->getStringAttribute ("romFolder", defaultRomFolder().getFullPathName()));
    loadRomFolder (folder);   // riavvia il firmware con la RAM del progetto
}

juce::AudioProcessorEditor* MBDX7Processor::createEditor() { return new MBDX7Editor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new MBDX7Processor(); }
