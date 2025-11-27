/*
  ==============================================================================

    This file contains the basic framework code for a JUCE plugin editor.

  ==============================================================================
*/

#pragma once

#include <JuceHeader.h>
#include "PluginProcessor.h"

//==============================================================================
// Custom components
class VUMeter : public juce::Component
{
public:
    VUMeter() : level(0.0f), peakLevel(0.0f), peakHoldCounter(0) {}
    
    void setLevel(float newLevel)
    {
        // Convert to dB with a floor of -60dB
        float dbValue = juce::Decibels::gainToDecibels(std::fmax(newLevel, 0.000001f), -60.0f);
        
        // Normalize to 0-1 range (assuming typical audio range of -60dB to +3dB)
        float normalizedLevel = juce::jmap(dbValue, -60.0f, 3.0f, 0.0f, 1.0f);
        
        // Ensure level is between 0 and 1
        level = juce::jlimit(0.0f, 1.0f, normalizedLevel);
        
        // Update peak level
        if (level > peakLevel)
        {
            peakLevel = level;
            peakHoldCounter = 30; // Hold peak for 30 frames (about 1 second at 30Hz refresh)
        }
        else if (peakHoldCounter > 0)
        {
            peakHoldCounter--;
        }
        else
        {
            // Gradually reduce peak level
            peakLevel *= 0.95f;
        }
        
        repaint();
    }
    
    void paint(juce::Graphics& g) override
    {
        // Get the component bounds
        auto bounds = getLocalBounds().toFloat();
        if (bounds.isEmpty())
            return;
        
        // Draw meter frame with a stronger border
        g.setColour(juce::Colours::black);
        g.fillRoundedRectangle(bounds, 3.0f);
        
        // Create the background area
        auto meterBounds = bounds.reduced(2.0f);
        g.setColour(juce::Colour(0xFF202020)); // Darker background
        g.fillRoundedRectangle(meterBounds, 2.0f);
        
        // Calculate meter height based on level (from bottom to top)
        float meterHeight = meterBounds.getHeight() * level;
        
        // Create meter area from bottom
        juce::Rectangle<float> meterArea = meterBounds;
        float bottomY = meterBounds.getBottom();
        meterArea.setBottom(bottomY);
        meterArea.setTop(bottomY - meterHeight);
        
        if (meterArea.getHeight() > 0)
        {
            // Create gradient for VU meter (green to yellow to red)
            juce::ColourGradient gradient;
            gradient.point1 = {meterArea.getCentreX(), meterArea.getBottom()};
            gradient.point2 = {meterArea.getCentreX(), meterBounds.getY()};
            
            gradient.addColour(0.0, juce::Colour(0xFF00AA00)); // Darker green
            gradient.addColour(0.65, juce::Colour(0xFFFFAA00)); // Orange-yellow
            gradient.addColour(0.8, juce::Colour(0xFFFF5500)); // Orange
            gradient.addColour(1.0, juce::Colour(0xFFFF0000)); // Red
            
            g.setGradientFill(gradient);
            g.fillRoundedRectangle(meterArea, 2.0f);
        }
        
        // Draw peak level marker
        if (peakLevel > 0.01f)
        {
            float peakY = meterBounds.getBottom() - peakLevel * meterBounds.getHeight();
            g.setColour(juce::Colours::white);
            g.fillRect(meterBounds.getX(), peakY - 1.0f, meterBounds.getWidth(), 2.0f);
        }
        
        // Draw level markers (tick marks)
        g.setColour(juce::Colours::white.withAlpha(0.4f));
        
        // Define percentage levels for markers
        float markers[] = {0.0f, 0.25f, 0.5f, 0.75f, 1.0f};
        
        for (float marker : markers)
        {
            float y = meterBounds.getBottom() - marker * meterBounds.getHeight();
            float lineWidth = meterBounds.getWidth() * 0.5f;
            float lineX = meterBounds.getCentreX() - lineWidth * 0.5f;
            
            g.fillRect(lineX, y, lineWidth, 1.0f);
        }
    }
    
private:
    float level;
    float peakLevel;
    int peakHoldCounter;
};

