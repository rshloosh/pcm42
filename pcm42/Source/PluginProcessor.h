/*
  ==============================================================================

    This file contains the basic framework code for a JUCE plugin processor.

  ==============================================================================
*/

#pragma once

#include <JuceHeader.h>

//==============================================================================
/**
*/
class PCM42AudioProcessor  : public juce::AudioProcessor,
                            public juce::AudioProcessorValueTreeState::Listener
{
public:
    //==============================================================================
    PCM42AudioProcessor();
    ~PCM42AudioProcessor() override;

    //==============================================================================
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;

   #ifndef JucePlugin_PreferredChannelConfigurations
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
   #endif

    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    //==============================================================================
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override;

    //==============================================================================
    const juce::String getName() const override;

    bool acceptsMidi() const override;
    bool producesMidi() const override;
    bool isMidiEffect() const override;
    double getTailLengthSeconds() const override;

    //==============================================================================
    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int index, const juce::String& newName) override;

    //==============================================================================
    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;
    
    //==============================================================================
    // Parameter listener
    void parameterChanged(const juce::String& parameterID, float newValue) override;
    
    void updateDelayTime();
    void updateFilterCoefficients();
    
    // Public getter for the APVTS
    juce::AudioProcessorValueTreeState& getAPVTS() { return apvts; }
    
    // Enum for LFO shapes
    enum class LFOShape {
        Sine,
        Triangle,
        Square,
        Random
    };

    // Enum for saturation types
    enum class SaturationType {
        None,
        Soft,
        Hard
    };

    // VU meters
    float inputLevel = 0.0f;
    float outputLevel = 0.0f;

    // Access parameters
    float getDelayTime() const { return delayTime; }
    float getFeedback() const { return feedback; }
    float getMix() const { return mix; }
    float getInputGain() const { return inputGain; }
    float getLfoRate() const { return lfoRate; }
    float getLfoDepth() const { return lfoDepth; }
    
    // X1/X2 mode toggle - exposed for UI control
    bool isDoubleDelayTimeMode() const { return doubleDelayTime; }
    void setDoubleDelayTimeMode(bool isDoubleMode);
    
    // Access levels
    float getInputLevel() const { return inputLevel; }
    float getOutputLevel() const { return outputLevel; }
    float getLeftChannelLevel() const { 
        // Convert from dB to normalized (0-1) level for the meter
        if (rmsLevels[0] <= -60.0f) return 0.0f;
        if (rmsLevels[0] >= 0.0f) return 1.0f;
        return (rmsLevels[0] + 60.0f) / 60.0f; 
    }
    float getRightChannelLevel() const { 
        // Convert from dB to normalized (0-1) level for the meter
        if (rmsLevels[1] <= -60.0f) return 0.0f;
        if (rmsLevels[1] >= 0.0f) return 1.0f;
        return (rmsLevels[1] + 60.0f) / 60.0f; 
    }
    double getHostBPM() const;

    // Functions for UI interaction
    float getRmsValue(int channel) const;
    
    // Parameter access method
    juce::AudioProcessorValueTreeState& getParameters() { return apvts; }

private:
    //==============================================================================
    // Parameter setup
    juce::AudioProcessorValueTreeState apvts;
    juce::AudioProcessorValueTreeState::ParameterLayout createParameters();
    
    // DSP parameters
    float delayTime = 250.0f;      // in ms (changed from 100ms to 250ms)
    float feedback = 0.0f;       // 0.0 to 1.0 - Changed to 0.0f
    float mix = 0.5f;            // 0.0 to 1.0
    float inputGain = 0.0f;      // in dB
    float lfoRate = 0.0f;        // in Hz (changed from 1.0 to 0.0)
    float lfoDepth = 0.0f;       // 0.0 to 1.0
    float lfoShape = 0.0f;       // 0.0 to 1.0 (0.0 = sine, 0.5 = triangle, 1.0 = square)
    bool syncToHost = false;
    bool isBypassed = false;     // Bypass state
    float highPassFreq = 20.0f;   // in Hz
    float lowPassFreq = 20000.0f;    // in Hz
    
    // X1/X2 mode for delay time doubling (emulating the original hardware)
    bool doubleDelayTime = false;
    
    // BBD emulation flag - moved near mix section parameters for logical grouping
    bool bbdEmulation = true;
    
    // Saturation parameters
    SaturationType inputSatType = SaturationType::None;
    SaturationType feedbackSatType = SaturationType::None;
    float inputSatDrive = 1.5f;
    float feedbackSatDrive = 1.5f;
    
    // DSP processing objects
    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::Linear> delayLine;
    juce::SmoothedValue<float> delayTimeSmoothed;
    juce::SmoothedValue<float> mixSmoothed;
    
    // Input/output stage emulation and filtering
    juce::dsp::IIR::Filter<float> inputFilter;
    juce::dsp::IIR::Filter<float> feedbackFilter;
    juce::dsp::IIR::Filter<float> highPassFilter;
    juce::dsp::IIR::Filter<float> lowPassFilter;
    juce::dsp::Gain<float> inputGainProcessor;
    juce::dsp::IIR::Filter<float> outputFilter;
    
    // Saturation emulation
    struct Saturation
    {
        std::function<float(float)> functionToUse;
    };
    
    Saturation inputSaturation;
    Saturation feedbackSaturation;
    
    // LFO
    float lfoPhase = 0.0f;
    float prevLfoPhase = 0.0f;
    float randomValue = 0.5f;
    float prevRandomValue = 0.5f;  // For smoother random transitions
    float randomTransitionPhase = 0.0f;  // For interpolating between random values
    float sampleRate = 44100.0f;
    
    // Utility functions
    float calculateLFOValue();
    float saturate(float input, float drive);
    void setupSaturationFunctions();
    
    // Added RMS level tracking
    std::array<float, 2> rmsLevels = {0.0f, 0.0f};
    
    // Current delay time
    float currentDelayTime = 250.0f;
    
    // Last filter frequencies
    float lastHighPassFreq = 20.0f;
    float lastLowPassFreq = 20000.0f;
    
    // Track playback state to handle buffer clearing
    bool wasPlaying = false;
    
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PCM42AudioProcessor)
};
