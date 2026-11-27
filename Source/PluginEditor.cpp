/*
  ==============================================================================

    This file contains the basic framework code for a JUCE plugin editor.

  ==============================================================================
*/

#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "BinaryData.h"

namespace
{
    const juce::Colour backgroundColour { 0xffc2f0f5 };
    const juce::Colour accentColour { 0xff5b9227 };
    const juce::Colour darkColour { 0xff171c1b };
    const juce::Colour panelColour { 0xffeaf9fa };
    const juce::Colour mutedColour { 0xff6b9998 };

    
class SwitchLookAndFeel : public juce::LookAndFeel_V4
{
public:
    void drawToggleButton(juce::Graphics& g,
                          juce::ToggleButton& button,
                          bool highlighted,
                          bool down) override
    {
        juce::ignoreUnused(highlighted, down);

        auto bounds = button.getLocalBounds()
                           .toFloat()
                           .reduced(2.0f);

        const auto text = button.getButtonText();
        const bool selected = button.getToggleState();
        const float alpha = button.isEnabled() ? 1.0f : 0.35f;

        const bool isSwitch =
            text == "party mode" || text == "zeno";

        g.setFont(juce::Font(juce::FontOptions(
            "Trebuchet MS", 15.0f, juce::Font::plain)));

        if (isSwitch)
        {
            // Translucent rounded panel.
            g.setColour(
                juce::Colours::white.withAlpha(0.5f * alpha));
            g.fillRoundedRectangle(bounds, 14.0f);

            g.setColour(
                mutedColour.withAlpha(0.45f * alpha));
            g.drawRoundedRectangle(bounds, 14.0f, 1.2f);

            // Centered switch track.
            const float trackW = juce::jmin(
                92.0f, bounds.getWidth() * 0.36f);

            const float trackH = 24.0f;
            const float knobD = 32.0f;

            const float trackX =
                bounds.getCentreX() - trackW * 0.5f;
            const float trackY =
                bounds.getCentreY() - trackH * 0.5f;

            const juce::Rectangle<float> track(
                trackX, trackY, trackW, trackH);

            g.setColour(
                mutedColour.withMultipliedAlpha(alpha));
            g.fillRoundedRectangle(track, trackH * 0.5f);

            const float knobX = selected
                ? track.getRight() - knobD + 2.0f
                : track.getX() - 2.0f;

            const juce::Rectangle<float> knob(
                knobX,
                track.getCentreY() - knobD * 0.5f,
                knobD,
                knobD);

            g.setColour(
                (selected ? accentColour : juce::Colours::white)
                    .withMultipliedAlpha(alpha));

            g.fillEllipse(knob);

            const float labelW =
                (bounds.getWidth() - trackW - 2.0f) * 0.5f;

            const auto leftLabel = juce::Rectangle<float>(
                bounds.getX() + 1.0f,
                bounds.getY(),
                labelW,
                bounds.getHeight());

            const auto rightLabel = juce::Rectangle<float>(
                track.getRight() + 1.0f,
                bounds.getY(),
                labelW,
                bounds.getHeight());

            g.setColour(darkColour.withMultipliedAlpha(alpha));

            g.drawText("OFF",
                       leftLabel.toNearestInt(),
                       juce::Justification::centred);

            g.drawText("ON",
                       rightLabel.toNearestInt(),
                       juce::Justification::centred);

            return;
        }

        // Rounded, translucent segmented controls.
        auto segmentBounds = bounds.reduced(1.5f);

        const auto fill = selected
            ? mutedColour.withAlpha(0.5f * alpha)
            : juce::Colours::white.withAlpha(0.5f * alpha);

        g.setColour(fill);
        g.fillRoundedRectangle(segmentBounds, 9.0f);

        g.setColour(
            mutedColour.withAlpha(0.65f * alpha));
        g.drawRoundedRectangle(segmentBounds, 9.0f, 1.2f);

        // Subtle hover/press feedback.
        if (highlighted || down)
        {
            g.setColour(
                accentColour.withAlpha(
                    down ? 0.12f * alpha : 0.06f * alpha));
            g.fillRoundedRectangle(segmentBounds, 9.0f);
        }

        g.setColour(darkColour.withMultipliedAlpha(alpha));

        g.drawText(
            text,
            bounds.toNearestInt().reduced(4, 2),
            juce::Justification::centred);
    }

    // Rounded styling for ordinary JUCE TextButtons too.
    void drawButtonBackground(juce::Graphics& g,
                              juce::Button& button,
                              const juce::Colour& backgroundColour,
                              bool highlighted,
                              bool down) override
    {
        auto bounds = button.getLocalBounds()
                          .toFloat()
                          .reduced(2.0f);

        const float alpha = button.isEnabled() ? 1.0f : 0.35f;

        juce::Colour fill =
            backgroundColour.withAlpha(0.5f * alpha);

        if (button.getToggleState())
            fill = accentColour.withAlpha(0.5f * alpha);

        if (down)
            fill = mutedColour.withAlpha(0.5f * alpha);
        else if (highlighted)
            fill = fill.overlaidWith(
                juce::Colours::white.withAlpha(0.12f * alpha));

        g.setColour(fill);
        g.fillRoundedRectangle(bounds, 9.0f);

        g.setColour(mutedColour.withAlpha(0.55f * alpha));
        g.drawRoundedRectangle(bounds, 9.0f, 1.2f);
    }

    void drawButtonText(
        juce::Graphics& g,
        juce::TextButton& button,
        bool,
        bool) override
    {
        g.setColour(
            darkColour.withAlpha(
                button.isEnabled() ? 1.0f : 0.35f));

        g.setFont(juce::Font(juce::FontOptions(
            "Trebuchet MS",
            15.0f,
            juce::Font::plain)));

        auto textBounds =
            button.getLocalBounds().reduced(10, 3);

        g.drawText(
            button.getButtonText(),
            textBounds,
            juce::Justification::centred);
    }
};

