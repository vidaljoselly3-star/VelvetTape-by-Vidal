#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include <array>
#include <memory>
#include <vector>

#include "PluginProcessor.h"

//==============================================================================
class VelvetLNF : public juce::LookAndFeel_V4
{
public:
    VelvetLNF();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider&) override;
};

class SegButton : public juce::Button
{
public:
    SegButton (const juce::String& text, int pos) : juce::Button (text), position (pos) {}
    void paintButton (juce::Graphics&, bool, bool) override;

private:
    int position; // 0 = izquierda, 1 = centro, 2 = derecha
};

class PillButton : public juce::Button
{
public:
    explicit PillButton (const juce::String& text) : juce::Button (text) { setClickingTogglesState (true); }
    void paintButton (juce::Graphics&, bool, bool) override;
};

//==============================================================================
class VelvetTapeAudioProcessorEditor : public juce::AudioProcessorEditor,
                                       private juce::Timer
{
public:
    explicit VelvetTapeAudioProcessorEditor (VelvetTapeAudioProcessor&);
    ~VelvetTapeAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ButtonAttachment = juce::AudioProcessorValueTreeState::ButtonAttachment;

    struct Knob
    {
        juce::Slider slider;
        juce::Label value;
        std::unique_ptr<SliderAttachment> att;
    };

    struct SegGroup
    {
        std::vector<std::unique_ptr<SegButton>> btns;
        std::unique_ptr<juce::ParameterAttachment> att;
    };

    void timerCallback() override;
    void makeSeg (SegGroup& group, const char* paramId, const juce::StringArray& labels, int x, int y, int w);

    void buildBackground();
    void buildPlates();
    void buildReels();
    void buildVU (juce::Image& img, const juce::String& label);
    void buildVUOverlay();

    void drawReel (juce::Graphics&, float cx, float cy, float angleRad, const juce::Image&);
    void drawVU (juce::Graphics&, int idx, int vx, int vy);
    void drawReadout (juce::Graphics&);

    VelvetTapeAudioProcessor& proc;
    VelvetLNF lnf;

    // capas pre-renderizadas (2x para pantallas nítidas)
    juce::Image bgImg, plateImg, reelImg[2], reelOver, vuFace[2], vuOver;

    std::array<Knob, 6> knobs;
    SegGroup speedSeg, headSeg;
    juce::ComboBox presetBox;
    std::array<std::unique_ptr<PillButton>, 3> pills;
    std::array<std::unique_ptr<ButtonAttachment>, 3> pillAtt;

    // estado de animación
    double lastMs = 0.0;
    float rotL = 0.0f, rotR = 0.0f, speedCur = 0.0f, runCur = 0.0f, tAnim = 0.0f;
    float vuPos[2] = { 0.0f, 0.0f }, vuVel[2] = { 0.0f, 0.0f }, vuAngle[2] = { -48.0f, -48.0f };
    float lampAlpha[2] = { 0.0f, 0.0f };
    juce::String rd[4];

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VelvetTapeAudioProcessorEditor)
};
