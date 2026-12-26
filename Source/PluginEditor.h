#pragma once
#include "PluginProcessor.h"

namespace bsui {
inline const juce::Colour bg{0xff0b0e14}, panel{0xff141a24}, panel2{0xff1b2331},
    accent{0xff38bdf8}, accent2{0xfff59e0b}, text{0xffe8eef7}, dim{0xff8b98ad}, line{0xff27324a};
}

class LayerRow : public juce::Component {
public:
    LayerRow(BlackSkyProcessor& p, int index) : proc(p), idx(index) {
        addAndMakeVisible(enabled); addAndMakeVisible(instrument); addAndMakeVisible(volume);
        addAndMakeVisible(pan); addAndMakeVisible(transpose); addAndMakeVisible(keyLow);
        addAndMakeVisible(keyHigh); addAndMakeVisible(velLow); addAndMakeVisible(velHigh);
        addAndMakeVisible(mute); addAndMakeVisible(solo); addAndMakeVisible(remove);
        for (int i = 0; i <= 7; ++i) instrument.addItem(blacksky::instrumentName((blacksky::Instrument)i), i + 1);
        auto setupSlider = [](juce::Slider& s, double lo, double hi, double step) {
            s.setSliderStyle(juce::Slider::LinearHorizontal);
            s.setTextBoxStyle(juce::Slider::TextBoxRight, false, 44, 18);
            s.setRange(lo, hi, step);
        };
        setupSlider(volume, -30, 6, 0.5); setupSlider(pan, -1, 1, 0.05);
        setupSlider(transpose, -24, 24, 1); setupSlider(keyLow, 0, 127, 1);
        setupSlider(keyHigh, 0, 127, 1); setupSlider(velLow, 1, 127, 1); setupSlider(velHigh, 1, 127, 1);
        enabled.setButtonText("On"); mute.setButtonText("Mute"); solo.setButtonText("Solo");
        remove.setButtonText("X");
        auto changed = [this] { pushToPatch(); };
        enabled.onClick = changed; mute.onClick = changed; solo.onClick = changed;
        instrument.onChange = changed;
        for (auto* s : {&volume, &pan, &transpose, &keyLow, &keyHigh, &velLow, &velHigh})
            s->onValueChange = changed;
        remove.onClick = [this] {
            auto& layers = proc.getPatches()[(size_t)proc.getCurrentPatchIndex()].layers;
            if (layers.size() > 1 && idx < (int)layers.size()) {
                layers.erase(layers.begin() + idx);
                proc.applyCurrentPatchToEngine();
                if (onStructureChanged) onStructureChanged();
            }
        };
        pullFromPatch();
    }
    std::function<void()> onStructureChanged;
    void pullFromPatch() {
        auto& layers = proc.getPatches()[(size_t)proc.getCurrentPatchIndex()].layers;
        if (idx >= (int)layers.size()) return;
        const auto& l = layers[(size_t)idx];
        enabled.setToggleState(l.enabled, juce::dontSendNotification);
        instrument.setSelectedId((int)l.instrument + 1, juce::dontSendNotification);
        volume.setValue(l.volumeDb, juce::dontSendNotification);
        pan.setValue(l.pan, juce::dontSendNotification);
        transpose.setValue(l.transpose, juce::dontSendNotification);
        keyLow.setValue(l.keyLow, juce::dontSendNotification);
        keyHigh.setValue(l.keyHigh, juce::dontSendNotification);
        velLow.setValue(l.velLow, juce::dontSendNotification);
        velHigh.setValue(l.velHigh, juce::dontSendNotification);
        mute.setToggleState(l.mute, juce::dontSendNotification);
        solo.setToggleState(l.solo, juce::dontSendNotification);
    }
    void paint(juce::Graphics& g) override {
        g.setColour(bsui::panel2);
        g.fillRoundedRectangle(getLocalBounds().toFloat(), 8.0f);
        g.setColour(bsui::line);
        g.drawRoundedRectangle(getLocalBounds().toFloat().reduced(0.5f), 8.0f, 1.0f);
        g.setColour(bsui::dim); g.setFont(11.0f);
        auto r = getLocalBounds().reduced(8, 4);
        g.drawText("Vol dB", r.getX() + 250, r.getY(), 60, 14, juce::Justification::left);
        g.drawText("Pan", r.getX() + 400, r.getY(), 40, 14, juce::Justification::left);
        g.drawText("Transp.", r.getX() + 540, r.getY(), 60, 14, juce::Justification::left);
        g.drawText("Tecla desde (split)", r.getX() + 250, r.getY() + 34, 130, 14, juce::Justification::left);
        g.drawText("Tecla hasta", r.getX() + 430, r.getY() + 34, 90, 14, juce::Justification::left);
        g.drawText("Vel. desde", r.getX() + 600, r.getY() + 34, 80, 14, juce::Justification::left);
        g.drawText("Vel. hasta", r.getX() + 740, r.getY() + 34, 80, 14, juce::Justification::left);
    }
    void resized() override {
        auto r = getLocalBounds().reduced(8, 6);
        auto top = r.removeFromTop(30);
        enabled.setBounds(top.removeFromLeft(52));
        instrument.setBounds(top.removeFromLeft(190).reduced(2));
        volume.setBounds(top.removeFromLeft(140).reduced(2));
        pan.setBounds(top.removeFromLeft(130).reduced(2));
        transpose.setBounds(top.removeFromLeft(120).reduced(2));
        mute.setBounds(top.removeFromLeft(62));
        solo.setBounds(top.removeFromLeft(58));
        remove.setBounds(top.removeFromLeft(30).reduced(2));
        r.removeFromTop(16);
        auto bottom = r.removeFromTop(28);
        bottom.removeFromLeft(242);
        keyLow.setBounds(bottom.removeFromLeft(170).reduced(2));
        keyHigh.setBounds(bottom.removeFromLeft(160).reduced(2));
        velLow.setBounds(bottom.removeFromLeft(130).reduced(2));
        velHigh.setBounds(bottom.removeFromLeft(130).reduced(2));
    }
private:
    void pushToPatch() {
        auto& layers = proc.getPatches()[(size_t)proc.getCurrentPatchIndex()].layers;
        if (idx >= (int)layers.size()) return;
        auto& l = layers[(size_t)idx];
        l.enabled = enabled.getToggleState();
        l.instrument = (blacksky::Instrument)juce::jlimit(0, 7, instrument.getSelectedId() - 1);
        l.volumeDb = (float)volume.getValue(); l.pan = (float)pan.getValue();
        l.transpose = (int)transpose.getValue();
        l.keyLow = (int)keyLow.getValue(); l.keyHigh = (int)keyHigh.getValue();
        if (l.keyHigh < l.keyLow) std::swap(l.keyLow, l.keyHigh);
        l.velLow = (int)velLow.getValue(); l.velHigh = (int)velHigh.getValue();
        if (l.velHigh < l.velLow) std::swap(l.velLow, l.velHigh);
        l.mute = mute.getToggleState(); l.solo = solo.getToggleState();
        proc.applyCurrentPatchToEngine();
    }
    BlackSkyProcessor& proc; int idx;
    juce::ToggleButton enabled, mute, solo;
    juce::ComboBox instrument;
    juce::Slider volume, pan, transpose, keyLow, keyHigh, velLow, velHigh;
    juce::TextButton remove;
};

