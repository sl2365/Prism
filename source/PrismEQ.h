#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <utility>

namespace prismEq
{
constexpr int pointCount = 16, killCount = 7;
// Assignment values are 0 (unassigned), or 1..16 (point identity).
inline constexpr bool invertBase(bool latched, bool toggle, bool held) noexcept
{
    return latched || (!toggle && held);
}
inline constexpr bool effectiveKill(bool base, bool invert, bool assigned) noexcept
{
    return assigned && (base != invert);
}
inline std::array<bool, pointCount> killMask(const std::array<int, killCount>& assignments,
                                             const std::array<bool, killCount>& enabled) noexcept
{
    std::array<bool, pointCount> result {};
    for (int i = 0; i < killCount; ++i)
        if (enabled[i] && assignments[i] > 0 && assignments[i] <= pointCount)
            result[static_cast<size_t>(assignments[i] - 1)] = true;
    return result;
}
constexpr float minHz = 20.0f, maxHz = 20000.0f;
constexpr float minGain = -36.0f, maxGain = 36.0f;
constexpr float minQ = 0.1f, maxQ = 20.0f;
constexpr double pi = 3.14159265358979323846;
inline double frequencyLimit(double rate) noexcept { return std::min<double>(maxHz, rate * 0.49); }
inline float frequencyAt(float x) noexcept { return minHz * std::pow(maxHz / minHz, std::clamp(x, 0.0f, 1.0f)); }
inline float frequencyPosition(float hz) noexcept { return std::log(std::clamp(hz, minHz, maxHz) / minHz) / std::log(maxHz / minHz); }
inline float scaleGain(float gain,float percent) noexcept
{ return percent==100.0f ? gain : gain * (std::clamp(percent,-100.0f,100.0f)*0.01f); }
// Stable internal choice IDs. Menu order is independent of these IDs.
enum class ChannelMode { stereo, left, right, mid, side };
constexpr std::array<const char*,5> channelNames {{ "Stereo", "Left", "Right", "Mid", "Side" }};
inline ChannelMode channelMode(int index) noexcept { return static_cast<ChannelMode>(std::clamp(index,0,4)); }
// On a mono bus, all modes except Side operate on the one available channel.
inline ChannelMode effectiveChannel(ChannelMode mode, bool mono) noexcept
{ return mono && mode != ChannelMode::side ? ChannelMode::stereo : mode; }
enum class FilterType { bell, lowShelf, highShelf, lowCut, highCut, notch, bandPass, tilt, kill };
constexpr std::array<const char*, 9> filterNames {{ "Bell", "Low Shelf", "High Shelf", "Low Cut", "High Cut", "Notch", "Band Pass", "Tilt", "Kill" }};
constexpr float minSlope=6.0f, maxSlope=96.0f, defaultSlope=12.0f;
constexpr int maxSections=32;
inline FilterType filterType(int index) noexcept { return static_cast<FilterType>(std::clamp(index, 0, 8)); }
inline bool usesGain(FilterType type) noexcept { return type == FilterType::bell || type == FilterType::lowShelf || type == FilterType::highShelf || type == FilterType::tilt; }
inline bool usesSlope(FilterType type) noexcept { return type != FilterType::kill; }
inline bool isCut(FilterType type) noexcept { return type==FilterType::lowCut || type==FilterType::highCut; }
inline bool usesQ(FilterType type, float slope) noexcept { return type != FilterType::kill && (!isCut(type) || slope > minSlope); }
struct Coefficients
{
    double b0 = 1.0, b1 = 0.0, b2 = 0.0, a1 = 0.0, a2 = 0.0;
    static Coefficients bell(double rate, float hz, float gain, float q) noexcept
    {
        const double w = 2.0 * pi * std::clamp<double>(hz, std::min<double>(minHz, frequencyLimit(rate)), frequencyLimit(rate)) / rate;
        const double a = std::pow(10.0, std::clamp<double>(gain, minGain, maxGain) / 40.0);
        const double alpha = std::sin(w) / (2.0 * std::clamp<double>(q, minQ, maxQ));
        const double a0 = 1.0 + alpha / a;
        return {(1.0 + alpha * a) / a0, -2.0 * std::cos(w) / a0, (1.0 - alpha * a) / a0,
                -2.0 * std::cos(w) / a0, (1.0 - alpha / a) / a0};
    }
    static Coefficients notch(double rate, float hz, float q) noexcept
    {
        const double w = 2.0 * pi * std::clamp<double>(hz, std::min<double>(minHz, frequencyLimit(rate)), frequencyLimit(rate)) / rate;
        const double alpha = std::sin(w) / (2.0 * std::clamp<double>(q, minQ, maxQ));
        const double inv = 1.0 / (1.0 + alpha), middle = -2.0 * std::cos(w) * inv;
        return {inv, middle, inv, middle, (1.0 - alpha) * inv};
    }
    double responseDb(double rate, double hz) const noexcept
    {
        const double w = 2.0 * pi * std::clamp(hz, 0.0, rate * 0.5) / rate;
        const double c = std::cos(w), s = std::sin(w), c2 = 2.0*c*c-1.0, s2 = 2.0*s*c;
        const double nr = b0+b1*c+b2*c2, ni = b1*s+b2*s2;
        const double dr = 1.0+a1*c+a2*c2, di = a1*s+a2*s2;
        return 10.0 * std::log10(std::max(1.0e-30, (nr*nr+ni*ni) / std::max(1.0e-30, dr*dr+di*di)));
    }
    void approach(const Coefficients& target, double fraction) noexcept
    {
        b0 += (target.b0-b0)*fraction; b1 += (target.b1-b1)*fraction; b2 += (target.b2-b2)*fraction;
        a1 += (target.a1-a1)*fraction; a2 += (target.a2-a2)*fraction;
    }
};
// Both graph and audio use the same cascaded transfer function.
using Complex = std::complex<double>;
// Complex transfer is needed when a cascade mixes L/R and M/S bases.
struct StereoResponse
{
    Complex ll{1,0}, lr{0,0}, rl{0,0}, rr{1,0};
    void append(Complex h,ChannelMode mode) noexcept
    {
        Complex a{1,0}, b{}, c{}, d{1,0};
        switch (mode)
        {
            case ChannelMode::stereo: a=d=h; break;
            case ChannelMode::left: a=h; break;
            case ChannelMode::right: d=h; break;
            case ChannelMode::mid: a=d=(h+1.0)*0.5; b=c=(h-1.0)*0.5; break;
            case ChannelMode::side: a=d=(h+1.0)*0.5; b=c=(1.0-h)*0.5; break;
        }
        const auto l=a*ll+b*rl, r=a*lr+b*rr, u=c*ll+d*rl, v=c*lr+d*rr;
        ll=l; lr=r; rl=u; rr=v;
    }
    // Total stereo output power for unit L, R, M or S input respectively.
    double responseDb(int input) const noexcept
    {
        double power=0;
        switch (input)
        {
            case 0: power=std::norm(ll)+std::norm(rl); break;
            case 1: power=std::norm(lr)+std::norm(rr); break;
            case 2: power=(std::norm(ll+lr)+std::norm(rl+rr))*0.5; break;
            default: power=(std::norm(ll-lr)+std::norm(rl-rr))*0.5; break;
        }
        return 10.0*std::log10(std::max(1.0e-30,power));
    }
};
struct FilterDesign
{
    std::array<Coefficients,maxSections> sections{};
    int count=1;
    bool classic=false;
    static Complex pathTransfer(const std::array<Coefficients,maxSections>& path,int length,Complex z) noexcept
    {
        const auto z2=z*z; Complex h{1,0};
        for(int i=0;i<length;++i)
        {
            const auto& c=path[i];
            h*=(c.b0+c.b1*z+c.b2*z2)/(1.0+c.a1*z+c.a2*z2);
        }
        return h;
    }
    Complex transfer(Complex z) const noexcept
    {
        return pathTransfer(sections,count,z);
    }
    double responseDb(double rate,double hz) const noexcept
    {
        double db=0.0;
        for(int i=0;i<count;++i) db+=sections[i].responseDb(rate,hz);
        return db;
    }
};
inline Coefficients designSection(double rate, float hz, float gain, double q, FilterType type, bool firstOrder = false, bool extended = false) noexcept
{
    const double limit = extended ? rate*0.49 : frequencyLimit(rate);
    const double w = 2.0*pi*std::clamp<double>(hz, std::min<double>(minHz, limit), limit)/rate;
    const double c = std::cos(w), alpha = std::sin(w)/(2.0*q);
    if (firstOrder)
    {
        const double k = std::tan(w*0.5), inv = 1.0/(1.0+k);
        const double b = (type == FilterType::lowCut ? 1.0 : k)*inv;
        return {b, type == FilterType::lowCut ? -b : b, 0.0, (k-1.0)*inv, 0.0};
    }
    const auto normalise = [](double b0, double b1, double b2, double a0, double a1, double a2)
    { return Coefficients {b0/a0,b1/a0,b2/a0,a1/a0,a2/a0}; };
    if (type == FilterType::lowCut)
        return normalise((1+c)*0.5,-(1+c),(1+c)*0.5,1+alpha,-2*c,1-alpha);
    if (type == FilterType::highCut)
        return normalise((1-c)*0.5,1-c,(1-c)*0.5,1+alpha,-2*c,1-alpha);
    if (type == FilterType::bandPass)
        return normalise(alpha,0,-alpha,1+alpha,-2*c,1-alpha);
    const double A = std::pow(10.0, std::clamp<double>(gain,minGain,maxGain)/40.0);
    const double beta = 2.0*std::sqrt(A)*alpha;
    if (type == FilterType::lowShelf)
        return normalise(A*((A+1)-(A-1)*c+beta),2*A*((A-1)-(A+1)*c),A*((A+1)-(A-1)*c-beta),
            (A+1)+(A-1)*c+beta,-2*((A-1)+(A+1)*c),(A+1)+(A-1)*c-beta);
    return normalise(A*((A+1)+(A-1)*c+beta),-2*A*((A-1)+(A+1)*c),A*((A+1)+(A-1)*c-beta),
        (A+1)-(A-1)*c+beta,2*((A-1)-(A+1)*c),(A+1)-(A-1)*c-beta);
}
// A shelf moving off the audible range becomes its exact constant endpoint.
// Construct the negative shelf as the reciprocal of the positive shelf so
// coincident boost/cut regions cancel, including at the range boundaries.
inline Coefficients movingShelf(double rate, double hz, float gain, double q, FilterType type) noexcept
{
    const double lower=std::min<double>(minHz,rate*0.49), upper=rate*0.49;
    const double magnitude=std::pow(10.0,std::abs(gain)/20.0);
    auto c=designSection(rate,static_cast<float>(std::clamp(hz,lower,upper)),std::abs(gain),q,type,false,true);
    if (hz<lower || hz>upper)
    {
        const bool atLow=hz<lower;
        const double blend=atLow?std::clamp(hz/lower,0.0,1.0):std::clamp((rate*0.5-hz)/(rate*0.5-upper),0.0,1.0);
        const double constant=(atLow==(type==FilterType::highShelf))?magnitude:1.0;
        if (blend==0.0) c={constant,0,0,0,0};
        else { c.b0=constant+(c.b0-constant)*blend; c.b1=constant*c.a1+(c.b1-constant*c.a1)*blend; c.b2=constant*c.a2+(c.b2-constant*c.a2)*blend; }
    }
    if (gain<0) c={1.0/c.b0,c.a1/c.b0,c.a2/c.b0,c.b1/c.b0,c.b2/c.b0};
    return c;
}
inline Coefficients scaleNumerator(Coefficients c,double scale) noexcept
{ c.b0*=scale; c.b1*=scale; c.b2*=scale; return c; }
inline FilterDesign originalDesign(double rate, float hz, float gain, float q, bool kill,
                           FilterType type = FilterType::bell, int slope = 1, float tilt = 100.0f) noexcept
{
    FilterDesign d; d.classic=true;
    q = std::clamp(q, minQ, maxQ);
    if (kill || type == FilterType::notch) d.sections[0] = Coefficients::notch(rate,hz,q);
    else if (type == FilterType::bell) d.sections[0] = Coefficients::bell(rate,hz,gain,q);
    else if (isCut(type))
    {
        slope = std::clamp(slope,0,4);
        if (slope == 0) d.sections[0] = designSection(rate,hz,gain,q,type,true);
        else
        {
            d.count = slope;
            // Butterworth at Q=0.70710678. Adjust only one section's damping
            // so a resonant steep cut does not multiply the same boost four times.
            for (int i=0; i<d.count; ++i)
            {
                double sectionQ = 1.0/(2.0*std::cos(pi*(2*i+1)/(4.0*d.count)));
                if (i==0) sectionQ *= q/0.7071067811865476;
                d.sections[i] = designSection(rate,hz,gain,sectionQ,type);
            }
        }
    }
    else if (type == FilterType::tilt)
    {
        const float half=gain*0.5f;
        tilt=std::clamp(tilt,-100.0f,100.0f);
        if (tilt==100.0f)
        {
            // Original response AND original two-section signal path.
            d.count=2;
            d.sections[0]=designSection(rate,hz,-half,q,FilterType::lowShelf);
            d.sections[1]=designSection(rate,hz,half,q,FilterType::highShelf);
        }
        else
        {
            // Two equal-magnitude, opposite-sign bands travel across one
            // another. Each band uses two shelves with a fixed gain offset;
            // no orientation-dependent gain scaling. Endpoints are shelves.
            const double pivot=std::clamp<double>(hz,std::min<double>(minHz,frequencyLimit(rate)),frequencyLimit(rate));
            const double nyquist=rate*0.5;
            const double t=(100.0-tilt)*0.005;
            const auto lower=[pivot](double x) { return minHz*std::expm1(x*std::log1p(pivot/minHz)); };
            const auto upper=[pivot,nyquist](double x) { return pivot+ pivot*std::expm1(x*std::log(nyquist/pivot)); };
            const double negLow=lower(t), negHigh=upper(t);
            const double posLow=lower(1.0-t), posHigh=upper(1.0-t);
            const double linear=std::pow(10.0,half/20.0);
            d.count=4;
            d.sections[0]=movingShelf(rate,negHigh,-half,q,FilterType::lowShelf);
            d.sections[1]=movingShelf(rate,posLow,half,q,FilterType::highShelf);
            d.sections[2]=scaleNumerator(movingShelf(rate,negLow,-half,q,FilterType::highShelf),linear);
            d.sections[3]=scaleNumerator(movingShelf(rate,posHigh,half,q,FilterType::lowShelf),1.0/linear);
        }
    }
    else d.sections[0] = designSection(rate,hz,gain,q,type);
    return d;
}
// Single minimum-phase cascades with continuous pole/zero progression.
// The control is nominal order/edge sharpness, not a literal fractional
// asymptotic rate for finite-gain or fractional-order shapes.
inline Coefficients analogSection(double k, double n0, double n1, double n2,
                                  double d0, double d1, double d2) noexcept
{
    const double k2=k*k;
    const double a0=d0*k2+d1*k+d2;
    return {(n0*k2+n1*k+n2)/a0,2*(n0*k2-n2)/a0,(n0*k2-n1*k+n2)/a0,
            2*(d0*k2-d2)/a0,(d0*k2-d1*k+d2)/a0};
}
// First-order bilinear transform, without a redundant pole/zero at Nyquist.
inline Coefficients analogFirst(double k,double n0,double n1,double d0,double d1) noexcept
{
    const double a0=d0*k+d1;
    return {(n0*k+n1)/a0,(n0*k-n1)/a0,0,(d0*k-d1)/a0,0};
}
inline double butterQ(int order,int pair) noexcept
{ return 1.0/(2.0*std::sin(pi*(2.0*pair+(order%2?2.0:1.0))/(2.0*order))); }
// Interpolate a matched pair in the power domain, then recover a real,
// minimum-phase polynomial. There is no parallel phase cancellation at a
// stationary fractional setting. Bilinear-domain polynomials are expressed
// at the selected frequency to avoid ill-conditioned low-frequency roots.
struct PowerPolynomial { double lo,mid,hi; };
inline PowerPolynomial polynomialPower(double a,double b,double c,double k) noexcept
{
    const double l=a+b+c, m=2*k*(a-c), h=k*k*(a-b+c);
    return {l*l,m*m-2*l*h,h*h};
}
inline std::array<double,3> factorPower(PowerPolynomial p) noexcept
{
    const double l=std::sqrt(std::max(0.0,p.lo)),h=std::sqrt(std::max(0.0,p.hi));
    return {l,std::sqrt(std::max(0.0,p.mid+2*l*h)),h};
}
inline Coefficients powerMorph(const Coefficients& a,const Coefficients& b,double k,double t) noexcept
{
    if(t<=0) return a;
    if(t>=1) return b;
    const auto ad=polynomialPower(1,a.a1,a.a2,k),bd=polynomialPower(1,b.a1,b.a2,k);
    const auto an=polynomialPower(a.b0,a.b1,a.b2,k),bn=polynomialPower(b.b0,b.b1,b.b2,k);
    // Scale each endpoint at the pivot; each stage's intermediate power is
    // a positive weighted average of its two endpoint powers, never a sum
    // of complex transfers. Equal endpoint gains remain equal.
    const double u=(1-t)/std::max(1e-80,ad.lo+ad.mid+ad.hi),v=t/std::max(1e-80,bd.lo+bd.mid+bd.hi);
    const auto mix=[&](PowerPolynomial x,PowerPolynomial y){return PowerPolynomial{u*x.lo+v*y.lo,u*x.mid+v*y.mid,u*x.hi+v*y.hi};};
    const auto n=factorPower(mix(an,bn)),d=factorPower(mix(ad,bd));
    return analogSection(k,n[0],n[1],n[2],d[0],d[1],d[2]);
}
inline double slopeK(double rate,double hz,bool extended=false) noexcept
{ return std::tan(pi*std::clamp(hz,std::min<double>(minHz,frequencyLimit(rate)),extended?rate*.49:frequencyLimit(rate))/rate); }
// Continuous even-order Butterworth pole family. New low-Q pairs enter at
// zero gain; all existing pair dampings and gain shares change continuously.
// The resonant pair is always the same (highest Q), not an alternating pair.
inline double pairQ(int pairs,int i) noexcept {return butterQ(2*pairs,i);}
inline double movingPairQ(int pairs,int i,double t) noexcept
{
    if(i==pairs) return pairQ(pairs+1,i);
    const double a=pairQ(pairs,i),b=pairQ(pairs+1,i);
    return a*std::pow(b/a,t);
}
inline FilterDesign progressiveShelf(double rate,double hz,float gain,double q,FilterType type,double order,bool extended=false) noexcept
{
    const double k=slopeK(rate,hz,extended);
    const bool high=type==FilterType::highShelf;
    if(order<=2)
    {
        auto d=FilterDesign{};
        const double rz=std::pow(10.0,(high?-gain:gain)/40.0),rp=1/rz;
        const auto first=scaleNumerator(analogFirst(k,rz,1,rp,1),high?std::pow(10.0,gain/20.0):1.0);
        const auto second=designSection(rate,static_cast<float>(hz),gain,q,type,false,extended);
        d.sections[0]=powerMorph(first,second,k,order-1);return d;
    }
    const double pairs=order*.5;const int n=static_cast<int>(pairs);const double t=pairs-n;
    FilterDesign d;d.count=0;
    for(int i=n+(t>0?1:0)-1;i>=0;--i)
    {
        const double share=(i==n?t:1.0)/pairs;
        const double rz=std::pow(10.0,(high?-gain:gain)*share/80.0),rp=1/rz;
        const double scale=high?std::pow(10.0,gain*share/20.0):1.0;
        double sectionQ=movingPairQ(n,i,t);
        // Preserve the original Q at order two. At higher orders keep a
        // single resonant pair, with increasing damping protection at high Q.
        if(i==0) sectionQ*=std::pow(q/0.7071067811865476,1.0/std::sqrt(pairs));
        d.sections[d.count++]=scaleNumerator(analogSection(k,rz*rz,rz/sectionQ,1,rp*rp,rp/sectionQ,1),scale);
    }
    return d;
}
inline FilterDesign progressiveMovingShelf(double rate,double hz,float gain,double q,FilterType type,double order) noexcept
{
    const double lower=std::min<double>(minHz,rate*.49),upper=rate*.49;
    auto d=progressiveShelf(rate,std::clamp(hz,lower,upper),std::abs(gain),q,type,order,true);
    if(hz<lower || hz>upper)
    {
        const bool low=hz<lower;
        const double blend=low?std::clamp(hz/lower,0.0,1.0):std::clamp((rate*.5-hz)/(rate*.5-upper),0.0,1.0);
        const double endpoint=(low==(type==FilterType::highShelf))?std::pow(10.0,std::abs(gain)/20.0):1.0;
        const double pairs=std::max(1.0,order*.5),fraction=pairs-std::floor(pairs);
        for(int i=0;i<d.count;++i)
        {
            auto& c=d.sections[i];
            const double share=(i==0&&fraction>0?fraction:1.0)/pairs;
            const double constant=std::pow(endpoint,share);
            c.b0=constant+(c.b0-constant)*blend;c.b1=constant*c.a1+(c.b1-constant*c.a1)*blend;c.b2=constant*c.a2+(c.b2-constant*c.a2)*blend;
        }
    }
    if(gain<0)for(int i=0;i<d.count;++i){auto& c=d.sections[i];c={1/c.b0,c.a1/c.b0,c.a2/c.b0,c.b1/c.b0,c.b2/c.b0};}
    return d;
}
inline FilterDesign progressiveTilt(double rate,float hz,float gain,float q,float tilt,double order) noexcept
{
    FilterDesign d;d.count=0;const float half=gain*.5f;
    const auto append=[&](const FilterDesign& part,double scale=1.0){for(int i=0;i<part.count;++i)d.sections[d.count++]=i==0?scaleNumerator(part.sections[i],scale):part.sections[i];};
    if(tilt==100){append(progressiveShelf(rate,hz,-half,q,FilterType::lowShelf,order));append(progressiveShelf(rate,hz,half,q,FilterType::highShelf,order));}
    else
    {
        const double pivot=std::clamp<double>(hz,std::min<double>(minHz,frequencyLimit(rate)),frequencyLimit(rate)),nyquist=rate*.5;
        const double t=(100.0-std::clamp(tilt,-100.0f,100.0f))*.005;
        const auto lower=[pivot](double x){return minHz*std::expm1(x*std::log1p(pivot/minHz));};
        const auto upper=[pivot,nyquist](double x){return pivot+pivot*std::expm1(x*std::log(nyquist/pivot));};
        const double linear=std::pow(10.0,half/20.0);
        append(progressiveMovingShelf(rate,upper(t),-half,q,FilterType::lowShelf,order));
        append(progressiveMovingShelf(rate,lower(1-t),half,q,FilterType::highShelf,order));
        append(progressiveMovingShelf(rate,lower(t),-half,q,FilterType::highShelf,order),linear);
        append(progressiveMovingShelf(rate,upper(1-t),half,q,FilterType::lowShelf,order),1/linear);
    }
    return d;
}
// For cuts above order two, progressively introduce a pole pair while its
// cancelling zeros move out of the stopband. Full pairs converge to the
// even-order Butterworth family. Tune the resonance pair so the response
// exactly at FREQ remains Q for the entire 12–96 range.
inline FilterDesign progressiveCut(double rate,float hz,float q,FilterType type,double order) noexcept
{
    const double k=slopeK(rate,hz);
    FilterDesign d;d.count=0;
    if(order<=2)
    {
        d.count=1;d.sections[0]=powerMorph(designSection(rate,hz,0,q,type,true),designSection(rate,hz,0,q,type),k,order-1);return d;
    }
    const bool lp=type==FilterType::highCut;
    const double pairs=order*.5;const int n=static_cast<int>(pairs);const double t=pairs-n;
    double centreProduct=1;
    if(t>0)
    {
        const double pair=movingPairQ(n,n,t),r=1-t;
        const double b0=1,b1=r/pair,b2=r*r;
        d.sections[d.count++]=lp?analogSection(k,b0,b1,b2,1,1/pair,1):analogSection(k,b2,b1,b0,1,1/pair,1);
        centreProduct*=std::hypot(1-r*r,r/pair)*pair;
    }
    for(int i=n-1;i>=0;--i)
    {
        const double pair=i==0?q/centreProduct:movingPairQ(n,i,t);
        d.sections[d.count++]=designSection(rate,hz,0,pair,type);
        centreProduct*=pair;
    }
    return d;
}
// Low-pass prototype stages are transformed into real band biquads. Doing
// this before the transform keeps the two skirts symmetric in prewarped
// frequency, and avoids mismatched digital pole pairing between orders.
struct AnalogStage { std::array<double,3> n{1,0,0},d{1,1,0}; int degree=1; };
inline PowerPolynomial analogPower(const std::array<double,3>& p) noexcept
{ return {p[0]*p[0],p[1]*p[1]-2*p[0]*p[2],p[2]*p[2]}; }
inline AnalogStage morphPrototype(const AnalogStage& a,const AnalogStage& b,double t) noexcept
{
    const auto ad=analogPower(a.d),bd=analogPower(b.d),an=analogPower(a.n),bn=analogPower(b.n);
    const double u=(1-t)/(ad.lo+ad.mid+ad.hi),v=t/(bd.lo+bd.mid+bd.hi);
    const auto mix=[&](PowerPolynomial x,PowerPolynomial y){return factorPower({u*x.lo+v*y.lo,u*x.mid+v*y.mid,u*x.hi+v*y.hi});};
    return {mix(an,bn),mix(ad,bd),2};
}
inline void appendBandStage(FilterDesign& out,const AnalogStage& stage,double k,double B,FilterType type) noexcept
{
    const bool stop=type==FilterType::notch;
    using Pair=std::array<Complex,2>;
    const auto bilinear=[](Complex p){return (1.0+p)/(1.0-p);};
    const auto mapped=[&](Complex p,bool infinite)->Pair
    {
        if(infinite)return stop?Pair{bilinear({0,k}),bilinear({0,-k})}:Pair{Complex{1,0},Complex{-1,0}};
        if(stop&&std::abs(p)<1e-40)return {Complex{1,0},Complex{-1,0}};
        const Complex v=(stop?B/p:B*p)*.5,root=std::sqrt(v*v-k*k);
        // Use the product of the roots to avoid cancellation for large p.
        const auto large=std::abs(v+root)>=std::abs(v-root)?v+root:v-root;
        return {bilinear(large),bilinear(k*k/large)};
    };
    const auto transform=[&](const std::array<double,3>& c)->std::array<Pair,2>
    {
        std::array<Pair,2> result{};
        if(stage.degree==1){result[0]=mapped(c[1]==0?Complex{}:Complex{-c[0]/c[1],0},c[1]==0);return result;}
        if(c[2]==0)
        {
            result[0]=mapped(c[1]==0?Complex{}:Complex{-c[0]/c[1],0},c[1]==0);result[1]=mapped({},true);return result;
        }
        const double disc=c[1]*c[1]-4*c[0]*c[2];
        if(disc<0)
        {
            const auto p=mapped(Complex{-c[1]/(2*c[2]),std::sqrt(-disc)/(2*c[2])},false);
            result[0]={p[0],std::conj(p[0])};result[1]={p[1],std::conj(p[1])};
        }
        else
        {
            const double large=(-c[1]-std::sqrt(disc))/(2*c[2]);
            result[0]=mapped({large,0},false);result[1]=mapped({large!=0?c[0]/(c[2]*large):0,0},false);
        }
        return result;
    };
    const auto poles=transform(stage.d),zeros=transform(stage.n);
    const Complex ref=stop?Complex{1,0}:std::polar(1.0,-2*std::atan(k));
    const double gain=std::pow(stage.n[0]/stage.d[0],1.0/stage.degree);
    for(int i=0;i<stage.degree;++i)
    {
        const auto& p=poles[i];const auto& z=zeros[i];
        const double a1=-(p[0]+p[1]).real(),a2=(p[0]*p[1]).real(),b1=-(z[0]+z[1]).real(),b2=(z[0]*z[1]).real();
        const double scale=gain*std::abs((1.0-p[0]*ref)*(1.0-p[1]*ref))/std::max(1e-80,std::abs((1.0-z[0]*ref)*(1.0-z[1]*ref)));
        out.sections[out.count++]={scale,scale*b1,scale*b2,a1,a2};
    }
}
inline FilterDesign progressiveBand(double rate,float hz,float gain,float q,FilterType type,double order) noexcept
{
    if(order<=1)return originalDesign(rate,hz,gain,q*static_cast<float>(order),false,type);
    const double k=slopeK(rate,hz),B=k/q;
    const bool bell=type==FilterType::bell;
    FilterDesign d;d.count=0;
    const auto append=[&](AnalogStage stage){appendBandStage(d,stage,k,B,type);};
    if(order<=2)
    {
        const double rz=std::pow(10.0,gain/40.0),rp=1/rz,r2=std::sqrt(rz),p2=1/r2;
        const AnalogStage a=bell?AnalogStage{{rz,1,0},{rp,1,0},1}:AnalogStage{};
        const AnalogStage b=bell?AnalogStage{{r2*r2,std::sqrt(2.0)*r2,1},{p2*p2,std::sqrt(2.0)*p2,1},2}:AnalogStage{{1,0,0},{1,std::sqrt(2.0),1},2};
        append(order==2?b:morphPrototype(a,b,order-1));
    }
    else
    {
        const double pairs=order*.5;const int n=static_cast<int>(pairs);const double t=pairs-n;
        double centreProduct=1;
        if(t>0&&!bell)
        {
            const double pair=movingPairQ(n,n,t),r=1-t;
            append({{1,r/pair,r*r},{1,1/pair,1},2});centreProduct*=std::hypot(1-r*r,r/pair)*pair;
        }
        for(int i=n+(t>0&&bell?1:0)-1;i>=0;--i)
        {
            const double pair=bell?movingPairQ(n,i,t):(i==0?0.7071067811865476/centreProduct:movingPairQ(n,i,t));
            if(bell)
            {
                const double share=(i==n?t:1.0)/pairs,rz=std::pow(10.0,gain*share/80.0),rp=1/rz;
                append({{rz*rz,rz/pair,1},{rp*rp,rp/pair,1},2});
            }
            else{append({{1,0,0},{1,1/pair,1},2});centreProduct*=pair;}
        }
    }
    std::sort(d.sections.begin(),d.sections.begin()+d.count,[](const auto& a,const auto& b){return a.a2<b.a2;});
    return d;
}
inline FilterDesign design(double rate,float hz,float gain,float q,bool kill,FilterType type=FilterType::bell,float slope=defaultSlope,float tilt=100.0f) noexcept
{
    q=std::clamp(q,minQ,maxQ);slope=std::clamp(slope,minSlope,maxSlope);
    if(slope==defaultSlope)
    {
        auto d=originalDesign(rate,hz,gain,q,kill,type,1,tilt);
        return d;
    }
    if(kill)type=FilterType::notch;
    FilterDesign d;
    if(isCut(type))d=progressiveCut(rate,hz,q,type,slope/6.0);
    else if(type==FilterType::lowShelf||type==FilterType::highShelf)d=progressiveShelf(rate,hz,gain,q,type,slope/6.0);
    else if(type==FilterType::tilt)d=progressiveTilt(rate,hz,gain,q,tilt,slope/6.0);
    else d=progressiveBand(rate,hz,gain,q,type,slope/12.0);
    return d;
}
// Double precision transposed direct form II. Linear interpolation between
// stable second-order denominators stays in the convex Schur-stable region.
class Section
{
public:
    void prepare(double rate) noexcept { rampLength = std::max(1, static_cast<int>(rate * 0.020)); reset(); }
    void reset() noexcept { *this = Section(rampLength); }
    void configure(bool wanted, const Coefficients& next,bool immediate=false) noexcept
    {
        if (!wanted && blend == 0.0 && blendTarget == 0.0) return;
        if (wanted)
        {
            if (blend == 0.0 && blendTarget == 0.0)
            {
                current = target = next;
                remaining = 0; states = {};
            }
            else if (next.b0 != target.b0 || next.b1 != target.b1 || next.b2 != target.b2 || next.a1 != target.a1 || next.a2 != target.a2)
            {
                target = next; remaining = rampLength;
            }
        }
        const double nextBlend = wanted ? 1.0 : 0.0;
        if (immediate) { if(wanted){current=target=next;remaining=0;} blend=blendTarget=nextBlend;blendRemaining=0; if(!wanted) states={}; }
        else if (nextBlend != blendTarget) { blendTarget = nextBlend; blendRemaining = rampLength; }
    }
    bool running() const noexcept { return blend != 0.0 || blendRemaining != 0; }
    void process(float& left, float& right) noexcept
    {
        if (!running()) return;
        if (remaining > 0) { current.approach(target, 1.0 / remaining); if (--remaining == 0) current = target; }
        if (blendRemaining > 0) { blend += (blendTarget-blend) / blendRemaining; if (--blendRemaining == 0) blend = blendTarget; }
        if (blend == 0.0 && blendTarget == 0.0) { states = {}; return; }
        left = tick(left, states[0]); right = tick(right, states[1]);
    }
private:
    explicit Section(int ramp) noexcept : rampLength(ramp) {}
public:
    Section() = default;
private:
    struct State { double z1 = 0.0, z2 = 0.0; };
    float tick(float input, State& state) const noexcept
    {
        const double x = std::isfinite(input) ? input : 0.0;
        const double y = current.b0*x + state.z1;
        state.z1 = current.b1*x - current.a1*y + state.z2;
        state.z2 = current.b2*x - current.a2*y;
        if (!std::isfinite(y) || !std::isfinite(state.z1) || !std::isfinite(state.z2)) { state = {}; return 0.0f; }
        return static_cast<float>(x + (y-x)*blend);
    }
    int rampLength = 882, remaining = 0, blendRemaining = 0;
    double blend = 0.0, blendTarget = 0.0;
    Coefficients current, target;
    std::array<State, 2> states {};
};
// A topology-preserving state-variable realization of the same biquad.
// The two integrator states have a common meaning across filter shapes,
// unlike direct-form delay states. This prevents large state discontinuities
// when a steep cut changes into a shelf (or vice versa).
struct SvfParameters
{
    double g=1.0, k=1.4142135623730951, m0=1.0, m1=0.0, m2=0.0;
    static SvfParameters from(const Coefficients& c) noexcept
    {
        const double high = 1.0-c.a1+c.a2, low = 1.0+c.a1+c.a2;
        const double g = std::sqrt(low/high);
        const double k = 2.0*(1.0-c.a2)/(high*g);
        const double m0 = (c.b0-c.b1+c.b2)/high;
        const double m2 = (c.b0+c.b1+c.b2)/low-m0;
        const double m1 = 2.0*(c.b0-c.b2-m0*(1.0-c.a2))/(high*g);
        return {g,k,m0,m1,m2};
    }
    void approach(const SvfParameters& p,double f) noexcept
    {
        g+=(p.g-g)*f; k+=(p.k-k)*f; m0+=(p.m0-m0)*f; m1+=(p.m1-m1)*f; m2+=(p.m2-m2)*f;
    }
};
class ModernSection
{
public:
    void prepare(double rate) noexcept { rampLength=std::max(1,static_cast<int>(rate*.020)); reset(); }
    void reset() noexcept { *this=ModernSection(rampLength); }
    void configure(bool wanted,const Coefficients& next,bool immediate=false) noexcept
    {
        if (!wanted && blend==0.0 && blendTarget==0.0) return;
        if (wanted)
        {
            if (blend==0.0 && blendTarget==0.0)
            {
                targetCoefficients=next; current=target=SvfParameters::from(next);
                remaining=0; states={}; update();
            }
            else if (next.b0!=targetCoefficients.b0 || next.b1!=targetCoefficients.b1 || next.b2!=targetCoefficients.b2 || next.a1!=targetCoefficients.a1 || next.a2!=targetCoefficients.a2)
            {
                targetCoefficients=next; target=SvfParameters::from(next); remaining=rampLength;
            }
        }
        const double nextBlend=wanted?1.0:0.0;
        if(immediate) { if(wanted){targetCoefficients=next;current=target=SvfParameters::from(next);remaining=0;update();} blend=blendTarget=nextBlend;blendRemaining=0;if(!wanted)states={}; }
        else if (nextBlend!=blendTarget) { blendTarget=nextBlend; blendRemaining=rampLength; }
    }
    bool running() const noexcept { return blend!=0.0 || blendRemaining!=0; }
    void process(float& left,float& right) noexcept
    {
        if (!running()) return;
        if (remaining>0) { current.approach(target,1.0/remaining); if (--remaining==0) current=target; update(); }
        if (blendRemaining>0) { blend+=(blendTarget-blend)/blendRemaining; if (--blendRemaining==0) blend=blendTarget; }
        if (blend==0.0 && blendTarget==0.0) { states={}; return; }
        left=tick(left,states[0]); right=tick(right,states[1]);
    }
    ModernSection()=default;
private:
    explicit ModernSection(int ramp) noexcept : rampLength(ramp) {}
    struct State { double s1=0,s2=0; };
    void update() noexcept { a1=1.0/(1.0+current.g*(current.g+current.k)); a2=current.g*a1; a3=current.g*a2; }
    float tick(float input,State& s) const noexcept
    {
        const double x=std::isfinite(input)?input:0.0, v3=x-s.s2;
        const double v1=a1*s.s1+a2*v3, v2=s.s2+a2*s.s1+a3*v3;
        s.s1=2*v1-s.s1; s.s2=2*v2-s.s2;
        const double y=current.m0*x+current.m1*v1+current.m2*v2;
        if (!std::isfinite(y) || !std::isfinite(s.s1) || !std::isfinite(s.s2)) { s={}; return 0.0f; }
        return static_cast<float>(x+(y-x)*blend);
    }
    int rampLength=882,remaining=0,blendRemaining=0;
    double blend=0,blendTarget=0,a1=0,a2=0,a3=0;
    Coefficients targetCoefficients;
    SvfParameters current,target;
    std::array<State,2> states {};
};
// Preserve the original low-order Bell/Kill and SVF realization.
class ClassicEndpoint
{
public:
    void prepare(double rate) noexcept
    {
        rampLength=std::max(1,static_cast<int>(rate*.020));
        legacy.prepare(rate);for(auto& section:sections)section.prepare(rate);reset();
    }
    void reset() noexcept
    {
        legacy.reset();for(int i=0;i<activeCount;++i)sections[i].reset();
        activeCount=0;mode=modeTarget=0.0;modeRemaining=0;
    }
    void configure(bool wanted,const std::array<Coefficients,maxSections>& coeff,int count,bool modern,bool immediate=false) noexcept
    {
        const double nextMode=modern?1.0:0.0;
        if(wanted)
        {
            if(!legacy.running()&&activeCount==0){mode=modeTarget=nextMode;modeRemaining=0;}
            else if(nextMode!=modeTarget){modeTarget=nextMode;modeRemaining=rampLength;}
        }
        if(immediate){mode=modeTarget=nextMode;modeRemaining=0;}
        legacy.configure(wanted&&!modern,coeff[0],immediate);
        const int previousCount=activeCount;activeCount=0;
        for(int i=0;i<std::max(previousCount,wanted&&modern?count:0);++i)
        {
            sections[i].configure(wanted&&modern&&i<count,coeff[i],immediate);
            if(sections[i].running())activeCount=i+1;
        }
    }
    bool running() const noexcept {return legacy.running()||activeCount!=0;}
    void process(float& left,float& right) noexcept
    {
        if(modeRemaining>0){mode+=(modeTarget-mode)/modeRemaining;if(--modeRemaining==0)mode=modeTarget;}
        if(mode==0.0&&activeCount==0){legacy.process(left,right);return;}
        if(mode==1.0&&!legacy.running()){for(int i=0;i<activeCount;++i)sections[i].process(left,right);return;}
        float modernL=left,modernR=right;legacy.process(left,right);
        for(int i=0;i<activeCount;++i)sections[i].process(modernL,modernR);
        left=static_cast<float>(left+(modernL-left)*mode);right=static_cast<float>(right+(modernR-right)*mode);
    }
private:
    double mode=0,modeTarget=0;
    int rampLength=882,modeRemaining=0,activeCount=0;
    Section legacy;
    std::array<ModernSection,4> sections;
};
// New high-order designs use fixed, individually stable SOS paths. Never
// interpolate the internal states or coefficients of a moving cascade.
class FixedEndpoint
{
    struct Path
    {
        std::array<Coefficients,maxSections> coeff{};
        struct State {double z1=0,z2=0;};
        std::array<std::array<State,maxSections>,2> state{};
        int count=0;
        bool matches(const std::array<Coefficients,maxSections>& c,int n) const noexcept
        {
            if(n!=count)return false;
            for(int i=0;i<n;++i){const auto& a=coeff[i];const auto& b=c[i];if(a.b0!=b.b0||a.b1!=b.b1||a.b2!=b.b2||a.a1!=b.a1||a.a2!=b.a2)return false;}
            return true;
        }
        void set(const std::array<Coefficients,maxSections>& c,int n) noexcept {coeff=c;state={};count=n;}
        double tick(double x,int ch) noexcept
        {
            for(int i=0;i<count;++i)
            {
                auto& st=state[ch][i];const auto& c=coeff[i];const double y=c.b0*x+st.z1;
                st.z1=c.b1*x-c.a1*y+st.z2;st.z2=c.b2*x-c.a2*y;
                if(std::abs(st.z1)<1.0e-30)st.z1=0;
                if(std::abs(st.z2)<1.0e-30)st.z2=0;
                if(!std::isfinite(y)||!std::isfinite(st.z1)||!std::isfinite(st.z2)){st={};return 0;}
                x=y;
            }
            return x;
        }
    };
public:
    void prepare(double rate) noexcept {ramp=std::max(1,static_cast<int>(rate*.020));reset();}
    void reset() noexcept {paths={};current=changing=remaining=0;mix=target=0;}
    bool running() const noexcept {return mix!=0.0||remaining!=0;}
    void configure(bool wanted,const std::array<Coefficients,maxSections>& coeff,int count,bool immediate=false) noexcept
    {
        if(immediate)
        {
            if(wanted){if(!paths[current].matches(coeff,count)) { if(changing>0 && paths[1-current].matches(coeff,count)) current=1-current; else paths[current].set(coeff,count); } mix=target=1;changing=remaining=0;}
            else reset();
            return;
        }
        if(wanted&&changing==0&&!paths[current].matches(coeff,count))
        {
            if(!running())paths[current].set(coeff,count);
            else{paths[1-current].set(coeff,count);changing=ramp;}
        }
        const double next=wanted?1.0:0.0;
        if(next!=target){target=next;remaining=ramp;}
    }
    void process(float& left,float& right) noexcept
    {
        if(!running())return;
        if(remaining>0){mix+=(target-mix)/remaining;if(--remaining==0)mix=target;}
        if(mix==0.0){reset();return;}
        double l=paths[current].tick(left,0),r=paths[current].tick(right,1);
        if(changing>0)
        {
            const int other=1-current;const double t=1.0-static_cast<double>(changing-1)/ramp;
            l+=(paths[other].tick(left,0)-l)*t;r+=(paths[other].tick(right,1)-r)*t;
            if(--changing==0)current=other;
        }
        left=static_cast<float>(left+(l-left)*mix);right=static_cast<float>(right+(r-right)*mix);
    }
private:
    std::array<Path,2> paths{};
    int ramp=882,current=0,changing=0,remaining=0;
    double mix=0,target=0;
};
class EndpointBand
{
public:
    void prepare(double rate) noexcept {ramp=std::max(1,static_cast<int>(rate*.020));classic.prepare(rate);fixed.prepare(rate);reset();}
    void reset() noexcept {classic.reset();if(fixed.running())fixed.reset();mix=target=0;remaining=0;}
    bool running() const noexcept {return classic.running()||fixed.running();}
    void configure(bool wanted,const std::array<Coefficients,maxSections>& coeff,int count,bool modern,bool useClassic,bool immediate=false) noexcept
    {
        if(wanted)
        {
            const double next=useClassic?0.0:1.0;
            if(!running()){mix=target=next;remaining=0;}
            else if(next!=target){target=next;remaining=ramp;}
            if(immediate){mix=target=next;remaining=0;}
            if(useClassic){classic.configure(true,coeff,count,modern,immediate);if(mix==0.0&&remaining==0&&fixed.running())fixed.reset();}
            else{fixed.configure(true,coeff,count,immediate);if(mix==1.0&&remaining==0&&classic.running())classic.reset();}
        }
        else {classic.configure(false,coeff,0,false,immediate);fixed.configure(false,coeff,0,immediate);}
    }
    void process(float& left,float& right) noexcept
    {
        if(remaining>0){mix+=(target-mix)/remaining;if(--remaining==0)mix=target;}
        if(mix==0.0){classic.process(left,right);if(remaining==0&&fixed.running())fixed.reset();return;}
        if(mix==1.0){fixed.process(left,right);if(remaining==0&&classic.running())classic.reset();return;}
        float l=left,r=right;classic.process(left,right);fixed.process(l,r);
        left=static_cast<float>(left+(l-left)*mix);right=static_cast<float>(right+(r-right)*mix);
    }
private:
    ClassicEndpoint classic;FixedEndpoint fixed;
    int ramp=882,remaining=0;double mix=0,target=0;
};
// A single designed cascade at every slope. Parallel paths are used only
// temporarily when a real parameter change requires a click-safe transition.
class Band
{
public:
    void prepare(double rate) noexcept {sampleRate=std::max(1.0,rate);path.prepare(sampleRate);reset();}
    void reset() noexcept {path.reset();valid=false;}
    void configure(bool enabled,float hz,float gain,float q,bool kill=false,
                   FilterType type=FilterType::bell,float slope=defaultSlope,float tilt=100.0f,bool immediate=false) noexcept
    {
        const bool wanted=enabled&&(kill||!usesGain(type)||std::abs(gain)>=0.0001f);
        if(wanted&&(!valid||hz!=lastHz||gain!=lastGain||q!=lastQ||kill!=lastKill||type!=lastType||slope!=lastSlope||(type==FilterType::tilt&&!kill&&tilt!=lastTilt)))
        {
            cached=design(sampleRate,hz,gain,q,kill,type,slope,tilt);
            valid=true;lastHz=hz;lastGain=gain;lastQ=q;lastKill=kill;lastType=type;lastSlope=slope;lastTilt=tilt;
        }
        path.configure(wanted,cached.sections,cached.count,type!=FilterType::bell||cached.count!=1,cached.classic,immediate);
    }
    bool running() const noexcept {return path.running();}
    void process(float& left,float& right) noexcept {path.process(left,right);}
private:
    double sampleRate=44100;
    bool valid=false,lastKill=false;
    float lastHz=0,lastGain=0,lastQ=0,lastTilt=100,lastSlope=defaultSlope;
    FilterType lastType=FilterType::bell;
    FilterDesign cached;
    EndpointBand path;
};
// Route the unchanged filter core in the L/R and M/S bases. Only bases
// needed by the current or outgoing mode are processed. Route changes are
// crossfaded as parallel deltas, so the dry component is never duplicated.
class RoutedBand
{
public:
    void prepare(double rate) noexcept
    {
        rampLength=std::max(1,static_cast<int>(rate*.020));
        lr.prepare(rate); ms.prepare(rate); reset();
    }
    void reset() noexcept
    {
        lr.reset(); ms.reset(); weights=target={1,1,0,0}; remaining=0;
        lrUsed=msUsed=false;
    }
    void configure(bool enabled,float hz,float gain,float q,bool kill,
                   FilterType type,float slope,ChannelMode mode,bool mono=false,float tilt=100.0f,bool immediate=false) noexcept
    {
        if (mono && mode==ChannelMode::side) enabled=false;
        mode=effectiveChannel(mode,mono);
        std::array<double,4> next{};
        switch (mode)
        {
            case ChannelMode::stereo: next={1,1,0,0}; break;
            case ChannelMode::left: next[0]=1; break;
            case ChannelMode::right: next[1]=1; break;
            case ChannelMode::mid: next[2]=1; break;
            case ChannelMode::side: next[3]=1; break;
        }
        if (!running()) { weights=target=next; remaining=0; }
        else if (next!=target) { target=next; remaining=rampLength; }
        const bool needLr=weights[0]!=0 || weights[1]!=0 || target[0]!=0 || target[1]!=0;
        const bool needMs=weights[2]!=0 || weights[3]!=0 || target[2]!=0 || target[3]!=0;
        if (needLr) lr.configure(enabled,hz,gain,q,kill,type,slope,tilt,immediate);
        else if (lrUsed) lr.reset();
        if (needMs) ms.configure(enabled,hz,gain,q,kill,type,slope,tilt,immediate);
        else if (msUsed) ms.reset();
        lrUsed=needLr; msUsed=needMs;
    }
    bool running() const noexcept { return lr.running() || ms.running(); }
    void process(float& left,float& right) noexcept
    {
        if (remaining>0)
        {
            for (size_t i=0;i<weights.size();++i) weights[i]+=(target[i]-weights[i])/remaining;
            if (--remaining==0) weights=target;
        }
        const bool useLr=weights[0]!=0 || weights[1]!=0;
        const bool useMs=weights[2]!=0 || weights[3]!=0;
        // Keep the default stereo path sample-exact, with no conversion.
        if (!useMs && weights[0]==1 && weights[1]==1) { lr.process(left,right); return; }
        const float dryL=left,dryR=right;
        double dl=0,dr=0;
        if (useLr)
        {
            float l=dryL,r=dryR; lr.process(l,r);
            dl=weights[0]*(static_cast<double>(l)-dryL);
            dr=weights[1]*(static_cast<double>(r)-dryR);
        }
        if (useMs)
        {
            const float m=static_cast<float>((static_cast<double>(dryL)+dryR)*0.5);
            const float s=static_cast<float>((static_cast<double>(dryL)-dryR)*0.5);
            float fm=m,fs=s; ms.process(fm,fs);
            const double dm=weights[2]*(static_cast<double>(fm)-m), ds=weights[3]*(static_cast<double>(fs)-s);
            dl+=dm+ds; dr+=dm-ds;
        }
        left=static_cast<float>(dryL+dl); right=static_cast<float>(dryR+dr);
    }
private:
    Band lr,ms;
    std::array<double,4> weights{1,1,0,0},target{1,1,0,0};
    int rampLength=882,remaining=0;
    bool lrUsed=false,msUsed=false;
};
}
