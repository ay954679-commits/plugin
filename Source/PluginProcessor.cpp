#include "PluginProcessor.h"
#include "PluginEditor.h"

#include <algorithm>
#include <cmath>
#include <memory>

namespace
{
struct ChannelParamSpec
{
    const char* id;
    const char* name;
};

constexpr std::array<ChannelParamSpec, Surround71GainAudioProcessor::kNumOutputChannels> kChannelSpecs {{
    { "gainL",   "Gain L" },
    { "gainR",   "Gain R" },
    { "gainC",   "Gain C" },
    { "gainLFE", "Gain LFE" },
    { "gainLs",  "Gain Ls" },
    { "gainRs",  "Gain Rs" },
    { "gainLrs", "Gain Lrs" },
    { "gainRrs", "Gain Rrs" }
}};

struct SpeakerNode
{
    int slotIndex;
    float angleDeg;
};

constexpr float kMinGainDb = -60.0f;
constexpr float kMaxGainDb = 6.0f;
constexpr double kSmoothingSeconds = 0.025;

float wrapAngle180 (float deg) noexcept
{
    float a = std::fmod (deg + 180.0f, 360.0f);
    if (a < 0.0f)
        a += 360.0f;
    return a - 180.0f;
}

template <size_t N>
void panOnSortedRing (const std::array<SpeakerNode, N>& ring,
                      float angleDeg,
                      std::array<float, Surround71GainAudioProcessor::kNumOutputChannels>& outGains) noexcept
{
    outGains.fill (0.0f);
    const float theta = wrapAngle180 (angleDeg);

    size_t idxA = N - 1;
    size_t idxB = 0;
    bool wrapped = true;

    for (size_t i = 0; i + 1 < N; ++i)
    {
        if (theta >= ring[i].angleDeg && theta <= ring[i + 1].angleDeg)
        {
            idxA = i;
            idxB = i + 1;
            wrapped = false;
            break;
        }
    }

    float t = 0.0f;
    if (! wrapped)
    {
        const float span = juce::jmax (1.0e-4f, ring[idxB].angleDeg - ring[idxA].angleDeg);
        t = (theta - ring[idxA].angleDeg) / span;
    }
    else
    {
        const float startDeg = ring[idxA].angleDeg;
        const float endDeg = ring[idxB].angleDeg + 360.0f;
        const float shiftedTheta = (theta < startDeg) ? (theta + 360.0f) : theta;
        const float span = juce::jmax (1.0e-4f, endDeg - startDeg);
        t = juce::jlimit (0.0f, 1.0f, (shiftedTheta - startDeg) / span);
    }

    const float rad = t * juce::MathConstants<float>::halfPi;
    outGains[static_cast<size_t> (ring[idxA].slotIndex)] = std::cos (rad);
    outGains[static_cast<size_t> (ring[idxB].slotIndex)] = std::sin (rad);
}
} // namespace

Surround71GainAudioProcessor::Surround71GainAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",       juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Out 1 (L)",   juce::AudioChannelSet::mono(), true)
                          .withOutput ("Out 2 (R)",   juce::AudioChannelSet::mono(), true)
                          .withOutput ("Out 3 (C)",   juce::AudioChannelSet::mono(), true)
                          .withOutput ("Out 4 (LFE)", juce::AudioChannelSet::mono(), true)
                          .withOutput ("Out 5 (Ls)",  juce::AudioChannelSet::mono(), true)
                          .withOutput ("Out 6 (Rs)",  juce::AudioChannelSet::mono(), true)
                          .withOutput ("Out 7 (Lrs)", juce::AudioChannelSet::mono(), true)
                          .withOutput ("Out 8 (Rrs)", juce::AudioChannelSet::mono(), true)),
      apvts (*this, nullptr, juce::Identifier ("Parameters"), createParameterLayout())
{
    for (size_t i = 0; i < kNumOutputChannels; ++i)
    {
        rawChannelGainParams[i] = apvts.getRawParameterValue (kChannelSpecs[i].id);
        jassert (rawChannelGainParams[i] != nullptr);
    }

    rawAzimuth         = apvts.getRawParameterValue ("azimuth");
    rawElevation       = apvts.getRawParameterValue ("elevation");
    rawDistance        = apvts.getRawParameterValue ("distance");
    rawStereoWidth     = apvts.getRawParameterValue ("stereoWidth");
    rawMasterGain      = apvts.getRawParameterValue ("masterGain");
    rawOutputFormat    = apvts.getRawParameterValue ("outputFormat");
    rawUpliftOn        = apvts.getRawParameterValue ("upliftOn");
    rawUpliftAmount    = apvts.getRawParameterValue ("upliftAmount");
    rawReverbOn        = apvts.getRawParameterValue ("reverbOn");
    rawReverbPreset    = apvts.getRawParameterValue ("reverbPreset");
    rawReverbSize      = apvts.getRawParameterValue ("reverbSize");
    rawReverbHighPass  = apvts.getRawParameterValue ("reverbHighPass");
    rawReverbLowPass   = apvts.getRawParameterValue ("reverbLowPass");
    rawReverbGain      = apvts.getRawParameterValue ("reverbGain");
    rawReflectionsOn   = apvts.getRawParameterValue ("reflectionsOn");
    rawReflectionsGain = apvts.getRawParameterValue ("reflectionsGain");
    rawBypass          = apvts.getRawParameterValue ("bypass");

    rawEqOn            = apvts.getRawParameterValue ("eqOn");
    rawEqLowFreq       = apvts.getRawParameterValue ("eqLowFreq");
    rawEqLowGain       = apvts.getRawParameterValue ("eqLowGain");
    rawEqMidFreq       = apvts.getRawParameterValue ("eqMidFreq");
    rawEqMidGain       = apvts.getRawParameterValue ("eqMidGain");
    rawEqMidQ          = apvts.getRawParameterValue ("eqMidQ");
    rawEqHighFreq      = apvts.getRawParameterValue ("eqHighFreq");
    rawEqHighGain      = apvts.getRawParameterValue ("eqHighGain");
}

