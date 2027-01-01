#include "voice_engine.h"

#include "rnnoise.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace
{
constexpr float kPi = 3.14159265358979323846f;

float clampf (float v, float lo, float hi)
{
    return std::max (lo, std::min (hi, v));
}

void setHighpass (float& b0, float& b1, float& b2, float& a1, float& a2, float sr, float freq, float q)
{
    const float w0 = 2.f * kPi * freq / sr;
    const float cw = std::cos (w0);
    const float sw = std::sin (w0);
    const float alpha = sw / (2.f * q);
    const float a0 = 1.f + alpha;
    b0 = ((1.f + cw) * 0.5f) / a0;
    b1 = (-(1.f + cw)) / a0;
    b2 = ((1.f + cw) * 0.5f) / a0;
    a1 = (-2.f * cw) / a0;
    a2 = (1.f - alpha) / a0;
}

void setLowpass (float& b0, float& b1, float& b2, float& a1, float& a2, float sr, float freq, float q)
{
    const float w0 = 2.f * kPi * freq / sr;
    const float cw = std::cos (w0);
    const float sw = std::sin (w0);
    const float alpha = sw / (2.f * q);
    const float a0 = 1.f + alpha;
    b0 = ((1.f - cw) * 0.5f) / a0;
    b1 = (1.f - cw) / a0;
    b2 = ((1.f - cw) * 0.5f) / a0;
    a1 = (-2.f * cw) / a0;
    a2 = (1.f - alpha) / a0;
}

void setPeak (float& b0, float& b1, float& b2, float& a1, float& a2, float sr, float freq, float q, float gainDb)
{
    const float A = std::pow (10.f, gainDb / 40.f);
    const float w0 = 2.f * kPi * freq / sr;
    const float cw = std::cos (w0);
    const float sw = std::sin (w0);
    const float alpha = sw / (2.f * q);
    const float a0 = 1.f + alpha / A;
    b0 = (1.f + alpha * A) / a0;
    b1 = (-2.f * cw) / a0;
    b2 = (1.f - alpha * A) / a0;
    a1 = (-2.f * cw) / a0;
    a2 = (1.f - alpha / A) / a0;
}
} // namespace

float VoiceEngine::Biquad::process (float x)
{
    const float y = b0 * x + z1;
    z1 = b1 * x - a1 * y + z2;
    z2 = b2 * x - a2 * y;
    return y;
}

VoiceEngine::VoiceEngine () = default;

VoiceEngine::~VoiceEngine ()
{
    destroyChannels ();
}

void VoiceEngine::destroyChannels ()
{
    for (auto& ch : ch_)
    {
        if (ch.denoiser)
        {
            rnnoise_destroy (ch.denoiser);
            ch.denoiser = nullptr;
        }
    }
}

void VoiceEngine::configureFilters (ChannelState& ch)
{
    const float sr = 48000.f;
    setHighpass (ch.highpass.b0, ch.highpass.b1, ch.highpass.b2, ch.highpass.a1, ch.highpass.a2, sr, 80.f, 0.707f);
    setPeak (ch.mud.b0, ch.mud.b1, ch.mud.b2, ch.mud.a1, ch.mud.a2, sr, 280.f, 0.9f, -1.0f * focus_);
    setPeak (ch.presence.b0, ch.presence.b1, ch.presence.b2, ch.presence.a1, ch.presence.a2, sr, 3200.f, 1.0f, 1.1f * focus_);
    setHighpass (ch.clickHp.b0, ch.clickHp.b1, ch.clickHp.b2, ch.clickHp.a1, ch.clickHp.a2, sr, 2000.f, 0.707f);
    setLowpass (ch.clickLp.b0, ch.clickLp.b1, ch.clickLp.b2, ch.clickLp.a1, ch.clickLp.a2, sr, 900.f, 0.707f);
}

