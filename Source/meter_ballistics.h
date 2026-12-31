// Written anew from a specification for this port.
#pragma once

#include <cmath>

namespace squeezer
{

// Exponential approach of a meter to its level: 99 % of the way are done after secondsFor99Percent, however often it is called.
inline double approachLevel (double shown, double level, double elapsedSeconds, double secondsFor99Percent) noexcept
{
    const double remaining = std::pow (0.01, elapsedSeconds / secondsFor99Percent);
    return level + (shown - level) * remaining;
}

} // namespace squeezer