juce::AudioProcessorValueTreeState::ParameterLayout Surround71GainAudioProcessor::createParameterLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    const auto dbAttrs = juce::AudioParameterFloatAttributes()
        .withLabel ("dB")
        .withStringFromValueFunction ([] (float v, int) { return juce::String (v, 2); })
        .withValueFromStringFunction ([] (const juce::String& t) { return juce::jlimit (kMinGainDb, kMaxGainDb, t.getFloatValue()); });

    const auto eqDbAttrs = juce::AudioParameterFloatAttributes()
        .withLabel ("dB")
        .withStringFromValueFunction ([] (float v, int) { return (v > 0.0f ? "+" : "") + juce::String (v, 1) + " dB"; })
        .withValueFromStringFunction ([] (const juce::String& t) { return juce::jlimit (-12.0f, 12.0f, t.getFloatValue()); });

    for (const auto& spec : kChannelSpecs)
    {
        layout.add (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { spec.id, 1 },
            spec.name,
            juce::NormalisableRange<float> (kMinGainDb, kMaxGainDb, 0.01f),
            0.0f,
            dbAttrs));
    }

    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "azimuth", 1 },
        "Azimuth",
        juce::NormalisableRange<float> (-180.0f, 180.0f, 0.1f),
        0.0f,
        juce::AudioParameterFloatAttributes().withLabel ("deg")));

    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "elevation", 1 },
        "Elevation",
        juce::NormalisableRange<float> (-90.0f, 90.0f, 0.1f),
        0.0f,
        juce::AudioParameterFloatAttributes().withLabel ("deg")));

    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "distance", 1 },
        "Distance",
        juce::NormalisableRange<float> (0.5f, 12.0f, 0.01f, 0.65f),
        3.0f,
        juce::AudioParameterFloatAttributes().withLabel ("m")));

    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "stereoWidth", 1 },
        "Stereo Width",
        juce::NormalisableRange<float> (0.0f, 180.0f, 0.1f),
        60.0f,
        juce::AudioParameterFloatAttributes().withLabel ("deg")));

    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "masterGain", 1 },
        "Master Gain",
        juce::NormalisableRange<float> (kMinGainDb, kMaxGainDb, 0.01f),
        0.0f,
        dbAttrs));

    layout.add (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { "outputFormat", 1 },
        "Output Format",
        juce::StringArray { "Mono", "2.0 Stereo", "4.0", "5.1", "7.1", "7.1 SDDS" },
        5));

    layout.add (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { "upliftOn", 1 },
        "Uplift Engine",
        true));

    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "upliftAmount", 1 },
        "Uplift Amount",
        juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f),
        40.0f,
        juce::AudioParameterFloatAttributes().withLabel ("%")));

    layout.add (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { "reverbOn", 1 },
        "Reverb",
        true));

    layout.add (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { "reverbPreset", 1 },
        "Virtual Acoustics",
        juce::StringArray { "Open Air Studio", "Medium Recording Hall", "Concert Hall", "Scoring Stage", "Wide Ambient Space" },
        0));

    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "reverbSize", 1 },
        "Reverb Size",
        juce::NormalisableRange<float> (10.0f, 100.0f, 0.1f),
        75.0f,
        juce::AudioParameterFloatAttributes().withLabel ("%")));

    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "reverbHighPass", 1 },
        "Reverb High Pass",
        juce::NormalisableRange<float> (20.0f, 1000.0f, 1.0f, 0.4f),
        110.0f,
        juce::AudioParameterFloatAttributes().withLabel ("Hz")));

    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "reverbLowPass", 1 },
        "Reverb Low Pass",
        juce::NormalisableRange<float> (1000.0f, 20000.0f, 1.0f, 0.4f),
        14500.0f,
        juce::AudioParameterFloatAttributes().withLabel ("Hz")));

    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "reverbGain", 1 },
        "Reverb Gain",
        juce::NormalisableRange<float> (kMinGainDb, kMaxGainDb, 0.01f),
        -12.0f,
        dbAttrs));

    layout.add (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { "reflectionsOn", 1 },
        "Reflections",
        true));

    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "reflectionsGain", 1 },
        "Reflections Gain",
        juce::NormalisableRange<float> (kMinGainDb, kMaxGainDb, 0.01f),
        -14.0f,
        dbAttrs));

    layout.add (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { "bypass", 1 },
        "Bypass",
        false));

    // Pro Mastering 3-Band EQ Parameters
    layout.add (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { "eqOn", 1 },
        "Master EQ",
        true));

    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "eqLowFreq", 1 },
        "EQ Low Freq",
        juce::NormalisableRange<float> (30.0f, 300.0f, 1.0f, 0.5f),
        90.0f));

    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "eqLowGain", 1 },
        "EQ Low Gain",
        juce::NormalisableRange<float> (-12.0f, 12.0f, 0.1f),
        0.0f,
        eqDbAttrs));

    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "eqMidFreq", 1 },
        "EQ Mid Freq",
        juce::NormalisableRange<float> (250.0f, 4500.0f, 1.0f, 0.45f),
        1200.0f));

    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "eqMidGain", 1 },
        "EQ Mid Gain",
        juce::NormalisableRange<float> (-12.0f, 12.0f, 0.1f),
        0.0f,
        eqDbAttrs));

    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "eqMidQ", 1 },
        "EQ Mid Q",
        juce::NormalisableRange<float> (0.3f, 4.0f, 0.01f, 0.6f),
        0.9f));

    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "eqHighFreq", 1 },
        "EQ High Freq",
        juce::NormalisableRange<float> (3000.0f, 16000.0f, 1.0f, 0.5f),
        9500.0f));

    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "eqHighGain", 1 },
        "EQ High Gain",
        juce::NormalisableRange<float> (-12.0f, 12.0f, 0.1f),
        0.0f,
        eqDbAttrs));

    return layout;
}

