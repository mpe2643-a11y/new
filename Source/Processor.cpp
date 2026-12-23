#include "Processor.h"
#include "Editor.h"

using APVTS = juce::AudioProcessorValueTreeState;

static APVTS::ParameterLayout layout()
{
    APVTS::ParameterLayout l;
    auto f = [&l] (const char* id, const char* name, float lo, float hi, float def, float skew = 1.f)
    { l.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { id, 1 }, name,
             juce::NormalisableRange<float> (lo, hi, 0.f, skew), def)); };
    auto b = [&l] (const char* id, const char* name, bool def)
    { l.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { id, 1 }, name, def)); };

    f ("vowel", "Vowel", 0, 1, .5f);          f ("hum", "Hum (MMM)", 0, 1, 0);
    f ("vibdepth", "Vibrato", 0, 1.5f, .25f); f ("vibrate", "Vib Rate", 2, 9, 5.5f);
    f ("glide", "Glide", 0, 1, .1f, .5f);     f ("head", "Head Size", -1, 1, .2f);
    f ("breath", "Breath", 0, 1, .1f);        f ("attack", "Attack", .005f, 2, .05f, .4f);
    f ("decay", "Decay", .01f, 2, .2f, .4f);  f ("sustain", "Sustain", 0, 1, .85f);
    f ("release", "Release", .01f, 4, .25f, .4f);
    f ("dtime", "Echo Time", .05f, 1.2f, .38f); f ("dfb", "Echo Repeat", 0, .85f, .35f);
    f ("dmix", "Echo Mix", 0, 1, .2f);        f ("gain", "Volume", 0, 1, .6f);
    f ("tune", "Pitch", -24, 24, 0);
    b ("mono", "Mono", true);                 b ("wheel", "Pitch wheel = vowel", true);
    return l;
}

struct Preset { const char* name; float vowel, hum, vib, glide, head, breath, attack, release, mix; bool mono; };
static const Preset presets[] = {
    { "The Devil",     .5f,  0,  .25f, .1f,  .2f, .1f,  .05f, .25f, .2f,  true },
    { "Basement", .25f, 0,  .35f, .25f, .8f, .2f,  .09f, .4f,  .25f, true },
    { "Front Porch Hum",  .25f, 1,  .2f,  .15f, .3f, .08f, .3f,  .8f,  .3f,  false },
    { "Neighborhood Choir",     .5f,  0,  .3f,  0,    .1f, .25f, .35f, 1.2f, .35f, false },
    { "Little Imp",    1.f,  0,  .4f,  .05f, -.8f, .1f, .02f, .15f, .15f, true } };

SingerProcessor::SingerProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      params (*this, nullptr, "STATE", layout()) {}

int SingerProcessor::getNumPrograms() { return (int) std::size (presets); }
const juce::String SingerProcessor::getProgramName (int i) { return presets[juce::jlimit (0, getNumPrograms() - 1, i)].name; }

void SingerProcessor::setValue (const char* id, float v)
{
    auto* p = params.getParameter (id);
    p->setValueNotifyingHost (p->convertTo0to1 (v));
}

void SingerProcessor::setCurrentProgram (int i)
{
    program = juce::jlimit (0, getNumPrograms() - 1, i);
    const auto& p = presets[program];
    setValue ("vowel", p.vowel); setValue ("hum", p.hum); setValue ("vibdepth", p.vib);
    setValue ("glide", p.glide); setValue ("head", p.head); setValue ("breath", p.breath);
    setValue ("attack", p.attack); setValue ("release", p.release); setValue ("dmix", p.mix);
    setValue ("mono", p.mono ? 1.f : 0.f);
}

void SingerProcessor::prepareToPlay (double rate, int)
{
    sampleRate = rate;
    for (auto& v : voices) v.prepare (rate);
    delayLine.setSize (2, (int) (rate * 1.5) + 4);
    delayLine.clear();
    writePos = 0;
    monoStack.clear();
    padWasDown = pedal = false;
    wheelVowel = -1; modWheel = 0; settings.bend = 0; lastPitch = -1;
    gain.reset (rate, .02);         gain.setCurrentAndTargetValue (value ("gain"));
    delaySamples.reset (rate, .2);  delaySamples.setCurrentAndTargetValue (value ("dtime") * (float) rate);
}

void SingerProcessor::noteOn (int note, float vel)
{
    if (monoNow)
    {
        auto& v = voices[0];
        const bool legato = v.active() && v.held;
        monoStack.add ({ note, vel });
        v.start (note, vel, v.active() ? v.pitch : lastPitch, legato, settings);
    }
    else
    {
        Voice* pick = nullptr;
        for (auto& v : voices) if (v.active() && v.note == note) { pick = &v; break; }
        if (pick == nullptr) for (auto& v : voices) if (! v.active()) { pick = &v; break; }
        if (pick == nullptr) for (auto& v : voices) if (! v.held && (pick == nullptr || v.age < pick->age)) pick = &v;
        if (pick == nullptr) for (auto& v : voices) if (pick == nullptr || v.age < pick->age) pick = &v;
        pick->start (note, vel, -1.f, false, settings);
        pick->age = ++clock;
    }
    lastPitch = (float) note;
}

