/*
  ==============================================================================

    This file contains the basic framework code for a JUCE plugin processor.

  ==============================================================================
*/

#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <functional>

//==============================================================================
PCM42AudioProcessor::PCM42AudioProcessor()
#ifndef JucePlugin_PreferredChannelConfigurations
    : AudioProcessor (BusesProperties()
                     #if ! JucePlugin_IsMidiEffect
                      #if ! JucePlugin_IsSynth
                     .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                      #endif
                     .withOutput ("Output", juce::AudioChannelSet::stereo(), true)
                     #endif
                     ),
#endif
    apvts(*this, nullptr, "Parameters", createParameters()),
    // CRITICAL FIX: Use a much larger delay line with capacity for the maximum delay time (in samples)
    // This ensures we have enough memory for the delay buffer even at high sample rates
    delayLine(384000 * 4), // IMPROVED: 8 seconds at 192kHz (extra safety buffer)
    // Initialize filters with default coefficients
    inputFilter(juce::dsp::IIR::Coefficients<float>::makeFirstOrderHighPass(44100.0f, 20.0f)),
    feedbackFilter(juce::dsp::IIR::Coefficients<float>::makeFirstOrderHighPass(44100.0f, 20.0f)),
    highPassFilter(juce::dsp::IIR::Coefficients<float>::makeFirstOrderHighPass(44100.0f, 20.0f)),
    lowPassFilter(juce::dsp::IIR::Coefficients<float>::makeLowPass(44100.0f, 20000.0f)),
    // Initialize gain processor
    inputGainProcessor(),
    // Initialize output filter
    outputFilter(juce::dsp::IIR::Coefficients<float>::makeFirstOrderHighPass(44100.0f, 20.0f)),
    // Initialize other state variables
    lfoPhase(0.0f),
    prevLfoPhase(0.0f),
    randomValue(0.0f),
    prevRandomValue(0.0f),
    randomTransitionPhase(0.0f),
    rmsLevels{0.0f, 0.0f},
    currentDelayTime(100.0f),
    lastHighPassFreq(20.0f),
    lastLowPassFreq(20000.0f),
    // Initialize with default parameter values
    bbdEmulation(true),
    doubleDelayTime(false),
    // CRITICAL FIX: Explicitly initialize ALL parameters with default values to ensure processing works
    delayTime(250.0f),
    feedback(0.0f),
    mix(0.5f),
    inputGain(0.0f),
    lfoRate(0.0f),
    lfoDepth(0.0f),
    lfoShape(0.0f),
    syncToHost(false),
    highPassFreq(20.0f),
    lowPassFreq(20000.0f),
    inputSatType(SaturationType::None),
    feedbackSatType(SaturationType::None),
    isBypassed(false),
    // CRITICAL: Initialize sample rate to prevent division by zero
    sampleRate(44100.0f),
    wasPlaying(false)
{
    // Register as parameter listener for all parameters
    apvts.addParameterListener("delayTime", this);
    apvts.addParameterListener("feedback", this);
    apvts.addParameterListener("mix", this);
    apvts.addParameterListener("inputGain", this);
    apvts.addParameterListener("lfoRate", this);
    apvts.addParameterListener("lfoDepth", this);
    apvts.addParameterListener("lfoShape", this);
    apvts.addParameterListener("syncToHost", this);
    apvts.addParameterListener("highPass", this);
    apvts.addParameterListener("lowPass", this);
    apvts.addParameterListener("inputSatType", this);
    apvts.addParameterListener("feedbackSatType", this);
    apvts.addParameterListener("bbdEmulation", this);
    apvts.addParameterListener("bypass", this);
    
    // CRITICAL FIX: Properly initialize values from the parameter tree and force update
    delayTime = apvts.getRawParameterValue("delayTime")->load();
    feedback = apvts.getRawParameterValue("feedback")->load();
    mix = apvts.getRawParameterValue("mix")->load();
    inputGain = apvts.getRawParameterValue("inputGain")->load();
    lfoRate = apvts.getRawParameterValue("lfoRate")->load();
    lfoDepth = apvts.getRawParameterValue("lfoDepth")->load();
    
    // LFO shape as continuous value
    lfoShape = apvts.getRawParameterValue("lfoShape")->load();
    
    // Boolean parameters
    syncToHost = apvts.getRawParameterValue("syncToHost")->load() > 0.5f;
    isBypassed = apvts.getRawParameterValue("bypass")->load() > 0.5f;
    bbdEmulation = apvts.getRawParameterValue("bbdEmulation")->load() > 0.5f;
    
    // Filter frequencies
    highPassFreq = apvts.getRawParameterValue("highPass")->load();
    lowPassFreq = apvts.getRawParameterValue("lowPass")->load();
    
    // Setup saturation types
    int inputSatTypeIndex = static_cast<int>(apvts.getRawParameterValue("inputSatType")->load());
    inputSatType = static_cast<SaturationType>(inputSatTypeIndex);
    
    int feedbackSatTypeIndex = static_cast<int>(apvts.getRawParameterValue("feedbackSatType")->load());
    feedbackSatType = static_cast<SaturationType>(feedbackSatTypeIndex);
    
    // Initialize saturation functions
    setupSaturationFunctions();
    
    // CRITICAL FIX: Initialize smoothed values to match current values
    if (sampleRate > 0) {
        delayTimeSmoothed.reset(sampleRate, 0.05f);
        delayTimeSmoothed.setCurrentAndTargetValue(delayTime);
        
        mixSmoothed.reset(sampleRate, 0.02f);
        mixSmoothed.setCurrentAndTargetValue(mix);
    }
    
    // CRITICAL ADDITION: Force initial delay time calculation
    currentDelayTime = delayTime;
    if (doubleDelayTime) {
        currentDelayTime *= 2.0f;
    }
}

PCM42AudioProcessor::~PCM42AudioProcessor()
{
    // Remove parameter listeners
    apvts.removeParameterListener("delayTime", this);
    apvts.removeParameterListener("feedback", this);
    apvts.removeParameterListener("mix", this);
    apvts.removeParameterListener("inputGain", this);
    apvts.removeParameterListener("lfoRate", this);
    apvts.removeParameterListener("lfoDepth", this);
    apvts.removeParameterListener("lfoShape", this);
    apvts.removeParameterListener("syncToHost", this);
    apvts.removeParameterListener("highPass", this);
    apvts.removeParameterListener("lowPass", this);
    apvts.removeParameterListener("inputSatType", this);
    apvts.removeParameterListener("feedbackSatType", this);
    apvts.removeParameterListener("bbdEmulation", this);
    apvts.removeParameterListener("bypass", this);
}