float Surround71GainAudioProcessor::dbToLinearGain (float gainDb) noexcept
{
    return juce::Decibels::decibelsToGain (gainDb, kMinGainDb);
}

float Surround71GainAudioProcessor::getChannelPeak (int channel) const noexcept
{
    if (channel < 0 || channel >= kNumOutputChannels)
        return 0.0f;
    return channelPeaks[static_cast<size_t> (channel)].load (std::memory_order_relaxed);
}

bool Surround71GainAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    if (layouts.inputBuses.isEmpty() || layouts.outputBuses.size() != kNumOutputChannels)
        return false;

    const auto& mainIn = layouts.getMainInputChannelSet();
    if (mainIn != juce::AudioChannelSet::stereo() && mainIn != juce::AudioChannelSet::mono())
        return false;

    if (layouts.outputBuses[0] == juce::AudioChannelSet::stereo())
    {
        for (int i = 1; i < kNumOutputChannels; ++i)
            if (layouts.outputBuses[i] != juce::AudioChannelSet::disabled())
                return false;
        return true;
    }

    if (layouts.outputBuses[0] != juce::AudioChannelSet::mono())
        return false;

    for (int i = 1; i < kNumOutputChannels; ++i)
    {
        const auto& outSet = layouts.outputBuses[i];
        if (outSet != juce::AudioChannelSet::mono() && outSet != juce::AudioChannelSet::disabled())
            return false;
    }

    return true;
}

void Surround71GainAudioProcessor::computeRingPanGains (int formatIndex,
                                                        float angleDeg,
                                                        std::array<float, kNumOutputChannels>& outGains) noexcept
{
    outGains.fill (0.0f);

    switch (formatIndex)
    {
        case 0: // Mono
            outGains[0] = 1.0f;
            break;

        case 1: // 2.0 Stereo: Smooth 360-degree constant-power lateral panner
        {
            const float rad = wrapAngle180 (angleDeg) * juce::MathConstants<float>::pi / 180.0f;
            const float x = juce::jlimit (-1.0f, 1.0f, std::sin (rad));
            const float panAngle = (x + 1.0f) * (juce::MathConstants<float>::pi * 0.25f);
            outGains[0] = std::cos (panAngle);
            outGains[1] = std::sin (panAngle);
            break;
        }

        case 2: // 4.0 Quad: Out 1=L, Out 2=R, Out 3=Ls, Out 4=Rs
        {
            static constexpr std::array<SpeakerNode, 4> kQuadRing {{
                { 2, -135.0f }, { 0, -45.0f }, { 1, 45.0f }, { 3, 135.0f }
            }};
            panOnSortedRing (kQuadRing, angleDeg, outGains);
            break;
        }

        case 3: // 5.1: L(0), R(1), C(2), (LFE=3), Ls(4), Rs(5)
        {
            static constexpr std::array<SpeakerNode, 5> k51Ring {{
                { 4, -110.0f }, { 0, -30.0f }, { 2, 0.0f }, { 1, 30.0f }, { 5, 110.0f }
            }};
            panOnSortedRing (k51Ring, angleDeg, outGains);
            break;
        }

        case 5: // 7.1 SDDS: L(0), Lc(6), C(2), Rc(7), R(1), Rs(5), Ls(4), (LFE=3)
        {
            static constexpr std::array<SpeakerNode, 7> kSddsRing {{
                { 4, -115.0f }, { 0, -45.0f }, { 6, -22.5f }, { 2, 0.0f }, { 7, 22.5f }, { 1, 45.0f }, { 5, 115.0f }
            }};
            panOnSortedRing (kSddsRing, angleDeg, outGains);
            break;
        }

        case 4: // 7.1 Standard: L(0), R(1), C(2), (LFE=3), Ls(4), Rs(5), Lrs(6), Rrs(7)
        default:
        {
            static constexpr std::array<SpeakerNode, 7> k71Ring {{
                { 6, -150.0f }, { 4, -90.0f }, { 0, -30.0f }, { 2, 0.0f }, { 1, 30.0f }, { 5, 90.0f }, { 7, 150.0f }
            }};
            panOnSortedRing (k71Ring, angleDeg, outGains);
            break;
        }
    }
}

void Surround71GainAudioProcessor::updateUpliftFilters (float upliftNorm, float elevationDeg)
{
    if (std::abs (upliftNorm - lastUpliftAmount) < 0.001f && std::abs (elevationDeg - lastElevationDeg) < 0.1f)
        return;

    lastUpliftAmount = upliftNorm;
    lastElevationDeg = elevationDeg;

    const double elevLift  = juce::jlimit (0.0, 1.0, (static_cast<double> (elevationDeg) + 15.0) / 105.0);
    const double scale     = static_cast<double> (upliftNorm);

    const double mudCutDb   = -1.5 * scale;
    const double harshCutDb = (-1.1 - 0.5 * elevLift) * scale;
    const double airLiftDb  = (1.6 + 0.9 * elevLift) * scale;

    for (size_t ch = 0; ch < 2; ++ch)
    {
        upliftMudCarve[ch].setPeak (currentSampleRate, 220.0, 0.95, mudCutDb);
        upliftHarshTame[ch].setPeak (currentSampleRate, 7800.0, 1.6, harshCutDb);
        upliftVelvetAir[ch].setHighShelf (currentSampleRate, 13500.0, 0.65, airLiftDb);
    }
}

