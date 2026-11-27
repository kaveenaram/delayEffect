
/*
  ==============================================================================

    This file contains the basic framework code for a JUCE plugin editor.

  ==============================================================================
*/

#pragma once

#include <JuceHeader.h>
#include "PluginProcessor.h"

#include <memory>
#include <vector>


class OpaqueDropdownPanel : public juce::Component
{
public:
    void paint(juce::Graphics& g) override
    {
        // Fully solid background so controls underneath cannot show through.
        g.setColour(juce::Colour(0xffeaf9fa));
        g.fillRoundedRectangle(getLocalBounds().toFloat(), 12.0f);

        // Border
        g.setColour(juce::Colour(0xff6b9998).withAlpha(0.8f));
        g.drawRoundedRectangle(
            getLocalBounds().toFloat().reduced(0.6f),
            12.0f,
            1.2f);
    }
};

//==============================================================================
class KaveenaRamkissoonAssignment2Editor
    : public juce::AudioProcessorEditor,
      private juce::Slider::Listener,
      private juce::Timer
{
public:
    explicit KaveenaRamkissoonAssignment2Editor(
        KaveenaRamkissoonAssignment2& processor);

    ~KaveenaRamkissoonAssignment2Editor() override;

    //==============================================================================
    void paint(juce::Graphics& g) override;
    void paintOverChildren(juce::Graphics& g) override;
    void resized() override;

private:
    //==============================================================================
    // Event handlers

    void sliderValueChanged(juce::Slider* slider) override;
    void timerCallback() override;
    void mouseDown(const juce::MouseEvent& event) override;

    //==============================================================================
    // Background and UI configuration

    juce::Image loadBackgroundImage();

    void configureSlider(
        juce::Slider& slider,
        double minimum,
        double maximum,
        double interval,
        const juce::String& suffix);

    void configureLabel(
        juce::Label& label,
        const juce::String& text,
        float fontSize,
        bool serif,
        juce::Justification justification);

    //==============================================================================
    // Delay-line management

    void markConfigChanged();
    void rebuildLineSelector();
    void rebuildLineDropdownRows();
    void toggleLineDropdown();
    void closeLineDropdown();

    
    void addDelayLine();
    void removeDelayLine();

    //==============================================================================
    // Selected-line controls

    void refreshSelectedLineControls();
    void updateSelectedLineFromControls();
    void updateConditionalVisibility();

    //==============================================================================
    // Processor reference and background

    KaveenaRamkissoonAssignment2& audioProcessor;

    juce::Image backgroundImage;
    juce::ImageComponent backgroundImageComponent;

    //==============================================================================
    // Section headings and parameter labels

    juce::Label titleLabel;
    juce::Label globalSettingsLabel;
    juce::Label delaySettingsLabel;
    juce::Label activeLinesLabel;

    juce::Label dryLabel;
    juce::Label modeLabel;
    juce::Label partyLabel;

    juce::Label wetLabel;
    juce::Label feedbackLabel;
    juce::Label timeLabel;

    juce::Label zenoLabel;
    juce::Label channelLabel;
    juce::Label panningLabel;

    // These labels remain visible when their controls are inactive.
    juce::Label fixedPanLabel;
    juce::Label pingPongLabel;

    //==============================================================================
    // Continuous parameter controls

    juce::Slider volumeSlider;
    juce::Slider wetSlider;
    juce::Slider feedbackSlider;
    juce::Slider timeSlider;

    juce::Slider fixedPanSlider;
    juce::Slider pingPongSlider;

    //==============================================================================
    // Buffer mode and feature toggles

    juce::ToggleButton linkedButton;
    juce::ToggleButton independentButton;

    juce::ToggleButton partyButton;
    juce::ToggleButton zenoButton;

    //==============================================================================
    // Channel routing

    juce::ToggleButton leftChannelButton;
    juce::ToggleButton rightChannelButton;

    //==============================================================================
    // Panning mode segmented controls

    juce::ToggleButton originalPanButton;
    juce::ToggleButton fixedPanButton;
    juce::ToggleButton pingPongPanButton;

    //==============================================================================
    // Help and delay-line selection

    juce::TextButton helpButton;
    juce::TextButton lineSelectorButton;
    OpaqueDropdownPanel lineDropdownPanel;
    

    juce::TextButton lineDropdownAddButton;

    std::vector<std::unique_ptr<juce::TextButton>>
        lineSelectButtons;

    std::vector<std::unique_ptr<juce::TextButton>>
        lineRemoveButtons;

    //==============================================================================
    // Current editor configuration

    KaveenaRamkissoonAssignment2::EngineConfig currentConfig;

    int selectedLineIndex = 0;

    bool updatingControls = false;
    bool configDirty = false;
    bool lineDropdownOpen = false;

    //==============================================================================
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(
        KaveenaRamkissoonAssignment2Editor)
};