    class ThickSliderLookAndFeel : public juce::LookAndFeel_V4
    {
    public:
        void drawLinearSlider(
            juce::Graphics& g,
            int x,
            int y,
            int width,
            int height,
            float sliderPos,
            float minSliderPos,
            float maxSliderPos,
            const juce::Slider::SliderStyle style,
            juce::Slider& slider) override
        {
            juce::ignoreUnused(minSliderPos, maxSliderPos);

            if (style == juce::Slider::LinearHorizontal)
            {
                const float thumbWidth = 27.0f;
                const float thumbHeight = 27.0f;
                const float thumbRadius = thumbWidth * 0.5f;

                // Leave enough space at both ends for the full circle.
                const float trackStart =
                    static_cast<float>(x) + thumbRadius;

                const float trackEnd =
                    static_cast<float>(x + width) - thumbRadius;

                const float trackWidth =
                    juce::jmax(0.0f, trackEnd - trackStart);

                const float trackHeight = 10.0f;

                const float trackY =
                    static_cast<float>(y)
                    + (static_cast<float>(height) - trackHeight) * 0.5f;

                // Keep the thumb inside the drawable slider area.
                const float safeSliderPos =
                    juce::jlimit(trackStart, trackEnd, sliderPos);

                // Background track.
                juce::Rectangle<float> trackRect(
                    trackStart,
                    trackY,
                    trackWidth,
                    trackHeight);

                g.setColour(
                    slider.findColour(juce::Slider::backgroundColourId));

                g.fillRoundedRectangle(trackRect, trackHeight * 0.5f);

                // Filled track.
                const float filledWidth =
                    juce::jmax(0.0f, safeSliderPos - trackStart);

                juce::Rectangle<float> filledTrack(
                    trackStart,
                    trackY,
                    filledWidth,
                    trackHeight);

                g.setColour(
                    slider.findColour(juce::Slider::trackColourId));

                g.fillRoundedRectangle(filledTrack, trackHeight * 0.5f);

                // Slider thumb.
                juce::Rectangle<float> thumbRect(
                    safeSliderPos - thumbRadius,
                    static_cast<float>(y)
                        + (static_cast<float>(height) - thumbHeight) * 0.5f,
                    thumbWidth,
                    thumbHeight);

                // Small shadow.
                auto shadow = thumbRect.translated(0.0f, 1.5f);

                g.setColour(juce::Colours::black.withAlpha(0.16f));
                g.fillEllipse(shadow);

                // Main thumb.
                g.setColour(
                    slider.findColour(juce::Slider::thumbColourId));

                g.fillEllipse(thumbRect);

                // Dark outline.
                g.setColour(darkColour.withAlpha(0.65f));
                g.drawEllipse(thumbRect, 1.4f);
            }
            else
            {
                juce::LookAndFeel_V4::drawLinearSlider(
                    g,
                    x,
                    y,
                    width,
                    height,
                    sliderPos,
                    minSliderPos,
                    maxSliderPos,
                    style,
                    slider);
            }
        }
    };

    class HelpButtonLookAndFeel : public juce::LookAndFeel_V4
    {
    public:
        void drawButtonBackground(
            juce::Graphics& g,
            juce::Button& button,
            const juce::Colour&,
            bool highlighted,
            bool down) override
        {
            auto bounds = button.getLocalBounds()
                .toFloat().reduced(2.0f);

            const float diameter =
                juce::jmin(bounds.getWidth(), bounds.getHeight());

            const auto circle = juce::Rectangle<float>(
                bounds.getCentreX() - diameter * 0.5f,
                bounds.getCentreY() - diameter * 0.5f,
                diameter, diameter);

            g.setColour(
                panelColour.withAlpha(
                    down ? 0.65f : highlighted ? 0.4f : 0.08f));

            g.fillEllipse(circle);

            g.setColour(darkColour);
            g.drawEllipse(circle, 1.5f);
        }

        void drawButtonText(
            juce::Graphics& g,
            juce::TextButton& button,
            bool,
            bool) override
        {
            const auto textBounds = button.getLocalBounds();

            // Small white offset shadow beneath the serif question mark.
            g.setColour(juce::Colours::white.withAlpha(0.9f));
            g.setFont(juce::Font(
                juce::FontOptions("Georgia", 22.0f, juce::Font::plain)));
            g.drawText(
                button.getButtonText(),
                textBounds.translated(0, 1),
                juce::Justification::centred);

            g.setColour(darkColour);
            g.drawText(
                button.getButtonText(),
                textBounds,
                juce::Justification::centred);
        }
    };

    SwitchLookAndFeel switchLookAndFeel;
    ThickSliderLookAndFeel thickSliderLookAndFeel;
    HelpButtonLookAndFeel helpButtonLookAndFeel;

    constexpr int linkedRadioGroup = 100;
    constexpr int channelRadioGroup = 200;
    constexpr int panningRadioGroup = 300;
}

