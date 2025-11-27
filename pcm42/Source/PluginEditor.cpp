/*
  ==============================================================================

    This file contains the basic framework code for a JUCE plugin editor.

  ==============================================================================
*/

#include "PluginProcessor.h"
#include "PluginEditor.h"

//==============================================================================
PCM42AudioProcessorEditor::PCM42AudioProcessorEditor (PCM42AudioProcessor& p)
    : AudioProcessorEditor (&p), audioProcessor (p)
{
    // Set up look and feel
    lookAndFeel = std::make_unique<PCM42LookAndFeel>();
    setLookAndFeel(lookAndFeel.get());
    
    // Set up window size
    setSize (1040, 325); // Increased by 30%
    
    // Initialize horizontal delay time meter
    addAndMakeVisible(delayTimeMeter);
    
    // Initialize VU meters
    addAndMakeVisible(leftMeter);
    addAndMakeVisible(rightMeter);
    
    // Setup resizable corner
    resizeConstrainer = std::make_unique<juce::ComponentBoundsConstrainer>();
    resizeConstrainer->setMinimumSize(520, 162); // 50% of current size
    resizeConstrainer->setMaximumSize(1560, 487); // 150% of current size
    
    resizeCorner = std::make_unique<juce::ResizableCornerComponent>(this, resizeConstrainer.get());
    addAndMakeVisible(resizeCorner.get());
    
    // Add component listener to track resize events
    this->addComponentListener(this);
    
    // Set up title
    titleLabel.setFont(juce::Font(juce::Font::getDefaultSansSerifFontName(), 29.0f, juce::Font::bold));
    titleLabel.setText("PCM42 DELAY", juce::dontSendNotification);
    titleLabel.setJustificationType(juce::Justification::centred);
    addAndMakeVisible(titleLabel);
    
    // Set up X1/X2 toggle button
    x1x2Button.setButtonText("X1");
    x1x2Button.setToggleState(false, juce::dontSendNotification);
    x1x2Button.setColour(juce::ToggleButton::tickColourId, juce::Colour(0xFFE67E22)); // Orange when toggled
    x1x2Button.setColour(juce::ToggleButton::textColourId, juce::Colours::white);
    x1x2Button.onClick = [this]() {
        // Update button text
        x1x2Button.setButtonText(x1x2Button.getToggleState() ? "X2" : "X1");
        
        // Update processor state
        audioProcessor.setDoubleDelayTimeMode(x1x2Button.getToggleState());
    };
    addAndMakeVisible(x1x2Button);
    
    // Delay Time
    delayTimeSlider.setSliderStyle(juce::Slider::RotaryVerticalDrag);
    delayTimeSlider.setRange(0.0, 1000.0, 1.0);
    delayTimeSlider.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
    delayTimeSlider.setValue(100.0);
    addAndMakeVisible(delayTimeSlider);
    
    delayTimeLabel.setFont(juce::Font(juce::Font::getDefaultSansSerifFontName(), 14.0f, juce::Font::plain));
    delayTimeLabel.setText("DELAY TIME", juce::dontSendNotification);
    delayTimeLabel.setJustificationType(juce::Justification::centred);
    addAndMakeVisible(delayTimeLabel);
    
    // Delay time display
    delayTimeDisplay.setFont(juce::Font(juce::Font::getDefaultSansSerifFontName(), 14.0f, juce::Font::plain));
    delayTimeDisplay.setText("100 ms", juce::dontSendNotification);
    delayTimeDisplay.setJustificationType(juce::Justification::centred);
    delayTimeDisplay.setColour(juce::Label::textColourId, juce::Colours::orange);
    addAndMakeVisible(delayTimeDisplay);
    
    // Feedback
    feedbackSlider.setSliderStyle(juce::Slider::RotaryVerticalDrag);
    feedbackSlider.setRange(0.0, 100.0, 1.0);
    feedbackSlider.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
    feedbackSlider.setValue(50.0);
    addAndMakeVisible(feedbackSlider);
    
    feedbackLabel.setFont(juce::Font(juce::Font::getDefaultSansSerifFontName(), 14.0f, juce::Font::plain));
    feedbackLabel.setText("FEEDBACK", juce::dontSendNotification);
    feedbackLabel.setJustificationType(juce::Justification::centred);
    addAndMakeVisible(feedbackLabel);
    
    // Mix
    mixSlider.setSliderStyle(juce::Slider::RotaryVerticalDrag);
    // BUGFIX: The mixSlider is set to 0-100 but the internal parameter is 0-1
    // Create a normalized range that correctly maps the slider values
    mixSlider.setRange(0.0, 100.0, 1.0);
    mixSlider.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
    mixSlider.setValue(50.0);
    addAndMakeVisible(mixSlider);
    
    mixLabel.setFont(juce::Font(juce::Font::getDefaultSansSerifFontName(), 14.0f, juce::Font::plain));
    mixLabel.setText("MIX", juce::dontSendNotification);
    mixLabel.setJustificationType(juce::Justification::centred);
    addAndMakeVisible(mixLabel);
    
    // Input Gain
    inputGainSlider.setSliderStyle(juce::Slider::RotaryVerticalDrag);
    inputGainSlider.setRange(0.0, 100.0, 1.0);
    inputGainSlider.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
    inputGainSlider.setValue(50.0);
    addAndMakeVisible(inputGainSlider);
    
    inputGainLabel.setFont(juce::Font(juce::Font::getDefaultSansSerifFontName(), 14.0f, juce::Font::plain));
    inputGainLabel.setText("INPUT GAIN", juce::dontSendNotification);
    inputGainLabel.setJustificationType(juce::Justification::centred);
    addAndMakeVisible(inputGainLabel);
    
    // LFO Rate
    lfoRateSlider.setSliderStyle(juce::Slider::RotaryVerticalDrag);
    lfoRateSlider.setRange(0.0, 100.0, 1.0);
    lfoRateSlider.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
    lfoRateSlider.setValue(50.0);
    addAndMakeVisible(lfoRateSlider);
    
    lfoRateLabel.setFont(juce::Font(juce::Font::getDefaultSansSerifFontName(), 14.0f, juce::Font::plain));
    lfoRateLabel.setText("LFO RATE", juce::dontSendNotification);
    lfoRateLabel.setJustificationType(juce::Justification::centred);
    addAndMakeVisible(lfoRateLabel);
    
    // LFO Depth
    lfoDepthSlider.setSliderStyle(juce::Slider::RotaryVerticalDrag);
    lfoDepthSlider.setRange(0.0, 100.0, 1.0);
    lfoDepthSlider.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
    lfoDepthSlider.setValue(50.0);
    addAndMakeVisible(lfoDepthSlider);
    
    lfoDepthLabel.setFont(juce::Font(juce::Font::getDefaultSansSerifFontName(), 14.0f, juce::Font::plain));
    lfoDepthLabel.setText("LFO DEPTH", juce::dontSendNotification);
    lfoDepthLabel.setJustificationType(juce::Justification::centred);
    addAndMakeVisible(lfoDepthLabel);
    
    // High Pass Filter
    highPassSlider.setSliderStyle(juce::Slider::RotaryVerticalDrag);
    highPassSlider.setRange(20.0, 1000.0, 1.0);
    highPassSlider.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
    highPassSlider.setValue(80.0);
    addAndMakeVisible(highPassSlider);
    
    highPassLabel.setFont(juce::Font(juce::Font::getDefaultSansSerifFontName(), 14.0f, juce::Font::plain));
    highPassLabel.setText("HIGH PASS", juce::dontSendNotification);
    highPassLabel.setJustificationType(juce::Justification::centred);
    addAndMakeVisible(highPassLabel);
    
    // Low Pass Filter
    lowPassSlider.setSliderStyle(juce::Slider::RotaryVerticalDrag);
    lowPassSlider.setRange(1000.0, 20000.0, 100.0);
    lowPassSlider.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
    lowPassSlider.setValue(12000.0);
    addAndMakeVisible(lowPassSlider);
    
    lowPassLabel.setFont(juce::Font(juce::Font::getDefaultSansSerifFontName(), 14.0f, juce::Font::plain));
    lowPassLabel.setText("LOW PASS", juce::dontSendNotification);
    lowPassLabel.setJustificationType(juce::Justification::centred);
    addAndMakeVisible(lowPassLabel);
    
    // Saturation Type ComboBoxes
    inputSatTypeLabel.setFont(juce::Font(juce::Font::getDefaultSansSerifFontName(), 14.0f, juce::Font::plain));
    inputSatTypeLabel.setText("SAT TYPE", juce::dontSendNotification);
    inputSatTypeLabel.setJustificationType(juce::Justification::centred);
    addAndMakeVisible(inputSatTypeLabel);
    
    inputSatTypeBox.addItem("None", 1);
    inputSatTypeBox.addItem("Tape", 2);
    inputSatTypeBox.addItem("Tube", 3);
    inputSatTypeBox.setSelectedId(1);
    inputSatTypeBox.setJustificationType(juce::Justification::centred);
    addAndMakeVisible(inputSatTypeBox);
    
    feedbackSatTypeLabel.setFont(juce::Font(juce::Font::getDefaultSansSerifFontName(), 14.0f, juce::Font::plain));
    feedbackSatTypeLabel.setText("SAT TYPE", juce::dontSendNotification);
    feedbackSatTypeLabel.setJustificationType(juce::Justification::centred);
    addAndMakeVisible(feedbackSatTypeLabel);
    
    feedbackSatTypeBox.addItem("None", 1);
    feedbackSatTypeBox.addItem("Tape", 2);
    feedbackSatTypeBox.addItem("Tube", 3);
    feedbackSatTypeBox.setSelectedId(1);
    feedbackSatTypeBox.setJustificationType(juce::Justification::centred);
    addAndMakeVisible(feedbackSatTypeBox);
    
    // LFO Shape Knob (replacing ComboBox)
    lfoShapeSlider.setSliderStyle(juce::Slider::RotaryVerticalDrag);
    lfoShapeSlider.setRange(0.0, 1.0, 0.01);
    lfoShapeSlider.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
    lfoShapeSlider.setValue(0.0); // Default to sine wave
    lfoShapeSlider.setTooltip("Morphs between different LFO waveforms: Sine (left) → Triangle (middle) → Square (right)");
    addAndMakeVisible(lfoShapeSlider);
    
    lfoShapeLabel.setFont(juce::Font(juce::Font::getDefaultSansSerifFontName(), 14.0f, juce::Font::plain));
    lfoShapeLabel.setText("LFO SHAPE", juce::dontSendNotification);
    lfoShapeLabel.setJustificationType(juce::Justification::centred);
    addAndMakeVisible(lfoShapeLabel);
    
    // Bypass/Power button
    bypassButton.setButtonText("");
    bypassButton.setToggleState(false, juce::dontSendNotification);
    bypassButton.setColour(juce::TextButton::buttonColourId, juce::Colour(0xFFE73E2B)); // Red button color
    bypassButton.setColour(juce::TextButton::buttonOnColourId, juce::Colour(0xFF888888)); // Grey when bypassed
    addAndMakeVisible(bypassButton);
    
    // Sync button
    syncToHostButton.setButtonText("SYNC");
    syncToHostButton.setToggleState(false, juce::dontSendNotification);
    addAndMakeVisible(syncToHostButton);
    
    // BBD Emulation toggle
    bbdEmulationButton.setButtonText("BBD");
    bbdEmulationButton.setToggleState(true, juce::dontSendNotification);
    bbdEmulationButton.setTooltip("Enable/disable Bucket Brigade Device emulation for authentic analog delay character");
    addAndMakeVisible(bbdEmulationButton);
    
    bbdEmulationLabel.setFont(juce::Font(juce::Font::getDefaultSansSerifFontName(), 12.0f, juce::Font::plain));
    bbdEmulationLabel.setText("EMULATION", juce::dontSendNotification);
    bbdEmulationLabel.setJustificationType(juce::Justification::centred);
    addAndMakeVisible(bbdEmulationLabel);
    
    // Connect to parameters
    auto& apvts = audioProcessor.getAPVTS();
    
    // Set up slider attachments
    sliderAttachments.clear();
    sliderAttachments.push_back(std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        apvts, "delayTime", delayTimeSlider));
    sliderAttachments.push_back(std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        apvts, "feedback", feedbackSlider));
    sliderAttachments.push_back(std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        apvts, "mix", mixSlider));
    sliderAttachments.push_back(std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        apvts, "inputGain", inputGainSlider));
    sliderAttachments.push_back(std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        apvts, "lfoRate", lfoRateSlider));
    sliderAttachments.push_back(std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        apvts, "lfoDepth", lfoDepthSlider));
    sliderAttachments.push_back(std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        apvts, "lfoShape", lfoShapeSlider));
    sliderAttachments.push_back(std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        apvts, "highPass", highPassSlider));
    sliderAttachments.push_back(std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        apvts, "lowPass", lowPassSlider));
    
    // Set up combobox attachments
    inputSaturationAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(
        apvts, "inputSatType", inputSatTypeBox);
    feedbackSaturationAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(
        apvts, "feedbackSatType", feedbackSatTypeBox);
    
    // Set up button attachments
    syncToHostAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
        apvts, "syncToHost", syncToHostButton);
    bypassAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
        apvts, "bypass", bypassButton);
    bbdEmulationAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
        apvts, "bbdEmulation", bbdEmulationButton);
    
    // Start the timer with a higher refresh rate for smoother VU meters
    startTimerHz(30); // Changed from 60Hz to 30Hz for more stable updates
    
    // Initialize random seed for flickering effect
    juce::Random::getSystemRandom().setSeedRandomly();

    // Initialize and set up the input gain and mix display labels
    inputGainDisplay.setFont(juce::Font(juce::Font::getDefaultSansSerifFontName(), 14.0f, juce::Font::plain));
    inputGainDisplay.setText("0 dB", juce::dontSendNotification);
    inputGainDisplay.setJustificationType(juce::Justification::centred);
    inputGainDisplay.setColour(juce::Label::textColourId, juce::Colours::orange);
    addAndMakeVisible(inputGainDisplay);

    mixDisplay.setFont(juce::Font(juce::Font::getDefaultSansSerifFontName(), 14.0f, juce::Font::plain));
    mixDisplay.setText("50%", juce::dontSendNotification);
    mixDisplay.setJustificationType(juce::Justification::centred);
    mixDisplay.setColour(juce::Label::textColourId, juce::Colours::orange);
    addAndMakeVisible(mixDisplay);

    // Debug meter values on initialization
    DBG("PCM42Editor initialized - VU meters created");
}

