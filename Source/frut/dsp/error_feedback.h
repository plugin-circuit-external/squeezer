// Written anew from a specification for this port.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace squeezer
{

// Error feedback quantiser with high-pass triangular dither, see Lipshitz, Wannamaker, Vanderkooy, "Quantization and Dither:
// A Theoretical Survey", JAES 1992. Only the shaped error is added to the signal; the output itself isn't quantised.
class ErrorFeedback
{
public:
    explicit ErrorFeedback (int bits = 24, double shapingAmount = 0.5) noexcept { configure (bits, shapingAmount); }

    // Bits from 2 to 24. Keeps the state.
    void configure (int bits, double shapingAmount) noexcept
    {
        step = std::ldexp (1.0, 1 - std::clamp (bits, 2, 24));
        shaping = shapingAmount;
    }

    // random: from 0 to RAND_MAX, drawn by the caller.
    float process (double input, int random) noexcept
    {
        const double shaped = input + shaping * (2.0 * error1 - error2);

        // The difference of successive random numbers has a triangular distribution and a high-pass spectrum.
        const double currentRandom = random;
        const double dither = step * (currentRandom - previousRandom) / static_cast<double> (RAND_MAX);
        previousRandom = currentRandom;

        // floor() stays in double: an integer type would limit the level.
        const double quantised = step * std::floor ((shaped + 0.5 * step + dither) / step);
        const double error = shaped - quantised;

        error2 = error1;
        error1 = std::isfinite (error) ? error : 0.0; // otherwise one damaged sample would stay in the loop forever

        return static_cast<float> (shaped);
    }

    void clear() noexcept { error1 = error2 = previousRandom = 0.0; }

private:
    double step = 0.0;
    double shaping = 0.0;

    double error1 = 0.0; // of the previous sample
    double error2 = 0.0; // of the one before
    double previousRandom = 0.0;
};

} // namespace squeezer
