#include <iostream>
#include <cmath>
#include <vector>
#include <algorithm>

// Simulating the key components of the PCM42 Delay plugin to test headroom

// Saturation function as used in the plugin
float saturate(float input, float drive) {
    return std::tanh(input * drive) / std::tanh(drive);
}

// Simple low-pass filter simulation
class LowPassFilter {
public:
    float processSample(float sample) {
        // Simple one-pole lowpass filter
        output = output * 0.9f + sample * 0.1f;
        return output;
    }
    
private:
    float output = 0.0f;
};

// Main test function
void testHeadroom() {
    // Test with different input levels from -48dB to 0dB
    const int numSteps = 24;
    const float stepSize = 2.0f; // 2dB steps
    
    std::cout << "PCM42 Delay Headroom Test\n";
    std::cout << "========================\n";
    std::cout << "Input dB | Peak Output | Clipping\n";
    std::cout << "-------------------------------\n";
    
    for (int i = 0; i < numSteps; ++i) {
        float inputDb = -48.0f + i * stepSize;
        float inputGain = std::pow(10.0f, inputDb / 20.0f);
        
        // Test signal: a sine wave with increasing amplitude
        std::vector<float> signal(1000);
        for (int s = 0; s < 1000; ++s) {
            signal[s] = std::sin(2.0f * 3.14159f * s / 100.0f) * inputGain;
        }
        
        // Process through the signal chain similar to the plugin
        LowPassFilter inputFilter;
        LowPassFilter feedbackFilter;
        LowPassFilter outputFilter;
        float feedback = 0.6f; // Moderate feedback
        float mix = 0.5f;      // 50% wet/dry mix
        
        std::vector<float> delayBuffer(500, 0.0f); // Simple delay buffer
        int delayIndex = 0;
        
        std::vector<float> output(1000);
        float maxLevel = 0.0f;
        bool clipping = false;
        
        // Process samples
        for (int s = 0; s < 1000; ++s) {
            float inputSample = signal[s];
            float drySample = inputSample;
            
            // Input filter
            inputSample = inputFilter.processSample(inputSample);
            
            // Apply input saturation (soft, drive=1.5)
            inputSample = saturate(inputSample, 1.5f);
            
            // Get delayed sample
            float delayedSample = delayBuffer[delayIndex];
            
            // Apply feedback filter and saturation
            delayedSample = feedbackFilter.processSample(delayedSample);
            delayedSample = saturate(delayedSample, 1.5f);
            
            // Combine input with feedback for delay line
            // Note: This is the critical part that might cause clipping
            float combinedSample = inputSample * 0.7f + delayedSample * feedback;
            
            // Store in delay buffer
            delayBuffer[delayIndex] = combinedSample;
            delayIndex = (delayIndex + 1) % 500;
            
            // Output filter
            combinedSample = outputFilter.processSample(combinedSample);
            
            // Apply wet/dry mix
            float outputSample;
            if (mix >= 0.99f) {
                outputSample = combinedSample;
            } else {
                // Mix with potential scaling factor to avoid clipping
                float mixFactor = mix > 0.5f ? 0.9f : 1.0f;
                outputSample = (drySample * (1.0f - mix) + combinedSample * mix) * mixFactor;
            }
            
            output[s] = outputSample;
            maxLevel = std::max(maxLevel, std::abs(outputSample));
            
            // Check for clipping
            if (std::abs(outputSample) > 1.0f) {
                clipping = true;
            }
        }
        
        // Report results
        std::cout << inputDb << "dB | " << maxLevel << " | " << (clipping ? "Yes" : "No") << "\n";
    }
}