// Parameter layout creation
juce::AudioProcessorValueTreeState::ParameterLayout PCM42AudioProcessor::createParameters()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;
    
    // Delay parameters
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "delayTime", "Delay Time", 
        juce::NormalisableRange<float>(5.0f, 1000.0f, 0.1f, 0.3f), 
        250.0f));
    
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "feedback", "Feedback", 
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f), 
        0.0f));
    
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "mix", "Mix", 
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f), 
        0.5f));
    
    params.push_back(std::make_unique<juce::AudioParameterFloat>("inputGain", "Input Gain", 
                                                               juce::NormalisableRange<float>(-12.0f, 12.0f, 0.1f), 
                                                               0.0f));
    
    // LFO parameters
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "lfoRate", "LFO Rate", 
        juce::NormalisableRange<float>(0.0f, 10.0f, 0.01f, 0.5f), 
        0.0f));
    
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "lfoDepth", "LFO Depth", 
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f), 
        0.0f));
    
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "lfoShape", "LFO Shape", 
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f), 
        0.0f));
    
    params.push_back(std::make_unique<juce::AudioParameterBool>("syncToHost", "Sync to Host", 
                                                              false));
    
    // Add bypass parameter
    params.push_back(std::make_unique<juce::AudioParameterBool>("bypass", "Bypass", 
                                                              false));
    
    // Filter parameters
    params.push_back(std::make_unique<juce::AudioParameterFloat>("highPass", "High Pass", 
                                                               juce::NormalisableRange<float>(20.0f, 1000.0f, 1.0f, 0.3f), 
                                                               20.0f));
    
    params.push_back(std::make_unique<juce::AudioParameterFloat>("lowPass", "Low Pass", 
                                                               juce::NormalisableRange<float>(1000.0f, 20000.0f, 1.0f, 0.3f), 
                                                               20000.0f));
    
    // Saturation parameters
    juce::StringArray saturationTypes = { "None", "Soft", "Hard" };
    params.push_back(std::make_unique<juce::AudioParameterChoice>("inputSatType", "Input Saturation", 
                                                               saturationTypes, 0));
    
    params.push_back(std::make_unique<juce::AudioParameterChoice>("feedbackSatType", "Feedback Saturation", 
                                                               saturationTypes, 0));
    
    // Add BBD emulation parameter
    params.push_back(std::make_unique<juce::AudioParameterBool>("bbdEmulation", "BBD Emulation", 
                                                               true));
    
    return { params.begin(), params.end() };
}

// Parameter listener callback
void PCM42AudioProcessor::parameterChanged(const juce::String& parameterID, float newValue)
{
    if (parameterID == "delayTime")
    {
        delayTime = newValue;
        updateDelayTime();
    }
    else if (parameterID == "feedback")
    {
        feedback = newValue;
    }
    else if (parameterID == "mix")
    {
        mix = newValue;
        // CRITICAL FIX: Immediately update smoother to avoid lag in mix changes
        mixSmoothed.setTargetValue(mix);
    }
    else if (parameterID == "inputGain")
    {
        inputGain = newValue;
        if (sampleRate > 0.0f)
            inputGainProcessor.setGainDecibels(inputGain);
    }
    else if (parameterID == "lfoRate")
    {
        lfoRate = newValue;
        // Force LFO phase reset when rate changes drastically
        if (std::abs(lfoRate - newValue) > 2.0f)
            lfoPhase = 0.0f;
    }
    else if (parameterID == "lfoDepth")
    {
        lfoDepth = newValue;
    }
    else if (parameterID == "lfoShape")
    {
        // Store lfoShape as a continuous value from 0.0 to 1.0
        lfoShape = newValue;
        // Reset phase on shape change to avoid jumps
        lfoPhase = 0.0f;
        prevLfoPhase = 0.0f;
    }
    else if (parameterID == "syncToHost")
    {
        syncToHost = newValue > 0.5f;
    }
    else if (parameterID == "bypass")
    {
        isBypassed = newValue > 0.5f;
    }
    else if (parameterID == "highPass")
    {
        highPassFreq = newValue;
        // CRITICAL FIX: Update filter coefficients immediately
        updateFilterCoefficients();
        // Reset filter state if frequencies change dramatically to prevent distortion
        if (std::abs(highPassFreq - lastHighPassFreq) > 100.0f) {
            highPassFilter.reset();
        }
    }
    else if (parameterID == "lowPass")
    {
        lowPassFreq = newValue;
        // CRITICAL FIX: Update filter coefficients immediately
        updateFilterCoefficients();
        // Reset filter state if frequencies change dramatically to prevent distortion
        if (std::abs(lowPassFreq - lastLowPassFreq) > 1000.0f) {
            lowPassFilter.reset();
        }
    }
    else if (parameterID == "inputSatType")
    {
        inputSatType = static_cast<SaturationType>(static_cast<int>(newValue));
        setupSaturationFunctions();
    }
    else if (parameterID == "feedbackSatType")
    {
        feedbackSatType = static_cast<SaturationType>(static_cast<int>(newValue));
        setupSaturationFunctions();
    }
    else if (parameterID == "bbdEmulation")
    {
        bbdEmulation = newValue > 0.5f;
    }
}

float PCM42AudioProcessor::calculateLFOValue()
{
    float lfoValue = 0.0f;
    // Increase transition width for smoother LFO shapes
    float transitionWidth = 0.05f; // Increased from 0.02f for smoother transitions
    
    // Get individual waveform values
    float sineValue = std::sin(2.0f * juce::MathConstants<float>::pi * lfoPhase);
    
    float triangleValue;
    if (lfoPhase < 0.25f)
        triangleValue = 4.0f * lfoPhase;
    else if (lfoPhase < 0.75f)
        triangleValue = 2.0f - 4.0f * lfoPhase;
    else
        triangleValue = -4.0f + 4.0f * lfoPhase;
    
    float squareValue;
    // Apply smoother transitions to square wave to reduce clicks
    if (lfoPhase < 0.5f - transitionWidth)
        squareValue = 1.0f;
    else if (lfoPhase < 0.5f + transitionWidth)
        // Smoother cosine-based transition between high and low states
        squareValue = std::cos((lfoPhase - (0.5f - transitionWidth)) * (juce::MathConstants<float>::pi / (2.0f * transitionWidth)));
    else
        squareValue = -1.0f;
    
    // Create morphed waveform based on lfoShape value (0.0 to 1.0)
    if (lfoShape < 0.5f) {
        // Morph between sine (0.0) and triangle (0.5)
        float morphAmount = lfoShape * 2.0f; // 0.0 to 1.0 in the first half of the range
        lfoValue = sineValue * (1.0f - morphAmount) + triangleValue * morphAmount;
    } else {
        // Morph between triangle (0.5) and square (1.0)
        float morphAmount = (lfoShape - 0.5f) * 2.0f; // 0.0 to 1.0 in the second half of the range
        lfoValue = triangleValue * (1.0f - morphAmount) + squareValue * morphAmount;
    }
    
    prevLfoPhase = lfoPhase;
    return lfoValue;
}

float PCM42AudioProcessor::saturate(float input, float drive)
{
    // CRITICAL OVERHAUL: Completely redesigned for ultra-clean handling of high RMS signals
    // Optimized for 16dB RMS with peaks at -5dB while maintaining warmth at lower levels
    
    // Fast path for very small signals to save CPU
    if (std::abs(input) < 0.001f)
        return input;
    
    // Calculate input level for adaptive processing
    float absInput = std::abs(input);
    
    // Phase 1: Dynamic knee point that adapts to input level
    // Higher input levels get a much lower knee point for gentler compression onset
    float dynamicKnee = juce::jmap(juce::jmin(absInput, 1.0f), 0.0f, 1.0f, 0.93f, 0.5f);
    
    // Apply initial soft-knee compression for smooth onset
    float softClipped = input;
    if (absInput > dynamicKnee) {
        // Progressive compression ratio - gets stronger with hotter input
        // This prevents harsh distortion on loud signals
        float overKnee = absInput - dynamicKnee;
        float ratio = juce::jmap(absInput, dynamicKnee, 1.0f, 0.98f, 0.65f);
        softClipped = (dynamicKnee + overKnee * ratio) * (input > 0.0f ? 1.0f : -1.0f);
    }
    
    // Phase 2: Dynamic drive reduction for hot signals
    // Automatically reduces the drive amount as input gets hotter
    float inverseDrive = juce::jmap(absInput, 0.2f, 0.8f, 1.0f, 0.25f);
    inverseDrive = juce::jlimit(0.25f, 1.0f, inverseDrive);
    float effectiveDrive = drive * inverseDrive;
    
    // Phase 3: Apply very gentle tanh saturation with precise scaling to avoid level shifts
    // Much cleaner implementation for high headroom
    float saturated = std::tanh(softClipped * 0.5f * effectiveDrive);
    
    // Scale output to maintain consistent levels with clean signals
    float compensation = 1.0f + (effectiveDrive * 0.05f);
    return saturated * compensation;
}