//==============================================================================
KaveenaRamkissoonAssignment2Editor::KaveenaRamkissoonAssignment2Editor(KaveenaRamkissoonAssignment2& processor) : AudioProcessorEditor(&processor), audioProcessor(processor){
    setSize(1200, 850);
    setResizable(false, false);

    currentConfig.bufferMode =
        KaveenaRamkissoonAssignment2::BufferMode::Linked;
    currentConfig.dry = 1.0f;
    currentConfig.lines.emplace_back();

    backgroundImage = loadBackgroundImage();
    backgroundImageComponent.setImage(backgroundImage);
    backgroundImageComponent.setImagePlacement(juce::RectanglePlacement::stretchToFit);
    backgroundImageComponent.setInterceptsMouseClicks(false, false);
    addAndMakeVisible(backgroundImageComponent);

    configureLabel(titleLabel, "MULTI-TAP DELAY",
                   40.0f, true, juce::Justification::centredLeft);
    
    titleLabel.setFont(juce::Font(juce::FontOptions(
        "Georgia",
        44.0f,
        juce::Font::bold)));

    configureLabel(globalSettingsLabel, "global settings",
                   28.0f, true, juce::Justification::centredLeft);

    configureLabel(delaySettingsLabel, "delay line settings",
                   28.0f, true, juce::Justification::centredLeft);

    configureLabel(activeLinesLabel, "active lines: 1",
                   20.0f, false, juce::Justification::centredLeft);

    configureLabel(dryLabel, "dry (%)",
                   20.0f, false, juce::Justification::centred);

    configureLabel(modeLabel, "buffer mode",
                   20.0f, false, juce::Justification::centred);

    configureLabel(partyLabel, "party mode",
                   20.0f, false, juce::Justification::centred);

    configureLabel(wetLabel, "wet (%)",
                   20.0f, false, juce::Justification::centred);

    configureLabel(feedbackLabel, "feedback (%)",
                   20.0f, false, juce::Justification::centred);

    configureLabel(timeLabel, "time interval (seconds)",
                   20.0f, false, juce::Justification::centred);

    configureLabel(zenoLabel, "zeno",
                   20.0f, false, juce::Justification::centred);

    configureLabel(channelLabel, "mono channel routing",
                   20.0f, false, juce::Justification::centred);

    configureLabel(panningLabel, "panning mode selector",
                   20.0f, false, juce::Justification::centred);

    configureLabel(fixedPanLabel, "panning (%)",
                   18.0f, false, juce::Justification::centred);

    configureLabel(pingPongLabel, "ping pong frequency (%)",
                   18.0f, false, juce::Justification::centred);

    for (auto* label : {
             &titleLabel,
             &globalSettingsLabel,
             &delaySettingsLabel,
             &activeLinesLabel,
             &dryLabel,
             &modeLabel,
             &partyLabel,
             &wetLabel,
             &feedbackLabel,
             &timeLabel,
             &zenoLabel,
             &channelLabel,
             &panningLabel,
             &fixedPanLabel,
             &pingPongLabel })
    {
        addAndMakeVisible(*label);
    }

    configureSlider(volumeSlider, 0.0, 100.0, 1.0, " %");
    configureSlider(wetSlider, 0.0, 100.0, 1.0, " %");
    configureSlider(feedbackSlider, 0.0, 100.0, 1.0, " %");
    configureSlider(timeSlider, 0.001, 3.0, 0.001, " s");
    configureSlider(fixedPanSlider, -100.0, 100.0, 1.0, " %");
    configureSlider(pingPongSlider, 0.0, 20.0, 0.01, " hz");

    for (auto* slider : {
             &volumeSlider,
             &wetSlider,
             &feedbackSlider,
             &timeSlider,
             &fixedPanSlider,
             &pingPongSlider })
    {
        slider->setLookAndFeel(&thickSliderLookAndFeel);
        slider->setSliderStyle(juce::Slider::LinearHorizontal);
        slider->setColour(
            juce::Slider::trackColourId, accentColour);
        slider->setColour(
            juce::Slider::thumbColourId, accentColour);
        slider->setColour(
            juce::Slider::backgroundColourId,
            juce::Colours::white.withAlpha(0.6f));
        slider->setColour(
            juce::Slider::textBoxTextColourId, juce::Colours::black);
        slider->setColour(
            juce::Slider::textBoxBackgroundColourId,
            juce::Colours::white.withAlpha(0.85f));
        slider->setColour(
            juce::Slider::textBoxHighlightColourId,
            juce::Colours::lightblue.withAlpha(0.8f));
        slider->setColour(
            juce::Slider::textBoxOutlineColourId,
            darkColour.withAlpha(0.35f));

        addAndMakeVisible(*slider);
    }

    volumeSlider.setValue(100.0, juce::dontSendNotification);
    wetSlider.setValue(50.0, juce::dontSendNotification);
    feedbackSlider.setValue(50.0, juce::dontSendNotification);
    timeSlider.setValue(0.5, juce::dontSendNotification);
    fixedPanSlider.setValue(-100.0, juce::dontSendNotification);
    pingPongSlider.setValue(0.5, juce::dontSendNotification);

    volumeSlider.addListener(this);

    linkedButton.setButtonText("linked");
    independentButton.setButtonText("independent");
    partyButton.setButtonText("party mode");
    zenoButton.setButtonText("zeno");

    leftChannelButton.setButtonText("left");
    rightChannelButton.setButtonText("right");

    originalPanButton.setButtonText("original");
    fixedPanButton.setButtonText("fixed");
    pingPongPanButton.setButtonText("ping pong");

    linkedButton.setRadioGroupId(linkedRadioGroup);
    independentButton.setRadioGroupId(linkedRadioGroup);

    leftChannelButton.setRadioGroupId(channelRadioGroup);
    rightChannelButton.setRadioGroupId(channelRadioGroup);

    originalPanButton.setRadioGroupId(panningRadioGroup);
    fixedPanButton.setRadioGroupId(panningRadioGroup);
    pingPongPanButton.setRadioGroupId(panningRadioGroup);

    linkedButton.setClickingTogglesState(true);
    independentButton.setClickingTogglesState(true);

    leftChannelButton.setClickingTogglesState(true);
    rightChannelButton.setClickingTogglesState(true);

    originalPanButton.setClickingTogglesState(true);
    fixedPanButton.setClickingTogglesState(true);
    pingPongPanButton.setClickingTogglesState(true);

    for (auto* button : {
             &linkedButton,
             &independentButton,
             &partyButton,
             &zenoButton,
             &leftChannelButton,
             &rightChannelButton,
             &originalPanButton,
             &fixedPanButton,
             &pingPongPanButton })
    {
        button->setLookAndFeel(&switchLookAndFeel);
        button->setColour(
            juce::ToggleButton::textColourId, darkColour);
        button->setColour(
            juce::ToggleButton::tickColourId, accentColour);
        button->setColour(
            juce::ToggleButton::tickDisabledColourId,
            mutedColour.withAlpha(0.5f));

        addAndMakeVisible(*button);
    }

    partyLabel.setVisible(true);
    
    linkedButton.setToggleState(true, juce::dontSendNotification);
    independentButton.setToggleState(false, juce::dontSendNotification);
    partyButton.setToggleState(
        audioProcessor.partyEnabled, juce::dontSendNotification);

    leftChannelButton.setToggleState(true, juce::dontSendNotification);
    rightChannelButton.setToggleState(false, juce::dontSendNotification);

    originalPanButton.setToggleState(true, juce::dontSendNotification);
    fixedPanButton.setToggleState(false, juce::dontSendNotification);
    pingPongPanButton.setToggleState(false, juce::dontSendNotification);

    helpButton.setButtonText("?");
    helpButton.setLookAndFeel(&helpButtonLookAndFeel);
    lineSelectorButton.setButtonText("line 1 (active)");
    lineDropdownAddButton.setButtonText("+ add a line");
    
    lineSelectorButton.setLookAndFeel(&switchLookAndFeel);
    lineDropdownAddButton.setLookAndFeel(&switchLookAndFeel);

    for (auto* button : { &helpButton, &lineSelectorButton, &lineDropdownAddButton })
    {
        button->setColour(
            juce::TextButton::buttonColourId,
            panelColour.withAlpha(0.9f));
        button->setColour(
            juce::TextButton::buttonOnColourId,
            accentColour.withAlpha(0.65f));
        button->setColour(
            juce::TextButton::textColourOffId, darkColour);
        button->setColour(
            juce::TextButton::textColourOnId, darkColour);
    }

    addAndMakeVisible(helpButton);
    addAndMakeVisible(lineSelectorButton);
    addAndMakeVisible(lineDropdownPanel);
    lineDropdownPanel.setOpaque(true);
    lineDropdownPanel.addAndMakeVisible(lineDropdownAddButton);
    lineDropdownPanel.setVisible(false);

    helpButton.setTooltip("show plugin controls and their meanings");

    lineSelectorButton.setTriggeredOnMouseDown(true);
    lineSelectorButton.setClickingTogglesState(false);

    lineDropdownAddButton.onClick = [this]
    {
        addDelayLine();
        closeLineDropdown();
    };

    lineSelectorButton.onClick = [this]
    {
        toggleLineDropdown();
    };

    rebuildLineSelector();
    refreshSelectedLineControls();

    volumeSlider.onValueChange = [this]
    {
        if (updatingControls)
            return;

        currentConfig.dry =
            static_cast<float>(volumeSlider.getValue() / 100.0);

        markConfigChanged();
    };

    wetSlider.onValueChange = [this]
    {
        if (updatingControls)
            return;

        updateSelectedLineFromControls();
    };

    feedbackSlider.onValueChange = [this]
    {
        if (updatingControls)
            return;

        if (selectedLineIndex >= 0
            && selectedLineIndex < static_cast<int>(currentConfig.lines.size())
            && !currentConfig.lines[static_cast<std::size_t>(
                selectedLineIndex)].zenoEnabled)
        {
            updateSelectedLineFromControls();
        }
    };

    timeSlider.onValueChange = [this]
    {
        if (updatingControls)
            return;

        updateSelectedLineFromControls();
    };

    fixedPanSlider.onValueChange = [this]
    {
        if (updatingControls)
            return;

        updateSelectedLineFromControls();
    };

    pingPongSlider.onValueChange = [this]
    {
        if (updatingControls)
            return;

        updateSelectedLineFromControls();
    };

    linkedButton.onClick = [this]
    {
        if (!linkedButton.getToggleState())
            return;

        currentConfig.bufferMode =
            KaveenaRamkissoonAssignment2::BufferMode::Linked;

        markConfigChanged();
    };

    independentButton.onClick = [this]
    {
        if (!independentButton.getToggleState())
            return;

        currentConfig.bufferMode =
            KaveenaRamkissoonAssignment2::BufferMode::Independent;

        markConfigChanged();
    };

    partyButton.onClick = [this]
    {
        audioProcessor.partyEnabled = partyButton.getToggleState();
    };

    zenoButton.onClick = [this]
    {
        if (selectedLineIndex < 0
            || selectedLineIndex >= static_cast<int>(currentConfig.lines.size()))
        {
            return;
        }

        auto& line = currentConfig.lines[
            static_cast<std::size_t>(selectedLineIndex)];

        line.zenoEnabled = zenoButton.getToggleState();

        if (line.zenoEnabled)
            line.feedback = 0.75f;

        refreshSelectedLineControls();
        markConfigChanged();
    };

    leftChannelButton.onClick = [this]
    {
        if (!leftChannelButton.getToggleState())
            return;

        updateSelectedLineFromControls();
    };

    rightChannelButton.onClick = [this]
    {
        if (!rightChannelButton.getToggleState())
            return;

        updateSelectedLineFromControls();
    };

    originalPanButton.onClick = [this]
    {
        if (originalPanButton.getToggleState())
            updateSelectedLineFromControls();
    };

    fixedPanButton.onClick = [this]
    {
        if (fixedPanButton.getToggleState())
            updateSelectedLineFromControls();
    };

    pingPongPanButton.onClick = [this]
    {
        if (pingPongPanButton.getToggleState())
            updateSelectedLineFromControls();
    };

    helpButton.onClick = []
    {
        juce::AlertWindow::showMessageBoxAsync(
            juce::MessageBoxIconType::InfoIcon,
            "MULTI-TAP DELAY",
            "Dry: The loudness of the incoming signal expressed as a percentage. Normally set at 100%, so the incoming sound can be heard at full volume.\n\n"
            "Wet: The loudness of the repeated sounds expressed as a percentage. At 0%, there are no repetitions. At 100%, the first repetition is as loud as the incoming sound. The loudness of further repetitions are controlled by Feedback.\n\n"
            "Feedback: The amount that each repetition gets fed back into the delay. Expressed as a percentage. When set to a value between 0% and 100%, the loudness of each repetition is multiplied by that value.\n\n"
            "Time interval: The amount of time between an incoming sound and its first repetition.\n\n"
            "Zeno: This is a binary setting that is initially deselected. If selected, then each feedback repetition comes back at half the time of the previous one. Feedback becomes fixed at 75%.\n\n" // experiment with this value here...
            "Linked Buffer Mode: Shares delay history between delay-lines\n\n"
            "Independent Buffer Mode: Gives each line its own delay history\n\n"
            "Original Mode: keeps the repeat on its assigned channel\n\n"
            "Fixed Mode: Splits the repeat across the left and right channels. -100% means the repeat is split fully to the left channel, and +100% means that the repeat is split fully to the right channel.\n\n"
            "Ping Pong Mode: The panning percentages are not set by the user but they move between the left and right channel at a chosen frequency.\n\n"
            "Party Mode: Creates fun glitches, stutters and freezes from the dry input to form interesting patterns to play around with!"
                                               );
    };

    backgroundImageComponent.toBack();
    startTimerHz(30);
}

