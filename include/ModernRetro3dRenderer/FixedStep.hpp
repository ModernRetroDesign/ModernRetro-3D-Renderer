#pragma once

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <stdexcept>

namespace mrr {

class FixedStep {
public:
    FixedStep(unsigned numerator, unsigned denominator) : numerator_(numerator),
        frameUnits_(1'000'000'000LL * denominator) {
        if (numerator == 0 || denominator == 0 || numerator > 1'000'000) {
            throw std::invalid_argument("Invalid simulation frame rate");
        }
    }

    // Cap wall-time catch-up after stalls. A simulation step always advances one full frame.
    unsigned advance(std::chrono::nanoseconds elapsed) {
        constexpr auto maxElapsed = std::chrono::duration_cast<std::chrono::nanoseconds>(
            std::chrono::milliseconds(250));
        remainder_ += std::clamp(elapsed, std::chrono::nanoseconds::zero(), maxElapsed).count() * numerator_;
        const auto steps = static_cast<unsigned>(remainder_ / frameUnits_);
        remainder_ %= frameUnits_;
        return steps;
    }

    float alpha() const { return static_cast<float>(static_cast<double>(remainder_) / frameUnits_); }
    void clear() noexcept { remainder_ = 0; }

private:
    std::int64_t numerator_, frameUnits_, remainder_{};
};

}  // namespace mrr