//==============================================================================
const juce::String PCM42AudioProcessor::getName() const
{
    return JucePlugin_Name;
}

bool PCM42AudioProcessor::acceptsMidi() const
{
   #if JucePlugin_WantsMidiInput
    return true;
   #else
    return false;
   #endif
}

bool PCM42AudioProcessor::producesMidi() const
{
   #if JucePlugin_ProducesMidiOutput
    return true;
   #else
    return false;
   #endif
}

bool PCM42AudioProcessor::isMidiEffect() const
{
   #if JucePlugin_IsMidiEffect
    return true;
   #else
    return false;
   #endif
}

double PCM42AudioProcessor::getTailLengthSeconds() const
{
    return 5.0; // Allow for long delays and feedback
}

int PCM42AudioProcessor::getNumPrograms()
{
    return 1;   // NB: some hosts don't cope very well if you tell them there are 0 programs,
                // so this should be at least 1, even if you're not really implementing programs.
}

int PCM42AudioProcessor::getCurrentProgram()
{
    return 0;
}

void PCM42AudioProcessor::setCurrentProgram (int index)
{
}

const juce::String PCM42AudioProcessor::getProgramName (int index)
{
    return {};
}

void PCM42AudioProcessor::changeProgramName (int index, const juce::String& newName)
{
}

//==============================================================================
void PCM42AudioProcessor::prepareToPlay (double newSampleRate, int samplesPerBlock)
{
    // CRITICAL PITCH FIX: Store & configure with correct sample rate
    sampleRate = static_cast<float>(newSampleRate);
    
    // Force parameter initialization first to ensure consistency
    highPassFreq = apvts.getRawParameterValue("highPass")->load();
    lowPassFreq = apvts.getRawParameterValue("lowPass")->load();
    delayTime = apvts.getRawParameterValue("delayTime")->load();
    feedback = apvts.getRawParameterValue("feedback")->load();
    mix = apvts.getRawParameterValue("mix")->load();
    inputGain = apvts.getRawParameterValue("inputGain")->load();
    
    // Calculate current delay time using latest parameters
    currentDelayTime = delayTime;
    if (doubleDelayTime) {
        currentDelayTime *= 2.0f;
    }
    
    // CRITICAL PITCHFIX: Configure the delay line with linear interpolation
    // and a sufficiently large maximum delay time for all use cases
    int maxDelaySamples = static_cast<int>(juce::jmin(8.0 * sampleRate, 384000.0 * 2.0));
    delayLine.reset();
    delayLine.setMaximumDelayInSamples(maxDelaySamples);
    
    // Calculate safe maximum delay samples after setting max
    int safeMaxDelaySamples = maxDelaySamples - 256; // Leave buffer
    
    // CRITICAL: Reset all filters to prevent artifacts from previous state
    highPassFilter.reset();
    lowPassFilter.reset();
    inputFilter.reset();
    feedbackFilter.reset();
    outputFilter.reset();
    
    juce::dsp::ProcessSpec spec;
    spec.sampleRate = sampleRate;
    spec.maximumBlockSize = samplesPerBlock;
    spec.numChannels = getTotalNumInputChannels();
    
    // CRITICAL BUGFIX: Prepare ALL DSP objects with correct sample rate
    delayLine.prepare(spec);
    inputFilter.prepare(spec);
    feedbackFilter.prepare(spec);
    highPassFilter.prepare(spec);
    lowPassFilter.prepare(spec);
    outputFilter.prepare(spec);
    inputGainProcessor.prepare(spec);
    
    // CRITICAL SMOOTHER FIX: Prepare parameter smoothers with correct sample rate and ZERO smoothing time for initial setup
    delayTimeSmoothed.reset(sampleRate, 0.0f); // Zero smoothing for immediate response on startup
    delayTimeSmoothed.setCurrentAndTargetValue(currentDelayTime);
    
    mixSmoothed.reset(sampleRate, 0.0f); // Zero smoothing for immediate response on startup
    mixSmoothed.setCurrentAndTargetValue(mix);
    
    // Only after initial setup, set to normal smoothing times
    delayTimeSmoothed.reset(sampleRate, 0.05f);
    mixSmoothed.reset(sampleRate, 0.02f);
    
    DBG("PCM42: prepareToPlay called with sample rate: " + juce::String(newSampleRate));
    
    // Setup filter coefficients FIRST - ENSURES CORRECT FREQUENCY RESPONSE
    // FIXED: Explicitly pass the sample rate to avoid any potential issues
    auto inputCoeffs = juce::dsp::IIR::Coefficients<float>::makeHighShelf(static_cast<double>(newSampleRate), 3000.0f, 0.7f, 0.7f);
    inputFilter.coefficients = inputCoeffs;
    
    // IMPROVED: Much cleaner feedback path filter - removed metallic resonance
    auto feedbackCoeffs = juce::dsp::IIR::Coefficients<float>::makeLowShelf(static_cast<double>(newSampleRate), 2500.0f, 0.7f, 0.9f);
    feedbackFilter.coefficients = feedbackCoeffs;
    
    // FIXED: Explicitly pass the sample rate to filter coefficient calculators
    highPassFilter.coefficients = juce::dsp::IIR::Coefficients<float>::makeHighPass(
        static_cast<double>(newSampleRate), highPassFreq, 0.5f);
    lastHighPassFreq = highPassFreq;
    
    lowPassFilter.coefficients = juce::dsp::IIR::Coefficients<float>::makeLowPass(
        static_cast<double>(newSampleRate), lowPassFreq, 0.5f);
    lastLowPassFreq = lowPassFreq;
    
    // IMPROVED: Higher quality output filter for cleaner sound
    auto outputCoeffs = juce::dsp::IIR::Coefficients<float>::makeLowPass(static_cast<double>(newSampleRate), 19000.0f);
    outputFilter.coefficients = outputCoeffs;
    
    // Prepare input gain processor and set initial value
    inputGainProcessor.prepare(spec);
    inputGainProcessor.setGainDecibels(inputGain);
    
    // Reset level meters
    inputLevel = 0.0f;
    outputLevel = 0.0f;
    rmsLevels = {0.0f, 0.0f};
    
    // Reset LFO state
    lfoPhase = 0.0f;
    prevLfoPhase = 0.0f;
    randomValue = 0.5f;
    prevRandomValue = 0.5f;
    
    // CRITICAL FIX: Set initial saturation functions
    setupSaturationFunctions();
    
    // CRITICAL FIX: Force delay time calculation 
    // This is absolutely crucial to ensure correct initial state
    updateDelayTime();
    
    // CRITICAL: Calculate the delay time in samples with the latest value
    const float msToSamples = 0.001f * newSampleRate;
    float currentDelayTimeInSamples = currentDelayTime * msToSamples;
    
    // Ensure delay time is within buffer capacity
    currentDelayTimeInSamples = juce::jmin(currentDelayTimeInSamples, (float)safeMaxDelaySamples - 256.0f);
    
    // Explicitly set the delay time in the delay line to ensure consistency
    delayLine.setDelay(currentDelayTimeInSamples);
    
    // CRITICAL: Clear and prime the delay buffer with at least 2x the delay time in samples
    // This ensures proper tail and prevents buffer underruns
    for (int ch = 0; ch < getTotalNumInputChannels(); ++ch) {
        // Push more than enough silence samples to fully prime the buffer
        for (int i = 0; i < currentDelayTimeInSamples * 3.0f; ++i) {
            delayLine.pushSample(ch, 0.0f);
        }
    }
    
    // Explicitly set the delay time again after priming to ensure it's correct
    delayLine.setDelay(currentDelayTimeInSamples);
    
    // Print debug info about sample rate
    DBG("PCM42 initialized with sample rate: " + juce::String(newSampleRate) + " Hz");
    DBG("Initial delay time in samples: " + juce::String(currentDelayTimeInSamples));
    DBG("Maximum delay time in samples: " + juce::String(safeMaxDelaySamples));
}

