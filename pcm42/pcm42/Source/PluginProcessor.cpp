void PCM42AudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    // Store sample rate
    this->sampleRate = static_cast<float>(sampleRate);
    
    // Set up delay line with maximum delay time of 5 seconds
    delayLine.reset();
    delayLine.prepare({ sampleRate, static_cast<juce::uint32>(samplesPerBlock), 2 });
    
    // Ensure the delay line has enough capacity for maximum delay (5 seconds)
    int maxDelaySamples = static_cast<int>(5.0 * sampleRate);
    delayLine.setMaximumDelayInSamples(maxDelaySamples);
    
    // Improve smoothing time for more natural delay time changes - important to reduce clicks
    delayTimeSmoothed.reset(sampleRate, 0.05f); // 50ms smoothing time for gradual transitions
    delayTimeSmoothed.setCurrentAndTargetValue(delayTime); // Set initial value to parameter value
}

float PCM42AudioProcessor::processBlock(AudioBuffer<float>& buffer, MidiBuffer& midiMessages)
{
    // ... existing code ...

    // In processBlock where we read from the delay line, use linear interpolation
    float delayedSample = delayLine.popSample(channel, true); // Set to true to use linear interpolation

    // ... existing code ...
} 