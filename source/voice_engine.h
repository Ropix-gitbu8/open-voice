#pragma once

#include <array>
#include <vector>

struct DenoiseState;

class VoiceEngine
{
public:
    static constexpr int kMaxChannels = 2;
    static constexpr int kFrameSize = 480;

    VoiceEngine ();
    ~VoiceEngine ();

    VoiceEngine (const VoiceEngine&) = delete;
    VoiceEngine& operator= (const VoiceEngine&) = delete;

    void prepare (double sampleRate, int channels);
    void reset ();
    void setFocus (float focus01);
    void setBypass (bool bypass);
    int latencySamples () const { return latencySamples_; }

    void process (float** inputs, float** outputs, int channels, int numSamples);

private:
    struct Biquad
    {
        float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
        float z1 = 0, z2 = 0;
        float process (float x);
        void reset () { z1 = z2 = 0; }
    };

    struct ChannelState
    {
        DenoiseState* denoiser = nullptr;
        std::vector<float> inFifo;
        std::vector<float> wetFifo;
        int wetRead = 0;
        std::vector<float> dryDelay;
        int dryWrite = 0;
        Biquad highpass;
        Biquad mud;
        Biquad presence;
        Biquad clickHp;
        Biquad clickLp;
        float vad = 1;
        float gateGain = 1;
        float holdSamples = 0;
        float onsetSamples = 0;
        float envFast = 0;
        float envSlow = 0;
        float hfFast = 0;
        float hfSlow = 0;
        float lowSlow = 0;
        float clickGain = 1;
        float clickHold = 0;
    };

    void destroyChannels ();
    void configureFilters (ChannelState& ch);
    void processChannel (ChannelState& ch, const float* in, float* out, int numSamples);
    void processFrame (ChannelState& ch, const float* frame, float* wetOut);
    float popWet (ChannelState& ch);
    float delayedDry (ChannelState& ch, float sample);

    double sampleRate_ = 48000.0;
    int channels_ = 1;
    float focus_ = 1.0f;
    bool bypass_ = false;
    int latencySamples_ = 1408;
    std::array<ChannelState, kMaxChannels> ch_ {};
    std::vector<float> monoIn_;
    std::vector<float> monoOut_;
};