//==============================================================================
// Horizontal VU Meter for delay time visualizer
class HorizontalVUMeter : public juce::Component
{
public:
    HorizontalVUMeter() : level(0.0f) {}
    
    void setLevel(float newLevel)
    {
        // Ensure level is between 0 and 1
        level = juce::jlimit(0.0f, 1.0f, newLevel);
        repaint();
    }
    
    void paint(juce::Graphics& g) override
    {
        // Get the component bounds
        auto bounds = getLocalBounds().toFloat();
        if (bounds.isEmpty())
            return;
        
        // Draw meter frame
        g.setColour(juce::Colours::darkgrey.darker(0.2f));
        g.fillRoundedRectangle(bounds, 2.0f);
        
        // Create meter area
        auto meterBounds = bounds.reduced(1.0f);
        
        // Calculate meter width based on level (from left to right)
        float meterWidth = meterBounds.getWidth() * level;
        
        // Create meter area from left
        juce::Rectangle<float> meterArea = meterBounds;
        meterArea.setWidth(meterWidth);
        
        if (meterArea.getWidth() > 0)
        {
            // Create gradient for horizontal meter
            juce::ColourGradient gradient;
            gradient.point1 = {meterArea.getX(), meterArea.getCentreY()};
            gradient.point2 = {meterArea.getRight(), meterArea.getCentreY()};
            
            gradient.addColour(0.0, juce::Colours::green);
            gradient.addColour(0.7, juce::Colours::yellow);
            gradient.addColour(1.0, juce::Colours::red);
            
            g.setGradientFill(gradient);
            g.fillRoundedRectangle(meterArea, 1.0f);
        }
        
        // Draw level markers
        g.setColour(juce::Colours::white.withAlpha(0.3f));
        for (float i = 0.1f; i < 1.0f; i += 0.1f)
        {
            float x = bounds.getX() + i * bounds.getWidth();
            g.drawLine(x, bounds.getY(), x, bounds.getBottom(), 1.0f);
        }
    }
    
private:
    float level;
};

//==============================================================================
// Custom look and feel for Lexicon PSP 42-style knobs
class PCM42LookAndFeel : public juce::LookAndFeel_V4
{
public:
    PCM42LookAndFeel()
    {
        // Set default colors for Lexicon PSP style
        setColour(juce::Slider::thumbColourId, juce::Colours::white);
        setColour(juce::Slider::rotarySliderFillColourId, juce::Colours::orange.withAlpha(0.6f));
        setColour(juce::Slider::rotarySliderOutlineColourId, juce::Colour(0xFF404040));
        setColour(juce::Slider::textBoxTextColourId, juce::Colours::white);
        setColour(juce::Slider::textBoxOutlineColourId, juce::Colour(0xFF404040));
        
        // ComboBox colors
        setColour(juce::ComboBox::backgroundColourId, juce::Colour(0xFF303030));
        setColour(juce::ComboBox::textColourId, juce::Colours::white);
        setColour(juce::ComboBox::outlineColourId, juce::Colours::grey);
        setColour(juce::ComboBox::arrowColourId, juce::Colours::white);
        setColour(juce::PopupMenu::backgroundColourId, juce::Colour(0xFF303030));
        setColour(juce::PopupMenu::textColourId, juce::Colours::white);
        setColour(juce::PopupMenu::highlightedBackgroundColourId, juce::Colour(0xFF505050));
        
        // ToggleButton colors
        setColour(juce::ToggleButton::textColourId, juce::Colours::white);
        setColour(juce::ToggleButton::tickColourId, juce::Colours::orange);
        setColour(juce::ToggleButton::tickDisabledColourId, juce::Colours::grey);
    }
    