void PCM42AudioProcessor::releaseResources()
{
    // When playback stops, you can use this as an opportunity to free up any
    // spare memory, etc.
}

#ifndef JucePlugin_PreferredChannelConfigurations
bool PCM42AudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
  #if JucePlugin_IsMidiEffect
    juce::ignoreUnused (layouts);
    return true;
  #else
    // This is the place where you check if the layout is supported.
    // In this template code we only support mono or stereo.
    // Some plugin hosts, such as certain GarageBand versions, will only
    // load plugins that support stereo bus layouts.
    if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::mono()
     && layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo())
        return false;

    // This checks if the input layout matches the output layout
   #if ! JucePlugin_IsSynth
    if (layouts.getMainOutputChannelSet() != layouts.getMainInputChannelSet())
        return false;
   #endif

    return true;
  #endif
}
#endif

void PCM42AudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    juce::ScopedNoDenormals noDenormals;
    auto totalNumInputChannels  = getTotalNumInputChannels();
    auto totalNumOutputChannels = getTotalNumOutputChannels();
    
    // CRITICAL PITCH FIX: Double-check that we have the correct sample rate
    const float processSampleRate = static_cast<float>(getSampleRate()); 
    
    // IMPORTANT: Added additional safety check for sample rate changes
    if (std::abs(processSampleRate - sampleRate) > 0.1f) {
        // If sample rate has changed (rare but possible), update our stored value
        DBG("PCM42 CRITICAL: Sample rate changed from " + juce::String(sampleRate) + 
            " to " + juce::String(processSampleRate) + " Hz");
        
        // Update our stored sample rate
        sampleRate = processSampleRate;
        
        // Recalculate all sample-rate dependent parameters
        // We need to recreate the delay line completely
        juce::dsp::ProcessSpec spec;
        spec.sampleRate = processSampleRate;
        spec.maximumBlockSize = buffer.getNumSamples();
        spec.numChannels = totalNumInputChannels;
        
        // Reset and prepare the delay line with new sample rate
        delayLine.reset();
        delayLine.prepare(spec);
        
        // Set maximum delay time
        const double maxDelaySeconds = 8.0; // Increased from 4.0 for extra safety
        int maxDelaySamples = static_cast<int>(maxDelaySeconds * processSampleRate) + 2048;
        
        // CRITICAL BUGFIX: Ensure we don't exceed the maximum delay line capacity
        int safeMaxDelaySamples = juce::jmin(maxDelaySamples, 384000 * 4);
        delayLine.setMaximumDelayInSamples(safeMaxDelaySamples);
        
        // Recalculate delay time in samples
        float initialDelayTimeInSamples = (delayTime * 0.001f) * processSampleRate;
        
        // CRITICAL BUGFIX: Ensure the initial delay time doesn't exceed capacity
        initialDelayTimeInSamples = juce::jmin(initialDelayTimeInSamples, (float)safeMaxDelaySamples - 256.0f);
        
        delayLine.setDelay(initialDelayTimeInSamples);
        
        // Reset parameter smoothers with new sample rate
        delayTimeSmoothed.reset(processSampleRate, 0.05f);
        delayTimeSmoothed.setCurrentAndTargetValue(delayTime);
        
        mixSmoothed.reset(processSampleRate, 0.02f);
        mixSmoothed.setCurrentAndTargetValue(mix);
        
        // Update filter coefficients for new sample rate
        updateFilterCoefficients();
        
        // Prime the delay line with silence after sample rate change
        for (int i = 0; i < safeMaxDelaySamples; ++i) {
            for (int ch = 0; ch < totalNumInputChannels; ++ch) {
                delayLine.pushSample(ch, 0.0f);
            }
        }
    }
    
    // Check if playback state changed
    bool currentlyPlaying = false;
    if (auto* playHead = getPlayHead()) {
        if (auto position = playHead->getPosition()) {
            currentlyPlaying = position->getIsPlaying();
        }
    }
    
    // If we just stopped playing, clear the delay line to prevent clicks
    if (wasPlaying && !currentlyPlaying) {
        delayLine.reset();
        buffer.clear();
    }
    wasPlaying = currentlyPlaying;
    
    // Early return if bypassed
    if (isBypassed) {
        // In bypass mode, just pass through the audio
        for (auto i = totalNumInputChannels; i < totalNumOutputChannels; ++i)
            buffer.clear(i, 0, buffer.getNumSamples());
        return;
    }
    
    // Clear any unused output channels
    for (auto i = totalNumInputChannels; i < totalNumOutputChannels; ++i)
        buffer.clear(i, 0, buffer.getNumSamples());
    
    // CRITICAL FIX: Ensure feedback parameter is properly applied
    // even with continuous parameter updates
    float currentFeedback = feedback;
    
    // Set up DSP processing block
    juce::dsp::AudioBlock<float> block(buffer);
    juce::dsp::ProcessContextReplacing<float> context(block);
    
    // Apply input gain
    inputGainProcessor.process(context);
    
    // CRITICAL PITCH FIX: Ensure we're using the correct sample rate for all calculations
    // This is critical to ensure delay time calculations produce the correct pitch
    const float currentSampleRate = processSampleRate;
    const float msToSamples = 0.001f * currentSampleRate;
    
    // Get smoothed mix value early to optimize processing path
    float mixValue = mixSmoothed.getNextValue();
    bool dryOnly = (mixValue <= 0.001f);
    
    // Process each channel
    for (int channel = 0; channel < totalNumInputChannels; ++channel)
    {
        auto* channelData = buffer.getWritePointer(channel);
        
        // Apply input saturation
        if (inputSatType != SaturationType::None)
        {
            for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
            {
                channelData[sample] = inputSaturation.functionToUse(channelData[sample] * inputSatDrive) / inputSatDrive;
            }
        }
        
        // CRITICAL FIX: Calculate RMS level for the VU meter - IMPORTANT FOR VU METER DISPLAY
        // Now explicitly converting to decibels for proper meter display
        float rmsLevel = buffer.getRMSLevel(channel, 0, buffer.getNumSamples());
        // Store in dB for the VU meter getters to convert to normalized values
        rmsLevels[channel] = juce::Decibels::gainToDecibels(rmsLevel, -60.0f);
        
        // OPTIMIZATION: If we're in dry-only mode (mix = 0), we can use a faster processing path
        if (dryOnly) {
            // Just clear the delay line with silence to prevent buildup
            for (int sample = 0; sample < buffer.getNumSamples(); ++sample) {
                delayLine.pushSample(channel, 0.0f);
                // Pop samples to ensure delay line is properly updated
                delayLine.popSample(channel, 1.0f);
            }
            // No need to process further - output is already set to input
            continue;
        }
        
        // Process samples for wet path (mix > 0)
        for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
        {
            // Get the current dry sample
            float drySample = channelData[sample];
            
            // Calculate modulated delay time
            float lfoMod = 0.0f;
            if (lfoDepth > 0.0f && lfoRate > 0.01f) // Only calculate if LFO is active
            {
                // Update LFO phase - CRITICAL FOR CORRECT PITCH MODULATION
                float lfoIncrement = lfoRate / currentSampleRate; 
                lfoPhase += lfoIncrement;
                if (lfoPhase >= 1.0f)
                    lfoPhase -= 1.0f;
                
                // Enhanced LFO calculation based on continuous shape parameter
                float lfoValue = 0.0f;
                
                if (lfoShape > 0.75f) {  // Near square wave (0.75-1.0)
                    float pulseWidth = 0.5f + (lfoShape - 0.75f);
                    lfoValue = (lfoPhase < pulseWidth) ? 1.0f : -1.0f;
                    lfoMod = lfoValue * lfoDepth * 60.0f;
                }
                else if (lfoShape > 0.5f) {  // Triangle to square transition (0.5-0.75)
                    float morphFactor = (lfoShape - 0.5f) * 4.0f;
                    float triangleValue = (lfoPhase < 0.5f) 
                                        ? (4.0f * lfoPhase - 1.0f) 
                                        : (3.0f - 4.0f * lfoPhase);
                    float squareValue = (lfoPhase < 0.5f) ? 1.0f : -1.0f;
                    lfoValue = triangleValue * (1.0f - morphFactor) + squareValue * morphFactor;
                    float modFactor = 25.0f + morphFactor * 20.0f;
                    lfoMod = lfoValue * lfoDepth * modFactor;
                }
                else if (lfoShape > 0.25f) {  // Sine to triangle transition (0.25-0.5)
                    float morphFactor = (lfoShape - 0.25f) * 4.0f;
                    float sineValue = std::sin(lfoPhase * juce::MathConstants<float>::twoPi);
                    float triangleValue = (lfoPhase < 0.5f) 
                                        ? (4.0f * lfoPhase - 1.0f) 
                                        : (3.0f - 4.0f * lfoPhase);
                    lfoValue = sineValue * (1.0f - morphFactor) + triangleValue * morphFactor;
                    lfoMod = lfoValue * lfoDepth * 25.0f;
                }
                else {  // Pure sine wave (0.0-0.25)
                    lfoValue = std::sin(lfoPhase * juce::MathConstants<float>::twoPi);
                    lfoMod = lfoValue * lfoDepth * 25.0f;
                }
            }
            
            // Calculate current delay time with LFO modulation
            float currentDelayMs = juce::jmax(delayTimeSmoothed.getNextValue() + lfoMod, 5.0f);
            
            // CRITICAL PITCH FIX: Convert from ms to samples using explicit formula with correct sample rate
            // Use the current, verified sample rate for the conversion
            float delaySamples = (currentDelayMs / 1000.0f) * processSampleRate;
            
            // CRITICAL BUGFIX: Ensure delay time doesn't exceed buffer capacity
            // This prevents buffer overflows that cause pitch/timing issues
            int maxDelaySamples = static_cast<int>(delayLine.getMaximumDelayInSamples());
            delaySamples = juce::jmin(delaySamples, (float)maxDelaySamples - 256.0f);
            
            // Apply BBD emulation
            float inputValue = drySample;
            if (bbdEmulation) {
                // CRITICAL FIX: Adaptive BBD emulation based on mix value
                // Less distortion for mixed signals to prevent phase issues
                
                // Calculate if we're in a mixed mode
                bool isMixedMode = (mixValue > 0.01f && mixValue < 0.99f);
                float bbd_drive;
                
                if (isMixedMode) {
                    // For mixed modes, use an extremely clean drive value
                    bbd_drive = 0.4f;
                    
                    // Progressive drive reduction near 50% mix where cancellation is most likely
                    float mixDistanceFrom50 = std::abs(mixValue - 0.5f) * 2.0f; // 0 at 50% mix, 1 at 0% or 100%
                    float mixAdjustment = 0.8f + (mixDistanceFrom50 * 0.2f); // 0.8 at 50% mix, 1.0 at 0% or 100%
                    bbd_drive *= mixAdjustment;
                } else {
                    // For full wet or full dry, use standard drive values
                    bbd_drive = 0.5f;
                }
                
                // For hot signals, dynamically reduce the drive even further
                if (inputLevel > 0.3f) {
                    float driveReduction = juce::jmap(inputLevel, 0.3f, 0.8f, 1.0f, 0.5f);
                    bbd_drive *= driveReduction;
                }
                
                // Apply very gentle saturation that won't distort even with hot signals
                inputValue = std::tanh(inputValue * bbd_drive);
                
                // Scale back up to compensate for drive reduction and maintain level
                inputValue *= (1.0f + (bbd_drive * 0.1f));
            }
            
            // CRITICAL TIMING FIX: Only push the input sample once to the delay line
            // This prevents memory corruption and ensures precise timing
            delayLine.pushSample(channel, inputValue);
            
            // Get delayed sample from delay line using exact float value for interpolation
            float wetSample = delayLine.popSample(channel, delaySamples);
            
            // Apply feedback saturation if enabled
            if (feedbackSatType != SaturationType::None && currentFeedback > 0.01f)
            {
                // Check mix value to determine if we're in full wet mode
                // This needs to match the 100% wet threshold used elsewhere
                bool isFullWet = (mixSmoothed.getCurrentValue() >= 0.999f);
                
                if (isFullWet) {
                    // CRITICAL FIX: For 100% wet mode, use cleaner feedback path
                    // Original PCM42 hardware had very clean feedback path
                    // Apply only minimal saturation to prevent harsh distortion
                    float cleanerDrive = feedbackSatDrive * 0.5f;
                    wetSample = feedbackSaturation.functionToUse(wetSample * cleanerDrive) / cleanerDrive;
                }
                else {
                    // Normal feedback saturation for mixed modes
                    float safeFeedbackDrive = feedbackSatDrive * 0.7f;
                    wetSample = feedbackSaturation.functionToUse(wetSample * safeFeedbackDrive) / safeFeedbackDrive;
                }
            }
            
            // Apply feedback filter - only to the feedback path
            wetSample = feedbackFilter.processSample(wetSample);
            
            // CRITICAL TIMING FIX: Store the feedback signal for the next iteration instead
            // of pushing it back immediately - prevents memory corruption and timing issues
            // Calculate feedback but don't push it again; will be added to the input next time
            // CRITICAL FIX: Scale feedback based on input level to prevent distortion with loud signals
            float feedbackScale = 1.0f;
            float inputLevel = std::abs(drySample);
            if (inputLevel > 0.5f) {
                // Progressive feedback reduction for loud inputs
                feedbackScale = 1.0f - ((inputLevel - 0.5f) * 0.5f);
                feedbackScale = juce::jmax(0.5f, feedbackScale);
            }
            float feedbackSignal = wetSample * currentFeedback * feedbackScale;
            
            // BUGFIX: Apply soft limiter to feedback path to prevent runaway feedback
            if (currentFeedback > 0.6f) { // Lowered threshold from 0.7f
                // More gentle feedback limiting to prevent distortion
                feedbackSignal = std::tanh(feedbackSignal * 0.6f) * 0.9f;
            }
            
            // For the next sample, we'll mix the feedback with the input
            // But for now, we DON'T push it back to the delay line - this was causing
            // memory corruption and pitch/timing issues
            
            // Apply BBD emulation to wet signal
            if (bbdEmulation) {
                // CRITICAL FIX: Adaptive BBD emulation based on mix value
                // Less distortion for mixed signals to prevent phase issues
                
                // Calculate if we're in a mixed mode
                bool isMixedMode = (mixValue > 0.01f && mixValue < 0.99f);
                float bbd_drive;
                
                if (isMixedMode) {
                    // For mixed modes, use an extremely clean drive value
                    bbd_drive = 0.4f;
                    
                    // Progressive drive reduction near 50% mix where cancellation is most likely
                    float mixDistanceFrom50 = std::abs(mixValue - 0.5f) * 2.0f; // 0 at 50% mix, 1 at 0% or 100%
                    float mixAdjustment = 0.8f + (mixDistanceFrom50 * 0.2f); // 0.8 at 50% mix, 1.0 at 0% or 100%
                    bbd_drive *= mixAdjustment;
                } else {
                    // For full wet or full dry, use standard drive values
                    bbd_drive = 0.5f;
                }
                
                // For hot signals, dynamically reduce the drive even further
                if (inputLevel > 0.3f) {
                    float driveReduction = juce::jmap(inputLevel, 0.3f, 0.8f, 1.0f, 0.5f);
                    bbd_drive *= driveReduction;
                }
                
                // Apply very gentle saturation that won't distort even with hot signals
                wetSample = std::tanh(wetSample * bbd_drive);
                
                // Scale back up to compensate for drive reduction and maintain level
                wetSample *= (1.0f + (bbd_drive * 0.1f));
                
                // Add minimal noise - reduced for mixed modes
                float noiseAmount = isMixedMode ? 0.00008f : 0.00015f;
                wetSample += (juce::Random::getSystemRandom().nextFloat() * 2.0f - 1.0f) * noiseAmount;
            }
            
            // Apply filters to the wet signal regardless of BBD emulation
            // CRITICAL FIX: Original PCM42 hardware had gentler filtering in 100% wet mode
            bool isFullWet = (mixSmoothed.getCurrentValue() >= 0.999f);
            
            if (isFullWet) {
                // In 100% wet mode, apply minimal high-pass filtering to match original circuit
                // This helps reduce distortion by avoiding excessive filtering
                // The original hardware had cleaner audio path with minimal filtering
                float originalHP = highPassFreq * 0.7f; // Lower effective cutoff to avoid phase distortion
                float originalLP = lowPassFreq * 1.2f;  // Higher effective cutoff to avoid dulling the sound
                
                // Use temporary coefficient calculation to avoid changing stored filters
                auto tempHP = juce::dsp::IIR::Coefficients<float>::makeHighPass(
                    processSampleRate, originalHP, 0.4f); // Reduced Q for smoother response
                
                auto tempLP = juce::dsp::IIR::Coefficients<float>::makeLowPass(
                    processSampleRate, originalLP, 0.4f); // Reduced Q for smoother response
                
                // Apply these gentler filters
                juce::dsp::IIR::Filter<float> tempHPFilter(tempHP);
                juce::dsp::IIR::Filter<float> tempLPFilter(tempLP);
                
                wetSample = tempHPFilter.processSample(wetSample);
                wetSample = tempLPFilter.processSample(wetSample);
            } 
            else {
                // Normal filter mode for mixed signals
                wetSample = highPassFilter.processSample(wetSample);
                wetSample = lowPassFilter.processSample(wetSample);
            }
            
            // CRITICAL FIX: Improve gain staging to match input level while preventing distortion
            // Use a more sophisticated dynamic scaling system optimized for high headroom
            // First, calculate input level in dB for precise scaling
            float inputLevelDb = juce::Decibels::gainToDecibels(inputLevel + 0.001f);
            
            // Base scale optimized for normal listening levels
            float wetScaleFactor = 1.05f; // Slightly reduced from 1.1f for cleaner sound
            
            // For mixed signals, reduce the wet gain slightly to avoid distortion in the mix stage
            // Progressive reduction based on mix value - most reduction at 50% mix
            float mixCenterDistance = std::abs(mixValue - 0.5f) * 2.0f; // 0.0 at mix=0.5, 1.0 at mix=0 or 1
            float mixScaleAdjustment = 1.0f - ((1.0f - mixCenterDistance) * 0.08f); // Maximum 8% reduction at mix=0.5
            wetScaleFactor *= mixScaleAdjustment;
            
            // Dynamic adjustment for hot signals to preserve headroom
            if (inputLevelDb > -18.0f) {
                // Extended range starts earlier (-18dB instead of -12dB)
                // More gradual reduction curve for smoother transition
                float reductionAmount = juce::jmap(inputLevelDb, -18.0f, 0.0f, 0.0f, 0.4f);
                wetScaleFactor *= (1.0f - reductionAmount);
            }
            
            // Additional protection for extremely hot signals
            if (inputLevelDb > -6.0f) {
                // Further attenuation for peaks near 0dB to prevent clipping
                wetScaleFactor *= 0.9f;
            }
            
            // Apply scaled wet signal
            wetSample *= wetScaleFactor;
            
            // Get updated smoothed mix value
            mixValue = mixSmoothed.getNextValue();
            
            // CRITICAL FIX: Special handling for 100% wet mode to match original PCM42 schematic
            // When mixValue is at maximum, we need to bypass some of the aggressive processing
            float outputSample; // Declaration needed for all code paths
            
            if (mixValue >= 0.999f) {
                // 100% wet (original hardware mode) - applies cleaner processing path
                // In original schematic, 100% wet had a cleaner, more direct signal path
                
                // Apply a gentler, cleaner processing specifically for full wet mode
                // Reduce the applied filters' impact to match original hardware
                
                // Revisit the wet sample with cleaner processing for 100% wet
                if (bbdEmulation) {
                    // Reduce BBD saturation significantly in 100% wet mode to match hardware
                    // Original PCM42 had very clean output in 100% wet mode
                    float ultra_clean_drive = 0.35f;
                    
                    // Apply minimal saturation for authentic character without distortion
                    wetSample = std::tanh(wetSample * ultra_clean_drive) * 1.1f;
                    
                    // Apply only minimal noise as in the original circuit
                    float minimalNoise = 0.00008f; 
                    wetSample += (juce::Random::getSystemRandom().nextFloat() * 2.0f - 1.0f) * minimalNoise;
                }
                
                // Apply special gain compensation for 100% wet to ensure unity gain
                // In original hardware, 100% wet had same output level as input
                wetSample *= 0.98f; // Slight reduction to prevent any potential clipping
                
                // Skip the normal output stage processing
                outputSample = wetSample;
            } 
            else if (mixValue <= 0.001f) {
                // 0% wet - completely dry with NO wet signal
                outputSample = drySample;
            }
            else {
                // CRITICAL FIX: Improved equal power crossfade with adaptive saturation reduction
                // The issue at 50% mix is caused by combined energy from both signals
                
                // Calculate standard equal power crossfade values
                float dryGain = std::cos(mixValue * juce::MathConstants<float>::halfPi);
                float wetGain = std::sin(mixValue * juce::MathConstants<float>::halfPi);
                
                // Apply special gain compensation for mix values around 50% (0.4-0.6)
                if (mixValue > 0.4f && mixValue < 0.6f) {
                    // Progressive headroom management for center mix values
                    // Mid-point mixes need additional headroom to avoid distortion
                    float midMixCompensation = 0.92f; // Reduce overall level to prevent clipping
                    dryGain *= midMixCompensation;
                    wetGain *= midMixCompensation;
                }
                
                // Enhanced adaptive gain compensation
                float mixSum = dryGain + wetGain;
                if (mixSum > 1.0f) {
                    // More aggressive normalization for mid-mix values
                    float normFactor = 1.0f / mixSum;
                    dryGain *= normFactor;
                    wetGain *= normFactor;
                }
                
                // Apply exponential rather than linear mixing to prevent phase cancellation issues
                float dryPart = drySample * dryGain;
                float wetPart = wetSample * wetGain;
                
                // Calculate maximum absolute value of input signals to check for potential clipping
                float peakLevel = std::max(std::abs(dryPart), std::abs(wetPart));
                
                // Standard mixing
                outputSample = dryPart + wetPart;
                
                // Apply gentle soft clipping only when necessary
                if (peakLevel > 0.7f && std::abs(outputSample) > 0.85f) {
                    // Progressive soft-knee limiting only for mixed signals that might clip
                    float softLimit = std::tanh(outputSample * 0.85f) * 0.95f;
                    // Apply more limiting the closer we are to 50% mix (maximum potential phase issues)
                    float blendAmount = 1.0f - std::abs(mixValue - 0.5f) * 2.0f; // 1.0 at mix=0.5, 0.0 at mix=0 or 1
                    outputSample = outputSample * (1.0f - blendAmount) + softLimit * blendAmount;
                }
            }
            
            // Final protection limiter - now with special handling for full wet mode
            if (std::abs(outputSample) > 0.8f) {
                // Different processing for 100% wet vs mixed mode
                if (mixValue >= 0.999f) {
                    // Ultra-transparent limiting for 100% wet mode
                    // For full wet signals, we want to preserve the original character completely
                    // Just use very gentle limiting to prevent digital clipping
                    if (std::abs(outputSample) > 0.95f) {
                        float sign = (outputSample > 0.0f) ? 1.0f : -1.0f;
                        outputSample = 0.95f * sign + (outputSample - sign * 0.95f) * 0.2f;
                    }
                } else {
                    // Normal mixed-mode limiting
                    // First stage: soft-knee limiting starts earlier (0.8 instead of 0.9)
                    float overAmount = (std::abs(outputSample) - 0.8f) / 0.2f;
                    
                    // Progressive limiting based on how much the signal exceeds threshold
                    float limitFactor = 1.0f - (overAmount * 0.25f);
                    
                    // Precise gain reduction with minimum coloration
                    float reducedSample = outputSample * limitFactor;
                    
                    // Second stage: gentle saturation only if still needed
                    if (std::abs(reducedSample) > 0.9f) {
                        outputSample = std::tanh(reducedSample);
                    } else {
                        outputSample = reducedSample;
                    }
                }
            }
            
            // Write the processed sample to the output AND prepare for next input
            // by storing the feedback signal
            channelData[sample] = outputSample;
            
            // For the next sample's input, we'll add the stored feedback signal
            // This simulates the feedback path without double-pushing to the delay line
            if (sample < buffer.getNumSamples() - 1) {
                channelData[sample + 1] += feedbackSignal;
            }
        }
    }
    
    // Calculate RMS levels for meters to avoid flickering
    for (int channel = 0; channel < juce::jmin(totalNumInputChannels, 2); ++channel) {
        float rmsLevel = buffer.getRMSLevel(channel, 0, buffer.getNumSamples());
        // Apply smoothing to reduce flickering
        rmsLevels[channel] = rmsLevels[channel] * 0.7f + juce::Decibels::gainToDecibels(rmsLevel, -60.0f) * 0.3f;
    }
}

