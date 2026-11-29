#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
juce::String signedStr (float v, int decimals, const juce::String& suffix)
{
    const juce::String s (v, decimals);
    return (v > 0.0005f ? juce::String ("+") : juce::String()) + s + suffix;
}

float parseNumber (const juce::String& t)
{
    return t.retainCharacters ("+-.0123456789").getFloatValue();
}
} // namespace

juce::AudioProcessorValueTreeState::ParameterLayout VelvetTapeAudioProcessor::createLayout()
{
    using APF = juce::AudioParameterFloat;
    using APC = juce::AudioParameterChoice;
    using APB = juce::AudioParameterBool;
    using Attr = juce::AudioParameterFloatAttributes;

    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    layout.add (std::make_unique<APF> (juce::ParameterID { "drive", 1 }, "Input / Drive",
                                       juce::NormalisableRange<float> (0.0f, 10.0f, 0.01f), 3.5f,
                                       Attr().withStringFromValueFunction ([] (float v, int) { return juce::String (v, 1); })
                                             .withValueFromStringFunction (parseNumber)));

    layout.add (std::make_unique<APF> (juce::ParameterID { "bias", 1 }, "Bias",
                                       juce::NormalisableRange<float> (-50.0f, 50.0f, 0.1f), 0.0f,
                                       Attr().withStringFromValueFunction ([] (float v, int) { return signedStr (v, 0, "%"); })
                                             .withValueFromStringFunction (parseNumber)));

    layout.add (std::make_unique<APF> (juce::ParameterID { "wow", 1 }, "Wow & Flutter",
                                       juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 12.0f,
                                       Attr().withStringFromValueFunction ([] (float v, int) { return juce::String (juce::roundToInt (v)) + "%"; })
                                             .withValueFromStringFunction (parseNumber)));

    layout.add (std::make_unique<APF> (juce::ParameterID { "low", 1 }, "Low Trim",
                                       juce::NormalisableRange<float> (-6.0f, 6.0f, 0.1f), 0.0f,
                                       Attr().withStringFromValueFunction ([] (float v, int) { return signedStr (v, 1, " dB"); })
                                             .withValueFromStringFunction (parseNumber)));

    layout.add (std::make_unique<APF> (juce::ParameterID { "high", 1 }, "High Trim",
                                       juce::NormalisableRange<float> (-6.0f, 6.0f, 0.1f), 0.0f,
                                       Attr().withStringFromValueFunction ([] (float v, int) { return signedStr (v, 1, " dB"); })
                                             .withValueFromStringFunction (parseNumber)));

    layout.add (std::make_unique<APF> (juce::ParameterID { "mix", 1 }, "Mix",
                                       juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 100.0f,
                                       Attr().withStringFromValueFunction ([] (float v, int) { return juce::String (juce::roundToInt (v)) + "%"; })
                                             .withValueFromStringFunction (parseNumber)));

    layout.add (std::make_unique<APC> (juce::ParameterID { "speed", 1 }, "Tape Speed",
                                       juce::StringArray { "15 IPS", "30 IPS" }, 0));
    layout.add (std::make_unique<APC> (juce::ParameterID { "headroom", 1 }, "Headroom",
                                       juce::StringArray { "+4 dB", "+6 dB", "+9 dB" }, 1));

    layout.add (std::make_unique<APB> (juce::ParameterID { "hq", 1 }, "HQ Mode", false));
    layout.add (std::make_unique<APB> (juce::ParameterID { "autocal", 1 }, "Auto-Cal", true));
    layout.add (std::make_unique<APB> (juce::ParameterID { "bypass", 1 }, "Bypass", false));

    return layout;
}

