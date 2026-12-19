#include "PluginEditor.h"
#include "AlgorithmChart.h"

#include "MBStudioAccess.h"
#include "MBStudioLookAndFeel.h"
namespace ui = mbstudio::ui;
namespace C = mbstudio::ui::colours;

namespace
{
const char* bankNames[8] { "ROM1A", "ROM1B", "ROM2A", "ROM2B", "ROM3A", "ROM3B", "ROM4A", "ROM4B" };
// Tasti a sinistra dei 32 numerati: funzione e lettera per l'inserimento dei nomi (W X Y Z CHAR - . SP)
struct LeftKey { Message::CtrlID id; const char* name; const char* chr; };
const LeftKey leftKeys[8] {
    { Message::CtrlID::b_w,    "STORE",          "W" },
    { Message::CtrlID::b_x,    "PROTECT INT",    "X" },
    { Message::CtrlID::b_y,    "PROTECT CRT",    "Y" },
    { Message::CtrlID::b_z,    "OP SELECT",      "Z" },
    { Message::CtrlID::b_chr,  "EDIT",           "CHAR" },
    { Message::CtrlID::b_dash, "MEMORY INT",     "-" },
    { Message::CtrlID::b_dot,  "MEMORY CRT",     "." },
    { Message::CtrlID::b_sp,   "FUNCTION",       "SP" },
};
constexpr int W = 1060, H = 716;
}

MBDX7Editor::MBDX7Editor (MBDX7Processor& p) : AudioProcessorEditor (p), proc (p)
{
    setLookAndFeel (&lnf);

    addAndMakeVisible (romButton);
    romButton.onClick = [this] { chooseRomFolder(); };
    addAndMakeVisible (panicButton);
    panicButton.getProperties().set ("led", true);
    panicButton.getProperties().set ("ledColour", "ffff3b30");
    panicButton.onClick = [this] { proc.requestPanic(); panicFlash = 15; };

    volume.setSliderStyle (juce::Slider::RotaryVerticalDrag);
    volume.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    addAndMakeVisible (volume);
    volumeAttach = mbstudio::ui::attach<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.params, "volume", volume);

    data.setSliderStyle (juce::Slider::LinearVertical);
    data.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    data.setRange (0, 127, 1);
    data.setValue (64, juce::dontSendNotification);
    data.onValueChange = [this] { proc.setDataSlider ((int) data.getValue()); };
    addAndMakeVisible (data);

    for (int i = 0; i < 8; ++i) { bankBox.addItem (bankNames[i], i + 1); cartBox.addItem (bankNames[i], i + 1); }
    bankBox.setTextWhenNothingSelected ("SCEGLI");
    cartBox.setTextWhenNothingSelected ("NESSUNA");
    bankBox.onChange = [this] { if (bankBox.getSelectedId() > 0) proc.loadFactoryBankIntoMemory (bankBox.getSelectedId() - 1); };
    cartBox.onChange = [this] { if (cartBox.getSelectedId() > 0) { proc.insertFactoryCartridge (cartBox.getSelectedId() - 1); cartMessage = {}; repaint(); } };
    addAndMakeVisible (bankBox);
    addAndMakeVisible (cartBox);
    addAndMakeVisible (syxButton);
    syxButton.onClick = [this] { chooseCartridge(); };

    for (auto& k : leftKeys) addAndMakeVisible (keys.add (new PanelKey (proc, k.id, k.chr)));
    for (int i = 0; i < 32; ++i)
        addAndMakeVisible (keys.add (new PanelKey (proc, (Message::CtrlID) i, juce::String (i + 1))));
    addAndMakeVisible (keys.add (new PanelKey (proc, Message::CtrlID::b_no, "NO  -1")));
    addAndMakeVisible (keys.add (new PanelKey (proc, Message::CtrlID::b_yes, "YES  +1")));

    setSize (W, H);
    startTimerHz (30);
    timerCallback();

    // regole Apple: VoiceOver e Tab su tutti i controlli, menu standard nell'app Standalone del Mac
    mbstudio::ui::makeAccessible (*this);
    mbstudio::ui::installStandaloneMenu ();
}

MBDX7Editor::~MBDX7Editor() { stopTimer(); setLookAndFeel (nullptr); }

void MBDX7Editor::chooseRomFolder()
{
    chooser = std::make_unique<juce::FileChooser> ("Cartella con firmware.bin e voices.bin", proc.getRomFolder());
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
                          [this] (const juce::FileChooser& fc)
                          {
                              const auto f = fc.getResult();
                              if (f.isDirectory()) proc.loadRomFolder (f);
                              timerCallback();
                          });
}

