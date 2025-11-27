PCM42AudioProcessor::PCM42AudioProcessor()
    : AudioProcessor(BusesProperties()
        .withInput("Input", juce::AudioChannelSet::stereo(), true)
        .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
        inputGainProcessor(),
        outputFilter(),
        prevLfoPhase(0.0f),
        randomValue(0.0f),
        rmsLevels{0.0f, 0.0f},
        currentDelayTime(100.0f)
{
    // Initialize filter coefficients
    highPassCoeffs = juce::dsp::IIR::Coefficients<float>::makeHighPass(getSampleRate(), highPassFreq);
    lowPassCoeffs = juce::dsp::IIR::Coefficients<float>::makeLowPass(getSampleRate(), lowPassFreq);
    
    // Set initial filter coefficients
    highPassFilter.coefficients = highPassCoeffs;
    lowPassFilter.coefficients = lowPassCoeffs;
}

// Update high-pass filter coefficients
void PCM42AudioProcessor::updateFilterCoefficients()
{
    if (lastHighPassFreq != *highPassFreqParam)
    {
        auto highPassCoeffs = juce::dsp::IIR::Coefficients<float>::makeHighPass(sampleRate, *highPassFreqParam);
        highPassFilter.coefficients = highPassCoeffs;
        lastHighPassFreq = *highPassFreqParam;
    }

    if (lastLowPassFreq != *lowPassFreqParam)
    {
        auto lowPassCoeffs = juce::dsp::IIR::Coefficients<float>::makeLowPass(sampleRate, *lowPassFreqParam);
        lowPassFilter.coefficients = lowPassCoeffs;
        lastLowPassFreq = *lowPassFreqParam;
    }
}

void PCM42AudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    // Store sample rate
    this->sampleRate = static_cast<float>(sampleRate);
    
    // Initialize DSP components
    juce::dsp::ProcessSpec spec;
    spec.sampleRate = sampleRate;
    spec.maximumBlockSize = samplesPerBlock;
    spec.numChannels = getTotalNumInputChannels();
    
    // Completely recreate the delay line with proper capacity
    delayLine.reset();
    delayLine.prepare(spec);
    
    // Critical: Set maximum delay to 5 seconds
    const float maxDelaySeconds = 5.0f;
    delayLine.setMaximumDelayInSamples(maxDelaySeconds * sampleRate);
    
    // Ensure smoothing is reset with proper ramp time
    delayTimeSmoothed.reset(sampleRate, 0.05f);
    delayTimeSmoothed.setCurrentAndTargetValue(delayTime);
    
    // Initialize mix smoother
    mixSmoothed.reset(sampleRate, 0.01f);
    mixSmoothed.setCurrentAndTargetValue(mix);
}