class BlackSkyEditor : public juce::AudioProcessorEditor, private juce::ListBoxModel,
                       private juce::Timer, private juce::MidiKeyboardStateListener {
public:
    explicit BlackSkyEditor(BlackSkyProcessor& p)
        : AudioProcessorEditor(&p), proc(p), keyboard(p.keyboardState, juce::MidiKeyboardComponent::horizontalKeyboard) {
        setLookAndFeel(&lnf);
        addAndMakeVisible(setlist); setlist.setModel(this); setlist.setRowHeight(34);
        addAndMakeVisible(patchTitle); patchTitle.setFont(juce::FontOptions(34.0f, juce::Font::bold));
        patchTitle.setColour(juce::Label::textColourId, bsui::text);
        addAndMakeVisible(status); status.setColour(juce::Label::textColourId, bsui::dim);
        addAndMakeVisible(keyboard);
        keyboard.setAvailableRange(21, 108);
        proc.keyboardState.addListener(this);
        auto btn = [this](juce::TextButton& b, const juce::String& t, std::function<void()> fn) {
            b.setButtonText(t); b.onClick = std::move(fn); addAndMakeVisible(b);
        };
        btn(prevBtn, "< Anterior", [this] { proc.prevPatch(); refreshAll(); });
        btn(nextBtn, "Siguiente >", [this] { proc.nextPatch(); refreshAll(); });
        btn(addPatchBtn, "+ Patch", [this] {
            blacksky::Patch np; np.name = "Nuevo patch " + std::to_string(proc.getPatches().size() + 1);
            np.layers = {blacksky::LayerConfig{}};
            proc.getPatches().push_back(np); proc.selectPatch((int)proc.getPatches().size() - 1); refreshAll();
        });
        btn(dupPatchBtn, "Duplicar", [this] {
            auto copy = proc.getPatches()[(size_t)proc.getCurrentPatchIndex()];
            copy.name += " (copia)";
            proc.getPatches().insert(proc.getPatches().begin() + proc.getCurrentPatchIndex() + 1, copy);
            proc.selectPatch(proc.getCurrentPatchIndex() + 1); refreshAll();
        });
        btn(delPatchBtn, "Borrar", [this] {
            if (proc.getPatches().size() > 1) {
                proc.getPatches().erase(proc.getPatches().begin() + proc.getCurrentPatchIndex());
                proc.selectPatch(proc.getCurrentPatchIndex()); refreshAll();
            }
        });
        btn(upBtn, "Subir", [this] { movePatch(-1); });
        btn(downBtn, "Bajar", [this] { movePatch(1); });
        btn(renameBtn, "Renombrar", [this] { renamePatch(); });
        btn(addLayerBtn, "+ Capa", [this] {
            auto& layers = proc.getPatches()[(size_t)proc.getCurrentPatchIndex()].layers;
            if (layers.size() < 8) { blacksky::LayerConfig l; l.instrument = blacksky::Instrument::WarmPad; l.volumeDb = -10; layers.push_back(l); proc.applyCurrentPatchToEngine(); rebuildLayers(); }
        });
        btn(importBtn, "Importar .bspiano", [this] { importSample(); });
        btn(saveBtn, "Guardar setlist", [this] { saveSetlist(); });
        btn(loadBtn, "Cargar setlist", [this] { loadSetlist(); });
        btn(fullBtn, "Pantalla completa", [this] {
            if (auto* peer = getPeer()) peer->setFullScreen(!peer->isFullScreen());
        });
        struct FxDef { juce::Slider* s; const char* id; const char* label; };
        for (auto def : {FxDef{&master, "master", "Master"}, FxDef{&reverb, "reverb", "Reverb"},
                         FxDef{&chorus, "chorus", "Chorus"}, FxDef{&delay, "delay", "Delay"},
                         FxDef{&brightness, "brightness", "Brillo"}}) {
            def.s->setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
            def.s->setTextBoxStyle(juce::Slider::TextBoxBelow, false, 64, 16);
            addAndMakeVisible(def.s);
            fxLabels.emplace_back(std::make_unique<juce::Label>("", def.label));
            fxLabels.back()->setJustificationType(juce::Justification::centred);
            fxLabels.back()->setColour(juce::Label::textColourId, bsui::dim);
            addAndMakeVisible(fxLabels.back().get());
            attachments.emplace_back(std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
                proc.apvts, def.id, *def.s));
        }
        proc.onPatchChanged = [this] { refreshAll(); };
        setResizable(true, true);
        setSize(1240, 760);
        refreshAll();
        startTimerHz(20);
    }
    ~BlackSkyEditor() override {
        proc.keyboardState.removeListener(this);
        proc.onPatchChanged = nullptr;
        setLookAndFeel(nullptr);
    }
    void paint(juce::Graphics& g) override {
        g.fillAll(bsui::bg);
        g.setColour(bsui::panel);
        g.fillRoundedRectangle(10, 10, 250, getHeight() - 190, 10);
        g.setColour(bsui::accent); g.setFont(juce::FontOptions(22.0f, juce::Font::bold));
        g.drawText("BlackSky Piano", 24, 16, 230, 30, juce::Justification::left);
        g.setColour(bsui::dim); g.setFont(12.0f);
        g.drawText("SETLIST", 24, 48, 100, 16, juce::Justification::left);
        // medidor
        float peak = proc.peakLevel();
        int w = 180;
        g.setColour(bsui::panel2); g.fillRoundedRectangle((float)getWidth() - 210, 22, (float)w, 14, 4);
        g.setColour(peak > 0.92f ? juce::Colours::red : bsui::accent);
        g.fillRoundedRectangle((float)getWidth() - 210, 22, w * juce::jlimit(0.0f, 1.0f, peak), 14, 4);
        g.setColour(proc.pedalDown() ? bsui::accent2 : bsui::dim); g.setFont(13.0f);
        g.drawText(proc.pedalDown() ? "PEDAL" : "pedal", getWidth() - 210, 40, 70, 16, juce::Justification::left);
        g.setColour(midiFlash > 0 ? bsui::accent : bsui::dim);
        g.drawText("MIDI", getWidth() - 120, 40, 50, 16, juce::Justification::left);
    }
    void resized() override {
        auto r = getLocalBounds().reduced(10);
        auto left = r.removeFromLeft(250);
        left.removeFromTop(58);
        setlist.setBounds(left.removeFromTop(juce::jmax(120, left.getHeight() - 230)));
        auto lb = left;
        addPatchBtn.setBounds(lb.removeFromTop(32).reduced(2));
        dupPatchBtn.setBounds(lb.removeFromTop(32).reduced(2));
        renameBtn.setBounds(lb.removeFromTop(32).reduced(2));
        auto row = lb.removeFromTop(32);
        upBtn.setBounds(row.removeFromLeft(80).reduced(2));
        downBtn.setBounds(row.removeFromLeft(80).reduced(2));
        delPatchBtn.setBounds(row.reduced(2));
        saveBtn.setBounds(lb.removeFromTop(32).reduced(2));
        loadBtn.setBounds(lb.removeFromTop(32).reduced(2));
        r.removeFromLeft(10);
        auto kb = r.removeFromBottom(120);
        keyboard.setBounds(kb.reduced(2));
        auto fxRow = r.removeFromBottom(96);
        juce::Slider* sliders[] = {&master, &reverb, &chorus, &delay, &brightness};
        for (int i = 0; i < 5; ++i) {
            auto cell = fxRow.removeFromLeft(92);
            fxLabels[(size_t)i]->setBounds(cell.removeFromTop(16));
            sliders[i]->setBounds(cell);
        }
        importBtn.setBounds(fxRow.removeFromLeft(190).withSizeKeepingCentre(180, 36));
        fullBtn.setBounds(fxRow.withSizeKeepingCentre(170, 36));
        auto top = r.removeFromTop(86);
        patchTitle.setBounds(top.removeFromTop(48));
        auto nav = top.removeFromTop(36);
        prevBtn.setBounds(nav.removeFromLeft(150).reduced(2));
        nextBtn.setBounds(nav.removeFromLeft(150).reduced(2));
        addLayerBtn.setBounds(nav.removeFromLeft(110).reduced(2));
        status.setBounds(nav.reduced(6, 0));
        // capas
        int y = r.getY();
        for (auto& rowComp : layerRows) {
            rowComp->setBounds(r.getX(), y, r.getWidth(), 84);
            y += 90;
        }
    }
