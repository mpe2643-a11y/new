#include "Editor.h"
#include <BinaryData.h>

using namespace juce;

void Stage::sing (const MouseEvent& e)
{
    const float x = jlimit (0.f, 1.f, e.position.x / (float) getWidth());
    const float y = jlimit (0.f, 1.f, e.position.y / (float) getHeight());
    proc.params.getParameter ("vowel")->setValueNotifyingHost (x);
    proc.padNote = 45.f + (1.f - y) * 24.f;
    proc.padDown = true;
}

void Stage::mouseUp (const MouseEvent&)
{
    proc.padDown = false;
    proc.params.getParameter ("vowel")->endChangeGesture();
}

void Stage::timerCallback()
{
    clock += 1.f / 30.f;
    const float level = proc.uiLevel.load();
    const float target = level > .002f ? jlimit (.3f, 1.f, std::sqrt (level) * 1.7f) : 0.f;
    const bool singing = target > 0;
    const float lift = singing ? jlimit (-1.f, 1.f, (proc.uiNote.load() - 57.f) / 24.f) : 0.f;
    pose.open += (target - pose.open) * .5f;
    pose.vowel += (proc.params.getRawParameterValue ("vowel")->load() - pose.vowel) * .4f;
    pose.hum = proc.params.getRawParameterValue ("hum")->load();
    pose.pitch += (lift * .2f + std::sin (clock * .9f) * .02f - pose.pitch) * .2f;
    pose.yaw = std::sin (clock * .53f) * .11f + (singing ? std::sin (clock * 5.f) * .025f : 0.f);
    pose.roll = std::sin (clock * .37f) * .04f;
    pose.brow += (lift * .8f + (singing ? .3f : 0.f) - pose.brow) * .25f;
    pose.lids = std::fmod (clock, 4.1f) < .13f ? 1.f : (singing ? .22f : .08f);
    pose.breathe = std::sin (clock * 1.8f) * .025f;
    repaint();
}

void Stage::paint (Graphics& g)
{
    devil.render (frame, pose);
    g.setImageResamplingQuality (Graphics::lowResamplingQuality);   // keep the old-game crunch
    g.drawImageWithin (frame, 0, 0, getWidth(), getHeight(), RectanglePlacement::centred | RectanglePlacement::yBottom);
}

SingerEditor::SingerEditor (SingerProcessor& p)
    : AudioProcessorEditor (p), proc (p), stage (p), keys (p.keyboard, MidiKeyboardComponent::horizontalKeyboard)
{
    look.setColour (Slider::rotarySliderFillColourId, Colour (0xffd0201c));
    look.setColour (Slider::thumbColourId, Colour (0xffffd9c8));
    setLookAndFeel (&look);

    static const char* ids[numKnobs] = { "vowel", "hum", "vibdepth", "vibrate", "glide", "head", "breath",
                                         "gain", "tune", "attack", "decay", "sustain", "release", "dtime", "dfb", "dmix" };
    for (int i = 0; i < numKnobs; ++i)
    {
        knobs[i].setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
        knobs[i].setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
        knobs[i].setPopupDisplayEnabled (true, false, this);
        labels[i].setText (proc.params.getParameter (ids[i])->getName (20), dontSendNotification);
        labels[i].setJustificationType (Justification::centred);
        labels[i].setFont (FontOptions (12.f));
        addAndMakeVisible (knobs[i]);
        addAndMakeVisible (labels[i]);
        sliderLinks[i] = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (proc.params, ids[i], knobs[i]);
    }

    for (int i = 0; i < proc.getNumPrograms(); ++i) presetBox.addItem (proc.getProgramName (i), i + 1);
    presetBox.setSelectedId (proc.getCurrentProgram() + 1, dontSendNotification);
    presetBox.onChange = [this] { proc.setCurrentProgram (presetBox.getSelectedId() - 1); };

    house = ImageCache::getFromMemory (BinaryData::house_jpg, BinaryData::house_jpgSize);
    monoLink = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (proc.params, "mono", mono);
    wheelLink = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (proc.params, "wheel", wheel);

    for (Component* c : std::initializer_list<Component*> { &stage, &keys, &presetBox, &mono, &wheel })
        addAndMakeVisible (c);
    keys.setLowestVisibleKey (36);
    setSize (900, 640);
}

void SingerEditor::paint (Graphics& g)
{
    g.drawImage (house, getLocalBounds().toFloat(), RectanglePlacement::fillDestination);
    g.setColour (Colour (0xb0100808));
    g.fillRect (0, 0, getWidth(), 46);
    g.fillRect (0, 418, getWidth(), getHeight() - 418);
    g.setFont (FontOptions (34.f, Font::bold));
    g.setColour (Colours::black);
    g.drawText ("THE DEVIL", 18, 3, 320, 44, Justification::centredLeft);
    g.setColour (Colour (0xffe0261f));
    g.drawText ("THE DEVIL", 16, 1, 320, 44, Justification::centredLeft);
    g.setColour (Colours::white.withAlpha (.8f));
    g.setFont (FontOptions (13.f));
    g.drawText ("Drag on him to sing: sideways = vowel, up = higher", 300, 0, 380, 46, Justification::centred);
}

void SingerEditor::resized()
{
    auto r = getLocalBounds();
    presetBox.setBounds (r.removeFromTop (46).reduced (10).removeFromRight (190));
    stage.setBounds (r.removeFromTop (372));
    auto toggles = r.removeFromTop (26).reduced (10, 2);
    mono.setBounds (toggles.removeFromLeft (140));
    wheel.setBounds (toggles.removeFromLeft (150));
    keys.setBounds (r.removeFromBottom (54));
    const int perRow = 8, w = r.getWidth() / perRow, h = r.getHeight() / 2;
    for (int i = 0; i < numKnobs; ++i)
    {
        Rectangle<int> cell ((i % perRow) * w, r.getY() + (i / perRow) * h, w, h);
        labels[i].setBounds (cell.removeFromBottom (15));
        knobs[i].setBounds (cell.reduced (1));
    }
}