void SingerProcessor::noteOff (int note)
{
    if (monoNow)
    {
        for (int i = monoStack.size(); --i >= 0;) if (monoStack[i].first == note) monoStack.remove (i);
        auto& v = voices[0];
        if (v.note != note || ! v.held) return;
        if (! monoStack.isEmpty()) { const auto n = monoStack.getLast(); v.start (n.first, n.second, v.pitch, true, settings); }
        else if (pedal) v.pedalHeld = true;
        else v.stop();
    }
    else
        for (auto& v : voices)
            if (v.note == note && v.held) { if (pedal) v.pedalHeld = true; else v.stop(); }
}

void SingerProcessor::handle (const juce::MidiMessage& m)
{
    if (m.isNoteOn())        noteOn (m.getNoteNumber(), m.getFloatVelocity());
    else if (m.isNoteOff())  noteOff (m.getNoteNumber());
    else if (m.isPitchWheel())
    {
        const float x = (float) (m.getPitchWheelValue() - 8192) / 8192.f;
        if (value ("wheel") > .5f) { wheelVowel = juce::jlimit (0.f, 1.f, .5f + .5f * x); settings.bend = 0; }
        else settings.bend = 2.f * x;
    }
    else if (m.isControllerOfType (1))  modWheel = (float) m.getControllerValue() / 127.f;
    else if (m.isControllerOfType (74)) wheelVowel = (float) m.getControllerValue() / 127.f;
    else if (m.isControllerOfType (64))
    {
        pedal = m.getControllerValue() >= 64;
        if (! pedal) for (auto& v : voices) if (v.pedalHeld) v.stop();
    }
    else if (m.isAllNotesOff() || m.isAllSoundOff())
    {
        monoStack.clear(); pedal = false;
        for (auto& v : voices) { if (m.isAllSoundOff()) v.kill(); else v.stop(); }
    }
}

void SingerProcessor::renderRange (juce::AudioBuffer<float>& buf, int from, int to)
{
    for (int n = from; n < to; ++n)
    {
        float s = 0;
        for (auto& v : voices) if (v.active()) s += v.render (settings);
        buf.setSample (0, n, s);
    }
}

void SingerProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int len = buffer.getNumSamples();
    buffer.clear();
    keyboard.processNextMidiBuffer (midi, 0, len, true);

    const bool mono = value ("mono") > .5f;
    if (mono != monoNow) { monoNow = mono; monoStack.clear(); for (auto& v : voices) v.stop(); }

    settings.vowel = value ("vowel");       settings.hum = value ("hum");
    settings.tune = std::round (value ("tune"));
    settings.vibRate = value ("vibrate");   settings.glide = value ("glide");
    settings.head = value ("head");         settings.breath = value ("breath");
    const juce::ADSR::Parameters adsr { value ("attack"), value ("decay"), value ("sustain"), value ("release") };
    for (auto& v : voices) v.env.setParameters (adsr);

    const bool down = padDown.load();
    const int padTarget = juce::roundToInt (padNote.load());
    if (down && (! padWasDown || padTarget != padPlaying))
    {
        const int old = padPlaying;
        noteOn (padTarget, .9f);
        if (padWasDown) noteOff (old);
        padPlaying = padTarget;
    }
    else if (! down && padWasDown) noteOff (padPlaying);
    padWasDown = down;

    int pos = 0;
    auto update = [this]
    {
        settings.vibDepth = value ("vibdepth") + modWheel;
        settings.vowel = wheelVowel >= 0 ? wheelVowel : value ("vowel");
    };
    for (const auto meta : midi)
    {
        const int t = juce::jlimit (0, len, meta.samplePosition);
        update(); renderRange (buffer, pos, t); pos = t;
        handle (meta.getMessage());
    }
    update(); renderRange (buffer, pos, len);

    // wheel/CC moves the on-screen vowel knob too
    if (wheelVowel >= 0) { setValue ("vowel", wheelVowel); wheelVowel = -1; }

    uiLevel = buffer.getMagnitude (0, 0, len);
    for (auto& v : voices) if (v.active()) { uiNote = v.pitch; break; }

    const float fb = value ("dfb"), mix = value ("dmix");
    gain.setTargetValue (value ("gain"));
    delaySamples.setTargetValue (value ("dtime") * (float) sampleRate);
    const int size = delayLine.getNumSamples();
    auto* left = buffer.getWritePointer (0);
    auto* right = buffer.getWritePointer (1);
    auto* dl = delayLine.getWritePointer (0);
    auto* dr = delayLine.getWritePointer (1);
    for (int n = 0; n < len; ++n)
    {
        const float dry = left[n] * gain.getNextValue();
        float rp = (float) writePos - delaySamples.getNextValue();
        if (rp < 0) rp += (float) size;
        const int i = (int) rp % size, j = (i + 1) % size;
        const float t = rp - std::floor (rp);
        const float wl = dl[i] + t * (dl[j] - dl[i]), wr = dr[i] + t * (dr[j] - dr[i]);
        dl[writePos] = dry + wr * fb;   // ping-pong
        dr[writePos] = wl * fb;
        writePos = (writePos + 1) % size;
        left[n]  = std::tanh (dry + wl * mix);
        right[n] = std::tanh (dry + wr * mix);
    }
}

void SingerProcessor::getStateInformation (juce::MemoryBlock& data)
{
    auto state = params.copyState();
    state.setProperty ("program", program, nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, data);
}

void SingerProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (params.state.getType()))
        {
            params.replaceState (juce::ValueTree::fromXml (*xml));
            program = params.state.getProperty ("program", 0);
        }
}

juce::AudioProcessorEditor* SingerProcessor::createEditor() { return new SingerEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new SingerProcessor(); }
