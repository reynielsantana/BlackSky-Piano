#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace blacksky;

juce::AudioProcessorValueTreeState::ParameterLayout BlackSkyProcessor::createLayout() {
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{"master", 1}, "Master", juce::NormalisableRange<float>(-24.0f, 6.0f, 0.1f), 0.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{"reverb", 1}, "Reverb", juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f), 0.28f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{"chorus", 1}, "Chorus", juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f), 0.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{"delay", 1}, "Delay", juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f), 0.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{"brightness", 1}, "Brillo", juce::NormalisableRange<float>(-1.0f, 1.0f, 0.01f), 0.0f));
    params.push_back(std::make_unique<juce::AudioParameterInt>(
        juce::ParameterID{"transpose", 1}, "Transposicion global", -12, 12, 0));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{"finetune", 1}, "Afinacion fina (cent)", juce::NormalisableRange<float>(-100.0f, 100.0f, 1.0f), 0.0f));
    return {params.begin(), params.end()};
}

BlackSkyProcessor::BlackSkyProcessor()
    : AudioProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "BlackSkyPiano", createLayout()) {
    patches = factoryPatches();
    engine.prepare(44100.0);
    applyCurrentPatchToEngine();
}

bool BlackSkyProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const {
    return layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo()
        || layouts.getMainOutputChannelSet() == juce::AudioChannelSet::mono();
}

void BlackSkyProcessor::prepareToPlay(double sampleRate, int) {
    std::lock_guard<std::mutex> lock(engineMutex);
    engine.prepare(sampleRate);
    applyCurrentPatchToEngine();
}

void BlackSkyProcessor::applyCurrentPatchToEngine() {
    if (patches.empty()) return;
    currentPatch = juce::jlimit(0, (int)patches.size() - 1, currentPatch);
    engine.setPatch(patches[(size_t)currentPatch]);
    if (loadedSample) engine.setSampleInstrument(loadedSample);
}

void BlackSkyProcessor::selectPatch(int index) {
    if (patches.empty()) return;
    index = ((index % (int)patches.size()) + (int)patches.size()) % (int)patches.size();
    {
        std::lock_guard<std::mutex> lock(engineMutex);
        currentPatch = index;
        engine.allNotesOff();
        applyCurrentPatchToEngine();
        // efectos del patch a los parametros automatizables
        const auto& p = patches[(size_t)index];
        if (auto* r = apvts.getParameter("reverb")) r->setValueNotifyingHost(p.reverb);
        if (auto* c = apvts.getParameter("chorus")) c->setValueNotifyingHost(p.chorus);
        if (auto* d = apvts.getParameter("delay")) d->setValueNotifyingHost(p.delay);
        if (auto* b = apvts.getParameter("brightness")) b->setValueNotifyingHost((p.brightness + 1.0f) * 0.5f);
        // si el patch usa sample y hay ruta guardada distinta, cargarla
        for (auto& l : p.layers) {
            if (l.instrument == Instrument::Sampled && !l.samplePath.empty()
                && (!loadedSample || loadedSample->sourcePath != l.samplePath)) {
                juce::String err;
                auto inst = std::make_shared<SampleInstrument>();
                if (importBsPiano(juce::File(l.samplePath), *inst, err)) {
                    loadedSample = inst;
                    engine.setSampleInstrument(loadedSample);
                    sampleStatusText = "Sample: " + juce::String(inst->name);
                } else {
                    sampleStatusText = "AVISO: " + err + " (la capa sample queda en silencio)";
                }
            }
        }
    }
    if (onPatchChanged) onPatchChanged();
}

bool BlackSkyProcessor::loadSampleInstrument(const juce::File& f, juce::String& error) {
    auto inst = std::make_shared<SampleInstrument>();
    if (!importBsPiano(f, *inst, error)) { sampleStatusText = "AVISO: " + error; return false; }
    {
        std::lock_guard<std::mutex> lock(engineMutex);
        loadedSample = inst;
        engine.setSampleInstrument(loadedSample);
        // apunta las capas Sample del patch actual a este archivo
        if (!patches.empty())
            for (auto& l : patches[(size_t)currentPatch].layers)
                if (l.instrument == Instrument::Sampled) l.samplePath = f.getFullPathName().toStdString();
        applyCurrentPatchToEngine();
    }
    sampleStatusText = "Sample cargado: " + juce::String(inst->name) + " (" + juce::String((int)inst->zones.size()) + " zonas)";
    return true;
}

void BlackSkyProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) {
    juce::ScopedNoDenormals noDenormals;
    keyboardState.processNextMidiBuffer(midi, 0, buffer.getNumSamples(), true);
    std::unique_lock<std::mutex> lock(engineMutex, std::try_to_lock);
    if (!lock.owns_lock()) { buffer.clear(); return; }
    FxParams fx;
    fx.masterDb = apvts.getRawParameterValue("master")->load();
    fx.reverb = apvts.getRawParameterValue("reverb")->load();
    fx.chorus = apvts.getRawParameterValue("chorus")->load();
    fx.delay = apvts.getRawParameterValue("delay")->load();
    fx.brightness = apvts.getRawParameterValue("brightness")->load();
    fx.globalTranspose = (int)apvts.getRawParameterValue("transpose")->load();
    fx.fineTuneCents = apvts.getRawParameterValue("finetune")->load();
    engine.setFx(fx);

    int numSamples = buffer.getNumSamples();
    // eventos MIDI en orden, renderizando por tramos para timing correcto
    int pos = 0;
    auto renderRange = [&](int from, int to) {
        if (to <= from) return;
        std::vector<float> l((size_t)(to - from)), r((size_t)(to - from));
        engine.render(l.data(), r.data(), to - from);
        if (buffer.getNumChannels() > 0) buffer.copyFrom(0, from, l.data(), to - from);
        if (buffer.getNumChannels() > 1) buffer.copyFrom(1, from, r.data(), to - from);
        else if (buffer.getNumChannels() == 1)
            for (int i = 0; i < to - from; ++i) buffer.getWritePointer(0)[from + i] = 0.5f * (l[(size_t)i] + r[(size_t)i]);
    };
    for (auto meta : midi) {
        auto msg = meta.getMessage();
        int t = juce::jlimit(0, numSamples, meta.samplePosition);
        renderRange(pos, t); pos = t;
        midiFlag = true;
        if (msg.isNoteOn()) engine.noteOn(msg.getNoteNumber(), msg.getFloatVelocity());
        else if (msg.isNoteOff()) engine.noteOff(msg.getNoteNumber());
        else if (msg.isSustainPedalOn()) { engine.setPedal(true); pedal = true; }
        else if (msg.isSustainPedalOff()) { engine.setPedal(false); pedal = false; }
        else if (msg.isController() && msg.getControllerNumber() == 1) engine.setModWheel(msg.getControllerValue() / 127.0f);
        else if (msg.isPitchWheel()) engine.setPitchBend((msg.getPitchWheelValue() - 8192) / 8192.0f * 2.0f);
        else if (msg.isProgramChange()) {
            int idx = msg.getProgramChangeNumber();
            // no llamar selectPatch aqui (toma el mutex): aplicamos directo
            if (!patches.empty()) {
                currentPatch = juce::jlimit(0, (int)patches.size() - 1, idx);
                engine.allNotesOff();
                applyCurrentPatchToEngine();
                juce::MessageManager::callAsync([this] { if (onPatchChanged) onPatchChanged(); });
            }
        }
        else if (msg.isAllNotesOff() || msg.isAllSoundOff()) engine.allNotesOff();
    }
    renderRange(pos, numSamples);
    peak = engine.peakLevel();
}

