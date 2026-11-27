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

    // Interactive backpressure: execute a bounded burst and keep at most 250 ms
    // of wall-clock debt. No executed gameplay frame or event is discarded.
    unsigned advance(std::chrono::nanoseconds elapsed,unsigned maximumSteps) {
        if(!maximumSteps||maximumSteps>1024)throw std::invalid_argument("Invalid catch-up budget");
        constexpr std::int64_t maximumNs=250'000'000;
        const auto supplied=std::max<std::int64_t>(0,elapsed.count());
        const auto accepted=std::min(supplied,maximumNs);
        discardedNs_+=double(supplied-accepted);
        const auto pending=remainder_+accepted*numerator_,limit=maximumNs*numerator_;
        if(pending>limit)discardedNs_+=double(pending-limit)/double(numerator_);
        remainder_=std::min(pending,limit);
        const auto steps=std::min<std::int64_t>(maximumSteps,remainder_/frameUnits_);
        remainder_-=steps*frameUnits_;return static_cast<unsigned>(steps);
    }

    float alpha() const { return std::min(1.F,static_cast<float>(static_cast<double>(remainder_) / frameUnits_)); }
    double backlogFrames()const{return double(remainder_)/double(frameUnits_);}
    double discardedWallMilliseconds()const{return discardedNs_/1e6;}
    void clear() noexcept { remainder_ = 0;discardedNs_=0; }

private:
    std::int64_t numerator_, frameUnits_, remainder_{};
    double discardedNs_{};
};

}  // namespace mrr