KaveenaRamkissoonAssignment2Editor::
~KaveenaRamkissoonAssignment2Editor()
{
    stopTimer();
    volumeSlider.removeListener(this);
    volumeSlider.setLookAndFeel(nullptr);
    wetSlider.setLookAndFeel(nullptr);
    feedbackSlider.setLookAndFeel(nullptr);
    timeSlider.setLookAndFeel(nullptr);
    fixedPanSlider.setLookAndFeel(nullptr);
    pingPongSlider.setLookAndFeel(nullptr);

    lineSelectorButton.setLookAndFeel(nullptr);
    lineDropdownAddButton.setLookAndFeel(nullptr);
    
    for (auto* button : {
             &linkedButton,
             &independentButton,
             &partyButton,
             &zenoButton,
             &leftChannelButton,
             &rightChannelButton,
             &originalPanButton,
             &fixedPanButton,
             &pingPongPanButton })
    {
        button->setLookAndFeel(nullptr);
    }
    helpButton.setLookAndFeel(nullptr);
    
    for (auto& button : lineSelectButtons)
            button->setLookAndFeel(nullptr);

        for (auto& button : lineRemoveButtons)
            button->setLookAndFeel(nullptr);
    
}

//==============================================================================
void KaveenaRamkissoonAssignment2Editor::configureSlider(
    juce::Slider& slider,
    double minimum,
    double maximum,
    double interval,
    const juce::String& suffix)
{
    slider.setRange(minimum, maximum, interval);
    slider.setTextBoxStyle(
        juce::Slider::TextBoxBelow, false, 80, 22);
    slider.setTextValueSuffix(suffix);
    slider.setNumDecimalPlacesToDisplay(
        interval < 0.01 ? 3 : (interval < 1.0 ? 2 : 0));
}