// ---------- Estado / setlist JSON ----------
static juce::var layerToVar(const LayerConfig& l) {
    auto* o = new juce::DynamicObject();
    o->setProperty("enabled", l.enabled); o->setProperty("instrument", (int)l.instrument);
    o->setProperty("volumeDb", (double)l.volumeDb); o->setProperty("pan", (double)l.pan);
    o->setProperty("transpose", l.transpose);
    o->setProperty("keyLow", l.keyLow); o->setProperty("keyHigh", l.keyHigh);
    o->setProperty("velLow", l.velLow); o->setProperty("velHigh", l.velHigh);
    o->setProperty("mute", l.mute); o->setProperty("solo", l.solo);
    o->setProperty("samplePath", juce::String(l.samplePath));
    return juce::var(o);
}
static LayerConfig layerFromVar(const juce::var& v) {
    LayerConfig l;
    l.enabled = (bool)v.getProperty("enabled", true);
    l.instrument = (Instrument)juce::jlimit(0, 7, (int)v.getProperty("instrument", 0));
    l.volumeDb = (float)(double)v.getProperty("volumeDb", 0.0);
    l.pan = (float)(double)v.getProperty("pan", 0.0);
    l.transpose = (int)v.getProperty("transpose", 0);
    l.keyLow = (int)v.getProperty("keyLow", 0); l.keyHigh = (int)v.getProperty("keyHigh", 127);
    l.velLow = (int)v.getProperty("velLow", 1); l.velHigh = (int)v.getProperty("velHigh", 127);
    l.mute = (bool)v.getProperty("mute", false); l.solo = (bool)v.getProperty("solo", false);
    l.samplePath = v.getProperty("samplePath", "").toString().toStdString();
    return l;
}

juce::String BlackSkyProcessor::setlistToJson() const {
    juce::Array<juce::var> patchVars;
    for (auto& p : patches) {
        auto* o = new juce::DynamicObject();
        o->setProperty("name", juce::String(p.name));
        o->setProperty("reverb", (double)p.reverb); o->setProperty("chorus", (double)p.chorus);
        o->setProperty("delay", (double)p.delay); o->setProperty("brightness", (double)p.brightness);
        juce::Array<juce::var> layers;
        for (auto& l : p.layers) layers.add(layerToVar(l));
        o->setProperty("layers", juce::var(layers));
        patchVars.add(juce::var(o));
    }
    auto* root = new juce::DynamicObject();
    root->setProperty("format", "blacksky-setlist"); root->setProperty("version", 1);
    root->setProperty("currentPatch", currentPatch);
    root->setProperty("patches", juce::var(patchVars));
    return juce::JSON::toString(juce::var(root), true);
}

bool BlackSkyProcessor::setlistFromJson(const juce::String& json, juce::String& error) {
    juce::var root = juce::JSON::parse(json);
    auto* arr = root.getProperty("patches", juce::var()).getArray();
    if (!arr || arr->isEmpty()) { error = "Setlist invalido o vacio."; return false; }
    std::vector<Patch> newPatches;
    for (auto& pv : *arr) {
        Patch p;
        p.name = pv.getProperty("name", "Patch").toString().toStdString();
        p.reverb = (float)(double)pv.getProperty("reverb", 0.25);
        p.chorus = (float)(double)pv.getProperty("chorus", 0.0);
        p.delay = (float)(double)pv.getProperty("delay", 0.0);
        p.brightness = (float)(double)pv.getProperty("brightness", 0.0);
        if (auto* layers = pv.getProperty("layers", juce::var()).getArray())
            for (auto& lv : *layers) p.layers.push_back(layerFromVar(lv));
        if (p.layers.empty()) p.layers.push_back(LayerConfig{});
        newPatches.push_back(p);
    }
    patches = newPatches;
    currentPatch = juce::jlimit(0, (int)patches.size() - 1, (int)root.getProperty("currentPatch", 0));
    selectPatch(currentPatch);
    return true;
}

void BlackSkyProcessor::getStateInformation(juce::MemoryBlock& destData) {
    auto state = apvts.copyState();
    state.setProperty("setlistJson", setlistToJson(), nullptr);
    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    copyXmlToBinary(*xml, destData);
}
void BlackSkyProcessor::setStateInformation(const void* data, int sizeInBytes) {
    std::unique_ptr<juce::XmlElement> xml(getXmlFromBinary(data, sizeInBytes));
    if (!xml) return;
    auto state = juce::ValueTree::fromXml(*xml);
    juce::String json = state.getProperty("setlistJson", "").toString();
    apvts.replaceState(state);
    if (json.isNotEmpty()) { juce::String err; setlistFromJson(json, err); }
}

juce::AudioProcessorEditor* BlackSkyProcessor::createEditor() { return new BlackSkyEditor(*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new BlackSkyProcessor(); }