void Surround71GainAudioProcessor::updateReverbAndReflectionFilters (int presetIndex, float sizeNorm, float hpHz, float lpHz)
{
    if (presetIndex == lastReverbPreset && std::abs (sizeNorm - lastReverbSize) < 0.001f
        && std::abs (hpHz - lastReverbHP) < 0.5f && std::abs (lpHz - lastReverbLP) < 0.5f)
        return;

    lastReverbPreset = presetIndex;
    lastReverbSize   = sizeNorm;
    lastReverbHP     = hpHz;
    lastReverbLP     = lpHz;

    static constexpr std::array<double, kFdnSize> kBaseDelayMs {{
        31.7, 37.3, 43.9, 50.3, 57.1, 64.7, 71.9, 79.7
    }};
    static constexpr std::array<double, kNumOutputChannels> kBaseErMs {{
        8.3, 11.7, 15.1, 18.7, 22.9, 26.3, 30.7, 34.9
    }};

    double presetSizeMul = 1.0;
    double presetRt60Sec = 1.85;
    double preDelayMs    = 20.0;
    double dampScale     = 1.0;

    switch (presetIndex)
    {
        case 1: // Medium Recording Hall
            presetSizeMul = 1.05;
            presetRt60Sec = 1.75;
            preDelayMs    = 22.0;
            dampScale     = 1.0;
            break;
        case 2: // Concert Hall
            presetSizeMul = 1.35;
            presetRt60Sec = 2.75;
            preDelayMs    = 32.0;
            dampScale     = 0.92;
            break;
        case 3: // Scoring Stage
            presetSizeMul = 1.20;
            presetRt60Sec = 2.15;
            preDelayMs    = 26.0;
            dampScale     = 1.05;
            break;
        case 4: // Wide Ambient Space
            presetSizeMul = 1.50;
            presetRt60Sec = 3.50;
            preDelayMs    = 38.0;
            dampScale     = 0.95;
            break;
        case 0: // Open Air Studio
        default:
            presetSizeMul = 0.95;
            presetRt60Sec = 1.65;
            preDelayMs    = 18.0;
            dampScale     = 1.12;
            break;
    }

    const int maxPre = static_cast<int> (revPreDelayLine[0].size()) - 2;
    revPreDelaySamples = juce::jlimit (16, maxPre,
        static_cast<int> (std::round ((preDelayMs * (0.6 + 0.6 * static_cast<double> (sizeNorm))) * 0.001 * currentSampleRate)));

    const double sizeScale = (0.50 + 0.80 * static_cast<double> (sizeNorm)) * presetSizeMul;
    const double rt60 = juce::jmax (0.30, presetRt60Sec * (0.45 + 0.85 * static_cast<double> (sizeNorm)));

    double avgDelaySec = 0.0;
    for (size_t i = 0; i < kFdnSize; ++i)
    {
        const int maxSamples = static_cast<int> (fdnDelayLines[i].size()) - 2;
        const int samples = juce::jlimit (32, maxSamples,
            static_cast<int> (std::round (kBaseDelayMs[i] * sizeScale * 0.001 * currentSampleRate)));
        fdnDelaySamples[i] = samples;
        avgDelaySec += static_cast<double> (samples) / currentSampleRate;

        fdnDampLP[i].setCutoff (currentSampleRate, static_cast<double> (lpHz) * dampScale);
        fdnDampHP[i].setCutoff (currentSampleRate, static_cast<double> (hpHz));
        fdnOutHP[i].setCutoff  (currentSampleRate, static_cast<double> (hpHz));
        fdnOutLP[i].setCutoff  (currentSampleRate, static_cast<double> (lpHz));
        fdnAirShelf[i].setHighShelf (currentSampleRate, 8500.0, 0.707, 1.8);
    }

    avgDelaySec /= static_cast<double> (kFdnSize);
    const double fb = std::pow (10.0, (-3.0 * avgDelaySec) / rt60);
    fdnFeedback = juce::jlimit (0.15, 0.955, fb);

    for (size_t i = 0; i < kNumOutputChannels; ++i)
    {
        const int maxSamples = static_cast<int> (erDelayLines[i].size()) - 2;
        erDelaySamples[i] = juce::jlimit (16, maxSamples,
            static_cast<int> (std::round (kBaseErMs[i] * (0.55 + 0.65 * static_cast<double> (sizeNorm)) * 0.001 * currentSampleRate)));
        erLowPass[i].setCutoff (currentSampleRate, juce::jlimit (3500.0, 18000.0, static_cast<double> (lpHz) * 0.92));
    }
}

void Surround71GainAudioProcessor::updateMasterEqFilters (float lowFreq, float lowGain,
                                                          float midFreq, float midGain, float midQ,
                                                          float highFreq, float highGain)
{
    if (std::abs (lowFreq - lastEqLowFreq) < 0.1f && std::abs (lowGain - lastEqLowGain) < 0.05f
        && std::abs (midFreq - lastEqMidFreq) < 0.1f && std::abs (midGain - lastEqMidGain) < 0.05f
        && std::abs (midQ - lastEqMidQ) < 0.01f
        && std::abs (highFreq - lastEqHighFreq) < 0.1f && std::abs (highGain - lastEqHighGain) < 0.05f)
        return;

    lastEqLowFreq  = lowFreq;
    lastEqLowGain  = lowGain;
    lastEqMidFreq  = midFreq;
    lastEqMidGain  = midGain;
    lastEqMidQ     = midQ;
    lastEqHighFreq = highFreq;
    lastEqHighGain = highGain;

    for (size_t ch = 0; ch < kNumOutputChannels; ++ch)
    {
        eqLowShelf[ch].setLowShelf   (currentSampleRate, static_cast<double> (lowFreq),  0.7071, static_cast<double> (lowGain));
        eqMidPeak[ch].setPeak        (currentSampleRate, static_cast<double> (midFreq),  static_cast<double> (midQ), static_cast<double> (midGain));
        eqHighShelf[ch].setHighShelf (currentSampleRate, static_cast<double> (highFreq), 0.68,   static_cast<double> (highGain));
    }
}

