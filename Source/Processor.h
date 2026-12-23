#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "Voice.h"

class SingerProcessor : public juce::AudioProcessor
{
public:
    SingerProcessor();

    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& l) const override { return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo(); }
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "THE DEVIL"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 6.0; }

    int getNumPrograms() override;
    int getCurrentProgram() override { return program; }
    void setCurrentProgram (int) override;
    const juce::String getProgramName (int) override;
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    juce::AudioProcessorValueTreeState params;
    juce::MidiKeyboardState keyboard;

    // editor -> audio (mouse singing on the stage)
    std::atomic<bool>  padDown { false };
    std::atomic<float> padNote { 57.f };
    // audio -> editor (animation)
    std::atomic<float> uiLevel { 0 }, uiNote { 57.f };

private:
    float value (const char* id) const { return params.getRawParameterValue (id)->load(); }
    void setValue (const char* id, float v);
    void noteOn (int, float);
    void noteOff (int);
    void handle (const juce::MidiMessage&);
    void renderRange (juce::AudioBuffer<float>&, int, int);

    static constexpr int padMarker = -1;
    std::array<Voice, 8> voices;
    juce::Array<std::pair<int, float>> monoStack;
    VoiceSettings settings;
    juce::uint64 clock = 0;
    float lastPitch = -1, wheelVowel = -1, modWheel = 0;
    bool pedal = false, padWasDown = false, monoNow = true;
    int padPlaying = padMarker, program = 0;

    juce::AudioBuffer<float> delayLine;
    int writePos = 0;
    double sampleRate = 44100;
    juce::SmoothedValue<float> gain, delaySamples;
};
