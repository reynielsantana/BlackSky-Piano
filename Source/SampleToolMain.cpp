// BlackSky Sample: crear instrumentos .bspiano mapeando WAV/AIFF/FLAC.
#include <JuceHeader.h>
#include "BlackSkyEngine.h"
#include "BsPianoPackage.h"

using namespace blacksky;

class SampleToolComponent : public juce::Component, private juce::ListBoxModel,
                            public juce::FileDragAndDropTarget, private juce::AudioIODeviceCallback {
public:
    SampleToolComponent() : keyboard(keyboardState, juce::MidiKeyboardComponent::horizontalKeyboard) {
        setLookAndFeel(&lnf);
        addAndMakeVisible(list); list.setModel(this); list.setRowHeight(26);
        addAndMakeVisible(keyboard); keyboard.setAvailableRange(21, 108);
        auto btn = [this](juce::TextButton& b, const juce::String& t, std::function<void()> fn) {
            b.setButtonText(t); b.onClick = std::move(fn); addAndMakeVisible(b);
        };
        btn(importFilesBtn, "Importar WAV/AIFF/FLAC", [this] { importFiles(); });
        btn(importFolderBtn, "Importar carpeta", [this] { importFolder(); });
        btn(autoMapBtn, "Auto-mapear", [this] { autoMap(); });
        btn(validateBtn, "Validar huecos/solapes", [this] { validate(true); });
        btn(exportBtn, "Exportar .bspiano", [this] { exportPackage(); });
        btn(normalizeBtn, "Normalizar sel.", [this] { normalizeSelected(); });
        btn(trimBtn, "Recortar silencio sel.", [this] { trimSelected(); });
        btn(removeBtn, "Quitar sel.", [this] {
            int r = list.getSelectedRow();
            if (r >= 0 && r < (int)inst.zones.size()) { inst.zones.erase(inst.zones.begin() + r); refresh(); }
        });
        for (auto* e : {&nameEdit, &authorEdit, &descEdit}) addAndMakeVisible(e);
        nameEdit.setText("Mi Piano"); nameEdit.setTextToShowWhenEmpty("Nombre del instrumento", juce::Colours::grey);
        authorEdit.setTextToShowWhenEmpty("Autor", juce::Colours::grey);
        descEdit.setTextToShowWhenEmpty(u8"Descripción / notas de grabación", juce::Colours::grey);
        addAndMakeVisible(status); status.setColour(juce::Label::textColourId, juce::Colour(0xff8b98ad));
        status.setText(u8"Arrastra archivos aquí o importa una carpeta. Nombres tipo Piano_C4.wav, F#3, Db5 o midi60 se detectan solos.",
                       juce::dontSendNotification);
        struct F { juce::Slider* s; const char* label; double lo, hi, step; };
        for (auto f : {F{&rootNote, "Nota raíz", 0, 127, 1}, F{&keyLow, "Tecla desde", 0, 127, 1},
                       F{&keyHigh, "Tecla hasta", 0, 127, 1}, F{&velLow, "Vel. desde", 1, 127, 1},
                       F{&velHigh, "Vel. hasta", 1, 127, 1}, F{&roundRobin, "Round robin", 0, 15, 1},
                       F{&fineTune, "Afinación (cent)", -100, 100, 1}, F{&volume, "Volumen dB", -24, 12, 0.5},
                       F{&pan, "Pan", -1, 1, 0.05}, F{&attack, "Ataque s", 0, 2, 0.01},
                       F{&release, "Release s", 0.01, 4, 0.05}, F{&fadeIn, "Fade in s", 0, 1, 0.01},
                       F{&fadeOut, "Fade out s", 0, 2, 0.05}}) {
            f.s->setSliderStyle(juce::Slider::LinearHorizontal);
            f.s->setTextBoxStyle(juce::Slider::TextBoxRight, false, 52, 18);
            f.s->setRange(f.lo, f.hi, f.step);
            f.s->onValueChange = [this] { pushSelected(); };
            addAndMakeVisible(f.s);
            labels.emplace_back(std::make_unique<juce::Label>("", juce::String::fromUTF8(f.label)));
            labels.back()->setColour(juce::Label::textColourId, juce::Colour(0xff8b98ad));
            addAndMakeVisible(labels.back().get());
        }
        loopToggle.setButtonText("Loop (zona central)");
        loopToggle.onClick = [this] { pushSelected(); };
        addAndMakeVisible(loopToggle);
        stepCombo.addItem("Cada semitono", 1); stepCombo.addItem("Cada 2 semitonos", 2);
        stepCombo.addItem("Cada 3 semitonos", 3); stepCombo.addItem("Cada 4 semitonos", 4);
        stepCombo.setSelectedId(3);
        addAndMakeVisible(stepCombo);
        deviceManager.initialiseWithDefaultDevices(0, 2);
        deviceManager.addAudioCallback(this);
        engine.prepare(44100.0);
        Patch p; p.name = "Preview";
        LayerConfig l; l.instrument = Instrument::Sampled; p.layers = {l}; p.reverb = 0.15f;
        engine.setPatch(p);
        setSize(1180, 780);
    }
    ~SampleToolComponent() override { deviceManager.removeAudioCallback(this); setLookAndFeel(nullptr); }

    bool isInterestedInFileDrag(const juce::StringArray&) override { return true; }
    void filesDropped(const juce::StringArray& files, int, int) override {
        for (auto& f : files) {
            juce::File file(f);
            if (file.isDirectory()) importDirectory(file); else addFile(file);
        }
        refresh();
    }
    void paint(juce::Graphics& g) override {
        g.fillAll(juce::Colour(0xff0b0e14));
        g.setColour(juce::Colour(0xff38bdf8)); g.setFont(juce::FontOptions(26.0f, juce::Font::bold));
        g.drawText("BlackSky Sample", 18, 12, 400, 34, juce::Justification::left);
        g.setColour(juce::Colour(0xff8b98ad)); g.setFont(13.0f);
        g.drawText("Crea tu instrumento .bspiano para BlackSky Piano", 18, 46, 500, 18, juce::Justification::left);
    }
    void resized() override {
        auto r = getLocalBounds().reduced(14);
        r.removeFromTop(62);
        auto top = r.removeFromTop(36);
        nameEdit.setBounds(top.removeFromLeft(240).reduced(2));
        authorEdit.setBounds(top.removeFromLeft(180).reduced(2));
        descEdit.setBounds(top.reduced(2));
        auto buttons = r.removeFromTop(40);
        for (auto* b : {&importFilesBtn, &importFolderBtn, &autoMapBtn, &validateBtn, &exportBtn})
            b->setBounds(buttons.removeFromLeft(210).reduced(3));
        auto kb = r.removeFromBottom(110);
        keyboard.setKeyWidth((float)(kb.getWidth() - 4) / 52.0f);
        keyboard.setLowestVisibleKey(21);
        keyboard.setBounds(kb.reduced(2));
        status.setBounds(r.removeFromBottom(44).reduced(4));
        auto left = r.removeFromLeft(560);
        list.setBounds(left.reduced(2));
        r.removeFromLeft(14);
        auto row2 = r.removeFromTop(36);
        stepCombo.setBounds(row2.removeFromLeft(180).reduced(2));
        normalizeBtn.setBounds(row2.removeFromLeft(150).reduced(2));
        trimBtn.setBounds(row2.removeFromLeft(190).reduced(2));
        removeBtn.setBounds(row2.reduced(2));
        juce::Slider* sliders[] = {&rootNote, &keyLow, &keyHigh, &velLow, &velHigh, &roundRobin,
                                   &fineTune, &volume, &pan, &attack, &release, &fadeIn, &fadeOut};
        for (int i = 0; i < 13; ++i) {
            auto row = r.removeFromTop(30);
            labels[(size_t)i]->setBounds(row.removeFromLeft(150));
            sliders[i]->setBounds(row);
        }
        loopToggle.setBounds(r.removeFromTop(30));
    }
private:
    struct Lnf : juce::LookAndFeel_V4 {
        Lnf() {
            setColour(juce::ResizableWindow::backgroundColourId, juce::Colour(0xff0b0e14));
            setColour(juce::TextButton::buttonColourId, juce::Colour(0xff1b2331));
            setColour(juce::TextButton::textColourOffId, juce::Colour(0xffe8eef7));
            setColour(juce::ComboBox::backgroundColourId, juce::Colour(0xff1b2331));
            setColour(juce::ComboBox::textColourId, juce::Colour(0xffe8eef7));
            setColour(juce::TextEditor::backgroundColourId, juce::Colour(0xff141a24));
            setColour(juce::TextEditor::textColourId, juce::Colour(0xffe8eef7));
            setColour(juce::Slider::thumbColourId, juce::Colour(0xff38bdf8));
            setColour(juce::Slider::textBoxTextColourId, juce::Colour(0xffe8eef7));
            setColour(juce::Slider::textBoxBackgroundColourId, juce::Colour(0xff141a24));
            setColour(juce::ToggleButton::textColourId, juce::Colour(0xffe8eef7));
            setColour(juce::ToggleButton::tickColourId, juce::Colour(0xff38bdf8));
            setColour(juce::ListBox::backgroundColourId, juce::Colour(0xff141a24));
            setColour(juce::ListBox::outlineColourId, juce::Colour(0xff27324a));
        }
    } lnf;
    int getNumRows() override { return (int)inst.zones.size(); }
    void paintListBoxItem(int row, juce::Graphics& g, int w, int h, bool selected) override {
        if (row < 0 || row >= (int)inst.zones.size()) return;
        const auto& z = inst.zones[(size_t)row];
        if (selected) { g.setColour(juce::Colour(0xff38bdf8).withAlpha(0.22f)); g.fillRoundedRectangle(2, 2, w - 4, h - 4, 5); }
        g.setColour(juce::Colour(0xffe8eef7)); g.setFont(14.0f);
        juce::String txt = noteName(z.rootNote) + "  teclas " + noteName(z.keyLow) + "-" + noteName(z.keyHigh)
            + "  vel " + juce::String(z.velLow) + "-" + juce::String(z.velHigh)
            + "  RR" + juce::String(z.roundRobin) + "  " + juce::String(z.fileName);
        g.drawText(txt, 10, 0, w - 16, h, juce::Justification::centredLeft);
    }
    void listBoxItemClicked(int row, const juce::MouseEvent&) override { pullSelected(row); }
    void selectedRowsChanged(int lastRow) override { pullSelected(lastRow); }

    void addFile(const juce::File& f) {
        if (!f.hasFileExtension("wav;aiff;aif;flac")) return;
        SampleZone z; juce::String err;
        if (!readAudioFile(f, z, err)) { status.setText(err, juce::dontSendNotification); return; }
        int note = detectNoteFromName(f.getFileName());
        z.rootNote = note >= 0 ? note : 60;
        z.keyLow = z.keyHigh = z.rootNote;
        inst.zones.push_back(std::move(z));
    }
    void importDirectory(const juce::File& dir) {
        for (auto& f : dir.findChildFiles(juce::File::findFiles, true, "*.wav;*.aiff;*.aif;*.flac"))
            addFile(f);
    }
    void importFiles() {
        chooser = std::make_unique<juce::FileChooser>("Importar samples", juce::File{}, "*.wav;*.aiff;*.aif;*.flac");
        chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectMultipleItems,
            [this](const juce::FileChooser& fc) {
                for (auto& f : fc.getResults()) addFile(f);
                refresh();
            });
    }
    void importFolder() {
        chooser = std::make_unique<juce::FileChooser>("Importar carpeta de samples", juce::File{});
        chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
            [this](const juce::FileChooser& fc) {
                if (fc.getResult() != juce::File{}) importDirectory(fc.getResult());
                refresh();
            });
    }
    void autoMap() {
        if (inst.zones.empty()) return;
        int step = stepCombo.getSelectedId();
        // ordena por nota raíz y reparte rangos entre notas vecinas (misma capa vel/RR aparte)
        std::sort(inst.zones.begin(), inst.zones.end(), [](const SampleZone& a, const SampleZone& b) {
            if (a.velLow != b.velLow) return a.velLow < b.velLow;
            if (a.roundRobin != b.roundRobin) return a.roundRobin < b.roundRobin;
            return a.rootNote < b.rootNote;
        });
        for (size_t i = 0; i < inst.zones.size(); ++i) {
            auto& z = inst.zones[i];
            int prevRoot = -1, nextRoot = -1;
            for (size_t j = 0; j < inst.zones.size(); ++j) {
                if (inst.zones[j].velLow == z.velLow && inst.zones[j].roundRobin == z.roundRobin) {
                    if (inst.zones[j].rootNote < z.rootNote) prevRoot = std::max(prevRoot, inst.zones[j].rootNote);
                    if (inst.zones[j].rootNote > z.rootNote && nextRoot < 0) nextRoot = inst.zones[j].rootNote;
                }
            }
            z.keyLow = prevRoot < 0 ? std::max(0, z.rootNote - step / 2) : (prevRoot + z.rootNote) / 2 + 1;
            z.keyHigh = nextRoot < 0 ? std::min(127, z.rootNote + (step - step / 2) - 1) : (z.rootNote + nextRoot) / 2;
            if (prevRoot < 0) z.keyLow = 0;                    // extremos cubren todo el teclado
            if (nextRoot < 0) z.keyHigh = 127;
        }
        refresh();
        validate(false);
    }
    juce::String validate(bool showDialog) {
        juce::StringArray problems;
        if (inst.zones.empty()) problems.add("No hay samples importados.");
        for (int note = 21; note <= 108; ++note) {
            bool covered = false;
            for (auto& z : inst.zones) if (note >= z.keyLow && note <= z.keyHigh) covered = true;
            if (!covered) { problems.add("Hueco: ninguna zona cubre " + noteName(note) + " (y vecinas)."); break; }
        }
        for (size_t i = 0; i < inst.zones.size(); ++i)
            for (size_t j = i + 1; j < inst.zones.size(); ++j) {
                auto& a = inst.zones[i]; auto& b = inst.zones[j];
                bool sameGroup = a.velLow == b.velLow && a.velHigh == b.velHigh && a.roundRobin == b.roundRobin;
                if (sameGroup && a.keyLow <= b.keyHigh && b.keyLow <= a.keyHigh && a.rootNote != b.rootNote)
                    problems.add("Solape de teclas entre " + juce::String(a.fileName) + " y " + juce::String(b.fileName));
            }
        juce::String msg = problems.isEmpty()
            ? "Validacion OK: " + juce::String((int)inst.zones.size()) + " zonas, teclado 21-108 cubierto."
            : problems.joinIntoString("\n");
        status.setText(msg, juce::dontSendNotification);
        if (showDialog)
            juce::AlertWindow::showMessageBoxAsync(
                problems.isEmpty() ? juce::AlertWindow::InfoIcon : juce::AlertWindow::WarningIcon,
                u8"BlackSky Sample - validación", msg);
        return msg;
    }
    void normalizeSelected() {
        int r = list.getSelectedRow();
        if (r < 0 || r >= (int)inst.zones.size()) return;
        auto& z = inst.zones[(size_t)r];
        float peak = 0;
        for (float s : z.left) peak = std::max(peak, std::abs(s));
        for (float s : z.right) peak = std::max(peak, std::abs(s));
        if (peak > 0.0001f) {
            float g = 0.95f / peak;
            for (auto& s : z.left) s *= g;
            for (auto& s : z.right) s *= g;
        }
        refreshPreview();
    }
    void trimSelected() {
        int r = list.getSelectedRow();
        if (r < 0 || r >= (int)inst.zones.size()) return;
        auto& z = inst.zones[(size_t)r];
        auto trim = [](std::vector<float>& buf, float thresh) {
            size_t start = 0, end = buf.size();
            while (start < end && std::abs(buf[start]) < thresh) ++start;
            while (end > start && std::abs(buf[end - 1]) < thresh) --end;
            if (end > start) buf.assign(buf.begin() + (long)start, buf.begin() + (long)end);
        };
        // recorta usando el canal izquierdo como referencia para ambos
        size_t start = 0, end = z.left.size();
        while (start < end && std::abs(z.left[start]) < 0.001f) ++start;
        while (end > start && std::abs(z.left[end - 1]) < 0.001f) --end;
        if (end > start) {
            z.left.assign(z.left.begin() + (long)start, z.left.begin() + (long)end);
            if (!z.right.empty() && z.right.size() >= end)
                z.right.assign(z.right.begin() + (long)start, z.right.begin() + (long)end);
        }
        (void)trim;
        refreshPreview();
    }
    void applyFades(SampleZone& z) {
        // fades se aplican al exportar sobre copia; aquí solo guardamos valores en attack/release
        (void)z;
    }
    void pullSelected(int row) {
        if (row < 0 || row >= (int)inst.zones.size()) return;
        const auto& z = inst.zones[(size_t)row];
        updating = true;
        rootNote.setValue(z.rootNote, juce::dontSendNotification);
        keyLow.setValue(z.keyLow, juce::dontSendNotification);
        keyHigh.setValue(z.keyHigh, juce::dontSendNotification);
        velLow.setValue(z.velLow, juce::dontSendNotification);
        velHigh.setValue(z.velHigh, juce::dontSendNotification);
        roundRobin.setValue(z.roundRobin, juce::dontSendNotification);
        fineTune.setValue(z.fineTuneCents, juce::dontSendNotification);
        volume.setValue(z.volumeDb, juce::dontSendNotification);
        pan.setValue(z.pan, juce::dontSendNotification);
        attack.setValue(z.attack, juce::dontSendNotification);
        release.setValue(z.release, juce::dontSendNotification);
        loopToggle.setToggleState(z.loopStart >= 0, juce::dontSendNotification);
        updating = false;
    }
    void pushSelected() {
        if (updating) return;
        int r = list.getSelectedRow();
        if (r < 0 || r >= (int)inst.zones.size()) return;
        auto& z = inst.zones[(size_t)r];
        z.rootNote = (int)rootNote.getValue();
        z.keyLow = (int)keyLow.getValue(); z.keyHigh = (int)keyHigh.getValue();
        z.velLow = (int)velLow.getValue(); z.velHigh = (int)velHigh.getValue();
        z.roundRobin = (int)roundRobin.getValue();
        z.fineTuneCents = (float)fineTune.getValue();
        z.volumeDb = (float)volume.getValue(); z.pan = (float)pan.getValue();
        z.attack = (float)attack.getValue(); z.release = (float)release.getValue();
        if (loopToggle.getToggleState()) {
            int len = (int)z.left.size();
            z.loopStart = len / 3; z.loopEnd = std::max(z.loopStart + 1, len * 2 / 3);
        } else { z.loopStart = -1; z.loopEnd = -1; }
        list.repaint();
        refreshPreview();
    }
    void refreshPreview() {
        auto copy = std::make_shared<SampleInstrument>(inst);
        std::lock_guard<std::mutex> lock(engineMutex);
        engine.setSampleInstrument(copy);
    }
    void refresh() {
        list.updateContent(); list.repaint();
        if (!inst.zones.empty() && list.getSelectedRow() < 0) { list.selectRow(0); pullSelected(0); }
        status.setText(juce::String((int)inst.zones.size()) + " samples. Toca el teclado para escuchar el mapeo.",
                       juce::dontSendNotification);
        refreshPreview();
    }
    void exportPackage() {
        if (inst.zones.empty()) { validate(true); return; }
        inst.name = nameEdit.getText().toStdString();
        inst.author = authorEdit.getText().toStdString();
        inst.description = descEdit.getText().toStdString();
        // aplica fades sobre copia
        SampleInstrument out = inst;
        float fi = (float)fadeIn.getValue(), fo = (float)fadeOut.getValue();
        if (fi > 0 || fo > 0) {
            for (auto& z : out.zones) {
                int fiN = (int)(fi * z.sampleRate), foN = (int)(fo * z.sampleRate);
                auto apply = [&](std::vector<float>& buf) {
                    int n = (int)buf.size();
                    for (int i = 0; i < std::min(fiN, n); ++i) buf[(size_t)i] *= (float)i / (float)std::max(1, fiN);
                    for (int i = 0; i < std::min(foN, n); ++i) buf[(size_t)(n - 1 - i)] *= (float)i / (float)std::max(1, foN);
                };
                apply(z.left); if (!z.right.empty()) apply(z.right);
            }
        }
        chooser = std::make_unique<juce::FileChooser>("Exportar instrumento .bspiano",
            juce::File::getSpecialLocation(juce::File::userDocumentsDirectory)
                .getChildFile(juce::String(inst.name) + ".bspiano"), "*.bspiano");
        chooser->launchAsync(juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles,
            [this, out](const juce::FileChooser& fc) mutable {
                auto f = fc.getResult();
                if (f == juce::File{}) return;
                if (!f.hasFileExtension("bspiano")) f = f.withFileExtension("bspiano");
                juce::String err;
                if (exportBsPiano(out, f, err))
                    status.setText("Exportado: " + f.getFullPathName() + "  Importalo en BlackSky Piano con 'Importar .bspiano'.",
                                   juce::dontSendNotification);
                else
                    juce::AlertWindow::showMessageBoxAsync(juce::AlertWindow::WarningIcon, "BlackSky Sample", err);
            });
    }
    // preview audio
    void audioDeviceIOCallbackWithContext(const float* const*, int, float* const* output, int numOut,
                                          int numSamples, const juce::AudioIODeviceCallbackContext&) override {
        juce::MidiBuffer midi;
        keyboardState.processNextMidiBuffer(midi, 0, numSamples, true);
        std::lock_guard<std::mutex> lock(engineMutex);
        for (auto meta : midi) {
            auto m = meta.getMessage();
            if (m.isNoteOn()) engine.noteOn(m.getNoteNumber(), m.getFloatVelocity());
            else if (m.isNoteOff()) engine.noteOff(m.getNoteNumber());
            else if (m.isSustainPedalOn()) engine.setPedal(true);
            else if (m.isSustainPedalOff()) engine.setPedal(false);
        }
        std::vector<float> l((size_t)numSamples), r((size_t)numSamples);
        engine.render(l.data(), r.data(), numSamples);
        for (int c = 0; c < numOut; ++c) {
            auto& src = c == 0 ? l : r;
            std::copy(src.begin(), src.end(), output[c]);
        }
    }
    void audioDeviceAboutToStart(juce::AudioIODevice* device) override {
        std::lock_guard<std::mutex> lock(engineMutex);
        engine.prepare(device->getCurrentSampleRate());
        Patch p; p.name = "Preview"; LayerConfig l; l.instrument = Instrument::Sampled;
        p.layers = {l}; p.reverb = 0.15f; engine.setPatch(p);
        refreshPreviewLocked();
    }
    void refreshPreviewLocked() {
        engine.setSampleInstrument(std::make_shared<SampleInstrument>(inst));
    }
    void audioDeviceStopped() override {}

    SampleInstrument inst;
    Engine engine; std::mutex engineMutex;
    juce::AudioDeviceManager deviceManager;
    juce::MidiKeyboardState keyboardState;
    juce::MidiKeyboardComponent keyboard;
    juce::ListBox list;
    juce::TextEditor nameEdit, authorEdit, descEdit;
    juce::Label status;
    juce::TextButton importFilesBtn, importFolderBtn, autoMapBtn, validateBtn, exportBtn,
        normalizeBtn, trimBtn, removeBtn;
    juce::ComboBox stepCombo;
    juce::ToggleButton loopToggle;
    juce::Slider rootNote, keyLow, keyHigh, velLow, velHigh, roundRobin, fineTune, volume, pan,
        attack, release, fadeIn, fadeOut;
    std::vector<std::unique_ptr<juce::Label>> labels;
    std::unique_ptr<juce::FileChooser> chooser;
    bool updating = false;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SampleToolComponent)
};

class BlackSkySampleApp : public juce::JUCEApplication {
public:
    const juce::String getApplicationName() override { return "BlackSky Sample"; }
    const juce::String getApplicationVersion() override { return "1.0.0"; }
    void initialise(const juce::String&) override {
        mainWindow = std::make_unique<MainWindow>(getApplicationName());
    }
    void shutdown() override { mainWindow = nullptr; }
    void systemRequestedQuit() override { quit(); }
private:
    struct MainWindow : juce::DocumentWindow {
        explicit MainWindow(const juce::String& name)
            : DocumentWindow(name, juce::Colour(0xff0b0e14), DocumentWindow::allButtons) {
            setUsingNativeTitleBar(true);
            setContentOwned(new SampleToolComponent(), true);
            setResizable(true, true);
            centreWithSize(getWidth(), getHeight());
            setVisible(true);
        }
        void closeButtonPressed() override { JUCEApplication::getInstance()->systemRequestedQuit(); }
    };
    std::unique_ptr<MainWindow> mainWindow;
};

START_JUCE_APPLICATION(BlackSkySampleApp)