void KaveenaRamkissoonAssignment2Editor::configureLabel(
    juce::Label& label,
    const juce::String& text,
    float fontSize,
    bool serif,
    juce::Justification justification)
{
    label.setText(text, juce::dontSendNotification);

    // All labels and headings use Georgia.
    juce::ignoreUnused(serif);

    label.setFont(juce::Font(juce::FontOptions(
        "Georgia",
        fontSize,
        juce::Font::plain)));

    label.setColour(
        juce::Label::textColourId, darkColour);

    auto* shadowEffect = new juce::DropShadowEffect();
    shadowEffect->setShadowProperties(juce::DropShadow(
        juce::Colours::white.withAlpha(0.9f),
        3,
        { 0, 1 }));
    label.setComponentEffect(shadowEffect);

    label.setJustificationType(justification);
    label.setMinimumHorizontalScale(0.85f);
}

//==============================================================================
juce::Image
KaveenaRamkissoonAssignment2Editor::loadBackgroundImage()
{
    return juce::ImageFileFormat::loadFrom(
        BinaryData::delaybackground_png,
        static_cast<size_t>(BinaryData::delaybackground_pngSize));
}
//==============================================================================
void KaveenaRamkissoonAssignment2Editor::paint(
    juce::Graphics& g)
{
    if (!backgroundImage.isValid())
        g.fillAll(backgroundColour);

}

void KaveenaRamkissoonAssignment2Editor::paintOverChildren(
    juce::Graphics& g)
{
    // Draw above the full-window background ImageComponent so the divider
    // remains visible regardless of child-component paint order.
    g.setColour(mutedColour.withAlpha(0.70f));
    g.fillRoundedRectangle(
        40.0f, 289.0f,
        static_cast<float>(getWidth() - 80),
        3.5f,
        1.75f);
}


