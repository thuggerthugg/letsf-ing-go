#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <cmath>

juce::AudioProcessorValueTreeState::ParameterLayout StickkyChopAudioProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    params.push_back (std::make_unique<juce::AudioParameterChoice> (
        "tab", "Mode Tab", juce::StringArray { "STUTTER", "RISER" }, 0));
    params.push_back (std::make_unique<juce::AudioParameterBool> (
        "autoSync", "Sync Auto", true));
    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        "bpm", "BPM", juce::NormalisableRange<float> (60.0f, 220.0f, 1.0f), 142.0f));
    params.push_back (std::make_unique<juce::AudioParameterChoice> (
        "chopMode", "Chop Mode", juce::StringArray { "USE ONLY", "WITH BEAT", "BEFORE / AFTER" }, 0));

    params.push_back (std::make_unique<juce::AudioParameterInt> ("repeats", "Repeats", 1, 32, 8));
    params.push_back (std::make_unique<juce::AudioParameterChoice> (
        "rate", "Rate", juce::StringArray { "1/4", "1/8", "1/16", "1/32", "1/64", "1/2" }, 1));
    params.push_back (std::make_unique<juce::AudioParameterFloat> ("fadeIn", "Fade In", 0.0f, 1.0f, 0.10f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> ("pan", "Pan", -1.0f, 1.0f, 0.0f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> ("amount", "Amount", 0.0f, 1.0f, 0.80f));

    params.push_back (std::make_unique<juce::AudioParameterFloat> ("riseLen", "Rise Length", 0.05f, 1.0f, 0.60f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> ("riseShape", "Rise Shape", 0.0f, 1.0f, 0.65f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> ("riseAmt", "Rise Amount", 0.0f, 1.0f, 0.85f));

    params.push_back (std::make_unique<juce::AudioParameterBool> ("phoneEn", "Phone On", false));
    params.push_back (std::make_unique<juce::AudioParameterFloat> ("phoneTone", "Phone Tone", 0.0f, 1.0f, 0.55f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> ("phoneMix", "Phone Mix", 0.0f, 1.0f, 0.85f));

    params.push_back (std::make_unique<juce::AudioParameterBool> ("chorusEn", "Chorus On", false));
    params.push_back (std::make_unique<juce::AudioParameterFloat> ("chorusDepth", "Chorus Depth", 0.0f, 1.0f, 0.55f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> ("chorusMix", "Chorus Mix", 0.0f, 1.0f, 0.65f));

    params.push_back (std::make_unique<juce::AudioParameterBool> ("revEn", "Reverse On", false));
    params.push_back (std::make_unique<juce::AudioParameterFloat> ("revLen", "Reverse Length", 0.0f, 1.0f, 0.70f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> ("revLvl", "Reverse Level", 0.0f, 1.0f, 0.80f));

    params.push_back (std::make_unique<juce::AudioParameterBool> ("tremEn", "Tremolo On", false));
    params.push_back (std::make_unique<juce::AudioParameterFloat> ("tremRate", "Tremolo Rate", 0.0f, 1.0f, 0.55f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> ("tremDepth", "Tremolo Depth", 0.0f, 1.0f, 0.75f));

    params.push_back (std::make_unique<juce::AudioParameterBool> ("tapeEn", "Tape Stop On", false));
    params.push_back (std::make_unique<juce::AudioParameterFloat> ("tapeDive", "Tape Dive", 0.0f, 1.0f, 0.65f));

    return { params.begin(), params.end() };
}

StickkyChopAudioProcessor::StickkyChopAudioProcessor()
    : AudioProcessor (BusesProperties().withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "StickkyChopParams", createParameterLayout())
{
}

bool StickkyChopAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& mainIn  = layouts.getMainInputChannelSet();
    const auto& mainOut = layouts.getMainOutputChannelSet();
    if (mainOut != juce::AudioChannelSet::mono() && mainOut != juce::AudioChannelSet::stereo())
        return false;
    return mainIn == mainOut;
}

void StickkyChopAudioProcessor::prepareToPlay (double sampleRate, int)
{
    currentSampleRate = sampleRate > 0.0 ? sampleRate : 44100.0;
    const int maxCapture = (int) (currentSampleRate * 16.0);
    captureBuffer.setSize (2, maxCapture);
    captureBuffer.clear();
    renderedBuffer.setSize (2, maxCapture);
    renderedBuffer.clear();
    captureWriteL.reserve ((size_t) maxCapture);
    captureWriteR.reserve ((size_t) maxCapture);
}

StickkyChopAudioProcessor::EngineTab StickkyChopAudioProcessor::getEngineTab() const noexcept
{
    return (int) apvts.getRawParameterValue ("tab")->load() == 1 ? EngineTab::Riser : EngineTab::Stutter;
}

void StickkyChopAudioProcessor::setEngineTab (EngineTab t) noexcept
{
    if (auto* p = dynamic_cast<juce::AudioParameterChoice*> (apvts.getParameter ("tab")))
        *p = (int) t;
    renderDirty.store (true);
}

int StickkyChopAudioProcessor::getRateDenominator() const noexcept
{
    static constexpr int denoms[6] = { 4, 8, 16, 32, 64, 2 };
    const int idx = juce::jlimit (0, 5, (int) apvts.getRawParameterValue ("rate")->load());
    return denoms[idx];
}

double StickkyChopAudioProcessor::getPlayheadNorm() const noexcept
{
    const int len = capturedLength.load();
    if (len <= 0) return 0.0;
    const double start = selStartNorm.load();
    const double end   = selEndNorm.load();
    const double span  = juce::jmax (0.01, end - start);
    return juce::jlimit (0.0, 1.0, start + (previewPos / (double) len) * span);
}

void StickkyChopAudioProcessor::setRecording (bool shouldRecord)
{
    if (shouldRecord)
    {
        previewing.store (false);
        captureWriteL.clear();
        captureWriteR.clear();
        recording.store (true);
    }
    else if (recording.exchange (false))
    {
        pendingFinalizeCapture.store (true);
    }
}

void StickkyChopAudioProcessor::setPreviewing (bool shouldPreview)
{
    if (shouldPreview && recording.exchange (false))
        pendingFinalizeCapture.store (true);

    if (shouldPreview && capturedLength.load() > 0)
    {
        rebuildRenderedSlice();
        previewPos = 0.0;
        previewing.store (true);
    }
    else
    {
        previewing.store (false);
    }
}

void StickkyChopAudioProcessor::stopAll()
{
    if (recording.exchange (false))
        pendingFinalizeCapture.store (true);
    previewing.store (false);
    previewPos = 0.0;
}

void StickkyChopAudioProcessor::setSelection (double startNorm, double endNorm)
{
    auto a = juce::jlimit (0.0, 1.0, startNorm);
    auto b = juce::jlimit (0.0, 1.0, endNorm);
    if (b < a) std::swap (a, b);
    if (b - a < 0.03) b = juce::jmin (1.0, a + 0.03);
    selStartNorm.store (a);
    selEndNorm.store (b);
    renderDirty.store (true);
}

void StickkyChopAudioProcessor::finalizeCapture()
{
    if (! pendingFinalizeCapture.exchange (false))
        return;

    const int n = (int) captureWriteL.size();
    if (n <= 0)
    {
        capturedLength.store (0);
        return;
    }

    const int clamped = juce::jmin (n, captureBuffer.getNumSamples());
    captureBuffer.clear();
    captureBuffer.copyFrom (0, 0, captureWriteL.data(), clamped);
    captureBuffer.copyFrom (1, 0, captureWriteR.data(), clamped);
    capturedLength.store (clamped);
    previewPos = 0.0;
    renderChopBuffer (renderedBuffer, effectiveBpm.load());
    renderDirty.store (false);
}

void StickkyChopAudioProcessor::rebuildRenderedSlice()
{
    if (capturedLength.load() <= 0) return;
    renderChopBuffer (renderedBuffer, effectiveBpm.load());
    renderDirty.store (false);
}

void StickkyChopAudioProcessor::renderChopBuffer (juce::AudioBuffer<float>& dst, double bpm) const
{
    const int capLen = capturedLength.load();
    if (capLen <= 0) return;

    dst.setSize (2, capLen, false, false, true);
    dst.copyFrom (0, 0, captureBuffer, 0, 0, capLen);
    dst.copyFrom (1, 0, captureBuffer, 1, 0, capLen);

    const int selStart = juce::jlimit (0, capLen - 1, (int) (selStartNorm.load() * capLen));
    const int selEnd   = juce::jlimit (selStart + 64, capLen, (int) (selEndNorm.load() * capLen));
    const int selLen   = selEnd - selStart;

    const bool isRiser = getEngineTab() == EngineTab::Riser;
    const int chopMode = (int) apvts.getRawParameterValue ("chopMode")->load();
    const int reps     = juce::jmax (1, (int) apvts.getRawParameterValue ("repeats")->load());
    const float fadeIn = apvts.getRawParameterValue ("fadeIn")->load();
    const float panVal = apvts.getRawParameterValue ("pan")->load();
    const float amount = apvts.getRawParameterValue ("amount")->load();

    const float riseLen   = apvts.getRawParameterValue ("riseLen")->load();
    const float riseShape = apvts.getRawParameterValue ("riseShape")->load();
    const float riseAmt   = apvts.getRawParameterValue ("riseAmt")->load();

    const double safeBpm  = juce::jmax (60.0, bpm);
    const double stepSamp = juce::jmax (128.0, ((4.0 / (double) getRateDenominator()) / (safeBpm / 60.0)) * currentSampleRate);

    juce::AudioBuffer<float> slice (2, selLen);
    slice.copyFrom (0, 0, captureBuffer, 0, selStart, selLen);
    slice.copyFrom (1, 0, captureBuffer, 1, selStart, selLen);

    // 1. Reverse selected slice if enabled (true slice reversal, not a delay loop)
    if (apvts.getRawParameterValue ("revEn")->load() > 0.5f)
    {
        const float revLen = apvts.getRawParameterValue ("revLen")->load();
        const float revLvl = apvts.getRawParameterValue ("revLvl")->load();
        const int revSamples = juce::jlimit (64, selLen, (int) (selLen * (0.25f + 0.75f * revLen)));
        const int revStart   = selLen - revSamples;
        for (int ch = 0; ch < 2; ++ch)
        {
            auto* d = slice.getWritePointer (ch);
            for (int i = 0; i < revSamples / 2; ++i)
            {
                const float revSample = d[revStart + revSamples - 1 - i];
                const float origSample = d[revStart + i];
                d[revStart + i] = origSample * (1.0f - revLvl) + revSample * revLvl;
                d[revStart + revSamples - 1 - i] = origSample * revLvl + revSample * (1.0f - revLvl);
            }
        }
    }

    // 2. Stutter or Riser shaping
    juce::AudioBuffer<float> shaped (2, selLen);
    shaped.clear();
    const int chunkLen = juce::jmax (64, (int) juce::jmin ((double) selLen, stepSamp));

    for (int i = 0; i < selLen; ++i)
    {
        float env = 1.0f;
        int srcIdx = i;

        if (isRiser)
        {
            const float rSpan = juce::jmax (64.0f, selLen * riseLen);
            const float p = juce::jlimit (0.0f, 1.0f, (float) i / rSpan);
            const float curve = std::pow (p, 0.45f + riseShape * 2.2f);
            env = (1.0f - riseAmt) + riseAmt * curve;
            srcIdx = juce::jlimit (0, selLen - 1, (int) ((double) i * (0.35 + 0.65 * curve)));
        }
        else if (amount > 0.01f)
        {
            const int repIdx = (i / chunkLen) % reps;
            const int localPos = i % chunkLen;
            const int base = (repIdx * chunkLen) % selLen;
            srcIdx = (base + localPos) % selLen;

            const float fadeSamp = juce::jmax (1.0f, chunkLen * (0.04f + fadeIn * 0.45f));
            const float fEnv = juce::jlimit (0.0f, 1.0f, (float) localPos / fadeSamp);
            env = (1.0f - amount) + amount * fEnv;
        }

        for (int ch = 0; ch < 2; ++ch)
            shaped.setSample (ch, i, slice.getSample (ch, srcIdx) * env);
    }

    // 3. Tape stop pitch/rate dive on tail
    if (apvts.getRawParameterValue ("tapeEn")->load() > 0.5f)
    {
        const float dive = apvts.getRawParameterValue ("tapeDive")->load();
        juce::AudioBuffer<float> taped (2, selLen);
        double readPos = 0.0;
        double rate = 1.0;
        for (int i = 0; i < selLen; ++i)
        {
            const float t = (float) i / (float) juce::jmax (1, selLen - 1);
            if (t > 0.55f)
                rate = juce::jmax (0.08, rate - dive * 0.00018);
            const int i0 = juce::jlimit (0, selLen - 1, (int) readPos);
            const int i1 = juce::jmin (selLen - 1, i0 + 1);
            const float frac = (float) (readPos - (double) i0);
            for (int ch = 0; ch < 2; ++ch)
            {
                const float s = shaped.getSample (ch, i0) + frac * (shaped.getSample (ch, i1) - shaped.getSample (ch, i0));
                taped.setSample (ch, i, s);
            }
            readPos += rate;
        }
        shaped = std::move (taped);
    }

    // 4. Phone (bandpass + saturation)
    if (apvts.getRawParameterValue ("phoneEn")->load() > 0.5f)
    {
        const float tone = apvts.getRawParameterValue ("phoneTone")->load();
        const float mix  = apvts.getRawParameterValue ("phoneMix")->load();
        juce::dsp::StateVariableTPTFilter<float> bpL, bpR;
        juce::dsp::ProcessSpec spec { currentSampleRate, (juce::uint32) selLen, 1 };
        bpL.prepare (spec); bpR.prepare (spec);
        bpL.setType (juce::dsp::StateVariableTPTFilterType::bandpass);
        bpR.setType (juce::dsp::StateVariableTPTFilterType::bandpass);
        bpL.setResonance (1.7f); bpR.setResonance (1.7f);
        const float freq = juce::jmap (tone, 0.0f, 1.0f, 420.0f, 2900.0f);
        bpL.setCutoffFrequency (freq); bpR.setCutoffFrequency (freq);

        auto* dL = shaped.getWritePointer (0);
        auto* dR = shaped.getWritePointer (1);
        for (int i = 0; i < selLen; ++i)
        {
            const float wL = std::tanh (bpL.processSample (0, dL[i]) * 2.8f);
            const float wR = std::tanh (bpR.processSample (0, dR[i]) * 2.8f);
            dL[i] = dL[i] * (1.0f - mix) + wL * mix;
            dR[i] = dR[i] * (1.0f - mix) + wR * mix;
        }
    }

    // 5. Chorus (stereo modulated delay)
    if (apvts.getRawParameterValue ("chorusEn")->load() > 0.5f)
    {
        const float depth = apvts.getRawParameterValue ("chorusDepth")->load();
        const float mix   = apvts.getRawParameterValue ("chorusMix")->load();
        const int maxD = (int) (currentSampleRate * 0.06) + 8;
        juce::AudioBuffer<float> dBuf (2, maxD);
        dBuf.clear();
        auto* dL = shaped.getWritePointer (0);
        auto* dR = shaped.getWritePointer (1);
        double phase = 0.0;
        for (int i = 0; i < selLen; ++i)
        {
            dBuf.setSample (0, i % maxD, dL[i]);
            dBuf.setSample (1, i % maxD, dR[i]);
            const float modL = 0.5f + 0.5f * std::sin ((float) phase);
            const float modR = 0.5f + 0.5f * std::sin ((float) phase + 1.5708f);
            phase += 2.0 * juce::MathConstants<double>::pi * 2.2 / currentSampleRate;
            const int delL = juce::jlimit (1, maxD - 1, (int) ((0.010f + depth * 0.025f * modL) * currentSampleRate));
            const int delR = juce::jlimit (1, maxD - 1, (int) ((0.014f + depth * 0.025f * modR) * currentSampleRate));
            const float cL = dBuf.getSample (0, (i - delL + maxD) % maxD);
            const float cR = dBuf.getSample (1, (i - delR + maxD) % maxD);
            dL[i] = dL[i] * (1.0f - mix) + cL * mix;
            dR[i] = dR[i] * (1.0f - mix) + cR * mix;
        }
    }

    // 6. Tremolo
    if (apvts.getRawParameterValue ("tremEn")->load() > 0.5f)
    {
        const float rateHz = juce::jmap (apvts.getRawParameterValue ("tremRate")->load(), 0.0f, 1.0f, 1.5f, 16.0f);
        const float depth  = apvts.getRawParameterValue ("tremDepth")->load();
        auto* dL = shaped.getWritePointer (0);
        auto* dR = shaped.getWritePointer (1);
        double phase = 0.0;
        for (int i = 0; i < selLen; ++i)
        {
            const float mod = 1.0f - depth * (0.5f + 0.5f * std::sin ((float) phase));
            phase += 2.0 * juce::MathConstants<double>::pi * rateHz / currentSampleRate;
            dL[i] *= mod;
            dR[i] *= mod;
        }
    }

    // 7. Pan
    const float gL = std::cos ((panVal + 1.0f) * 0.25f * juce::MathConstants<float>::pi);
    const float gR = std::sin ((panVal + 1.0f) * 0.25f * juce::MathConstants<float>::pi);

    const float dryBlend = (chopMode == 0) ? 0.0f : (chopMode == 1 ? 0.35f : 0.20f);
    for (int i = 0; i < selLen; ++i)
    {
        const float dryL = captureBuffer.getSample (0, selStart + i);
        const float dryR = captureBuffer.getSample (1, selStart + i);
        dst.setSample (0, selStart + i, (dryL * dryBlend + shaped.getSample (0, i) * (1.0f - dryBlend * 0.5f)) * gL);
        dst.setSample (1, selStart + i, (dryR * dryBlend + shaped.getSample (1, i) * (1.0f - dryBlend * 0.5f)) * gR);
    }
}

void StickkyChopAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    double bpm = (double) apvts.getRawParameterValue ("bpm")->load();
    if (apvts.getRawParameterValue ("autoSync")->load() > 0.5f)
    {
        if (auto* ph = getPlayHead())
            if (auto pos = ph->getPosition())
                if (pos->getBpm().hasValue() && *pos->getBpm() > 20.0)
                    bpm = *pos->getBpm();
    }
    effectiveBpm.store (bpm);

    finalizeCapture();

    if (renderDirty.exchange (false) && capturedLength.load() > 0)
        renderChopBuffer (renderedBuffer, bpm);

    const int numSamples = buffer.getNumSamples();
    const int numCh = buffer.getNumChannels();
    auto* outL = buffer.getWritePointer (0);
    auto* outR = numCh > 1 ? buffer.getWritePointer (1) : nullptr;

    if (recording.load())
    {
        const int maxCap = captureBuffer.getNumSamples();
        for (int i = 0; i < numSamples && (int) captureWriteL.size() < maxCap; ++i)
        {
            captureWriteL.push_back (outL[i]);
            captureWriteR.push_back (outR != nullptr ? outR[i] : outL[i]);
        }
    }

    const int capLen = capturedLength.load();
    if (previewing.load() && capLen > 0)
    {
        const int selStart = juce::jlimit (0, capLen - 1, (int) (selStartNorm.load() * capLen));
        const int selEnd   = juce::jlimit (selStart + 1, capLen, (int) (selEndNorm.load() * capLen));
        const int selLen   = selEnd - selStart;

        for (int i = 0; i < numSamples; ++i)
        {
            const int idx = selStart + ((int) previewPos % selLen);
            outL[i] = renderedBuffer.getSample (0, idx);
            if (outR != nullptr)
                outR[i] = renderedBuffer.getSample (1, idx);

            previewPos += 1.0;
            if (previewPos >= (double) selLen)
                previewPos = 0.0;
        }
    }
}

juce::File StickkyChopAudioProcessor::exportSelectionToTempWav()
{
    const int len = capturedLength.load();
    auto tempFile = juce::File::getSpecialLocation (juce::File::tempDirectory)
                        .getChildFile ("StickkyChop_Chop.wav");
    if (len <= 0) return tempFile;

    rebuildRenderedSlice();

    const int selStart = juce::jlimit (0, len - 1, (int) (selStartNorm.load() * len));
    const int selEnd   = juce::jlimit (selStart + 1, len, (int) (selEndNorm.load() * len));
    const int sliceLen = selEnd - selStart;

    tempFile.deleteFile();
    juce::WavAudioFormat wavFormat;
    if (auto stream = tempFile.createOutputStream())
    {
        std::unique_ptr<juce::AudioFormatWriter> writer (
            wavFormat.createWriterFor (stream.get(), currentSampleRate, 2, 24, {}, 0));
        if (writer != nullptr)
        {
            stream.release();
            juce::AudioBuffer<float> slice (2, sliceLen);
            slice.copyFrom (0, 0, renderedBuffer, 0, selStart, sliceLen);
            slice.copyFrom (1, 0, renderedBuffer, 1, selStart, sliceLen);
            writer->writeFromAudioSampleBuffer (slice, 0, sliceLen);
        }
    }
    return tempFile;
}

void StickkyChopAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("selStart", selStartNorm.load(), nullptr);
    state.setProperty ("selEnd", selEndNorm.load(), nullptr);
    juce::MemoryOutputStream mos (destData, true);
    state.writeToStream (mos);
}

void StickkyChopAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    auto state = juce::ValueTree::readFromData (data, (size_t) sizeInBytes);
    if (! state.isValid()) return;
    apvts.replaceState (state);
    selStartNorm.store ((double) state.getProperty ("selStart", 0.25));
    selEndNorm.store ((double) state.getProperty ("selEnd", 0.55));
    renderDirty.store (true);
}

juce::AudioProcessorEditor* StickkyChopAudioProcessor::createEditor()
{
    return new StickkyChopAudioProcessorEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new StickkyChopAudioProcessor();
}
