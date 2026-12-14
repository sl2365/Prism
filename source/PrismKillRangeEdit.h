#pragma once
#include "PrismEQ.h"
#include <utility>

namespace prismEq::killRangeEdit
{
// UI-only logarithmic width edit. Positive wheel delta narrows the range.
// Keep the geometric centre fixed, stop symmetrically at either end of the
// graph, and retain the original parameter order if the endpoints are crossed.
inline std::pair<float,float> scrollWidth(float low, float high, float delta, bool fine) noexcept
{
    const bool crossed = low > high;
    const double a = std::log2(static_cast<double>(std::min(low,high))/minHz);
    const double b = std::log2(static_cast<double>(std::max(low,high))/minHz);
    const double limit = std::log2(static_cast<double>(maxHz)/minHz);
    const double centre = (a+b)*0.5;
    const double width = b-a;
    const double maximum = 2.0*std::min(centre,limit-centre);
    // A ten-cent minimum for wheel narrowing; do not enlarge a narrower
    // range created by direct endpoint editing, including coincident endpoints.
    const double minimum = std::min(width,1.0/120.0);
    if (!std::isfinite(delta) || delta==0.0f || maximum<=0.0)
        return {low,high};
    const double next = std::clamp(width-static_cast<double>(delta)*(fine?0.2:1.0),minimum,std::max(width,maximum));
    if (next==width) return {low,high};
    const auto hz = [limit](double position) noexcept -> float
    {
        if (position<=0.0) return minHz;
        if (position>=limit) return maxHz;
        return std::clamp(static_cast<float>(static_cast<double>(minHz)*std::exp2(position)),minHz,maxHz);
    };
    const float first=hz(centre-next*0.5), last=hz(centre+next*0.5);
    return crossed ? std::make_pair(last,first) : std::make_pair(first,last);
}
}