//==============================================================================
void KaveenaRamkissoonAssignment2Editor::resized()
{
    const int w = getWidth();
    const int h = getHeight();

    backgroundImageComponent.setBounds(getLocalBounds());

    const int margin = 48;
    const int gap = 28;
    const int contentWidth = w - 2 * margin;
    const int colWidth = (contentWidth - 2 * gap) / 3;

    const int x1 = margin;
    const int x2 = x1 + colWidth + gap;
    const int x3 = x2 + colWidth + gap;

    // Header
    titleLabel.setBounds(margin, 24, contentWidth - 65, 52);
    helpButton.setBounds(w - margin - 44, 28, 44, 44);

    // Global settings
    globalSettingsLabel.setBounds(margin, 100, contentWidth, 38);

    const int topLabelY = 154;

    dryLabel.setBounds(x1, topLabelY, colWidth, 30);
    volumeSlider.setBounds(x1 + 10, 190, colWidth - 20, 65);

    modeLabel.setBounds(x2, topLabelY, colWidth, 30);

    const int segmentGap = 6;
    const int mainButtonHeight = 68;
    const int mainButtonY = 190;

    linkedButton.setBounds(
        x2,
        mainButtonY,
        colWidth / 2 - segmentGap / 2,
        mainButtonHeight);

    independentButton.setBounds(
        x2 + colWidth / 2 + segmentGap / 2,
        mainButtonY,
        colWidth - colWidth / 2 - segmentGap / 2,
        mainButtonHeight);

    partyLabel.setBounds(x3, topLabelY, colWidth, 30);

    partyButton.setBounds(
        x3 + 35,
        mainButtonY,
        colWidth - 70,
        mainButtonHeight);

    // Section divider is drawn in paint().
    // Delay line settings heading and selector share a row.
    delaySettingsLabel.setBounds(margin, 310, 540, 42);

    lineSelectorButton.setBounds(
        x3, 310, colWidth, 44);

    activeLinesLabel.setBounds(margin, 360, 260, 28);

    // Dropdown panel below the selector.
    const int rowHeight = 32;
    const int dropdownRows =
        static_cast<int>(lineSelectButtons.size()) + 1;
    const int dropdownHeight = dropdownRows * rowHeight + 8;

    lineDropdownPanel.setBounds(
        x3, lineSelectorButton.getBottom() + 4,
        colWidth, dropdownHeight);

    for (int i = 0;
         i < static_cast<int>(lineSelectButtons.size()); ++i)
    {
        juce::Rectangle<int> row(
            4, 4 + i * rowHeight,
            colWidth - 8, rowHeight - 2);

        lineRemoveButtons[static_cast<std::size_t>(i)]
            ->setBounds(row.removeFromRight(34).reduced(2));

        lineSelectButtons[static_cast<std::size_t>(i)]
            ->setBounds(row.reduced(1, 0));
    }

    lineDropdownAddButton.setBounds(
        4,
        4 + static_cast<int>(lineSelectButtons.size()) * rowHeight,
        colWidth - 8,
        rowHeight - 2);

    // Main delay parameters.
    // When the dropdown opens, reserve space below it.
    const int dropdownSpace = lineDropdownOpen ? 16 : 0;

    const int sliderLabelY = 425 + dropdownSpace;
    const int sliderY = 458 + dropdownSpace;
    const int sliderH = 70;

    wetLabel.setBounds(x1, sliderLabelY, colWidth, 30);
    wetSlider.setBounds(x1 + 10, sliderY, colWidth - 20, sliderH);

    feedbackLabel.setBounds(x2, sliderLabelY, colWidth, 30);
    feedbackSlider.setBounds(x2 + 10, sliderY, colWidth - 20, sliderH);

    timeLabel.setBounds(x3, sliderLabelY, colWidth, 30);
    timeSlider.setBounds(x3 + 10, sliderY, colWidth - 20, sliderH);

    // Lower controls.
    const int controlLabelY = 555 + dropdownSpace;
    const int controlY = 585 + dropdownSpace;
    const int controlH = 68;

    zenoLabel.setBounds(x1, controlLabelY, colWidth, 28);
    zenoButton.setBounds(
        x1 + 35, controlY, colWidth - 70, controlH);

    panningLabel.setBounds(x2, controlLabelY, colWidth, 28);

    const int segmentWidth = colWidth / 3;

    originalPanButton.setBounds(
        x2, controlY, segmentWidth, controlH);

    fixedPanButton.setBounds(
        x2 + segmentWidth, controlY, segmentWidth, controlH);

    pingPongPanButton.setBounds(
        x2 + 2 * segmentWidth, controlY,
        colWidth - 2 * segmentWidth, controlH);

    channelLabel.setBounds(x3, controlLabelY, colWidth, 28);

    const int channelWidth = colWidth - 15;
    const int channelHalfWidth = channelWidth / 2;

    leftChannelButton.setBounds(
        x3,
        controlY,
        channelHalfWidth,
        controlH);

    rightChannelButton.setBounds(
        x3 + channelHalfWidth,
        controlY,
        channelWidth - channelHalfWidth,
        controlH);

    // Conditional parameter sliders.
    const int conditionalLabelY = 700 + dropdownSpace;
    const int conditionalSliderY = 736 + dropdownSpace;

    fixedPanLabel.setBounds(
        x1, conditionalLabelY, colWidth, 44);

    fixedPanSlider.setBounds(
        x1 + 10, conditionalSliderY, colWidth - 20, 65);

    pingPongLabel.setBounds(
        x3, conditionalLabelY, colWidth, 44);

    pingPongSlider.setBounds(
        x3 + 10, conditionalSliderY, colWidth - 20, 65);

    updateConditionalVisibility();

    if (lineDropdownOpen)
        lineDropdownPanel.toFront(false);

    juce::ignoreUnused(h);
}

