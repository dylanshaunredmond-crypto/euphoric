#include <JuceHeader.h>

// Octave-up shimmer: two crossfaded read heads moving at double speed
struct OctaveUp {
    std::vector<float> buf; int w = 0; float phase = 0, win = 2048;
    void prepare(double sr) { win = float(sr * 0.05); buf.assign(size_t(win) + 4, 0.f); w = 0; phase = 0; }
    float read(float d) const {
        float r = w - d; int n = (int) buf.size();
        while (r < 0) r += n;
        int i = (int) r; float f = r - i;
        return buf[i % n] * (1 - f) + buf[(i + 1) % n] * f;
    }
    float process(float x) {
        buf[w] = x;
        float p2 = std::fmod(phase + 0.5f, 1.0f);
        float y = read(1 + (1 - phase) * win) * std::sin(juce::MathConstants<float>::pi * phase)
                + read(1 + (1 - p2) * win) * std::sin(juce::MathConstants<float>::pi * p2);
        phase = std::fmod(phase + 1.0f / win, 1.0f);
        w = (w + 1) % (int) buf.size();
        return y * 0.7f;
    }
};

class Euphoria : public juce::AudioProcessor {
public:
    Euphoria() : AudioProcessor(BusesProperties()
        .withInput("In", juce::AudioChannelSet::stereo())
        .withOutput("Out", juce::AudioChannelSet::stereo())) {
        addParameter(amount = new juce::AudioParameterFloat({"amount", 1}, "Euphoria", 0.f, 1.f, 0.5f));
        addParameter(pump = new juce::AudioParameterFloat({"pump", 1}, "Pump", 0.f, 1.f, 0.f));
    }
    void prepareToPlay(double sr, int block) override {
        juce::dsp::ProcessSpec spec { sr, (juce::uint32) block, 2 };
        chorus.prepare(spec); reverb.prepare(spec); air.prepare(spec);
        chorus.setRate(0.6f); chorus.setDepth(0.25f); chorus.setCentreDelay(12.f); chorus.setFeedback(0.f);
        *air.state = *juce::dsp::IIR::Coefficients<float>::makeHighShelf(sr, 7000.0, 0.7f, 1.8f);
        for (auto& s : shimmer) s.prepare(sr);
        wet.setSize(2, block);
    }
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout& l) const override {
        return l.getMainInputChannelSet() == juce::AudioChannelSet::stereo()
            && l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
    }
    void processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&) override {
        juce::ScopedNoDenormals noDenormals;
        const float a = *amount, p = *pump;
        const int n = buffer.getNumSamples();
        juce::dsp::AudioBlock<float> block(buffer);
        juce::dsp::ProcessContextReplacing<float> ctx(block);
        chorus.setMix(0.5f * a);
        chorus.process(ctx);

        wet.setSize(2, n, false, false, true);
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < n; ++i)
                wet.setSample(c, i, shimmer[c].process(buffer.getSample(c, i)));
        for (int c = 0; c < 2; ++c)
            buffer.addFrom(c, 0, wet, c, 0, n, 0.35f * a);

        juce::dsp::Reverb::Parameters r;
        r.roomSize = 0.5f + 0.4f * a; r.damping = 0.3f; r.width = 1.f;
        r.wetLevel = 0.3f * a; r.dryLevel = 0.5f;   // JUCE doubles dry, so this is unity
        reverb.setParameters(r);
        reverb.process(ctx);

        juce::AudioBuffer<float> dry; dry.makeCopyOf(buffer, true);
        air.process(ctx);
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < n; ++i) {
                float d = dry.getSample(c, i), e = std::tanh(buffer.getSample(c, i));
                buffer.setSample(c, i, d + a * (e - d));
            }

        // quarter-note sidechain pump, locked to the song position
        double bpm = 128.0, ppq = 0.0; bool playing = false;
        if (auto* head = getPlayHead())
            if (auto pos = head->getPosition()) {
                bpm = pos->getBpm().orFallback(128.0);
                ppq = pos->getPpqPosition().orFallback(0.0);
                playing = pos->getIsPlaying();
            }
        if (playing)
            for (int i = 0; i < n; ++i) {
                double beat = ppq + i * bpm / (60.0 * getSampleRate());
                float t = float(beat - std::floor(beat));
                float duck = juce::jmax(0.f, 1.f - t / 0.6f);
                float g = 1.f - p * duck * duck * juce::jmin(1.f, 0.2f + t * 40.f);
                for (int c = 0; c < 2; ++c) buffer.setSample(c, i, buffer.getSample(c, i) * g);
            }
    }
    juce::AudioProcessorEditor* createEditor() override { return new juce::GenericAudioProcessorEditor(*this); }
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Euphoria"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 5.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock& m) override {
        juce::MemoryOutputStream s(m, false); s.writeFloat(*amount); s.writeFloat(*pump);
    }
    void setStateInformation(const void* data, int size) override {
        if (size < 8) return;
        juce::MemoryInputStream s(data, (size_t) size, false);
        *amount = s.readFloat(); *pump = s.readFloat();
    }
private:
    juce::AudioParameterFloat* amount; juce::AudioParameterFloat* pump;
    juce::dsp::Chorus<float> chorus;
    juce::dsp::Reverb reverb;
    juce::dsp::ProcessorDuplicator<juce::dsp::IIR::Filter<float>, juce::dsp::IIR::Coefficients<float>> air;
    OctaveUp shimmer[2];
    juce::AudioBuffer<float> wet;
};
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new Euphoria(); }