void Surround71GainAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    currentSampleRate = sampleRate;

    inputScratchBuffer.setSize (2, juce::jmax (1, samplesPerBlock), false, true, true);
    wetMixBuffer.setSize (kNumOutputChannels, juce::jmax (1, samplesPerBlock), false, true, true);

    const int maxPreSamples = static_cast<int> (std::ceil (0.12 * sampleRate)) + 16;
    static constexpr std::array<std::array<double, kNumDiffusers>, 2> kDiffuserMs {{
        {{ 4.3, 9.7, 16.1, 23.3 }},
        {{ 5.1, 10.9, 17.3, 24.7 }}
    }};

    for (size_t ch = 0; ch < 2; ++ch)
    {
        revPreDelayLine[ch].assign (static_cast<size_t> (maxPreSamples), 0.0);
        revPreDelayWritePos[ch] = 0;

        for (size_t d = 0; d < kNumDiffusers; ++d)
        {
            const int dSamples = juce::jmax (8, static_cast<int> (std::round (kDiffuserMs[ch][d] * 0.001 * sampleRate)));
            revInputDiffusers[ch][d].prepare (dSamples + 16);
            revInputDiffusers[ch][d].delaySamples = dSamples;
            revInputDiffusers[ch][d].gain = 0.56;
        }
    }

    const int maxFdnSamples = static_cast<int> (std::ceil (0.30 * sampleRate)) + 16;
    for (size_t i = 0; i < kFdnSize; ++i)
    {
        fdnDelayLines[i].assign (static_cast<size_t> (maxFdnSamples), 0.0);
        fdnWritePos[i] = 0;
        fdnDampLP[i].reset();
        fdnDampHP[i].reset();
        fdnOutHP[i].reset();
        fdnOutLP[i].reset();
        fdnAirShelf[i].reset();
    }

    const int maxErSamples = static_cast<int> (std::ceil (0.10 * sampleRate)) + 16;
    for (size_t i = 0; i < kNumOutputChannels; ++i)
    {
        erDelayLines[i].assign (static_cast<size_t> (maxErSamples), 0.0);
        erWritePos[i] = 0;
        erLowPass[i].reset();
        eqLowShelf[i].reset();
        eqMidPeak[i].reset();
        eqHighShelf[i].reset();
        channelPeaks[i].store (0.0f, std::memory_order_relaxed);
    }

    const int maxUpliftDelay = static_cast<int> (std::ceil (0.01 * sampleRate)) + 8;
    upliftDelaySamplesR = juce::jmax (2, static_cast<int> (std::round (0.00042 * sampleRate)));
    for (size_t ch = 0; ch < 2; ++ch)
    {
        upliftMicroDelay[ch].assign (static_cast<size_t> (maxUpliftDelay), 0.0);
        upliftDelayWritePos[ch] = 0;
        upliftMudCarve[ch].reset();
        upliftHarshTame[ch].reset();
        upliftVelvetAir[ch].reset();
        upliftSideAirHP[ch].setCutoff (sampleRate, 320.0);
        upliftSideAirHP[ch].reset();
        distanceAirLP[ch].setCutoff (sampleRate, 19000.0);
        distanceAirLP[ch].reset();
    }

    upliftInRmsEnv = 1e-6;
    upliftOutRmsEnv = 1e-6;
    lastUpliftAmount = -1.0f;
    lastElevationDeg = -999.0f;
    lastReverbPreset = -1;
    lastEqLowGain = -999.0f;

    for (size_t i = 0; i < kNumOutputChannels; ++i)
    {
        channelGainSmoothers[i].reset (sampleRate, kSmoothingSeconds);
        channelGainSmoothers[i].setCurrentAndTargetValue (dbToLinearGain (rawChannelGainParams[i]->load (std::memory_order_relaxed)));

        panWeightLSmoothers[i].reset (sampleRate, kSmoothingSeconds);
        panWeightRSmoothers[i].reset (sampleRate, kSmoothingSeconds);
    }

    masterGainSmoother.reset (sampleRate, kSmoothingSeconds);
    masterGainSmoother.setCurrentAndTargetValue (dbToLinearGain (rawMasterGain->load (std::memory_order_relaxed)));

    reverbWetSmoother.reset (sampleRate, kSmoothingSeconds);
    reverbWetSmoother.setCurrentAndTargetValue (rawReverbOn->load() > 0.5f ? dbToLinearGain (rawReverbGain->load()) : 0.0f);

    reflectionsWetSmoother.reset (sampleRate, kSmoothingSeconds);
    reflectionsWetSmoother.setCurrentAndTargetValue (rawReflectionsOn->load() > 0.5f ? dbToLinearGain (rawReflectionsGain->load()) : 0.0f);

    upliftMixSmoother.reset (sampleRate, kSmoothingSeconds);
    upliftMixSmoother.setCurrentAndTargetValue (rawUpliftOn->load() > 0.5f ? (rawUpliftAmount->load() * 0.01f) : 0.0f);

    distanceGainSmoother.reset (sampleRate, kSmoothingSeconds);
    distanceGainSmoother.setCurrentAndTargetValue (1.0f);

    const int fmt = static_cast<int> (std::round (rawOutputFormat->load()));
    const float az = rawAzimuth->load();
    const float halfSpread = rawStereoWidth->load() * 0.5f;
    std::array<float, kNumOutputChannels> initL {}, initR {};
    computeRingPanGains (fmt, az - halfSpread, initL);
    computeRingPanGains (fmt, az + halfSpread, initR);

    float overlap = 0.0f;
    for (size_t i = 0; i < kNumOutputChannels; ++i)
        overlap += initL[i] * initR[i];
    const float normScale = 1.0f / std::sqrt (1.0f + overlap);

    for (size_t i = 0; i < kNumOutputChannels; ++i)
    {
        panWeightLSmoothers[i].setCurrentAndTargetValue (initL[i] * normScale);
        panWeightRSmoothers[i].setCurrentAndTargetValue (initR[i] * normScale);
    }
}

void Surround71GainAudioProcessor::releaseResources()
{
    inputScratchBuffer.setSize (0, 0);
    wetMixBuffer.setSize (0, 0);
}