//==============================================================================
void KaveenaRamkissoonAssignment2Editor::sliderValueChanged(
    juce::Slider* slider)
{
    if (slider == &volumeSlider && !updatingControls)
    {
        currentConfig.dry =
            static_cast<float>(volumeSlider.getValue() / 100.0);

        markConfigChanged();
    }
}

//==============================================================================
void KaveenaRamkissoonAssignment2Editor::timerCallback()
{
    if (!configDirty)
        return;

    if (audioProcessor.requestConfig(currentConfig))
        configDirty = false;
}

void KaveenaRamkissoonAssignment2Editor::mouseDown(const juce::MouseEvent& event)
{
    if (!lineDropdownOpen)
        return;

    const auto position = event.getPosition();
    if (!lineSelectorButton.getBounds().contains(position)
        && !lineDropdownPanel.getBounds().contains(position))
    {
        closeLineDropdown();
    }
}

//==============================================================================
void KaveenaRamkissoonAssignment2Editor::markConfigChanged()
{
    configDirty = true;
    activeLinesLabel.setText(
        "active lines: "
            + juce::String(currentConfig.lines.size()),
        juce::dontSendNotification);
}

void KaveenaRamkissoonAssignment2Editor::rebuildLineSelector()
{
    if (currentConfig.lines.empty())
    {
        selectedLineIndex = -1;
        lineSelectorButton.setButtonText("delay lines");
    }
    else
    {
        selectedLineIndex = juce::jlimit(
            0,
            static_cast<int>(currentConfig.lines.size()) - 1,
            selectedLineIndex);

        lineSelectorButton.setButtonText(
            "line " + juce::String(selectedLineIndex + 1)
            + " (active)  ›");
    }

    activeLinesLabel.setText(
        "active lines: "
            + juce::String(currentConfig.lines.size()),
        juce::dontSendNotification);

    rebuildLineDropdownRows();
    resized();
}

void KaveenaRamkissoonAssignment2Editor::rebuildLineDropdownRows()
{
    lineSelectButtons.clear();
    lineRemoveButtons.clear();

    for (int i = 0; i < static_cast<int>(currentConfig.lines.size()); ++i)
    {
        auto lineButton = std::make_unique<juce::TextButton>(
            "line " + juce::String(i + 1) + (i == selectedLineIndex ? " (active)" : ""));

        lineButton->setColour(
            juce::TextButton::buttonColourId,
            juce::Colours::transparentBlack);
        lineButton->setColour(
            juce::TextButton::buttonOnColourId,
            accentColour.withAlpha(0.18f));
        lineButton->setColour(
            juce::TextButton::textColourOffId,
            darkColour);
        lineButton->onClick = [this, i]
        {
            selectedLineIndex = i;
            refreshSelectedLineControls();
            rebuildLineSelector();
            closeLineDropdown();
        };
        lineButton->setLookAndFeel(&switchLookAndFeel);

        auto removeButton = std::make_unique<juce::TextButton>("-");
        removeButton->setColour(
            juce::TextButton::buttonColourId,
            mutedColour.withAlpha(0.22f));
        removeButton->setColour(
            juce::TextButton::buttonOnColourId,
            mutedColour.withAlpha(0.38f));
        removeButton->setColour(
            juce::TextButton::textColourOffId,
            darkColour);
        removeButton->setTooltip("remove this line");
        removeButton->setLookAndFeel(&switchLookAndFeel);
        removeButton->setEnabled(currentConfig.lines.size() > 1);
        removeButton->onClick = [this, i]
        {
            if (currentConfig.lines.size() <= 1)
                return;

            currentConfig.lines.erase(currentConfig.lines.begin() + i);
            selectedLineIndex = juce::jlimit(
                0,
                static_cast<int>(currentConfig.lines.size()) - 1,
                selectedLineIndex);

            rebuildLineSelector();
            refreshSelectedLineControls();
            markConfigChanged();
        };

        lineDropdownPanel.addAndMakeVisible(*lineButton);
        lineDropdownPanel.addAndMakeVisible(*removeButton);

        lineSelectButtons.push_back(std::move(lineButton));
        lineRemoveButtons.push_back(std::move(removeButton));
    }
}

void KaveenaRamkissoonAssignment2Editor::toggleLineDropdown()
{
    lineDropdownOpen = !lineDropdownOpen;
    lineDropdownPanel.setVisible(lineDropdownOpen);
    lineSelectorButton.setToggleState(lineDropdownOpen, juce::dontSendNotification);
    resized();
    repaint();
}

void KaveenaRamkissoonAssignment2Editor::closeLineDropdown()
{
    if (!lineDropdownOpen)
        return;

    lineDropdownOpen = false;
    lineDropdownPanel.setVisible(false);
    lineSelectorButton.setToggleState(false, juce::dontSendNotification);
    repaint();
}

