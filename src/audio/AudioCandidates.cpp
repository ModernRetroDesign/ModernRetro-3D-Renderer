// SPDX-License-Identifier: MIT
#include <ModernRetro3dRenderer/Audio.hpp>
#include <algorithm>
#include <cmath>
#include <numbers>
namespace mrr::audio {
void CandidateAnalysis::reference(std::span<const float> input, unsigned channels) {
    referenceLoaded_ = channels && channels <= 8 && !input.empty() && input.size() % channels == 0;
    if (!referenceLoaded_) {
        reference_.fill(0);
        return;
    }
    const auto frames = input.size() / channels;
    for (std::size_t i = 0; i < reference_.size(); ++i) {
        reference_[i] = 0;
        const auto frame = std::min(frames - 1, i * frames / reference_.size());
        for (unsigned c = 0; c < channels; ++c) {
            const auto value = input[frame * channels + c];
            if (std::isfinite(value))
                reference_[i] += value / float(channels);
        }
    }
}
CandidateMetrics CandidateAnalysis::observe(std::span<const float> input, unsigned channels,
                                            unsigned sampleRate) {
    CandidateMetrics result;
    if (!channels || channels > 8 || input.empty() || input.size() % channels)
        return result;
    double sum{};
    std::size_t valid{}, crossings{};
    float last{};
    for (float value : input) {
        if (!std::isfinite(value))
            continue;
        sum += double(value) * value;
        result.peak = std::max(result.peak, std::abs(value));
        if (valid && std::signbit(value) != std::signbit(last))
            ++crossings;
        last = value;
        ++valid;
    }
    result.rms = valid ? float(std::sqrt(sum / double(valid))) : 0;
    result.zeroCrossingRate = valid > 1 ? float(crossings) / float(valid - 1) : 0;
    result.referenceAvailable = initialized_;
    result.energyChange = initialized_ && std::abs(result.rms - previousRms_) > .05F;
    std::array<float, 256> current{};
    const auto frames = input.size() / channels;
    double normA{}, normB{}, correlation{};
    for (std::size_t i = 0; i < current.size(); ++i) {
        const auto frame = std::min(frames - 1, i * frames / current.size());
        for (unsigned c = 0; c < channels; ++c) {
            const auto value = input[frame * channels + c];
            if (std::isfinite(value))
                current[i] += value / float(channels);
        }
        normA += double(current[i]) * current[i];
        normB += double(previous_[i]) * previous_[i];
        correlation += double(current[i]) * previous_[i];
    }
    if (initialized_ && normA > 1e-12 && normB > 1e-12)
        result.correlation = float(std::clamp(correlation / std::sqrt(normA * normB), -1.0, 1.0));
    if (referenceLoaded_) {
        double referenceNorm{}, referenceProduct{};
        for (std::size_t i = 0; i < current.size(); ++i) {
            referenceNorm += double(reference_[i]) * reference_[i];
            referenceProduct += double(reference_[i]) * current[i];
        }
        if (referenceNorm > 1e-12 && normA > 1e-12)
            result.referenceCorrelation =
                float(std::clamp(referenceProduct / std::sqrt(referenceNorm * normA), -1.0, 1.0));
        result.authorizedReference = true;
    }
    double mean{}, weight{}, centroid{};
    for (auto value : current)
        mean += value;
    mean /= current.size();
    for (unsigned bin = 1; bin <= current.size() / 2; ++bin) {
        double real{}, imaginary{};
        for (unsigned i = 0; i < current.size(); ++i) {
            const auto angle = 2 * std::numbers::pi * bin * i / current.size();
            const auto window = .5 - .5 * std::cos(2 * std::numbers::pi * i / (current.size() - 1));
            const auto value = (current[i] - mean) * window;
            real += value * std::cos(angle);
            imaginary -= value * std::sin(angle);
        }
        const auto magnitude = real * real + imaginary * imaginary;
        weight += magnitude;
        centroid += magnitude * bin;
    }
    if (weight > 1e-12)
        result.spectralCentroidHz = float(centroid / weight * sampleRate / double(frames));
    previous_ = current;
    previousRms_ = result.rms;
    initialized_ = true;
    return result;
}
} // namespace mrr::audio
