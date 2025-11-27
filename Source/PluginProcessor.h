private:
    juce::AudioProcessorValueTreeState apvts;
    
    // CRITICAL FIX: Use explicit linear interpolation by setting the template parameter
    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::Linear> delayLine;
    
    juce::dsp::IIR::Filter<float> inputFilter;
    juce::dsp::IIR::Filter<float> feedbackFilter;
    juce::dsp::IIR::Filter<float> highPassFilter;
    juce::dsp::IIR::Filter<float> lowPassFilter;
    juce::dsp::Gain<float> inputGainProcessor;
    juce::dsp::IIR::Filter<float> outputFilter;
    
    // Value smoothers
    juce::SmoothedValue<float> delayTimeSmoothed;
    juce::SmoothedValue<float> mixSmoothed;
    
    // Parameters
    float mix;
    float feedback;
    float delayTime;
    float lfoRate;
    float lfoDepth;
    
    // ... existing code ... 