// Modified test that more closely matches the plugin's processing chain
void testPluginHeadroom() {
    // Test with different input levels from -48dB to 0dB
    const int numSteps = 24;
    const float stepSize = 2.0f; // 2dB steps
    
    std::cout << "\nPCM42 Delay Plugin-Like Headroom Test\n";
    std::cout << "===================================\n";
    std::cout << "Input dB | Peak Output | Feedback Gain | Clipping\n";
    std::cout << "------------------------------------------------\n";
    
    for (int i = 0; i < numSteps; ++i) {
        float inputDb = -48.0f + i * stepSize;
        float inputGain = std::pow(10.0f, inputDb / 20.0f);
        
        // Test multiple feedback gain levels
        for (float feedbackGain = 0.3f; feedbackGain <= 0.9f; feedbackGain += 0.3f) {
            // Test signal: a sine wave with increasing amplitude
            std::vector<float> signal(1000);
            for (int s = 0; s < 1000; ++s) {
                signal[s] = std::sin(2.0f * 3.14159f * s / 100.0f) * inputGain;
            }
            
            // Process through the signal chain similar to the plugin
            LowPassFilter inputFilter;
            LowPassFilter feedbackFilter;
            LowPassFilter outputFilter;
            float mix = 0.5f;      // 50% wet/dry mix
            
            std::vector<float> delayBuffer(500, 0.0f); // Simple delay buffer
            int delayIndex = 0;
            
            std::vector<float> output(1000);
            float maxLevel = 0.0f;
            bool clipping = false;
            
            // Process samples
            for (int s = 0; s < 1000; ++s) {
                float inputSample = signal[s];
                float drySample = inputSample;
                
                // Input filter
                inputSample = inputFilter.processSample(inputSample);
                
                // Apply input saturation (soft, drive=1.5)
                inputSample = saturate(inputSample, 1.5f);
                
                // Get delayed sample
                float delayedSample = delayBuffer[delayIndex];
                
                // Apply feedback filter and saturation
                delayedSample = feedbackFilter.processSample(delayedSample);
                delayedSample = saturate(delayedSample, 1.5f);
                
                // Mix input and feedback - THIS IS WHERE CLIPPING MIGHT HAPPEN
                // in the plugin: inputSample * 0.7f + delayedSample * feedback
                float combinedSample = inputSample * 0.7f + delayedSample * feedbackGain;
                
                // Store in delay buffer
                delayBuffer[delayIndex] = combinedSample;
                delayIndex = (delayIndex + 1) % 500;
                
                // Output filter
                combinedSample = outputFilter.processSample(combinedSample);
                
                // Apply wet/dry mix
                float outputSample;
                if (mix >= 0.99f) {
                    outputSample = combinedSample;
                } else {
                    // Mix with potential scaling factor to avoid clipping
                    float mixFactor = mix > 0.5f ? 0.9f : 1.0f;
                    outputSample = (drySample * (1.0f - mix) + combinedSample * mix) * mixFactor;
                }
                
                output[s] = outputSample;
                maxLevel = std::max(maxLevel, std::abs(outputSample));
                
                // Check for clipping
                if (std::abs(outputSample) > 1.0f) {
                    clipping = true;
                }
            }
            
            // Report results
            std::cout << inputDb << "dB | " << maxLevel << " | " << feedbackGain << " | " << (clipping ? "Yes" : "No") << "\n";
        }
    }
}

int main() {
    testHeadroom();
    testPluginHeadroom();
    
    // Output the suggested fix
    std::cout << "\nSuggested Fixes for PCM42 Delay Plugin:\n";
    std::cout << "======================================\n";
    std::cout << "1. Add input attenuation before processing chain:\n";
    std::cout << "   float inputAttenuationFactor = 0.5f; // -6dB\n";
    std::cout << "   inputSample = inputSample * inputAttenuationFactor;\n\n";
    std::cout << "2. Modify the feedback mixing to avoid level buildup:\n";
    std::cout << "   float combinedSample = (inputSample * 0.5f + delayedSample * feedback) * 0.9f;\n\n";
    std::cout << "3. Add output limiter to prevent clipping:\n";
    std::cout << "   outputSample = std::tanh(outputSample); // Soft clip the output\n\n";
    
    return 0;
}