void MBDX7Editor::chooseCartridge()
{
    chooser = std::make_unique<juce::FileChooser> ("Banco DX7 da 32 voci (.syx)", proc.getRomFolder(), "*.syx;*.SYX");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [this] (const juce::FileChooser& fc)
                          {
                              const auto f = fc.getResult();
                              if (! f.existsAsFile()) return;
                              const auto err = proc.insertCartridgeFile (f);
                              cartMessage = err.isEmpty() ? mbstudio::ui::upper (f.getFileNameWithoutExtension()) : err;
                              cartBox.setSelectedId (0, juce::dontSendNotification);
                              repaint();
                          });
}

void MBDX7Editor::timerCallback()
{
    auto d = proc.getDisplay();
    auto s = proc.getRomStatus();
    const bool running = proc.isRunning();
    if (panicFlash > 0) --panicFlash;
    panicButton.setToggleState (panicFlash > 0, juce::dontSendNotification);
    if (std::memcmp (&d, &shown, sizeof (d)) != 0 || s != status || running != ok || panicFlash > 0)
    {
        shown = d; status = s; ok = running;
        repaint();
    }
}

void MBDX7Editor::resized()
{
    auto r = getLocalBounds().reduced (16, 12);
    headerArea = r.removeFromTop (40);
    {
        auto h = headerArea;
        panicButton.setBounds (h.removeFromRight (96).reduced (0, 6));
        h.removeFromRight (8);
        romButton.setBounds (h.removeFromRight (140).reduced (0, 6));
    }
    r.removeFromTop (14);

    auto top = r.removeFromTop (190);
    auto left = top.removeFromLeft (200);
    volume.setBounds (left.removeFromLeft (90).withTrimmedTop (28).withHeight (90));
    left.removeFromLeft (10);
    auto dataCol = left.withTrimmedTop (28);
    data.setBounds (dataCol.removeFromLeft (44).withHeight (150));
    dataCol.removeFromLeft (8);
    keys[40]->setBounds (dataCol.getX(), dataCol.getY() + 20, 50, 40);
    keys[41]->setBounds (dataCol.getX(), dataCol.getY() + 76, 50, 40);

    top.removeFromLeft (16);
    auto right = top.removeFromRight (190);
    bankLabel.setBounds (right.getX(), right.getY() + 28, 190, 18);
    bankBox.setBounds (right.getX(), right.getY() + 50, 190, 30);
    cartBox.setBounds (right.getX(), right.getY() + 120, 190, 30);
    syxButton.setBounds (right.getX(), right.getY() + 156, 190, 28);
    top.removeFromRight (16);
    ledArea = top.removeFromLeft (120).withTrimmedTop (28).withHeight (110);
    top.removeFromLeft (14);
    lcdArea = top.withTrimmedTop (28).withHeight (110);

    r.removeFromTop (16);
    auto algRow = r.removeFromTop (222);
    bigAlgArea = algRow.removeFromLeft (4 * 62 + 10);
    algRow.removeFromLeft (14);
    algGridArea = algRow;

    r.removeFromTop (16);
    auto bottom = r.removeFromTop (190);
    leftKeysArea = bottom.removeFromLeft (4 * 62 + 10);
    for (int i = 0; i < 8; ++i)
    {
        const int col = i % 4, row = i / 4;
        keys[i]->setBounds (leftKeysArea.getX() + col * 62, leftKeysArea.getY() + 46 + row * 74, 54, 36);
    }
    bottom.removeFromLeft (14);
    numKeysArea = bottom;
    const float kw = (float) numKeysArea.getWidth() / 16.f;
    for (int i = 0; i < 32; ++i)
    {
        const int col = i % 16, row = i / 16;
        keys[8 + i]->setBounds ((int) (numKeysArea.getX() + col * kw) + 2, numKeysArea.getY() + 46 + row * 74, (int) kw - 4, 36);
    }
}

