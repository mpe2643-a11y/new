#pragma once
#include "Processor.h"
#include "Devil.h"

// Drag on the stage: left/right = vowel, up/down = pitch.
class Stage : public juce::Component, private juce::Timer
{
public:
    explicit Stage (SingerProcessor& p) : proc (p) { startTimerHz (30); }
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent& e) override { proc.params.getParameter ("vowel")->beginChangeGesture(); sing (e); }
    void mouseDrag (const juce::MouseEvent& e) override { sing (e); }
    void mouseUp (const juce::MouseEvent&) override;
private:
    void timerCallback() override;
    void sing (const juce::MouseEvent&);
    SingerProcessor& proc;
    DevilRenderer devil;
    DevilPose pose;
    juce::Image frame { juce::Image::ARGB, 440, 400, true };
    float clock = 0;
};

class SingerEditor : public juce::AudioProcessorEditor
{
public:
    explicit SingerEditor (SingerProcessor&);
    ~SingerEditor() override { setLookAndFeel (nullptr); }
    void paint (juce::Graphics&) override;
    void resized() override;
private:
    SingerProcessor& proc;
    juce::LookAndFeel_V4 look;
    Stage stage;
    juce::MidiKeyboardComponent keys;
    static constexpr int numKnobs = 16;
    juce::Slider knobs[numKnobs];
    juce::Label labels[numKnobs];
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> sliderLinks[numKnobs];
    juce::ToggleButton mono { "Mono + glide" }, wheel { "Wheel = vowel" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> monoLink, wheelLink;
    juce::ComboBox presetBox;
    juce::Image house;
};
