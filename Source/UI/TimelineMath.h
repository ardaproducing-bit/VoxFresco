#pragma once
#include <algorithm>

namespace vf
{
/** The visible window of the waveform, in seconds from the start of the clip. */
struct TimelineView
{
    double start = 0.0, length = 10.0, total = 10.0;
    static constexpr double minLength = 0.02;

    double timeToX (double t, double width) const { return (t - start) / length * width; }
    double xToTime (double x, double width) const { return start + x / width * length; }

    void clamp()
    {
        length = std::clamp (length, std::min (minLength, total), std::max (total, minLength));
        start  = std::clamp (start, 0.0, std::max (0.0, total - length));
    }
    /** factor < 1 zooms in. The time at anchor stays under the same pixel. */
    void zoom (double factor, double anchor)
    {
        const double proportion = (anchor - start) / length;
        length = std::clamp (length * factor, std::min (minLength, total), std::max (total, minLength));
        start = anchor - proportion * length;
        clamp();
    }
    void fit (double newTotal) { total = std::max (newTotal, minLength); start = 0.0; length = total; }
};
}