void Surround71GainAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer,
                                                 juce::MidiBuffer& midiMessages)
{
    juce::ignoreUnused (midiMessages);
    juce::ScopedNoDenormals noDenormals;

    const int numSamples = buffer.getNumSamples();
    if (numSamples <= 0)
        return;

    auto inBus = getBusBuffer (buffer, true, 0);
    const int inChannels = inBus.getNumChannels();
    if (inChannels <= 0)
    {
        buffer.clear();
        return;
    }

    const bool isBypassed = rawBypass->load (std::memory_order_relaxed) > 0.5f;
    if (isBypassed)
    {
        const int maxChunk = juce::jmax (1, inputScratchBuffer.getNumSamples());
        int offset = 0;
        while (offset < numSamples)
        {
            const int chunk = std::min (maxChunk, numSamples - offset);
            inputScratchBuffer.copyFrom (0, 0, inBus, 0, offset, chunk);
            inputScratchBuffer.copyFrom (1, 0, inBus, inChannels > 1 ? 1 : 0, offset, chunk);

            for (int b = 0; b < getBusCount (false); ++b)
            {
                auto outBus = getBusBuffer (buffer, false, b);
                if (outBus.getNumChannels() == 0)
                    continue;
                if (b < 2)
                    outBus.copyFrom (0, offset, inputScratchBuffer, b, 0, chunk);
                else
                    outBus.clear (offset, chunk);
            }
            offset += chunk;
        }
        return;
    }

    const int formatIndex      = juce::jlimit (0, 5, static_cast<int> (std::round (rawOutputFormat->load (std::memory_order_relaxed))));
    const float azimuthDeg     = rawAzimuth->load (std::memory_order_relaxed);
    const float elevationDeg   = rawElevation->load (std::memory_order_relaxed);
    const float distanceM      = juce::jlimit (0.5f, 12.0f, rawDistance->load (std::memory_order_relaxed));
    const float stereoWidthDeg = rawStereoWidth->load (std::memory_order_relaxed);

    const bool upliftEnabled = rawUpliftOn->load (std::memory_order_relaxed) > 0.5f;
    const float upliftNorm   = upliftEnabled ? (rawUpliftAmount->load (std::memory_order_relaxed) * 0.01f) : 0.0f;

    const bool reverbEnabled   = rawReverbOn->load (std::memory_order_relaxed) > 0.5f;
    const int reverbPreset     = static_cast<int> (std::round (rawReverbPreset->load (std::memory_order_relaxed)));
    const float reverbSizeNorm = rawReverbSize->load (std::memory_order_relaxed) * 0.01f;
    const float reverbHpHz     = rawReverbHighPass->load (std::memory_order_relaxed);
    const float reverbLpHz     = rawReverbLowPass->load (std::memory_order_relaxed);

    const bool reflectionsEnabled = rawReflectionsOn->load (std::memory_order_relaxed) > 0.5f;

    const bool eqEnabled = rawEqOn->load (std::memory_order_relaxed) > 0.5f;
    updateMasterEqFilters (rawEqLowFreq->load (std::memory_order_relaxed),
                           rawEqLowGain->load (std::memory_order_relaxed),
                           rawEqMidFreq->load (std::memory_order_relaxed),
                           rawEqMidGain->load (std::memory_order_relaxed),
                           rawEqMidQ->load (std::memory_order_relaxed),
                           rawEqHighFreq->load (std::memory_order_relaxed),
                           rawEqHighGain->load (std::memory_order_relaxed));

    updateUpliftFilters (upliftNorm, elevationDeg);
    updateReverbAndReflectionFilters (reverbPreset, reverbSizeNorm, reverbHpHz, reverbLpHz);

    const float distGain = juce::jlimit (0.35f, 1.22f, 3.0f / (1.8f + 0.4f * distanceM));
    distanceGainSmoother.setTargetValue (distGain);

    const double airLpHz = juce::jlimit (6500.0, 20000.0, 20000.0 - (static_cast<double> (distanceM) - 0.5) * 900.0);
    distanceAirLP[0].setCutoff (currentSampleRate, airLpHz);
    distanceAirLP[1].setCutoff (currentSampleRate, airLpHz);

    masterGainSmoother.setTargetValue (dbToLinearGain (rawMasterGain->load (std::memory_order_relaxed)));
    upliftMixSmoother.setTargetValue (upliftNorm);
    reverbWetSmoother.setTargetValue (reverbEnabled ? dbToLinearGain (rawReverbGain->load (std::memory_order_relaxed)) : 0.0f);
    reflectionsWetSmoother.setTargetValue (reflectionsEnabled ? dbToLinearGain (rawReflectionsGain->load (std::memory_order_relaxed)) : 0.0f);

    for (size_t i = 0; i < kNumOutputChannels; ++i)
        channelGainSmoothers[i].setTargetValue (dbToLinearGain (rawChannelGainParams[i]->load (std::memory_order_relaxed)));

    std::array<float, kNumOutputChannels> targetPanL {}, targetPanR {};
    const float halfSpread = stereoWidthDeg * 0.5f;
    computeRingPanGains (formatIndex, azimuthDeg - halfSpread, targetPanL);
    computeRingPanGains (formatIndex, azimuthDeg + halfSpread, targetPanR);

    float overlap = 0.0f;
    for (size_t i = 0; i < kNumOutputChannels; ++i)
        overlap += targetPanL[i] * targetPanR[i];
    const float normScale = 1.0f / std::sqrt (1.0f + juce::jmax (0.0f, overlap));

    for (size_t i = 0; i < kNumOutputChannels; ++i)
    {
        panWeightLSmoothers[i].setTargetValue (targetPanL[i] * normScale);
        panWeightRSmoothers[i].setTargetValue (targetPanR[i] * normScale);
    }

    const bool isStereoOutputFallback = (getBusCount (false) >= 1 && getBusBuffer (buffer, false, 0).getNumChannels() == 2);
    const int maxChunk = juce::jmax (1, inputScratchBuffer.getNumSamples());
    const double rmsAlpha = 1.0 - std::exp (-1.0 / (0.08 * currentSampleRate));

    std::array<float, kNumOutputChannels> blockPeaks {};

    int offset = 0;
    while (offset < numSamples)
    {
        const int chunk = std::min (maxChunk, numSamples - offset);

        inputScratchBuffer.copyFrom (0, 0, inBus, 0, offset, chunk);
        inputScratchBuffer.copyFrom (1, 0, inBus, inChannels > 1 ? 1 : 0, offset, chunk);

        float* dryL = inputScratchBuffer.getWritePointer (0);
        float* dryR = inputScratchBuffer.getWritePointer (1);

        // 1. Harshness-Free Vertical Uplift Engine (with True Auto-Gain RMS Matching)
        for (int n = 0; n < chunk; ++n)
        {
            const double uMix = static_cast<double> (upliftMixSmoother.getNextValue());
            const double dGain = static_cast<double> (distanceGainSmoother.getNextValue());

            double sL = static_cast<double> (dryL[n]);
            double sR = static_cast<double> (dryR[n]);

            const int dLen = static_cast<int> (upliftMicroDelay[1].size());
            const int wpR = upliftDelayWritePos[1];
            const int rpR = (wpR - upliftDelaySamplesR + dLen) % dLen;
            const double delayedR = upliftMicroDelay[1][static_cast<size_t> (rpR)];
            upliftMicroDelay[1][static_cast<size_t> (wpR)] = sR;
            upliftDelayWritePos[1] = (wpR + 1) % dLen;

            if (uMix > 0.0001)
            {
                const double inEnergy = 0.5 * (sL * sL + sR * sR);
                upliftInRmsEnv += rmsAlpha * (inEnergy - upliftInRmsEnv);

                double upL = upliftVelvetAir[0].process (upliftHarshTame[0].process (upliftMudCarve[0].process (sL)));
                double upR = upliftVelvetAir[1].process (upliftHarshTame[1].process (upliftMudCarve[1].process (sR)));

                const double mid = 0.5 * (upL + upR);
                const double side = 0.5 * (upL - upR);
                const double sideAir = upliftSideAirHP[0].processHighPass (side);
                const double openSide = side + sideAir * (0.18 * uMix);

                upL = mid + openSide;
                upR = (mid - openSide) * (1.0 - 0.14 * uMix) + delayedR * (0.14 * uMix);

                const double blendedL = sL + uMix * (upL - sL);
                const double blendedR = sR + uMix * (upR - sR);

                const double outEnergy = 0.5 * (blendedL * blendedL + blendedR * blendedR);
                upliftOutRmsEnv += rmsAlpha * (outEnergy - upliftOutRmsEnv);

                const double autoGain = juce::jlimit (0.75, 1.25, std::sqrt ((upliftInRmsEnv + 1e-12) / (upliftOutRmsEnv + 1e-12)));
                sL = blendedL * autoGain;
                sR = blendedR * autoGain;
            }

            dryL[n] = static_cast<float> (distanceAirLP[0].processLowPass (sL) * dGain);
            dryR[n] = static_cast<float> (distanceAirLP[1].processLowPass (sR) * dGain);
        }

        // 2. Stable 360° Spatializer + Early Reflections + Lush Open FDN Reverb + Pro 3-Band EQ
        for (int n = 0; n < chunk; ++n)
        {
            const double xL = static_cast<double> (dryL[n]);
            const double xR = static_cast<double> (dryR[n]);
            const double monoSum = 0.5 * (xL + xR);

            const double revWet = static_cast<double> (reverbWetSmoother.getNextValue());
            const double erWet  = static_cast<double> (reflectionsWetSmoother.getNextValue());
            const double mGain  = static_cast<double> (masterGainSmoother.getNextValue());

            std::array<double, kNumOutputChannels> panned {};

            for (size_t ch = 0; ch < kNumOutputChannels; ++ch)
            {
                const double wL = static_cast<double> (panWeightLSmoothers[ch].getNextValue());
                const double wR = static_cast<double> (panWeightRSmoothers[ch].getNextValue());
                panned[ch] = xL * wL + xR * wR;
            }

            if (formatIndex >= 3)
                panned[3] = monoSum;

            std::array<double, kNumOutputChannels> erOut {};
            if (erWet > 0.0001)
            {
                for (size_t ch = 0; ch < kNumOutputChannels; ++ch)
                {
                    auto& line = erDelayLines[ch];
                    const int len = static_cast<int> (line.size());
                    const int wp = erWritePos[ch];
                    const int rp = (wp - erDelaySamples[ch] + len) % len;
                    const double delayed = erLowPass[ch].processLowPass (line[static_cast<size_t> (rp)]);
                    const double feed = (ch % 2 == 0) ? (0.65 * panned[ch] + 0.35 * xL)
                                                      : (0.65 * panned[ch] + 0.35 * xR);
                    line[static_cast<size_t> (wp)] = feed;
                    erWritePos[ch] = (wp + 1) % len;
                    erOut[ch] = delayed * erWet;
                }
            }

            std::array<double, kNumOutputChannels> revOut {};
            if (revWet > 0.0001)
            {
                std::array<double, 2> diffIn {{ xL, xR }};
                std::array<double, 2> diffOut {};
                for (size_t ch = 0; ch < 2; ++ch)
                {
                    auto& pLine = revPreDelayLine[ch];
                    const int pLen = static_cast<int> (pLine.size());
                    const int pWp = revPreDelayWritePos[ch];
                    const int pRp = (pWp - revPreDelaySamples + pLen) % pLen;
                    double sig = pLine[static_cast<size_t> (pRp)];
                    pLine[static_cast<size_t> (pWp)] = diffIn[ch];
                    revPreDelayWritePos[ch] = (pWp + 1) % pLen;

                    for (size_t d = 0; d < kNumDiffusers; ++d)
                        sig = revInputDiffusers[ch][d].process (sig);

                    diffOut[ch] = sig;
                }

                std::array<double, kFdnSize> dOut {};
                for (size_t i = 0; i < kFdnSize; ++i)
                {
                    auto& line = fdnDelayLines[i];
                    const int len = static_cast<int> (line.size());
                    const int rp = (fdnWritePos[i] - fdnDelaySamples[i] + len) % len;
                    double y = line[static_cast<size_t> (rp)];
                    y = fdnDampLP[i].processLowPass (y);
                    y = fdnDampHP[i].processHighPass (y);
                    dOut[i] = y;
                }

                auto hadamardStep = [] (double a, double b, double& outA, double& outB) noexcept
                {
                    outA = a + b;
                    outB = a - b;
                };

                std::array<double, kFdnSize> h1 {}, h2 {}, h3 {};
                for (size_t i = 0; i < 8; i += 2) hadamardStep (dOut[i], dOut[i + 1], h1[i], h1[i + 1]);
                for (size_t i = 0; i < 8; i += 4)
                {
                    hadamardStep (h1[i],     h1[i + 2], h2[i],     h2[i + 2]);
                    hadamardStep (h1[i + 1], h1[i + 3], h2[i + 1], h2[i + 3]);
                }
                for (size_t i = 0; i < 4; ++i) hadamardStep (h2[i], h2[i + 4], h3[i], h3[i + 4]);

                constexpr double invSqrt8 = 0.3535533905932738;
                for (size_t i = 0; i < kFdnSize; ++i)
                {
                    const double diffusedStereo = (i % 2 == 0) ? diffOut[0] : diffOut[1];
                    const double crossDiffused  = (i % 2 == 0) ? diffOut[1] : diffOut[0];
                    const double inj = (i == 3) ? 0.0 : (0.38 * diffusedStereo + 0.14 * crossDiffused + 0.18 * panned[i]);

                    const double nextSample = inj + (h3[i] * invSqrt8) * fdnFeedback;
                    auto& line = fdnDelayLines[i];
                    line[static_cast<size_t> (fdnWritePos[i])] = nextSample;
                    fdnWritePos[i] = (fdnWritePos[i] + 1) % static_cast<int> (line.size());

                    double wet = fdnOutLP[i].processLowPass (fdnOutHP[i].processHighPass (dOut[i]));
                    wet = fdnAirShelf[i].process (wet);
                    revOut[i] = wet * revWet * 1.15;
                }
            }

            for (size_t ch = 0; ch < kNumOutputChannels; ++ch)
            {
                const double chGain = static_cast<double> (channelGainSmoothers[ch].getNextValue());

                bool channelActiveInFormat = true;
                if (formatIndex == 0 && ch > 0)      channelActiveInFormat = false;
                else if (formatIndex == 1 && ch > 1) channelActiveInFormat = false;
                else if (formatIndex == 2 && ch > 3) channelActiveInFormat = false;
                else if (formatIndex == 3 && ch > 5) channelActiveInFormat = false;

                double sample = 0.0;
                if (channelActiveInFormat)
                {
                    const double wetSum = (ch == 3 && formatIndex >= 3) ? 0.0 : (erOut[ch] + revOut[ch]);
                    sample = panned[ch] + wetSum;

                    if (eqEnabled && ! (ch == 3 && formatIndex >= 3))
                    {
                        sample = eqLowShelf[ch].process (sample);
                        sample = eqMidPeak[ch].process (sample);
                        sample = eqHighShelf[ch].process (sample);
                    }

                    sample *= chGain * mGain;

                    if (std::abs (sample) > 0.91)
                        sample = std::tanh (sample * 0.91) / 0.91;
                }

                const float outF = static_cast<float> (sample);
                wetMixBuffer.setSample (static_cast<int> (ch), n, outF);
                blockPeaks[ch] = std::max (blockPeaks[ch], std::abs (outF));
            }
        }

        if (isStereoOutputFallback)
        {
            auto outBus = getBusBuffer (buffer, false, 0);
            outBus.copyFrom (0, offset, wetMixBuffer, 0, 0, chunk);
            outBus.copyFrom (1, offset, wetMixBuffer, 1, 0, chunk);
        }
        else
        {
            const int numOutBuses = std::min (kNumOutputChannels, getBusCount (false));
            for (int b = 0; b < numOutBuses; ++b)
            {
                auto outBus = getBusBuffer (buffer, false, b);
                if (outBus.getNumChannels() > 0)
                    outBus.copyFrom (0, offset, wetMixBuffer, b, 0, chunk);
            }
        }

        offset += chunk;
    }

    for (size_t i = 0; i < kNumOutputChannels; ++i)
        channelPeaks[i].store (blockPeaks[i], std::memory_order_relaxed);
}