void VoiceEngine::prepare (double sampleRate, int channels)
{
    destroyChannels ();
    sampleRate_ = sampleRate > 1000.0 ? sampleRate : 48000.0;
    channels_ = std::max (1, std::min (channels, kMaxChannels));

    // RNNoise frame delay plus host FIFO alignment. Measured after build.
    latencySamples_ = 1408;

    for (int i = 0; i < channels_; ++i)
    {
        auto& ch = ch_[i];
        ch.denoiser = rnnoise_create (nullptr);
        ch.inFifo.reserve (kFrameSize * 8);
        ch.wetFifo.reserve (kFrameSize * 8);
        ch.dryDelay.assign (latencySamples_, 0.f);
        configureFilters (ch);
    }
    reset ();
}

void VoiceEngine::reset ()
{
    for (int i = 0; i < channels_; ++i)
    {
        auto& ch = ch_[i];
        if (ch.denoiser)
        {
            rnnoise_destroy (ch.denoiser);
            ch.denoiser = rnnoise_create (nullptr);
        }
        ch.inFifo.clear ();
        ch.wetFifo.clear ();
        ch.wetRead = 0;
        std::fill (ch.dryDelay.begin (), ch.dryDelay.end (), 0.f);
        ch.dryWrite = 0;
        ch.highpass.reset ();
        ch.mud.reset ();
        ch.presence.reset ();
        ch.clickHp.reset ();
        ch.clickLp.reset ();
        ch.vad = 1;
        ch.gateGain = 1;
        ch.holdSamples = 0;
        ch.onsetSamples = 0;
        ch.envFast = 0;
        ch.envSlow = 0;
        ch.hfFast = 0;
        ch.hfSlow = 0;
        ch.lowSlow = 0;
        ch.clickGain = 1;
        ch.clickHold = 0;
    }
}

void VoiceEngine::setFocus (float focus01)
{
    focus_ = clampf (focus01, 0.f, 1.f);
    for (int i = 0; i < channels_; ++i)
        configureFilters (ch_[i]);
}

void VoiceEngine::setBypass (bool bypass)
{
    bypass_ = bypass;
}

void VoiceEngine::processFrame (ChannelState& ch, const float* frame, float* wetOut)
{
    float scaled[kFrameSize];
    float denoised[kFrameSize];
    for (int i = 0; i < kFrameSize; ++i)
        scaled[i] = frame[i] * 32768.f;

    ch.vad = rnnoise_process_frame (ch.denoiser, denoised, scaled);

    if (ch.vad >= 0.50f)
        ch.holdSamples = 0.070f * 48000.f;
    else if (ch.holdSamples > 0.f)
        ch.holdSamples -= static_cast<float> (kFrameSize);

    for (int i = 0; i < kFrameSize; ++i)
    {
        float x = denoised[i] / 32768.f;
        x = ch.highpass.process (x);
        x = ch.mud.process (x);
        x = ch.presence.process (x);

        const float absx = std::fabs (x);
        ch.envFast += (absx > ch.envFast ? 0.55f : 0.08f) * (absx - ch.envFast);
        ch.envSlow += 0.010f * (absx - ch.envSlow);

        const float hf = std::fabs (ch.clickHp.process (x));
        const float low = std::fabs (ch.clickLp.process (x));
        ch.hfFast += (hf > ch.hfFast ? 0.62f : 0.07f) * (hf - ch.hfFast);
        ch.hfSlow += 0.008f * (hf - ch.hfSlow);
        ch.lowSlow += 0.012f * (low - ch.lowSlow);

        const bool click = ch.envFast > 0.012f && ch.envFast > ch.envSlow * 3.0f &&
                           ch.hfFast > ch.hfSlow * 2.2f && ch.vad < 0.40f;
        if (click)
            ch.clickHold = 0.010f * 48000.f;

        // Speech onsets arrive before RNNoise VAD rises. Keep those first consonants.
        if (ch.envFast > 0.025f && ch.vad < 0.50f && !click)
            ch.onsetSamples = 0.050f * 48000.f;
        else if (ch.onsetSamples > 0.f)
            ch.onsetSamples -= 1.f;
        if (click)
            ch.onsetSamples = 0.f;

        float gateTarget = 1.f;
        if (ch.holdSamples <= 0.f && ch.onsetSamples <= 0.f && ch.vad < 0.50f)
        {
            const float open = clampf (ch.vad / 0.50f, 0.f, 1.f);
            gateTarget = 0.008f + 0.992f * open;
            gateTarget = 1.f - focus_ * (1.f - gateTarget);
        }
        const float gateCoeff = gateTarget > ch.gateGain ? 0.18f : 0.020f;
        ch.gateGain += gateCoeff * (gateTarget - ch.gateGain);

        float clickTarget = 1.f;
        if (ch.clickHold > 0.f)
        {
            ch.clickHold -= 1.f;
            clickTarget = 0.03f + 0.97f * (1.f - focus_);
        }
        const float clickCoeff = clickTarget < ch.clickGain ? 0.50f : 0.05f;
        ch.clickGain += clickCoeff * (clickTarget - ch.clickGain);

        wetOut[i] = x * ch.gateGain * ch.clickGain;
    }
}