void MBDX7Editor::paintSevenSeg (juce::Graphics& g, juce::Rectangle<float> a, uint8_t bits)
{
    // Bit 0..6 = segmenti A..G, 7 = punto; nel DX7 un bit a zero accende il segmento
    const float t = a.getWidth() * 0.13f, x0 = a.getX() + t, x1 = a.getRight() - t;
    const float y0 = a.getY() + t * 0.6f, ym = a.getCentreY(), y1 = a.getBottom() - t * 0.6f;
    struct Seg { float ax, ay, bx, by; };
    const Seg segs[7] { { x0, y0, x1, y0 }, { x1, y0, x1, ym }, { x1, ym, x1, y1 }, { x0, y1, x1, y1 },
                        { x0, ym, x0, y1 }, { x0, y0, x0, ym }, { x0, ym, x1, ym } };
    for (int i = 0; i < 8; ++i)
    {
        const bool on = ok && ! (bits & (1 << i));
        const auto col = on ? C::ledRed : C::ledOff;
        if (i == 7)
        {
            ui::paintLed (g, { x1 + t * 0.6f, y1 }, t * 0.35f, col, on ? 1.f : 0.f);
            continue;
        }
        const auto& s = segs[i];
        if (on) { g.setColour (C::ledRed.withAlpha (0.25f)); g.drawLine (s.ax, s.ay, s.bx, s.by, t * 1.9f); }
        g.setColour (col);
        g.drawLine (s.ax, s.ay, s.bx, s.by, t * 0.8f);
    }
}