bool Surround71GainAudioProcessor::hasEditor() const { return true; }

juce::AudioProcessorEditor* Surround71GainAudioProcessor::createEditor()
{
    return new Surround71GainAudioProcessorEditor (*this);
}

const juce::String Surround71GainAudioProcessor::getName() const
{
   #ifdef JucePlugin_Name
    return JucePlugin_Name;
   #else
    return "My71Surround";
   #endif
}

bool Surround71GainAudioProcessor::acceptsMidi() const      { return false; }
bool Surround71GainAudioProcessor::producesMidi() const     { return false; }
bool Surround71GainAudioProcessor::isMidiEffect() const     { return false; }
double Surround71GainAudioProcessor::getTailLengthSeconds() const { return 3.0; }
int Surround71GainAudioProcessor::getNumPrograms()         { return 1; }
int Surround71GainAudioProcessor::getCurrentProgram()      { return 0; }
void Surround71GainAudioProcessor::setCurrentProgram (int index) { juce::ignoreUnused (index); }
const juce::String Surround71GainAudioProcessor::getProgramName (int index) { juce::ignoreUnused (index); return {}; }
void Surround71GainAudioProcessor::changeProgramName (int index, const juce::String& newName) { juce::ignoreUnused (index, newName); }

void Surround71GainAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    const auto state = apvts.copyState();
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void Surround71GainAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xmlState = getXmlFromBinary (data, sizeInBytes))
        if (xmlState->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xmlState));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new Surround71GainAudioProcessor();
}
