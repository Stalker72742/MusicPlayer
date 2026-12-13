//
// Created by Stalker7274 on 05.12.2026.
//

#pragma once

#include <QtGlobal>

#include <array>
#include <vector>

/// @brief Integrated loudness (ITU-R BS.1770 / EBU R128) and sample peak of interleaved float audio.
///
/// K-weighting, 400 ms blocks with 75% overlap, the absolute gate at -70 LUFS and the relative gate 10 LU below.
/// Blocks go into a histogram, so the integrated value can be asked for at any moment for free.
class LoudnessMeter
{
public:
    /// @brief Forgets everything and sets the format.
    void Reset(int sampleRate, int channels);

    /// @brief Measures more audio.
    /// @param samples Interleaved, `frames * channels` values.
    void Process(const float* samples, int frames);

    /// @brief Integrated loudness in LUFS so far; NaN while nothing above the absolute gate was heard.
    double GetIntegrated() const;
    /// @brief Largest absolute sample value so far, linear (1.0 = full scale).
    double GetPeak() const { return peak; }
    /// @brief Milliseconds of audio measured so far.
    qint64 GetMeasuredMs() const;

private:
    struct Biquad
    {
        double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
    };
    struct ChannelState
    {
        double z1 = 0, z2 = 0, w1 = 0, w2 = 0;
        double weight = 1;
    };

    static constexpr double HistogramMin = -70.0;
    static constexpr double HistogramStep = 0.1;
    static constexpr int HistogramBins = 750;

    void FinishSubBlock();

    int sampleRate = 0;
    int channels = 0;
    Biquad shelf;
    Biquad highPass;
    std::vector<ChannelState> state;

    int subBlockFrames = 0;
    int subBlockFilled = 0;
    double subBlockSum = 0;
    std::array<double, 4> lastSubBlocks{};
    int subBlocksSeen = 0;

    std::array<quint32, HistogramBins> binCount{};
    std::array<double, HistogramBins> binEnergy{};

    double peak = 0;
    qint64 framesMeasured = 0;
};