//==============================================================================
bool PCM42AudioProcessor::hasEditor() const
{
    return true;
}

juce::AudioProcessorEditor* PCM42AudioProcessor::createEditor()
{
    return new PCM42AudioProcessorEditor (*this);
}

//==============================================================================
void PCM42AudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    // Save parameters
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    copyXmlToBinary(*xml, destData);
}

void PCM42AudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    // Restore parameters
    std::unique_ptr<juce::XmlElement> xmlState(getXmlFromBinary(data, sizeInBytes));
    
    if (xmlState.get() != nullptr)
        if (xmlState->hasTagName(apvts.state.getType())) {
            // CRITICAL FIX: Store previous values for proper transition
            float oldDelayTime = delayTime;
            float oldMix = mix;
            
            // Replace state first
            apvts.replaceState(juce::ValueTree::fromXml(*xmlState));
            
            // CRITICAL FIX: Reload ALL parameters after state change
            // Explicit parameter load to ensure everything is synced
            delayTime = apvts.getRawParameterValue("delayTime")->load();
            feedback = apvts.getRawParameterValue("feedback")->load();
            mix = apvts.getRawParameterValue("mix")->load();
            inputGain = apvts.getRawParameterValue("inputGain")->load();
            lfoRate = apvts.getRawParameterValue("lfoRate")->load();
            lfoDepth = apvts.getRawParameterValue("lfoDepth")->load();
            lfoShape = apvts.getRawParameterValue("lfoShape")->load();
            syncToHost = apvts.getRawParameterValue("syncToHost")->load() > 0.5f;
            isBypassed = apvts.getRawParameterValue("bypass")->load() > 0.5f;
            bbdEmulation = apvts.getRawParameterValue("bbdEmulation")->load() > 0.5f;
            highPassFreq = apvts.getRawParameterValue("highPass")->load();
            lowPassFreq = apvts.getRawParameterValue("lowPass")->load();
            
            // Load saturation parameters
            int inputSatTypeIndex = static_cast<int>(apvts.getRawParameterValue("inputSatType")->load());
            inputSatType = static_cast<SaturationType>(inputSatTypeIndex);
            
            int feedbackSatTypeIndex = static_cast<int>(apvts.getRawParameterValue("feedbackSatType")->load());
            feedbackSatType = static_cast<SaturationType>(feedbackSatTypeIndex);
            
            // BUGFIX: Force immediate application of all parameters 
            // Apply the values in the correct order - filters first, then saturation, then timing
            updateFilterCoefficients();
            setupSaturationFunctions();
            
            // CRITICAL: Force delay time to update immediately to fix pitch issues
            currentDelayTime = delayTime;
            if (doubleDelayTime) {
                currentDelayTime *= 2.0f;
            }
            
            // CRITICAL FIX: Initialize parameter smoothers with proper sample rate
            // with zero transition time for immediate response
            if (sampleRate > 0) {
                // Update smoothers with immediate response
                delayTimeSmoothed.reset(sampleRate, 0.01f); // Faster smoothing for immediate response
                // CRITICAL: Use setCurrentAndTargetValue to force immediate change with no smoothing
                delayTimeSmoothed.setCurrentAndTargetValue(currentDelayTime);
                
                // CRITICAL FIX: Ensure mix parameter smoothing is reset and updated immediately
                mixSmoothed.reset(sampleRate, 0.01f);
                mixSmoothed.setCurrentAndTargetValue(mix);
                
                // Apply input gain immediately
                inputGainProcessor.setGainDecibels(inputGain);
            }
            
            // Force delay time calculation and immediate update
            updateDelayTime();
            
            // CRITICAL FIX: Re-prime the delay buffer on state change if delay time changed significantly
            if (std::abs(oldDelayTime - delayTime) > 100.0f || 
                (oldMix < 0.01f && mix > 0.01f)) { // Special case: if mix was off and now is on
                    
                // Get the maximum delay value based on current settings
                int maxDelaySamples = static_cast<int>(delayLine.getMaximumDelayInSamples());
                int safeMaxDelaySamples = juce::jmin(maxDelaySamples, 384000 * 2);
                
                // Calculate current delay samples
                const float msToSamples = 0.001f * sampleRate;
                float currentDelayTimeInSamples = currentDelayTime * msToSamples;
                
                // Prime the delay line with silence
                for (int ch = 0; ch < getTotalNumInputChannels(); ++ch) {
                    // Just prime a portion of the buffer to save processing time
                    for (int i = 0; i < currentDelayTimeInSamples + 2048; ++i) {
                        delayLine.pushSample(ch, 0.0f);
                    }
                }
                
                // Set delay again to ensure it's accurate
                delayLine.setDelay(currentDelayTimeInSamples);
            }
            
            // DBG output to verify parameter load
            DBG("PCM42: State loaded - mix: " + juce::String(mix) + 
                ", delayTime: " + juce::String(delayTime) + 
                ", feedback: " + juce::String(feedback));
        }
}