    void drawRotarySlider(juce::Graphics& g, int x, int y, int width, int height,
                          float sliderPosProportional, float rotaryStartAngle,
                          float rotaryEndAngle, juce::Slider& slider) override
    {
        // Define the knob area
        auto bounds = juce::Rectangle<int>(x, y, width, height).toFloat().reduced(2);
        auto radius = juce::jmin(bounds.getWidth(), bounds.getHeight()) / 2.0f;
        auto centerX = bounds.getCentreX();
        auto centerY = bounds.getCentreY();
        auto toAngle = rotaryStartAngle + sliderPosProportional * (rotaryEndAngle - rotaryStartAngle);
        
        // Fill for knob body - dark gray to match Lexicon PSP 42 knobs
        auto knobColor = juce::Colour(0xFF505050);
        g.setColour(knobColor);
        g.fillEllipse(centerX - radius, centerY - radius, radius * 2, radius * 2);
        
        // Add subtle gradient for 3D effect
        g.setGradientFill(juce::ColourGradient(juce::Colours::white.withAlpha(0.3f),
                                             centerX, centerY - radius,
                                             juce::Colours::black.withAlpha(0.3f),
                                             centerX, centerY + radius, false));
        g.fillEllipse(centerX - radius, centerY - radius, radius * 2, radius * 2);
        
        // Draw outer ring
        auto outlineWidth = 1.5f;
        g.setColour(juce::Colours::black);
        g.drawEllipse(centerX - radius, centerY - radius, radius * 2, radius * 2, outlineWidth);
        
        // Draw indicator line - white like in the reference image
        g.setColour(juce::Colours::white);
        auto lineThickness = 2.5f;
        float indicatorLength = radius * 0.8f;
        float indicatorOffset = radius * 0.2f;
        
        juce::Path p;
        p.addLineSegment(juce::Line<float>(
            centerX + indicatorOffset * std::cos(toAngle - juce::MathConstants<float>::halfPi),
            centerY + indicatorOffset * std::sin(toAngle - juce::MathConstants<float>::halfPi),
            centerX + indicatorLength * std::cos(toAngle - juce::MathConstants<float>::halfPi),
            centerY + indicatorLength * std::sin(toAngle - juce::MathConstants<float>::halfPi)),
            lineThickness);
        g.fillPath(p);
    }
    
    void drawToggleButton(juce::Graphics& g, juce::ToggleButton& button, 
                         bool shouldDrawButtonAsHighlighted, bool shouldDrawButtonAsDown) override
    {
        auto bounds = button.getLocalBounds().toFloat().reduced(2);
        auto cornerSize = 2.0f; // Less rounded corners for a more vintage look
        
        // Calculate background color based on toggle state
        juce::Colour baseColor;
        
        if (button.getToggleState())
            baseColor = juce::Colour(0xFFE73E2B); // Red for on state, similar to reference image
        else
            baseColor = juce::Colour(0xFF303030); // Dark gray for off state
        
        if (shouldDrawButtonAsDown)
            baseColor = baseColor.darker(0.2f);
        else if (shouldDrawButtonAsHighlighted)
            baseColor = baseColor.brighter(0.1f);
        
        g.setColour(baseColor);
        g.fillRoundedRectangle(bounds, cornerSize);
        
        // Draw outline
        g.setColour(juce::Colours::black);
        g.drawRoundedRectangle(bounds, cornerSize, 1.0f);
        
        // Draw text
        g.setColour(juce::Colours::white);
        g.setFont(juce::Font(14.0f, juce::Font::bold));
        g.drawText(button.getButtonText(), bounds, juce::Justification::centred);
    }
    
