#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_dsp/juce_dsp.h>
#include <atomic>
#include <memory>
#include <vector>

class StickkyChopAudioProcessor : public juce::AudioProcessor
{
public:
    StickkyChopAudioProcessor();
    ~StickkyChopAudioProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Stickky Chop"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.5; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;

    enum class EngineTab { Stutter = 0, Riser = 1 };
    void setEngineTab (EngineTab t) noexcept;
    EngineTab getEngineTab() const noexcept;

    void setRecording (bool shouldRecord);
    bool isRecording() const noexcept { return recording.load(); }
    void setPreviewing (bool shouldPreview);
    bool isPreviewing() const noexcept { return previewing.load(); }
    void stopAll();
    bool hasCapturedAudio() const noexcept { return capturedLength.load() > 0; }

    const juce::AudioBuffer<float>& getCapturedBuffer() const noexcept { return captureBuffer; }
    const juce::AudioBuffer<float>& getRenderedBuffer() const noexcept { return renderedBuffer; }
    int getCapturedLength() const noexcept { return capturedLength.load(); }
    double getPlayheadNorm() const noexcept;

    double getEffectiveBpm() const noexcept { return effectiveBpm.load(); }
    int getRateDenominator() const noexcept;

    void setSelection (double startNorm, double endNorm);
    double getSelStart() const noexcept { return selStartNorm.load(); }
    double getSelEnd() const noexcept { return selEndNorm.load(); }

    void rebuildRenderedSlice();
    juce::File exportSelectionToTempWav();

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    double currentSampleRate = 44100.0;

    juce::AudioBuffer<float> captureBuffer;
    juce::AudioBuffer<float> renderedBuffer;
    std::vector<float> captureWriteL, captureWriteR;
    std::atomic<int> capturedLength { 0 };
    std::atomic<bool> recording { false };
    std::atomic<bool> previewing { false };
    std::atomic<bool> pendingFinalizeCapture { false };
    std::atomic<bool> renderDirty { true };

    std::atomic<double> effectiveBpm { 142.0 };
    std::atomic<double> selStartNorm { 0.25 };
    std::atomic<double> selEndNorm { 0.55 };

    double previewPos = 0.0;

    void finalizeCapture();
    void renderChopBuffer (juce::AudioBuffer<float>& dst, double bpm) const;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (StickkyChopAudioProcessor)
};