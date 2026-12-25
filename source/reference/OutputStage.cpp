#include "OutputStage.h"

namespace
{
    std::array<float, 4> matrixFor (ListenMode mode)
    {
        switch (mode)
        {
            case ListenMode::mono:
            case ListenMode::mid:
                return { 0.5f, 0.5f, 0.5f, 0.5f };
            case ListenMode::side:
                return { 0.5f, -0.5f, 0.5f, -0.5f };
            case ListenMode::stereo:
                break;
        }

        return { 1.0f, 0.0f, 0.0f, 1.0f };
    }
}

void OutputStage::prepare (double sampleRate)
{
    blend.reset (sampleRate, switchSeconds);
    blend.setCurrentAndTargetValue (0.0f);
    gain.reset (sampleRate, 0.02);

    const auto stereo = matrixFor (ListenMode::stereo);

    for (size_t i = 0; i < matrix.size(); ++i)
    {
        matrix[i].reset (sampleRate, switchSeconds);
        matrix[i].setCurrentAndTargetValue (stereo[i]);
    }
}

void OutputStage::process (juce::AudioBuffer<float>& buffer, const juce::AudioBuffer<float>& reference, int start, int numSamples, bool wantReference, float referenceGain, ListenMode mode) noexcept
{
    blend.setTargetValue (wantReference ? 1.0f : 0.0f);

    // While the reference is silent there is nothing to glide: take the new gain at once.
    if (! blend.isSmoothing() && ! wantReference)
        gain.setCurrentAndTargetValue (referenceGain);
    else
        gain.setTargetValue (referenceGain);

    const auto wanted = matrixFor (mode);
    auto matrixMoving = false;

    for (size_t i = 0; i < matrix.size(); ++i)
    {
        matrix[i].setTargetValue (wanted[i]);
        matrixMoving = matrixMoving || matrix[i].isSmoothing();
    }

    // The rule that must never break: your mix, in Stereo, is not touched.
    if (! wantReference && ! blend.isSmoothing() && mode == ListenMode::stereo && ! matrixMoving)
        return;

    const auto numChannels = juce::jmin (2, buffer.getNumChannels());

    for (int i = 0; i < numSamples; ++i)
    {
        const auto amount = blend.getNextValue();
        const auto level = gain.getNextValue();
        std::array<float, 2> sample {};
        std::array<float, 4> m {};

        for (size_t k = 0; k < m.size(); ++k)
            m[k] = matrix[k].getNextValue();

        for (int channel = 0; channel < numChannels; ++channel)
            sample[static_cast<size_t> (channel)] = (1.0f - amount) * buffer.getSample (channel, start + i)
                                                    + amount * level * reference.getSample (channel, i);

        if (numChannels == 2)
        {
            buffer.setSample (0, start + i, m[0] * sample[0] + m[1] * sample[1]);
            buffer.setSample (1, start + i, m[2] * sample[0] + m[3] * sample[1]);
        }
        else
        {
            buffer.setSample (0, start + i, sample[0]);
        }
    }
}