    // Customize ComboBoxes to match the Lexicon PSP design
    void drawComboBox(juce::Graphics& g, int width, int height, bool isButtonDown,
                     int buttonX, int buttonY, int buttonW, int buttonH, juce::ComboBox& box) override
    {
        juce::Rectangle<int> boxBounds (0, 0, width, height);
        
        g.setColour(juce::Colour(0xFF303030)); // Dark background
        g.fillRect(boxBounds);
        
        g.setColour(juce::Colours::black);
        g.drawRect(boxBounds, 1);
        
        // Draw triangle arrow
        juce::Rectangle<int> arrowZone (width - 20, 0, 20, height);
        juce::Path path;
        path.startNewSubPath(arrowZone.getX() + 4.0f, arrowZone.getCentreY() - 2.0f);
        path.lineTo(arrowZone.getCentreX(), arrowZone.getCentreY() + 3.0f);
        path.lineTo(arrowZone.getRight() - 4.0f, arrowZone.getCentreY() - 2.0f);
        
        g.setColour(juce::Colours::white);
        g.fillPath(path);
    }
};

/**
*/
class PCM42AudioProcessorEditor  : public juce::AudioProcessorEditor,
                                  private juce::Timer,
                                  private juce::ComponentListener
{
public:
    PCM42AudioProcessorEditor (PCM42AudioProcessor&);
    ~PCM42AudioProcessorEditor() override;

    //==============================================================================
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    // Timer callback for animation and VU meters
    void timerCallback() override;
    
    // ComponentListener callback for resize events
    void componentMovedOrResized (Component& component, bool wasMoved, bool wasResized) override;
    
    // Helper method to get the processor
    PCM42AudioProcessor* getProcessor() const;
    
    // Custom lookAndFeel for our knobs
    std::unique_ptr<PCM42LookAndFeel> lookAndFeel;
    
    // This reference is provided as a quick way for your editor to
    // access the processor object that created it.
    PCM42AudioProcessor& audioProcessor;
    
    // Main sliders
    juce::Slider delayTimeSlider;
    juce::Slider feedbackSlider;
    juce::Slider mixSlider;
    juce::Slider inputGainSlider;
    juce::Slider lfoRateSlider;
    juce::Slider lfoDepthSlider;
    juce::Slider highPassSlider;
    juce::Slider lowPassSlider;
    
    // LFO Shape slider (replaced ComboBox)
    juce::Slider lfoShapeSlider;
    juce::Label lfoShapeLabel;
    
    // ComboBoxes
    juce::ComboBox inputSatTypeBox;
    juce::ComboBox feedbackSatTypeBox;
    
    // Buttons
    juce::ToggleButton syncToHostButton;
    juce::TextButton bypassButton;
    juce::ToggleButton x1x2Button; // X1/X2 toggle button for input section
    juce::ToggleButton bbdEmulationButton; // BBD emulation toggle
    
    // Labels
    juce::Label titleLabel;
    juce::Label delayTimeLabel;
    juce::Label delayTimeDisplay;
    juce::Label feedbackLabel;
    juce::Label mixLabel;
    juce::Label inputGainLabel;
    juce::Label lfoRateLabel;
    juce::Label lfoDepthLabel;
    juce::Label highPassLabel;
    juce::Label lowPassLabel;
    juce::Label inputSatTypeLabel;
    juce::Label feedbackSatTypeLabel;
    juce::Label leftMeterLabel;
    juce::Label rightMeterLabel;
    juce::Label bbdEmulationLabel; // Label for BBD emulation
    juce::Label inputGainDisplay;
    juce::Label mixDisplay;
    
    // Parameter attachments
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>> sliderAttachments;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> inputSaturationAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> feedbackSaturationAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> syncToHostAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> bypassAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> bbdEmulationAttachment; // Attachment for BBD emulation
    
    // VU Meters
    VUMeter leftMeter;
    VUMeter rightMeter;
    HorizontalVUMeter delayTimeMeter;
    
    // Background image
    juce::Image backgroundImage;
    
    // Resizing components
    std::unique_ptr<juce::ResizableCornerComponent> resizeCorner;
    std::unique_ptr<juce::ComponentBoundsConstrainer> resizeConstrainer;
    
    // Coordinates display
    juce::Label coordinatesLabel;
    
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PCM42AudioProcessorEditor)
};
