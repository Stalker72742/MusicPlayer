//
// Created by Stalker7274 on 05.12.2026.
//

#include "LoudnessMeter.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <numbers>

namespace
{
    double EnergyToLufs(double energy)
    {
        return -0.691 + 10.0 * std::log10(energy);
    }
}

void LoudnessMeter::Reset(int rate, int channelCount)
{
    sampleRate = std::max(1, rate);
    channels = std::max(1, channelCount);

    const double pi = std::numbers::pi;
    double f0 = 1681.974450955533;
    const double gainDb = 3.999843853973347;
    double q = 0.7071752369554196;
    double k = std::tan(pi * f0 / sampleRate);
    const double vh = std::pow(10.0, gainDb / 20.0);
    const double vb = std::pow(vh, 0.4996667741545416);
    double a0 = 1.0 + k / q + k * k;
    shelf = {(vh + vb * k / q + k * k) / a0, 2.0 * (k * k - vh) / a0, (vh - vb * k / q + k * k) / a0, 2.0 * (k * k - 1.0) / a0,
        (1.0 - k / q + k * k) / a0};

    f0 = 38.13547087602444;
    q = 0.5003270373238773;
    k = std::tan(pi * f0 / sampleRate);
    a0 = 1.0 + k / q + k * k;
    highPass = {1.0, -2.0, 1.0, 2.0 * (k * k - 1.0) / a0, (1.0 - k / q + k * k) / a0};

    state.assign(static_cast<size_t>(channels), ChannelState{});
    for (int c = 0; c < channels; ++c)
    {
        double weight = 1.0;
        if (channels >= 6)
            weight = c == 3 ? 0.0 : (c >= 4 ? 1.41 : 1.0);
        else if (channels == 4 || channels == 5)
            weight = c >= (channels == 4 ? 2 : 3) ? 1.41 : 1.0;
        state[static_cast<size_t>(c)].weight = weight;
    }

    subBlockFrames = std::max(1, sampleRate / 10);
    subBlockFilled = 0;
    subBlockSum = 0;
    lastSubBlocks.fill(0);
    subBlocksSeen = 0;
    binCount.fill(0);
    binEnergy.fill(0);
    peak = 0;
    framesMeasured = 0;
}

void LoudnessMeter::Process(const float* samples, int frames)
{
    if (state.empty() || !samples)
        return;

    for (int f = 0; f < frames; ++f)
    {
        double frameSum = 0;
        for (int c = 0; c < channels; ++c)
        {
            const double x = samples[static_cast<qsizetype>(f) * channels + c];
            peak = std::max(peak, std::abs(x));

            ChannelState& s = state[static_cast<size_t>(c)];
            const double y = shelf.b0 * x + s.z1;
            s.z1 = shelf.b1 * x - shelf.a1 * y + s.z2;
            s.z2 = shelf.b2 * x - shelf.a2 * y;
            const double z = highPass.b0 * y + s.w1;
            s.w1 = highPass.b1 * y - highPass.a1 * z + s.w2;
            s.w2 = highPass.b2 * y - highPass.a2 * z;
            if (std::abs(s.z1) < 1e-25)
                s.z1 = 0;
            if (std::abs(s.z2) < 1e-25)
                s.z2 = 0;
            if (std::abs(s.w1) < 1e-25)
                s.w1 = 0;
            if (std::abs(s.w2) < 1e-25)
                s.w2 = 0;

            frameSum += s.weight * z * z;
        }
        subBlockSum += frameSum;
        if (++subBlockFilled == subBlockFrames)
            FinishSubBlock();
    }
    framesMeasured += frames;
}

void LoudnessMeter::FinishSubBlock()
{
    std::rotate(lastSubBlocks.begin(), lastSubBlocks.begin() + 1, lastSubBlocks.end());
    lastSubBlocks.back() = subBlockSum;
    subBlockSum = 0;
    subBlockFilled = 0;
    if (++subBlocksSeen < 4)
        return;

    double sum = 0;
    for (double value : lastSubBlocks)
        sum += value;
    const double energy = sum / (4.0 * subBlockFrames);
    if (energy <= 0)
        return;

    const double loudness = EnergyToLufs(energy);
    if (loudness < HistogramMin)
        return;

    const int bin = std::clamp(static_cast<int>((loudness - HistogramMin) / HistogramStep), 0, HistogramBins - 1);
    ++binCount[static_cast<size_t>(bin)];
    binEnergy[static_cast<size_t>(bin)] += energy;
}

double LoudnessMeter::GetIntegrated() const
{
    double energy = 0;
    quint64 count = 0;
    for (int i = 0; i < HistogramBins; ++i)
    {
        energy += binEnergy[static_cast<size_t>(i)];
        count += binCount[static_cast<size_t>(i)];
    }
    if (count == 0)
        return std::numeric_limits<double>::quiet_NaN();

    const double threshold = EnergyToLufs(energy / count) - 10.0;
    const int first = std::clamp(static_cast<int>(std::ceil((threshold - HistogramMin) / HistogramStep)), 0, HistogramBins - 1);

    energy = 0;
    count = 0;
    for (int i = first; i < HistogramBins; ++i)
    {
        energy += binEnergy[static_cast<size_t>(i)];
        count += binCount[static_cast<size_t>(i)];
    }
    return count > 0 ? EnergyToLufs(energy / count) : std::numeric_limits<double>::quiet_NaN();
}

qint64 LoudnessMeter::GetMeasuredMs() const
{
    return sampleRate > 0 ? framesMeasured * 1000 / sampleRate : 0;
}