private:
    struct Lnf : juce::LookAndFeel_V4 {
        Lnf() {
            setColour(juce::ResizableWindow::backgroundColourId, bsui::bg);
            setColour(juce::TextButton::buttonColourId, bsui::panel2);
            setColour(juce::TextButton::textColourOffId, bsui::text);
            setColour(juce::ComboBox::backgroundColourId, bsui::panel2);
            setColour(juce::ComboBox::textColourId, bsui::text);
            setColour(juce::Slider::thumbColourId, bsui::accent);
            setColour(juce::Slider::trackColourId, bsui::line);
            setColour(juce::Slider::textBoxTextColourId, bsui::text);
            setColour(juce::Slider::textBoxBackgroundColourId, bsui::panel);
            setColour(juce::ToggleButton::textColourId, bsui::text);
            setColour(juce::ToggleButton::tickColourId, bsui::accent);
            setColour(juce::ListBox::backgroundColourId, bsui::panel);
            setColour(juce::ListBox::outlineColourId, bsui::line);
        }
    } lnf;
    int getNumRows() override { return (int)proc.getPatches().size(); }
    void paintListBoxItem(int row, juce::Graphics& g, int w, int h, bool selected) override {
        if (row < 0 || row >= (int)proc.getPatches().size()) return;
        if (selected) { g.setColour(bsui::accent.withAlpha(0.25f)); g.fillRoundedRectangle(2, 2, w - 4, h - 4, 6); }
        g.setColour(selected ? bsui::text : bsui::dim);
        g.setFont(juce::FontOptions(16.0f, selected ? juce::Font::bold : juce::Font::plain));
        g.drawText(juce::String(row + 1) + ". " + juce::String(proc.getPatches()[(size_t)row].name),
                   12, 0, w - 20, h, juce::Justification::centredLeft);
    }
    void listBoxItemClicked(int row, const juce::MouseEvent&) override { proc.selectPatch(row); refreshAll(); }
    void timerCallback() override {
        if (proc.midiActivity()) midiFlash = 6;
        if (midiFlash > 0) --midiFlash;
        repaint(getWidth() - 220, 16, 210, 48);
    }
    void handleNoteOn(juce::MidiKeyboardState*, int, int note, float vel) override {
        juce::MidiBuffer mb; mb.addEvent(juce::MidiMessage::noteOn(1, note, vel), 0);
        juce::AudioBuffer<float> dummy(2, 1); // el audio real lo hace el host; aqui solo encolamos via estado
        (void)mb; (void)dummy;
    }
    void handleNoteOff(juce::MidiKeyboardState*, int, int, float) override {}
    void movePatch(int dir) {
        int i = proc.getCurrentPatchIndex(), j = i + dir;
        if (j < 0 || j >= (int)proc.getPatches().size()) return;
        std::swap(proc.getPatches()[(size_t)i], proc.getPatches()[(size_t)j]);
        proc.selectPatch(j); refreshAll();
    }
    void renamePatch() {
        auto* w = new juce::AlertWindow("Renombrar patch", "Nombre del patch/cancion:", juce::AlertWindow::NoIcon);
        w->addTextEditor("name", juce::String(proc.getPatches()[(size_t)proc.getCurrentPatchIndex()].name));
        w->addButton("Guardar", 1); w->addButton("Cancelar", 0);
        w->enterModalState(true, juce::ModalCallbackFunction::create([this, w](int result) {
            if (result == 1) {
                proc.getPatches()[(size_t)proc.getCurrentPatchIndex()].name =
                    w->getTextEditorContents("name").toStdString();
                refreshAll();
            }
        }), true);
    }
    void importSample() {
        chooser = std::make_unique<juce::FileChooser>("Importar instrumento .bspiano",
            juce::File{}, "*.bspiano");
        chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
            [this](const juce::FileChooser& fc) {
                auto f = fc.getResult();
                if (f == juce::File{}) return;
                juce::String err;
                if (!proc.loadSampleInstrument(f, err))
                    juce::AlertWindow::showMessageBoxAsync(juce::AlertWindow::WarningIcon, "BlackSky Piano", err);
                // si ninguna capa es Sample, convierte la primera capa
                auto& layers = proc.getPatches()[(size_t)proc.getCurrentPatchIndex()].layers;
                bool hasSample = false;
                for (auto& l : layers) hasSample = hasSample || l.instrument == blacksky::Instrument::Sampled;
                if (!hasSample && !layers.empty()) {
                    layers[0].instrument = blacksky::Instrument::Sampled;
                    layers[0].samplePath = f.getFullPathName().toStdString();
                    proc.applyCurrentPatchToEngine();
                }
                refreshAll();
            });
    }
    void saveSetlist() {
        chooser = std::make_unique<juce::FileChooser>("Guardar setlist", juce::File{}, "*.bssetlist;*.json");
        chooser->launchAsync(juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles,
            [this](const juce::FileChooser& fc) {
                auto f = fc.getResult();
                if (f != juce::File{}) f.replaceWithText(proc.setlistToJson());
            });
    }
    void loadSetlist() {
        chooser = std::make_unique<juce::FileChooser>("Cargar setlist", juce::File{}, "*.bssetlist;*.json");
        chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
            [this](const juce::FileChooser& fc) {
                auto f = fc.getResult();
                if (f == juce::File{}) return;
                juce::String err;
                if (!proc.setlistFromJson(f.loadFileAsString(), err))
                    juce::AlertWindow::showMessageBoxAsync(juce::AlertWindow::WarningIcon, "BlackSky Piano", err);
                refreshAll();
            });
    }
    void rebuildLayers() {
        layerRows.clear();
        int n = (int)proc.getPatches()[(size_t)proc.getCurrentPatchIndex()].layers.size();
        for (int i = 0; i < n; ++i) {
            auto row = std::make_unique<LayerRow>(proc, i);
            row->onStructureChanged = [this] { rebuildLayers(); resized(); };
            addAndMakeVisible(row.get());
            layerRows.push_back(std::move(row));
        }
        resized();
    }
    void refreshAll() {
        if (proc.getPatches().empty()) return;
        patchTitle.setText(juce::String(proc.getCurrentPatchIndex() + 1) + "  " +
                           juce::String(proc.getPatches()[(size_t)proc.getCurrentPatchIndex()].name),
                           juce::dontSendNotification);
        status.setText(proc.sampleStatus(), juce::dontSendNotification);
        setlist.updateContent();
        setlist.selectRow(proc.getCurrentPatchIndex());
        rebuildLayers();
        repaint();
    }
    BlackSkyProcessor& proc;
    juce::ListBox setlist;
    juce::Label patchTitle, status;
    juce::MidiKeyboardComponent keyboard;
    juce::TextButton prevBtn, nextBtn, addPatchBtn, dupPatchBtn, delPatchBtn, upBtn, downBtn,
        renameBtn, addLayerBtn, importBtn, saveBtn, loadBtn, fullBtn;
    juce::Slider master, reverb, chorus, delay, brightness;
    std::vector<std::unique_ptr<juce::Label>> fxLabels;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>> attachments;
    std::vector<std::unique_ptr<LayerRow>> layerRows;
    std::unique_ptr<juce::FileChooser> chooser;
    int midiFlash = 0;
};