float VoiceEngine::popWet (ChannelState& ch)
{
    if (ch.wetRead >= static_cast<int> (ch.wetFifo.size ()))
        return 0.f;
    const float sample = ch.wetFifo[ch.wetRead++];
    if (ch.wetRead > 2048 && ch.wetRead * 2 > static_cast<int> (ch.wetFifo.size ()))
    {
        ch.wetFifo.erase (ch.wetFifo.begin (), ch.wetFifo.begin () + ch.wetRead);
        ch.wetRead = 0;
    }
    return sample;
}

float VoiceEngine::delayedDry (ChannelState& ch, float sample)
{
    const float delayed = ch.dryDelay[ch.dryWrite];
    ch.dryDelay[ch.dryWrite] = sample;
    ch.dryWrite = (ch.dryWrite + 1) % latencySamples_;
    return delayed;
}

void VoiceEngine::processChannel (ChannelState& ch, const float* in, float* out, int numSamples)
{
    ch.inFifo.insert (ch.inFifo.end (), in, in + numSamples);

    int consumed = 0;
    while (static_cast<int> (ch.inFifo.size ()) - consumed >= kFrameSize)
    {
        float wet[kFrameSize];
        processFrame (ch, ch.inFifo.data () + consumed, wet);
        ch.wetFifo.insert (ch.wetFifo.end (), wet, wet + kFrameSize);
        consumed += kFrameSize;
    }
    if (consumed > 0)
        ch.inFifo.erase (ch.inFifo.begin (), ch.inFifo.begin () + consumed);

    const float wetMix = bypass_ ? 0.f : focus_;
    for (int i = 0; i < numSamples; ++i)
    {
        const float dry = delayedDry (ch, in[i]);
        const float wet = popWet (ch);
        float y = dry * (1.f - wetMix) + wet * wetMix;
        if (y > 0.98f)
            y = 0.98f;
        if (y < -0.98f)
            y = -0.98f;
        out[i] = y;
    }
}

void VoiceEngine::process (float** inputs, float** outputs, int channels, int numSamples)
{
    const int nCh = std::max (1, std::min (channels, channels_));
    if (nCh == 1)
    {
        if (inputs[0] && outputs[0])
            processChannel (ch_[0], inputs[0], outputs[0], numSamples);
        return;
    }

    // Wave Link runs stereo. One voice path keeps left and right aligned.
    monoIn_.resize (static_cast<size_t> (numSamples));
    monoOut_.resize (static_cast<size_t> (numSamples));
    for (int i = 0; i < numSamples; ++i)
    {
        const float l = inputs[0] ? inputs[0][i] : 0.f;
        const float r = inputs[1] ? inputs[1][i] : l;
        monoIn_[static_cast<size_t> (i)] = 0.5f * (l + r);
    }
    processChannel (ch_[0], monoIn_.data (), monoOut_.data (), numSamples);
    for (int c = 0; c < nCh; ++c)
    {
        if (!outputs[c])
            continue;
        std::memcpy (outputs[c], monoOut_.data (), static_cast<size_t> (numSamples) * sizeof (float));
    }
}