PCM42AudioProcessorEditor::~PCM42AudioProcessorEditor()
{
    this->removeComponentListener(this);
    stopTimer();
    setLookAndFeel(nullptr);
}

void PCM42AudioProcessorEditor::timerCallback()
{
    // Update VU meters with RMS values from processor with smoother transitions
    // Apply additional smoothing to prevent flickering
    float leftTarget = audioProcessor.getLeftChannelLevel();
    float rightTarget = audioProcessor.getRightChannelLevel();
    
    // Apply lag filter to smooth VU meter movement (reduce flickering)
    // Use member variables to store previous values for smoother transitions
    static float prevLeftLevel = 0.0f;
    static float prevRightLevel = 0.0f;
    
    // Calculate smoothed levels with 30% weight to new values
    float leftLevel = prevLeftLevel * 0.7f + leftTarget * 0.3f;
    float rightLevel = prevRightLevel * 0.7f + rightTarget * 0.3f;
    
    // Store for next update
    prevLeftLevel = leftLevel;
    prevRightLevel = rightLevel;
    
    // CRITICAL FIX: Ensure VU meter values are properly normalized
    leftMeter.setLevel(juce::jlimit(0.0f, 1.0f, leftLevel));
    rightMeter.setLevel(juce::jlimit(0.0f, 1.0f, rightLevel));
    
    // Only repaint if values have changed significantly
    static float lastLeftLevel = 0.0f;
    static float lastRightLevel = 0.0f;
    
    bool shouldRepaintMeters = 
        std::abs(lastLeftLevel - leftLevel) > 0.01f || 
        std::abs(lastRightLevel - rightLevel) > 0.01f;
    
    if (shouldRepaintMeters) {
        leftMeter.repaint();
        rightMeter.repaint();
        lastLeftLevel = leftLevel;
        lastRightLevel = rightLevel;
    }
    
    // Calculate and update the normalized delay time based on current slider value
    float delayValue = delayTimeSlider.getValue();
    
    // Apply X1/X2 factor for display if needed
    if (x1x2Button.getToggleState()) {
        delayValue *= 2.0f;
    }
    
    // CRITICAL FIX: Properly normalize delay meter value
    float normalizedDelayValue = juce::jlimit(0.0f, 1.0f, delayValue / 2000.0f);
    delayTimeMeter.setLevel(normalizedDelayValue);
    
    // Only repaint delay meter if value has changed significantly
    static float lastDelayMeterValue = 0.0f;
    if (std::abs(lastDelayMeterValue - normalizedDelayValue) > 0.01f) {
        delayTimeMeter.repaint();
        lastDelayMeterValue = normalizedDelayValue;
    }
    
    // Update window size in coordinates label
    if (coordinatesLabel.isVisible())
    {
        coordinatesLabel.setText(juce::String(getWidth()) + " x " + juce::String(getHeight()), juce::dontSendNotification);
    }
    
    // If sync to host is active, update delay time display with host tempo
    auto syncButtonState = syncToHostButton.getToggleState();
    if (syncButtonState)
    {
        double hostBpm = audioProcessor.getHostBPM();
        if (hostBpm > 0)
        {
            delayTimeDisplay.setText("BPM: " + juce::String(int(hostBpm)), juce::dontSendNotification);
        }
        else
        {
            delayTimeDisplay.setText("No Host Sync", juce::dontSendNotification);
        }
    }
    else
    {
        // When sync is not active, show delay time in milliseconds
        // Apply X1/X2 factor for display if needed
        float displayValue = delayValue;
        if (x1x2Button.getToggleState()) {
            displayValue *= 2.0f;
        }
        delayTimeDisplay.setText(juce::String(int(displayValue)) + " ms", juce::dontSendNotification);
    }
    
    // Update input gain display (in dB)
    float inputGainValue = inputGainSlider.getValue();
    inputGainDisplay.setText(juce::String(int(inputGainValue)) + " dB", juce::dontSendNotification);
    
    // Update mix display (as percentage, with "Mon" for 0%)
    float mixValue = mixSlider.getValue();
    
    // CRITICAL FIX: Ensure "Mon" is only displayed when mix is exactly 0
    // and test against a more precise threshold to catch true minimum position
    if (mixValue < 0.5f) { // More precise threshold to catch true min value
        mixDisplay.setText("Mon", juce::dontSendNotification);
    } else {
        mixDisplay.setText(juce::String(int(mixValue)) + "%", juce::dontSendNotification);
    }
    
    // Only force repaint when necessary to avoid excessive CPU usage
    // This helps eliminate flickering by reducing unnecessary redraws
    static int repaintCounter = 0;
    if (++repaintCounter >= 15) { // Full repaint every 15 timer callbacks (about 0.5 second)
        repaint();
        repaintCounter = 0;
    }
}