void KaveenaRamkissoonAssignment2Editor::refreshSelectedLineControls()
{
    updatingControls = true;

    const bool hasSelectedLine =
        selectedLineIndex >= 0
        && selectedLineIndex < static_cast<int>(currentConfig.lines.size());

    if (!hasSelectedLine)
    {
        wetSlider.setValue(0.0, juce::dontSendNotification);
        feedbackSlider.setValue(0.0, juce::dontSendNotification);
        timeSlider.setValue(0.5, juce::dontSendNotification);
        fixedPanSlider.setValue(0.0, juce::dontSendNotification);
        pingPongSlider.setValue(0.5, juce::dontSendNotification);

        zenoButton.setToggleState(false, juce::dontSendNotification);
        leftChannelButton.setToggleState(true, juce::dontSendNotification);
        originalPanButton.setToggleState(true, juce::dontSendNotification);
    }
    else
    {
        const auto& line = currentConfig.lines[
            static_cast<std::size_t>(selectedLineIndex)];

        wetSlider.setValue(
            line.wet * 100.0f, juce::dontSendNotification);

        feedbackSlider.setValue(
            (line.zenoEnabled ? 0.75f : line.feedback) * 100.0f,
            juce::dontSendNotification);

        timeSlider.setValue(
            line.timeSeconds, juce::dontSendNotification);

        const float panPercent =
            (0.5f - line.leftPan) * 200.0f;

        fixedPanSlider.setValue(
            panPercent, juce::dontSendNotification);

        pingPongSlider.setValue(
            line.pingPongFrequency, juce::dontSendNotification);

        zenoButton.setToggleState(
            line.zenoEnabled, juce::dontSendNotification);

        leftChannelButton.setToggleState(
            line.channel == KaveenaRamkissoonAssignment2::Channel::Left,
            juce::dontSendNotification);

        rightChannelButton.setToggleState(
            line.channel == KaveenaRamkissoonAssignment2::Channel::Right,
            juce::dontSendNotification);

        originalPanButton.setToggleState(
            line.panningMode
                == KaveenaRamkissoonAssignment2::PanningMode::OriginalChannel,
            juce::dontSendNotification);

        fixedPanButton.setToggleState(
            line.panningMode
                == KaveenaRamkissoonAssignment2::PanningMode::Fixed,
            juce::dontSendNotification);

        pingPongPanButton.setToggleState(
            line.panningMode
                == KaveenaRamkissoonAssignment2::PanningMode::PingPong,
            juce::dontSendNotification);
    }

    updatingControls = false;
    updateConditionalVisibility();
}

void KaveenaRamkissoonAssignment2Editor::updateSelectedLineFromControls()
{
    if (updatingControls
        || selectedLineIndex < 0
        || selectedLineIndex >= static_cast<int>(currentConfig.lines.size()))
    {
        return;
    }

    auto& line = currentConfig.lines[
        static_cast<std::size_t>(selectedLineIndex)];

    line.wet = static_cast<float>(wetSlider.getValue() / 100.0);
    line.feedback = static_cast<float>(feedbackSlider.getValue() / 100.0);
    line.timeSeconds = static_cast<float>(timeSlider.getValue());
    line.leftPan = static_cast<float>(
        0.5 - fixedPanSlider.getValue() / 200.0);
    line.pingPongFrequency = static_cast<float>(pingPongSlider.getValue());

    if (leftChannelButton.getToggleState())
        line.channel = KaveenaRamkissoonAssignment2::Channel::Left;
    else if (rightChannelButton.getToggleState())
        line.channel = KaveenaRamkissoonAssignment2::Channel::Right;

    if (originalPanButton.getToggleState())
    {
        line.panningMode =
            KaveenaRamkissoonAssignment2::PanningMode::OriginalChannel;
    }
    else if (fixedPanButton.getToggleState())
    {
        line.panningMode =
            KaveenaRamkissoonAssignment2::PanningMode::Fixed;
    }
    else if (pingPongPanButton.getToggleState())
    {
        line.panningMode =
            KaveenaRamkissoonAssignment2::PanningMode::PingPong;
    }

    markConfigChanged();
    updateConditionalVisibility();
}

void KaveenaRamkissoonAssignment2Editor::updateConditionalVisibility()
{
    const bool hasSelectedLine =
        selectedLineIndex >= 0
        && selectedLineIndex < static_cast<int>(currentConfig.lines.size());

    // Keep both parameter sliders in the layout.  The active panning mode
    // remains fully opaque while the inactive mode is visibly de-emphasised.
    const bool fixedPanSelected =
        hasSelectedLine && fixedPanButton.getToggleState();
    const bool pingPongSelected =
        hasSelectedLine && pingPongPanButton.getToggleState();
    const bool feedbackSelected =
        hasSelectedLine && !zenoButton.getToggleState();

    fixedPanLabel.setVisible(true);
    fixedPanSlider.setVisible(true);
    fixedPanSlider.setEnabled(fixedPanSelected);
    fixedPanLabel.setAlpha(fixedPanSelected ? 1.0f : 0.5f);
    fixedPanSlider.setAlpha(fixedPanSelected ? 1.0f : 0.5f);

    pingPongLabel.setVisible(true);
    pingPongSlider.setVisible(true);
    pingPongSlider.setEnabled(pingPongSelected);
    pingPongLabel.setAlpha(pingPongSelected ? 1.0f : 0.5f);
    pingPongSlider.setAlpha(pingPongSelected ? 1.0f : 0.5f);

    // Zeno owns feedback, so prevent the feedback slider from moving while
    // Zeno is active. Its value is still updated programmatically above.
    feedbackLabel.setAlpha(feedbackSelected ? 1.0f : 0.5f);
    feedbackSlider.setEnabled(feedbackSelected);
    feedbackSlider.setAlpha(feedbackSelected ? 1.0f : 0.5f);
}

void KaveenaRamkissoonAssignment2Editor::addDelayLine()
{
    currentConfig.lines.emplace_back();
    selectedLineIndex = static_cast<int>(currentConfig.lines.size()) - 1;
    rebuildLineSelector();
    refreshSelectedLineControls();
    markConfigChanged();
}

void KaveenaRamkissoonAssignment2Editor::removeDelayLine()
{
    if (currentConfig.lines.size() <= 1
        || selectedLineIndex < 0
        || selectedLineIndex >= static_cast<int>(currentConfig.lines.size()))
    {
        return;
    }

    currentConfig.lines.erase(currentConfig.lines.begin() + selectedLineIndex);
    selectedLineIndex = juce::jlimit(
        0,
        static_cast<int>(currentConfig.lines.size()) - 1,
        selectedLineIndex);
    rebuildLineSelector();
    refreshSelectedLineControls();
    markConfigChanged();
}
