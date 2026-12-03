#pragma once

#include <array>
#include <atomic>
#include <vector>
#include <juce_audio_processors/juce_audio_processors.h>

class Surround71GainAudioProcessor final : public juce::AudioProcessor
{
public:
    Surround71GainAudioProcessor();
    ~Surround71GainAudioProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;

    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;

    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override;

    const juce::String getName() const override;

    bool acceptsMidi() const override;
    bool producesMidi() const override;
    bool isMidiEffect() const override;
    double getTailLengthSeconds() const override;

    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int index, const juce::String& newName) override;

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState& getAPVTS() noexcept { return apvts; }
    float getChannelPeak (int channel) const noexcept;

    static constexpr int kNumOutputChannels = 8;

private:
    enum Channel
    {
        L = 0,
        R,
        C,
        LFE,
        Ls,
        Rs,
        Lrs,
        Rrs
    };

    // High-precision 64-bit TPT State Variable Filter
    struct TptSvf
    {
        double sampleRate = 44100.0;
        double ic1eq = 0.0;
        double ic2eq = 0.0;
        double g = 0.0;
        double k = 1.4142135623730951;
        double a1 = 0.0, a2 = 0.0, a3 = 0.0;

        void reset() noexcept { ic1eq = 0.0; ic2eq = 0.0; }

        void setCutoff (double sr, double cutoffHz, double q = 0.7071067811865475) noexcept
        {
            sampleRate = sr;
            const double fc = juce::jlimit (15.0, sr * 0.46, cutoffHz);
            g = std::tan (juce::MathConstants<double>::pi * fc / sr);
            k = 1.0 / juce::jmax (0.1, q);
            a1 = 1.0 / (1.0 + g * (g + k));
            a2 = g * a1;
            a3 = g * a2;
        }

        double processLowPass (double v0) noexcept
        {
            const double v3 = v0 - ic2eq;
            const double v1 = a1 * ic1eq + a2 * v3;
            const double v2 = ic2eq + a2 * ic1eq + a3 * v3;
            ic1eq = 2.0 * v1 - ic1eq;
            ic2eq = 2.0 * v2 - ic2eq;
            return v2;
        }

        double processHighPass (double v0) noexcept
        {
            const double v3 = v0 - ic2eq;
            const double v1 = a1 * ic1eq + a2 * v3;
            const double v2 = ic2eq + a2 * ic1eq + a3 * v3;
            ic1eq = 2.0 * v1 - ic1eq;
            ic2eq = 2.0 * v2 - ic2eq;
            return v0 - k * v1 - v2;
        }
    };

    // High-precision 64-bit Transposed Direct Form II Biquad Filter (Mastering Grade)
    struct Biquad64
    {
        double b0 = 1.0, b1 = 0.0, b2 = 0.0;
        double a1 = 0.0, a2 = 0.0;
        double z1 = 0.0, z2 = 0.0;

        void reset() noexcept { z1 = 0.0; z2 = 0.0; }

        void setPeak (double sr, double freqHz, double q, double gainDb) noexcept
        {
            const double fc = juce::jlimit (15.0, sr * 0.46, freqHz);
            const double a = std::pow (10.0, gainDb / 40.0);
            const double w0 = juce::MathConstants<double>::twoPi * fc / sr;
            const double cosW = std::cos (w0);
            const double alpha = std::sin (w0) / (2.0 * juce::jmax (0.1, q));

            const double a0Inv = 1.0 / (1.0 + alpha / a);
            b0 = (1.0 + alpha * a) * a0Inv;
            b1 = (-2.0 * cosW) * a0Inv;
            b2 = (1.0 - alpha * a) * a0Inv;
            a1 = (-2.0 * cosW) * a0Inv;
            a2 = (1.0 - alpha / a) * a0Inv;
        }

        void setLowShelf (double sr, double freqHz, double slope, double gainDb) noexcept
        {
            const double fc = juce::jlimit (15.0, sr * 0.46, freqHz);
            const double a = std::pow (10.0, gainDb / 40.0);
            const double w0 = juce::MathConstants<double>::twoPi * fc / sr;
            const double cosW = std::cos (w0);
            const double sinW = std::sin (w0);
            const double alpha = (sinW * 0.5) * std::sqrt ((a + 1.0 / a) * (1.0 / slope - 1.0) + 2.0);
            const double twoSqrtAAlpha = 2.0 * std::sqrt (a) * alpha;

            const double a0 = (a + 1.0) + (a - 1.0) * cosW + twoSqrtAAlpha;
            const double a0Inv = 1.0 / a0;

            b0 = (a * ((a + 1.0) - (a - 1.0) * cosW + twoSqrtAAlpha)) * a0Inv;
            b1 = (2.0 * a * ((a - 1.0) - (a + 1.0) * cosW)) * a0Inv;
            b2 = (a * ((a + 1.0) - (a - 1.0) * cosW - twoSqrtAAlpha)) * a0Inv;
            a1 = (-2.0 * ((a - 1.0) + (a + 1.0) * cosW)) * a0Inv;
            a2 = ((a + 1.0) + (a - 1.0) * cosW - twoSqrtAAlpha) * a0Inv;
        }

        void setHighShelf (double sr, double freqHz, double slope, double gainDb) noexcept
        {
            const double fc = juce::jlimit (15.0, sr * 0.46, freqHz);
            const double a = std::pow (10.0, gainDb / 40.0);
            const double w0 = juce::MathConstants<double>::twoPi * fc / sr;
            const double cosW = std::cos (w0);
            const double sinW = std::sin (w0);
            const double alpha = (sinW * 0.5) * std::sqrt ((a + 1.0 / a) * (1.0 / slope - 1.0) + 2.0);
            const double twoSqrtAAlpha = 2.0 * std::sqrt (a) * alpha;

            const double a0 = (a + 1.0) - (a - 1.0) * cosW + twoSqrtAAlpha;
            const double a0Inv = 1.0 / a0;

            b0 = (a * ((a + 1.0) + (a - 1.0) * cosW + twoSqrtAAlpha)) * a0Inv;
            b1 = (-2.0 * a * ((a - 1.0) + (a + 1.0) * cosW)) * a0Inv;
            b2 = (a * ((a + 1.0) + (a - 1.0) * cosW - twoSqrtAAlpha)) * a0Inv;
            a1 = (2.0 * ((a - 1.0) - (a + 1.0) * cosW)) * a0Inv;
            a2 = ((a + 1.0) - (a - 1.0) * cosW - twoSqrtAAlpha) * a0Inv;
        }

        double process (double x) noexcept
        {
            const double y = b0 * x + z1;
            z1 = b1 * x - a1 * y + z2;
            z2 = b2 * x - a2 * y;
            return y;
        }
    };

    // Schroeder Allpass Diffuser for lush, open reverb
    struct AllpassDiffuser
    {
        std::vector<double> buffer;
        int writePos = 0;
        int delaySamples = 64;
        double gain = 0.55;

        void prepare (int maxSamples)
        {
            buffer.assign (static_cast<size_t> (juce::jmax (16, maxSamples)), 0.0);
            writePos = 0;
        }

        void reset() noexcept
        {
            std::fill (buffer.begin(), buffer.end(), 0.0);
            writePos = 0;
        }

        double process (double input) noexcept
        {
            const int len = static_cast<int> (buffer.size());
            const int rp = (writePos - delaySamples + len) % len;
            const double bufOut = buffer[static_cast<size_t> (rp)];
            const double output = -input + bufOut;
            buffer[static_cast<size_t> (writePos)] = input + bufOut * gain;
            writePos = (writePos + 1) % len;
            return output;
        }
    };

    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
    static float dbToLinearGain (float gainDb) noexcept;
    static void computeRingPanGains (int formatIndex, float angleDeg, std::array<float, kNumOutputChannels>& outGains) noexcept;

    void updateUpliftFilters (float upliftNorm, float elevationDeg);
    void updateReverbAndReflectionFilters (int presetIndex, float sizeNorm, float hpHz, float lpHz);
    void updateMasterEqFilters (float lowFreq, float lowGain, float midFreq, float midGain, float midQ, float highFreq, float highGain);

    juce::AudioProcessorValueTreeState apvts;

    // Atomic parameter pointers
    std::array<std::atomic<float>*, kNumOutputChannels> rawChannelGainParams {};
    std::atomic<float>* rawAzimuth = nullptr;
    std::atomic<float>* rawElevation = nullptr;
    std::atomic<float>* rawDistance = nullptr;
    std::atomic<float>* rawStereoWidth = nullptr;
    std::atomic<float>* rawMasterGain = nullptr;
    std::atomic<float>* rawOutputFormat = nullptr;
    std::atomic<float>* rawUpliftOn = nullptr;
    std::atomic<float>* rawUpliftAmount = nullptr;
    std::atomic<float>* rawReverbOn = nullptr;
    std::atomic<float>* rawReverbPreset = nullptr;
    std::atomic<float>* rawReverbSize = nullptr;
    std::atomic<float>* rawReverbHighPass = nullptr;
    std::atomic<float>* rawReverbLowPass = nullptr;
    std::atomic<float>* rawReverbGain = nullptr;
    std::atomic<float>* rawReflectionsOn = nullptr;
    std::atomic<float>* rawReflectionsGain = nullptr;
    std::atomic<float>* rawBypass = nullptr;

    // Pro 3-Band EQ atomic pointers
    std::atomic<float>* rawEqOn = nullptr;
    std::atomic<float>* rawEqLowFreq = nullptr;
    std::atomic<float>* rawEqLowGain = nullptr;
    std::atomic<float>* rawEqMidFreq = nullptr;
    std::atomic<float>* rawEqMidGain = nullptr;
    std::atomic<float>* rawEqMidQ = nullptr;
    std::atomic<float>* rawEqHighFreq = nullptr;
    std::atomic<float>* rawEqHighGain = nullptr;

    // Smoothers
    std::array<juce::LinearSmoothedValue<float>, kNumOutputChannels> channelGainSmoothers;
    std::array<juce::LinearSmoothedValue<float>, kNumOutputChannels> panWeightLSmoothers;
    std::array<juce::LinearSmoothedValue<float>, kNumOutputChannels> panWeightRSmoothers;
    juce::LinearSmoothedValue<float> masterGainSmoother;
    juce::LinearSmoothedValue<float> reverbWetSmoother;
    juce::LinearSmoothedValue<float> reflectionsWetSmoother;
    juce::LinearSmoothedValue<float> upliftMixSmoother;
    juce::LinearSmoothedValue<float> distanceGainSmoother;

    // Pre-allocated audio scratch buffers
    juce::AudioBuffer<float> inputScratchBuffer;
    juce::AudioBuffer<float> wetMixBuffer;

    // Harshness-free Vertical Uplift Engine DSP (64-bit)
    std::array<Biquad64, 2> upliftMudCarve;
    std::array<Biquad64, 2> upliftHarshTame;
    std::array<Biquad64, 2> upliftVelvetAir;
    std::array<TptSvf, 2>   upliftSideAirHP;
    std::array<std::vector<double>, 2> upliftMicroDelay;
    std::array<int, 2> upliftDelayWritePos {};
    int upliftDelaySamplesR = 18;
    double upliftInRmsEnv = 1e-6;
    double upliftOutRmsEnv = 1e-6;
    float lastUpliftAmount = -1.0f;
    float lastElevationDeg = -999.0f;

    // Open & Airy 8-channel Hadamard FDN Reverb with Pre-Delay & Allpass Diffusion
    static constexpr int kFdnSize = 8;
    static constexpr int kNumDiffusers = 4;
    std::array<std::vector<double>, 2> revPreDelayLine;
    std::array<int, 2> revPreDelayWritePos {};
    int revPreDelaySamples = 882;
    std::array<std::array<AllpassDiffuser, kNumDiffusers>, 2> revInputDiffusers;

    std::array<std::vector<double>, kFdnSize> fdnDelayLines;
    std::array<int, kFdnSize> fdnWritePos {};
    std::array<int, kFdnSize> fdnDelaySamples {};
    std::array<TptSvf, kFdnSize> fdnDampLP;
    std::array<TptSvf, kFdnSize> fdnDampHP;
    std::array<TptSvf, kFdnSize> fdnOutHP;
    std::array<TptSvf, kFdnSize> fdnOutLP;
    std::array<Biquad64, kFdnSize> fdnAirShelf;
    double fdnFeedback = 0.74;

    // 8-channel Early Reflections
    std::array<std::vector<double>, kNumOutputChannels> erDelayLines;
    std::array<int, kNumOutputChannels> erWritePos {};
    std::array<int, kNumOutputChannels> erDelaySamples {};
    std::array<TptSvf, kNumOutputChannels> erLowPass;

    // Air absorption for distance
    std::array<TptSvf, 2> distanceAirLP;

    // Pro Mastering 3-Band EQ (8 output channels, 64-bit precision)
    std::array<Biquad64, kNumOutputChannels> eqLowShelf;
    std::array<Biquad64, kNumOutputChannels> eqMidPeak;
    std::array<Biquad64, kNumOutputChannels> eqHighShelf;
    float lastEqLowFreq = -1.0f, lastEqLowGain = -999.0f;
    float lastEqMidFreq = -1.0f, lastEqMidGain = -999.0f, lastEqMidQ = -1.0f;
    float lastEqHighFreq = -1.0f, lastEqHighGain = -999.0f;

    double currentSampleRate = 44100.0;
    int lastReverbPreset = -1;
    float lastReverbSize = -1.0f;
    float lastReverbHP = -1.0f;
    float lastReverbLP = -1.0f;

    // UI Peak Metering
    std::array<std::atomic<float>, kNumOutputChannels> channelPeaks {};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Surround71GainAudioProcessor)
};