// Helper method to get the processor
PCM42AudioProcessor* PCM42AudioProcessorEditor::getProcessor() const
{
    return static_cast<PCM42AudioProcessor*>(getAudioProcessor());
}

//==============================================================================
void PCM42AudioProcessorEditor::paint(juce::Graphics& g)
{
    // Main background - Lexicon blue color
    g.fillAll(juce::Colour(0xFF375585));
    
    auto bounds = getLocalBounds();
    
    // Draw border
    g.setColour(juce::Colours::black);
    g.drawRect(bounds, 2);
    
    // Draw section dividers
    int numSections = 6;
    float sectionWidth = bounds.getWidth() / (float)numSections;
    
    g.setColour(juce::Colours::black);
    for (int i = 1; i < numSections; i++)
    {
        g.drawLine(i * sectionWidth, 0, i * sectionWidth, bounds.getHeight(), 2.0f);
    }
    
    // Draw section titles at the bottom
    g.setColour(juce::Colours::white);
    g.setFont(juce::Font(juce::Font::getDefaultSansSerifFontName(), 18.0f, juce::Font::bold));
    
    auto bottomLabelsArea = bounds.removeFromBottom(30);
    float labelWidth = bottomLabelsArea.getWidth() / (float)numSections;
    
    g.drawText("INPUT", bottomLabelsArea.removeFromLeft(labelWidth), juce::Justification::centred, false);
    g.drawText("DELAY", bottomLabelsArea.removeFromLeft(labelWidth), juce::Justification::centred, false);
    g.drawText("FILTER", bottomLabelsArea.removeFromLeft(labelWidth), juce::Justification::centred, false);
    g.drawText("PHASE", bottomLabelsArea.removeFromLeft(labelWidth), juce::Justification::centred, false);
    g.drawText("MIX", bottomLabelsArea.removeFromLeft(labelWidth), juce::Justification::centred, false);
    g.drawText("MODULATION", bottomLabelsArea, juce::Justification::centred, false);
    
    // Draw text for bypass button without red box
    g.setColour(juce::Colours::white);
    g.setFont(juce::Font(juce::Font::getDefaultSansSerifFontName(), 12.0f, juce::Font::bold));
    g.drawText("BYPASS", bounds.getRight() - 50, 75, 40, 20, juce::Justification::centred, false);
    
    // Phase section - draw red text box below sync button (4th section)
    int delayDisplayX = 3 * sectionWidth + (sectionWidth - 120) / 2;
    int delayDisplayY = 170;
    
    // Draw digital display for delay time
    g.setColour(juce::Colours::black);
    g.fillRect(delayDisplayX, delayDisplayY, 120, 40);
    
    // CRITICAL FIX: Reduce random flickering of the text display
    // Create subtle and controlled flickering text effect
    auto syncButtonState = syncToHostButton.getToggleState();
    
    // Generate consistent flickering that doesn't cause eye strain
    // Reduce flickering frequency and intensity
    float flickerChance = (std::sin(juce::Time::getMillisecondCounter() * 0.002f) + 1.0f) * 0.5f;
    
    // Set text color with subtle intensity variations for flickering effect
    if (flickerChance > 0.9f) // only 10% chance of dimming, and less intense
    {
        // Slightly dimmer red for subtle flicker effect
        g.setColour(juce::Colour(0xFFE73E2B).withAlpha(0.9f));
    }
    else
    {
        // Normal red display color
        g.setColour(juce::Colour(0xFFE73E2B));
    }
    
    g.setFont(juce::Font(24.0f, juce::Font::bold));
    
    // Update display content based on sync state
    if (syncButtonState)
    {
        double hostBpm = audioProcessor.getHostBPM();
        if (hostBpm > 0)
        {
            g.drawText("BPM: " + juce::String(int(hostBpm)), delayDisplayX, delayDisplayY, 120, 40, juce::Justification::centred, false);
        }
        else
        {
            g.drawText("No Sync", delayDisplayX, delayDisplayY, 120, 40, juce::Justification::centred, false);
        }
    }
    else
    {
        float delayValue = delayTimeSlider.getValue();
        g.drawText(juce::String(int(delayValue)) + " ms", delayDisplayX, delayDisplayY, 120, 40, juce::Justification::centred, false);
    }
}