void PCM42AudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    juce::ScopedNoDenormals noDenormals;
    auto totalNumInputChannels = getTotalNumInputChannels();
    auto totalNumOutputChannels = getTotalNumOutputChannels();

    // Early return if bypassed
    if (isBypassed) {
        return;
    }

    // Clear unused output channels
    for (auto i = totalNumInputChannels; i < totalNumOutputChannels; ++i)
        buffer.clear(i, 0, buffer.getNumSamples());

    // Process input gain
    juce::dsp::AudioBlock<float> block(buffer);
    juce::dsp::ProcessContextReplacing<float> context(block);
    inputGainProcessor.process(context);

    // Update mix parameter target but keep current value for smooth transitions
    mixSmoothed.setTargetValue(mix);
    
    // Calculate LFO phase increment per sample
    float lfoPhaseIncrement = lfoRate / getSampleRate();
    
    // Update delay time but only set target to avoid jumps
    updateDelayTime();

    // Pre-calculate some values to improve performance
    float sampleRate = static_cast<float>(getSampleRate());
    float msToSamples = 0.001f * sampleRate;
    
    // Process each channel
    for (int channel = 0; channel < totalNumInputChannels; ++channel)
    {
        auto* channelData = buffer.getWritePointer(channel);
        float maxLevel = 0.0f;

        // Process each sample
        for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
        {
            // Get input sample
            float inputSample = channelData[sample];
            float drySample = inputSample;

            // Apply input filtering
            inputSample = inputFilter.processSample(inputSample);
            
            // Apply saturation
            if (inputSatType != SaturationType::None)
                inputSample = inputSaturation.functionToUse(inputSample);
                
            // Calculate LFO value
            float lfoValue = calculateLFOValue();
            lfoPhase += lfoPhaseIncrement;
            if (lfoPhase >= 1.0f)
                lfoPhase -= 1.0f;

            // Calculate modulated delay time with minimal modulation
            float baseDelayMs = delayTimeSmoothed.getNextValue();
            float modulationAmount = lfoValue * lfoDepth * 0.1f; // Reduced modulation depth
            float modulatedDelayMs = baseDelayMs * (1.0f + modulationAmount);
            
            // Ensure minimum delay time
            modulatedDelayMs = juce::jmax(1.0f, modulatedDelayMs);
            
            // Convert from milliseconds to samples
            float modulatedDelaySamples = modulatedDelayMs * msToSamples;
            
            // CRITICAL: Always read before write to avoid reading what we just wrote
            delayLine.setDelay(modulatedDelaySamples);
            float delayedSample = delayLine.popSample(channel, true); // true = linear interpolation
            
            // Apply BBD emulation 
            if (bbdEmulation)
            {
                float noiseAmount = 0.0005f * (juce::Random::getSystemRandom().nextFloat() * 2.0f - 1.0f);
                delayedSample = std::tanh(delayedSample * 1.05f);
                
                static float lastSample[2] = {0.0f, 0.0f};
                float filterCoeff = 0.85f;
                delayedSample = delayedSample * (1.0f - filterCoeff) + lastSample[channel] * filterCoeff;
                lastSample[channel] = delayedSample;
                
                delayedSample += noiseAmount;
            }

            // Apply feedback processing
            delayedSample = feedbackFilter.processSample(delayedSample);
            
            if (feedbackSatType != SaturationType::None)
                delayedSample = feedbackSaturation.functionToUse(delayedSample);

            // Feedback signal limiting
            delayedSample = juce::jlimit(-0.95f, 0.95f, delayedSample);
            
            // CRITICAL: Scale input and feedback to prevent overloading
            float feedbackAmount = delayedSample * feedback * 0.8f;
            float delayInput = inputSample * 0.8f + feedbackAmount;
            
            // Hard limit to prevent instability
            delayInput = juce::jlimit(-0.98f, 0.98f, delayInput);
            
            // Push to delay line AFTER reading
            delayLine.pushSample(channel, delayInput);

            // Apply filtering to the delayed signal for output
            float wetSignal = delayedSample;
            wetSignal = highPassFilter.processSample(wetSignal);
            wetSignal = lowPassFilter.processSample(wetSignal);
            wetSignal = outputFilter.processSample(wetSignal);

            // Get smoothed mix value for this sample
            float currentMix = mixSmoothed.getNextValue();
            
            // Apply equal power crossfade with smoothing
            float dryGain = std::cos(currentMix * juce::MathConstants<float>::halfPi);
            float wetGain = std::sin(currentMix * juce::MathConstants<float>::halfPi);
            
            // Mix dry and wet signals
            float outputSample = (dryGain * drySample) + (wetGain * wetSignal);
            
            // Final gentle soft-clipping to prevent digital clipping
            outputSample = std::tanh(outputSample);
            
            channelData[sample] = outputSample;
            maxLevel = std::max(maxLevel, std::abs(outputSample));
        }

        // Update RMS level
        rmsLevels[channel] = maxLevel;
    }
}

void PCM42AudioProcessor::updateDelayTime()
{
    double actualDelayTime = delayTime;
    if (syncToHost)
    {
        // Handle host sync
        auto playHead = getPlayHead();
        if (playHead != nullptr)
        {
            auto position = playHead->getPosition();
            if (position.hasValue() && position->getBpm().hasValue())
            {
                double bpm = *position->getBpm();
                double noteValue = juce::jmap(static_cast<float>(delayTime), 5.0f, 2000.0f, 1.0f/32.0f, 1.0f/2.0f);
                actualDelayTime = 60000.0 / bpm * noteValue;
            }
        }
    }
    
    // Apply doubling if needed
    if (doubleDelayTime)
        actualDelayTime *= 2.0;
    
    // Store the current actual delay time
    currentDelayTime = actualDelayTime;
    
    // CRITICAL: Only set target value, never reset current
    delayTimeSmoothed.setTargetValue(actualDelayTime);
} 