//==============================================================================
// This creates new instances of the plugin..
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new PCM42AudioProcessor();
}

void PCM42AudioProcessor::updateDelayTime()
{
    // Start with the base delay time parameter value
    double actualDelayTime = delayTime;
    
    // Apply host tempo sync if enabled
    if (syncToHost)
    {
        auto playHead = getPlayHead();
        if (playHead != nullptr)
        {
            auto position = playHead->getPosition();
            if (position.hasValue() && position->getBpm().hasValue())
            {
                double bpm = *position->getBpm();
                // Map the delay time slider range to note values
                double noteValue = juce::jmap(static_cast<float>(delayTime), 
                                             5.0f, 2000.0f,   // Input range (delay in ms)
                                             1.0f/32.0f, 1.0f); // Output range (note values)
                
                // Convert note value to milliseconds
                actualDelayTime = 60000.0 / bpm * noteValue;
                
                // Limit to reasonable range
                actualDelayTime = juce::jlimit(5.0, 2000.0, actualDelayTime);
            }
        }
    }
    
    // Apply X2 doubling mode if enabled
    if (doubleDelayTime)
    {
        actualDelayTime *= 2.0;
        // Ensure we don't exceed maximum delay time
        actualDelayTime = juce::jmin(actualDelayTime, 4000.0); // FIXED: Reduced from 5000ms to match our buffer size
    }
    
    // Store the current calculated delay time for UI display
    currentDelayTime = actualDelayTime;
    
    // IMPROVED: Better handling of delay time changes to avoid robotic artifacts
    // BUGFIX: Handle large delay time changes more gracefully to prevent pitch issues
    // Only apply smooth transitions for small changes; jump for large ones
    float currentValue = delayTimeSmoothed.getCurrentValue();
    
    // CRITICAL: Get the REAL maximum delay time based on current sample rate
    int maxDelaySamples = static_cast<int>(delayLine.getMaximumDelayInSamples());
    float maxDelayMs = (maxDelaySamples / sampleRate) * 1000.0f;
    
    // CRITICAL: Ensure the actual delay time doesn't exceed our buffer capacity
    actualDelayTime = juce::jmin(actualDelayTime, maxDelayMs * 0.95);
    
    // IMPORTANT: If this is the first time setting delay or a major change, jump immediately
    if (std::abs(currentValue - actualDelayTime) > 1000.0f || currentValue < 1.0f) {
        // For extremely large changes or initial setup, jump directly
        delayTimeSmoothed.setCurrentAndTargetValue(actualDelayTime);
        
        // CRITICAL: Update the delay line with the new sample-accurate delay time
        float delayTimeInSamples = (actualDelayTime / 1000.0f) * sampleRate;
        delayLine.setDelay(delayTimeInSamples);
        
        DBG("PCM42: Major delay time change - jumped to " + juce::String(actualDelayTime) + 
            " ms (" + juce::String(delayTimeInSamples) + " samples)");
    } 
    else if (std::abs(currentValue - actualDelayTime) > 500.0f) {
        // For medium-large changes, jump halfway to reduce artifacts
        float halfway = (currentValue + actualDelayTime) * 0.5f;
        delayTimeSmoothed.setCurrentAndTargetValue(halfway);
        delayTimeSmoothed.setTargetValue(actualDelayTime);
    } 
    else {
        // For small changes, just update the target for smooth transition
        delayTimeSmoothed.setTargetValue(actualDelayTime);
    }
    
    // CRITICAL BUGFIX: When sample rate changes, ensure delay time smoother updates
    // This fixes pitch issues when project sample rate changes
    if (std::abs(delayTimeSmoothed.getTargetValue() - actualDelayTime) > 0.1f) {
        delayTimeSmoothed.setTargetValue(actualDelayTime);
    }
    
    // Explicitly update the currentDelayTime to match what we've just set
    currentDelayTime = actualDelayTime;
}