void PCM42AudioProcessorEditor::resized()
{
    // Get total dimensions
    int width = getWidth();
    int height = getHeight();
    
    // Minimum safe dimensions
    width = juce::jmax(300, width);
    height = juce::jmax(200, height);
    
    // Calculate section widths
    int numSections = 6; // Input, Delay, Filter, Phase, Mix, Modulation
    int sectionWidth = width / numSections;
    
    // Absolute positioning for all components
    
    // Resize corner
    if (resizeCorner != nullptr) {
        resizeCorner->setBounds(width - 20, height - 20, 20, 20);
    }
    
    // Title label
    titleLabel.setBounds(0, 0, width, 40);
    
    // VU meters
    int meterWidth = 20;
    int meterHeight = juce::jmin(160, height - 60);
    
    // Section 1: INPUT
    int currentX = 0;
    
    // X1/X2 Button - moved 40 pixels to the left (from 130 to 90)
    x1x2Button.setBounds(currentX + 90, 20, 60, 40);
    
    // Position the VU meters in input section
    leftMeter.setBounds(currentX + 10, 60, meterWidth, meterHeight);
    rightMeter.setBounds(currentX + 35, 60, meterWidth, meterHeight);
    
    // Input gain knob and label
    int baseKnobSize = juce::jmin(56, (height - 120) / 2);
    int inputKnobSize = static_cast<int>(baseKnobSize * 0.9f);
    int labelHeight = 20;
    int spacing = 8;
    int controlY = 60;
    
    inputGainSlider.setBounds(currentX + (sectionWidth - inputKnobSize) / 2 + 40, controlY + 60, inputKnobSize, inputKnobSize);
    inputGainLabel.setBounds(currentX + 40, inputGainSlider.getBottom() + spacing, sectionWidth - 20, labelHeight);
    // Add position for input gain display
    inputGainDisplay.setBounds(currentX + 40, inputGainLabel.getBottom() + spacing, sectionWidth - 20, labelHeight);
    
    // Saturation type label and menu - lowered 20 pixels down and 20% smaller
    int satMenuWidth = static_cast<int>(80 * 1.3f); // Increased by 30%
    int satLabelY = inputGainDisplay.getBottom() + spacing + 10; // Lowered by 20 pixels
    inputSatTypeLabel.setBounds(currentX + 20, satLabelY, sectionWidth - 20, labelHeight);
    inputSatTypeBox.setBounds(currentX + (sectionWidth - satMenuWidth) / 2 + 20, inputSatTypeLabel.getBottom() + spacing, satMenuWidth, 20);
    
    // Section 2: DELAY - Decrease elements by 15% (rather than 50%)
    currentX += sectionWidth;
    
    // Delay Time - using 85% of full size knob
    int delayKnobSize = static_cast<int>(baseKnobSize * 0.85f);
    int delayControlY = controlY - 10; // Raised a bit to have more space below
    
    // Position delay time knob and label
    delayTimeSlider.setBounds(currentX + (sectionWidth - delayKnobSize) / 2, delayControlY, delayKnobSize, delayKnobSize);
    delayTimeLabel.setBounds(currentX, delayTimeSlider.getBottom(), sectionWidth, labelHeight);
    
    // Delay meter - 85% of original height
    int delayMeterHeight = static_cast<int>(16 * 0.85f); 
    int delayMeterWidth = static_cast<int>(sectionWidth * 0.8f); // 80% of section width
    int delayMeterY = delayTimeLabel.getBottom() + spacing;
    delayTimeMeter.setBounds(currentX + (sectionWidth - delayMeterWidth) / 2, delayMeterY, delayMeterWidth, delayMeterHeight);
    
    // Position display
    int displayY = delayTimeMeter.getBottom() + spacing;
    delayTimeDisplay.setBounds(currentX, displayY, sectionWidth, labelHeight);
    
    // Feedback - 85% of original size
    int feedbackKnobSize = static_cast<int>(baseKnobSize * 0.85f);
    int feedbackY = displayY + labelHeight + spacing;
    
    feedbackSlider.setBounds(currentX + (sectionWidth - feedbackKnobSize) / 2, feedbackY, feedbackKnobSize, feedbackKnobSize);
    feedbackLabel.setBounds(currentX, feedbackSlider.getBottom(), sectionWidth, labelHeight);
    
    // Feedback Sat Type - properly spaced
    feedbackSatTypeLabel.setBounds(currentX, feedbackLabel.getBottom() + spacing/2, sectionWidth, labelHeight);
    
    // Feedback saturation menu scaled to 85% of section width
    int feedbackSatMenuWidth = static_cast<int>(sectionWidth * 0.75f);
    feedbackSatTypeBox.setBounds(currentX + (sectionWidth - feedbackSatMenuWidth) / 2, 
                                feedbackSatTypeLabel.getBottom() + spacing/2, 
                                feedbackSatMenuWidth, 20);
    
    // Section 3: FILTER
    currentX += sectionWidth;
    highPassSlider.setBounds(currentX + (sectionWidth - inputKnobSize) / 2, controlY, inputKnobSize, inputKnobSize);
    highPassLabel.setBounds(currentX, highPassSlider.getBottom() + spacing, sectionWidth, labelHeight);
    
    lowPassSlider.setBounds(currentX + (sectionWidth - inputKnobSize) / 2, highPassLabel.getBottom() + spacing * 3, inputKnobSize, inputKnobSize);
    lowPassLabel.setBounds(currentX, lowPassSlider.getBottom() + spacing, sectionWidth, labelHeight);
    
    // Section 4: PHASE (assuming this may include sync button)
    currentX += sectionWidth;
    syncToHostButton.setBounds(currentX + (sectionWidth - 100) / 2, controlY + inputKnobSize / 2, 100, 30);
    
    // Section 5: MIX
    currentX += sectionWidth;
    mixSlider.setBounds(currentX + (sectionWidth - inputKnobSize) / 2, controlY, inputKnobSize, inputKnobSize);
    mixLabel.setBounds(currentX, mixSlider.getBottom() + spacing, sectionWidth, labelHeight);
    // Add position for mix display
    mixDisplay.setBounds(currentX, mixLabel.getBottom() + spacing, sectionWidth, labelHeight);
    
    // Add BBD emulation toggle below mix slider in the mix section
    bbdEmulationButton.setBounds(currentX + (sectionWidth - 80) / 2, mixDisplay.getBottom() + spacing * 3, 80, 25);
    bbdEmulationLabel.setBounds(currentX, bbdEmulationButton.getBottom() + spacing, sectionWidth, labelHeight);
    
    // Section 6: MODULATION - Restore to original size (using 80% scaling as it was before)
    currentX += sectionWidth;
    
    // LFO Rate and Depth knobs restored to original size (80% of input knob size)
    int lfoKnobSize = static_cast<int>(inputKnobSize * 0.8f);
    
    // Arrange LFO controls vertically with proper spacing
    int lfoControlSpacing = (height - 120 - (lfoKnobSize * 3)) / 4; // Distribute 3 knobs evenly
    
    // LFO Rate knob and label
    lfoRateSlider.setBounds(currentX + (sectionWidth - lfoKnobSize) / 2, 
                           controlY, 
                           lfoKnobSize, lfoKnobSize);
    lfoRateLabel.setBounds(currentX, lfoRateSlider.getBottom() + spacing, sectionWidth, labelHeight);
    
    // LFO Depth knob and label
    lfoDepthSlider.setBounds(currentX + (sectionWidth - lfoKnobSize) / 2, 
                            lfoRateLabel.getBottom() + lfoControlSpacing, 
                            lfoKnobSize, lfoKnobSize);
    lfoDepthLabel.setBounds(currentX, lfoDepthSlider.getBottom() + spacing, sectionWidth, labelHeight);
    
    // LFO Shape knob and label
    lfoShapeSlider.setBounds(currentX + (sectionWidth - lfoKnobSize) / 2, 
                            lfoDepthLabel.getBottom() + lfoControlSpacing, 
                            lfoKnobSize, lfoKnobSize);
    lfoShapeLabel.setBounds(currentX, lfoShapeSlider.getBottom() + spacing, sectionWidth, labelHeight);
    
    // Power/bypass button in top right (no red box)
    bypassButton.setBounds(width - 50, 10, 40, 40);
}

void PCM42AudioProcessorEditor::componentMovedOrResized(Component& component, bool wasMoved, bool wasResized)
{
    if (&component == this && wasResized)
    {
        // Reposition the resize corner
        if (resizeCorner != nullptr) {
            resizeCorner->setBounds(getRight() - 20, getBottom() - 20, 20, 20);
        }
    }
}