void MBDX7Editor::paint (juce::Graphics& g)
{
    ui::paintChassis (g, getLocalBounds());
    // livrea: linea in alto che ricorda lo strumento originale (verde "DX Green" dei tasti a membrana della DX7 sul marrone scuro del corpo)
    {
        struct Part { juce::Colour c; float weight; };
        const Part parts[] = { { juce::Colour (0xff2fa27e), 1.f } };
        const float w = (float) getWidth(), h = 4.f;
        float total = 0.f, x = 0.f;
        for (const auto& pt : parts) total += pt.weight;
        for (const auto& pt : parts) { const float pw = w * pt.weight / total; g.setColour (pt.c); g.fillRect (x, 0.f, pw + 1.f, h); x += pw; }
        g.setColour (juce::Colour (0xff3a2a20)); g.fillRect (0.f, 0.f, w, 1.f);   // filo di luce
        g.setColour (juce::Colours::black.withAlpha (.6f)); g.fillRect (0.f, h, w, 1.f);
    }
    ui::paintBrand (g, headerArea.toFloat().withWidth (320), "MBDX7");

    // Stato delle ROM
    auto st = headerArea.toFloat().withTrimmedLeft (340).withTrimmedRight (260);
    ui::paintLed (g, { st.getX() + 6, st.getCentreY() }, 4.5f, ok ? C::ledGreen : C::ledRed, 1.f);
    ui::paintPrinted (g, st.withTrimmedLeft (18), ok ? status : status + "  -  SCEGLI LA CARTELLA ROM", 15.f,
                      juce::Justification::centredLeft, ok ? C::printDim : C::print);

    const float lineY = (float) headerArea.getBottom() + 7;
    ui::paintEngravedLine (g, { 16, lineY }, { (float) getWidth() - 16, lineY });

    // Sezione superiore
    ui::paintChip (g, { (float) volume.getX(), (float) volume.getY() - 28, 70, 18 }, "VOLUME");
    ui::paintChip (g, { (float) data.getX(), (float) data.getY() - 28, 104, 18 }, "DATA ENTRY");
    ui::paintChip (g, { (float) ledArea.getX(), (float) ledArea.getY() - 28, 74, 18 }, "MEMORIA");
    ui::paintChip (g, { (float) lcdArea.getX(), (float) lcdArea.getY() - 28, 60, 18 }, "DISPLAY");
    ui::paintChip (g, { (float) bankBox.getX(), (float) bankBox.getY() - 28, 150, 18 }, "BANCO IN MEMORIA");
    ui::paintChip (g, { (float) cartBox.getX(), (float) cartBox.getY() - 28, 96, 18 }, "CARTUCCIA");
    if (cartMessage.isNotEmpty())   // nome del file .syx inserito, o il motivo per cui non va
        ui::paintPrinted (g, { (float) cartBox.getX() + 104, (float) cartBox.getY() - 28, 86, 18 }, cartMessage, 11.f,
                          juce::Justification::centredRight, C::printDim);

    ui::paintRecess (g, ledArea.toFloat());
    auto la = ledArea.toFloat().reduced (14, 18);
    paintSevenSeg (g, la.removeFromLeft (la.getWidth() / 2).reduced (4, 0), shown.led2);
    paintSevenSeg (g, la.reduced (4, 0), shown.led1);

    ui::paintRecess (g, lcdArea.toFloat());
    auto lc = lcdArea.toFloat().reduced (18, 16);
    const float cw = lc.getWidth() / 16.f, ch = lc.getHeight() / 2.f;
    g.setFont (ui::Fonts::bold (ch * 0.62f));
    for (int line = 0; line < 2; ++line)
        for (int i = 0; i < 16; ++i)
        {
            const char c = line == 0 ? shown.line1[i] : shown.line2[i];
            juce::Rectangle<float> cell (lc.getX() + i * cw, lc.getY() + line * ch, cw, ch);
            g.setColour (C::engrave);
            g.fillRect (cell.reduced (1.5f, 4.f));
            if (ok && c > 32 && c < 127)
            {
                g.setColour (C::print);
                g.drawText (juce::String::charToString ((juce::juce_wchar) (unsigned char) c), cell, juce::Justification::centred, false);
            }
        }

    // Algoritmi: quello in uso in grande, e la tabella dei 32 come sul pannello del DX7
    const float line3Y = (float) bigAlgArea.getY() - 8;
    ui::paintEngravedLine (g, { 16, line3Y }, { (float) getWidth() - 16, line3Y });
    ui::paintChip (g, { (float) bigAlgArea.getX(), (float) bigAlgArea.getY() + 4, 86, 18 }, "ALGORITMO");
    {
        // LED degli operatori accesi (tasti 1-6 in EDIT)
        auto leds = juce::Rectangle<float> ((float) bigAlgArea.getX() + 96, (float) bigAlgArea.getY() + 4, 162, 18);
        ui::paintPrinted (g, leds.removeFromLeft (34), "OP", 12.f, juce::Justification::centredLeft, C::printDim);
        for (int op = 1; op <= 6; ++op)
        {
            const bool on = ok && ((shown.operatorsOn >> (6 - op)) & 1);
            auto cell = leds.removeFromLeft (21);
            ui::paintLed (g, { cell.getX() + 4, cell.getCentreY() }, 3.f, on ? C::ledGreen : C::ledOff, on ? 0.6f : 0.f);
            ui::paintPrinted (g, cell.withTrimmedLeft (11), juce::String (op), 11.f, juce::Justification::centredLeft, C::printDim);
        }
    }
    auto big = bigAlgArea.toFloat().withTrimmedTop (30);
    ui::paintRecess (g, big);
    mbdx7::paintAlgorithm (g, big.reduced (10, 6), shown.algorithm, false, ok, shown.operatorsOn, ok ? shown.feedback : -1);

    ui::paintChip (g, { (float) algGridArea.getX(), (float) algGridArea.getY() + 4, 110, 18 }, "32 ALGORITMI");
    auto grid = algGridArea.toFloat().withTrimmedTop (30);
    ui::paintRecess (g, grid);
    grid = grid.reduced (4, 4);
    const float gw = grid.getWidth() / 16.f, chh = grid.getHeight() / 2.f;
    for (int a = 0; a < 32; ++a)
    {
        juce::Rectangle<float> cell (grid.getX() + (a % 16) * gw, grid.getY() + (a / 16) * chh, gw, chh);
        const bool current = ok && a == shown.algorithm;
        if (current)
        {
            g.setColour (C::keyTop);
            g.fillRect (cell.reduced (1));
            g.setColour (C::ledBlue.withAlpha (0.8f));
            g.drawRect (cell.reduced (1), 1.f);
        }
        mbdx7::paintAlgorithm (g, cell.reduced (3, 2), a, true, current, current ? shown.operatorsOn : 0x3F, -1);
    }

    const float line2Y = (float) leftKeysArea.getY() - 8;
    ui::paintEngravedLine (g, { 16, line2Y }, { (float) getWidth() - 16, line2Y });

    // Etichette dei tasti
    ui::paintChip (g, { (float) leftKeysArea.getX(), (float) leftKeysArea.getY() + 4, 110, 18 }, "MODE SELECT");
    for (int i = 0; i < 8; ++i)
    {
        auto b = keys[i]->getBounds().toFloat();
        ui::paintPrinted (g, { b.getX() - 6, b.getY() - 20, b.getWidth() + 12, 16 }, leftKeys[i].name, 11.f,
                          juce::Justification::centred, C::printDim);
    }
    ui::paintChip (g, { (float) numKeysArea.getX(), (float) numKeysArea.getY() + 4, 230, 18 }, "VOCI  /  PARAMETRI  1-32");

    ui::paintLogo (g, { (float) getWidth() - 236, (float) getHeight() - 34, 220, 22 }, false, ui::Imprint::debossed,
                   juce::Justification::right);
}