VelvetTapeAudioProcessor::VelvetTapeAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMETERS", createLayout())
{
    pDrive = apvts.getRawParameterValue ("drive");
    pBias  = apvts.getRawParameterValue ("bias");
    pWow   = apvts.getRawParameterValue ("wow");
    pLow   = apvts.getRawParameterValue ("low");
    pHigh  = apvts.getRawParameterValue ("high");
    pMix   = apvts.getRawParameterValue ("mix");
    pSpeed = apvts.getRawParameterValue ("speed");
    pHead  = apvts.getRawParameterValue ("headroom");
    pHq    = apvts.getRawParameterValue ("hq");
    pAuto  = apvts.getRawParameterValue ("autocal");
    pByp   = apvts.getRawParameterValue ("bypass");
}

vt::VelvetTapeDSP::Params VelvetTapeAudioProcessor::readParams() const
{
    vt::VelvetTapeDSP::Params p;
    p.drive    = pDrive->load();
    p.biasPct  = pBias->load();
    p.wowPct   = pWow->load();
    p.lowDb    = pLow->load();
    p.highDb   = pHigh->load();
    p.mixPct   = pMix->load();
    p.speed    = (int) std::lround (pSpeed->load());
    p.headroom = (int) std::lround (pHead->load());
    p.hq       = pHq->load() > 0.5f;
    p.autocal  = pAuto->load() > 0.5f;
    p.bypass   = pByp->load() > 0.5f;
    return p;
}

void VelvetTapeAudioProcessor::prepareToPlay (double sampleRate, int)
{
    dsp.prepare (sampleRate);
    dsp.setParams (readParams(), true);
    reportedLatency = dsp.getLatency();
    setLatencySamples (reportedLatency.load());
}

bool VelvetTapeAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    return layouts.getMainInputChannelSet()  == juce::AudioChannelSet::stereo()
        && layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void VelvetTapeAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();

    for (int c = getTotalNumInputChannels(); c < getTotalNumOutputChannels(); ++c)
        buffer.clear (c, 0, n);

    if (buffer.getNumChannels() < 2 || n <= 0)
        return;

    dsp.setParams (readParams(), false);
    dsp.process (buffer.getWritePointer (0), buffer.getWritePointer (1), n);

    // Los carretes solo giran con el transporte en marcha (si el host no informa, se usa la señal)
    bool playing = false, known = false;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            playing = pos->getIsPlaying();
            known = true;
        }
    hostPlaying = known ? playing : (dsp.peakIn.load() > 0.0005f);

    if (dsp.getLatency() != reportedLatency.load())
        triggerAsyncUpdate();
}

void VelvetTapeAudioProcessor::handleAsyncUpdate()
{
    reportedLatency = dsp.getLatency();
    setLatencySamples (reportedLatency.load());
}

juce::AudioProcessorEditor* VelvetTapeAudioProcessor::createEditor()
{
    return new VelvetTapeAudioProcessorEditor (*this);
}

void VelvetTapeAudioProcessor::applyPreset (int index)
{
    const auto& all = vt::getPresets();
    if (index < 0 || index >= (int) all.size())
        return;

    const auto& p = all[(size_t) index];
    auto setP = [this] (const char* id, float v)
    {
        if (auto* prm = apvts.getParameter (id))
        {
            prm->beginChangeGesture();
            prm->setValueNotifyingHost (prm->convertTo0to1 (v));
            prm->endChangeGesture();
        }
    };

    setP ("drive", p.drive);
    setP ("bias", p.bias);
    setP ("wow", p.wow);
    setP ("low", p.low);
    setP ("high", p.high);
    setP ("mix", p.mix);
    setP ("speed", (float) p.speed);
    setP ("headroom", (float) p.headroom);
    setP ("hq", p.hq ? 1.0f : 0.0f);
    setP ("autocal", p.autocal ? 1.0f : 0.0f);
    currentPreset = index;
}

void VelvetTapeAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("preset", currentPreset.load(), nullptr);
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void VelvetTapeAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
    {
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto vtree = juce::ValueTree::fromXml (*xml);
            currentPreset = juce::jlimit (0, (int) vt::getPresets().size() - 1, (int) vtree.getProperty ("preset", 0));
            apvts.replaceState (vtree);
        }
    }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new VelvetTapeAudioProcessor();
}