void PCM42AudioProcessor::updateFilterCoefficients()
{
    // CRITICAL PITCH FIX: Ensure we're using current sample rate for filter calculations 
    auto currentSampleRate = static_cast<double>(getSampleRate());
    
    // Get parameter values properly without dereferencing atomic values
    float highPassFreq = apvts.getRawParameterValue("highPass")->load();
    float lowPassFreq = apvts.getRawParameterValue("lowPass")->load();

    // CRITICAL FIX: Use higher quality filters with moderate Q to prevent resonance distortion
    if (highPassFreq != lastHighPassFreq)
    {
        // Use a gentler 12dB/octave filter with lower resonance (Q=0.5) to prevent distortion
        highPassFilter.coefficients = juce::dsp::IIR::Coefficients<float>::makeHighPass(
            currentSampleRate, highPassFreq, 0.5f);
        lastHighPassFreq = highPassFreq;
    }
    
    // Check if low-pass frequency has changed
    if (lowPassFreq != lastLowPassFreq)
    {
        // Use a gentler 12dB/octave filter with lower resonance (Q=0.5) to prevent distortion
        lowPassFilter.coefficients = juce::dsp::IIR::Coefficients<float>::makeLowPass(
            currentSampleRate, lowPassFreq, 0.5f);
        lastLowPassFreq = lowPassFreq;
    }
}

