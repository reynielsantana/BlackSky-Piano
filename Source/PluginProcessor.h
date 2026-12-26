#pragma once
#include <JuceHeader.h>
#include "BlackSkyEngine.h"
#include "BsPianoPackage.h"
#include <mutex>

class BlackSkyProcessor : public juce::AudioProcessor {
public:
    BlackSkyProcessor();
    ~BlackSkyProcessor() override = default;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "BlackSky Piano"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 4.0; }
    int getNumPrograms() override { return (int)patches.size(); }
    int getCurrentProgram() override { return currentPatch; }
    void setCurrentProgram(int index) override { selectPatch(index); }
    const juce::String getProgramName(int index) override {
        return juce::isPositiveAndBelow(index, (int)patches.size()) ? juce::String(patches[(size_t)index].name) : juce::String();
    }
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    // --- API para el editor ---
    std::vector<blacksky::Patch>& getPatches() { return patches; }
    int getCurrentPatchIndex() const { return currentPatch; }
    void selectPatch(int index);
    void nextPatch() { selectPatch(currentPatch + 1); }
    void prevPatch() { selectPatch(currentPatch - 1); }
    void applyCurrentPatchToEngine();
    bool loadSampleInstrument(const juce::File& f, juce::String& error);
    juce::String sampleStatus() const { return sampleStatusText; }
    float peakLevel() const { return peak.load(); }
    bool pedalDown() const { return pedal.load(); }
    bool midiActivity() { return midiFlag.exchange(false); }
    juce::String setlistToJson() const;
    bool setlistFromJson(const juce::String& json, juce::String& error);
    juce::AudioProcessorValueTreeState apvts;
    juce::MidiKeyboardState keyboardState;
    std::function<void()> onPatchChanged;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    blacksky::Engine engine;
    std::mutex engineMutex;
    std::vector<blacksky::Patch> patches;
    int currentPatch = 0;
    std::atomic<float> peak{0};
    std::atomic<bool> pedal{false}, midiFlag{false};
    juce::String sampleStatusText = "Sin instrumento .bspiano cargado";
    std::shared_ptr<const blacksky::SampleInstrument> loadedSample;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(BlackSkyProcessor)
};