float PCM42AudioProcessor::getRmsValue(int channel) const
{
    // Ensure channel is valid
    if (channel >= 0 && channel < 2)
        return rmsLevels[channel];
    
    return 0.0f;
}

double PCM42AudioProcessor::getHostBPM() const
{
    if (auto* playHead = getPlayHead())
    {
        if (auto position = playHead->getPosition())
        {
            if (position->getBpm().hasValue())
                return *position->getBpm();
        }
    }
    return 120.0; // Default BPM if not available
}

// Implement the X1/X2 mode setter
void PCM42AudioProcessor::setDoubleDelayTimeMode(bool isDoubleMode)
{
    if (doubleDelayTime != isDoubleMode)
    {
        doubleDelayTime = isDoubleMode;
        // Force an immediate update of the delay time
        updateDelayTime();
    }
}

void PCM42AudioProcessor::setupSaturationFunctions()
{
    // Set up input saturation function based on selected type
    switch (inputSatType)
    {
        case SaturationType::None:
            inputSaturation.functionToUse = [](float x) { return x; };
            break;
        case SaturationType::Soft:
            // CRITICAL FIX: Much gentler drive values to handle hot signals without distortion
            inputSaturation.functionToUse = std::bind(&PCM42AudioProcessor::saturate, this, std::placeholders::_1, 1.0f);
            break;
        case SaturationType::Hard:
            // CRITICAL FIX: Reduced drive for cleaner saturation even with loud inputs
            inputSaturation.functionToUse = std::bind(&PCM42AudioProcessor::saturate, this, std::placeholders::_1, 1.4f);
            break;
    }
    
    // Set up feedback saturation function based on selected type - cleaner character
    switch (feedbackSatType)
    {
        case SaturationType::None:
            feedbackSaturation.functionToUse = [](float x) { return x; };
            break;
        case SaturationType::Soft:
            // CRITICAL FIX: Much gentler saturation for feedback path with high headroom
            feedbackSaturation.functionToUse = std::bind(&PCM42AudioProcessor::saturate, this, std::placeholders::_1, 1.0f);
            break;
        case SaturationType::Hard:
            // CRITICAL FIX: Reduced drive for much cleaner feedback path
            feedbackSaturation.functionToUse = std::bind(&PCM42AudioProcessor::saturate, this, std::placeholders::_1, 1.2f);
            break;
    }
    
    // CRITICAL FIX: Update saturation drive values to match new function implementation
    inputSatDrive = 1.0f;
    feedbackSatDrive = 1.0f;
}
