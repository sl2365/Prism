#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <complex>

namespace prismEq
{
constexpr int pointCount = 16, killCount = 7;
// Assignment values are 0 (unassigned), or 1..16 (point identity).
inline bool killValue(bool base, float canonical, bool bipolar, bool negative, float depth) noexcept
{
    const float movement = (2.0f * std::clamp(canonical, 0.0f, 1.0f) - 1.0f) * std::clamp(depth, 0.0f, 1.0f);
    if (bipolar) return movement >= 0.5f ? true : movement <= -0.5f ? false : base;
    return movement >= 0.5f ? !negative : base;
}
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
// Stable internal choice IDs. Menu order is independent of these IDs.
enum class ChannelMode { stereo, left, right, mid, side };
constexpr std::array<const char*,5> channelNames {{ "Stereo", "Left", "Right", "Mid", "Side" }};
inline ChannelMode channelMode(int index) noexcept { return static_cast<ChannelMode>(std::clamp(index,0,4)); }
// On a mono bus, all modes except Side operate on the one available channel.
inline ChannelMode effectiveChannel(ChannelMode mode, bool mono) noexcept
{ return mono && mode != ChannelMode::side ? ChannelMode::stereo : mode; }
enum class FilterType { bell, lowShelf, highShelf, lowCut, highCut, notch, bandPass, tilt, kill };
constexpr std::array<const char*, 9> filterNames {{ "Bell", "Low Shelf", "High Shelf", "Low Cut", "High Cut", "Notch", "Band Pass", "Tilt", "Kill" }};
constexpr std::array<int, 5> slopeDb {{ 6, 12, 24, 36, 48 }};
inline FilterType filterType(int index) noexcept { return static_cast<FilterType>(std::clamp(index, 0, 8)); }
inline bool usesGain(FilterType type) noexcept { return type == FilterType::bell || type == FilterType::lowShelf || type == FilterType::highShelf || type == FilterType::tilt; }
inline bool usesSlope(FilterType type) noexcept { return type == FilterType::lowCut || type == FilterType::highCut; }
inline bool usesQ(FilterType type, int slope) noexcept { return type != FilterType::kill && (!usesSlope(type) || slope != 0); }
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
    std::array<Coefficients, 4> sections {};
    int count = 1;
    Complex transfer(Complex z) const noexcept
    {
        const auto z2=z*z;
        Complex h{1,0};
        for (int i=0;i<count;++i)
        {
            const auto& c=sections[i];
            h *= (c.b0+c.b1*z+c.b2*z2)/(1.0+c.a1*z+c.a2*z2);
        }
        return h;
    }
    double responseDb(double rate, double hz) const noexcept
    {
        double db = 0.0;
        for (int i = 0; i < count; ++i) db += sections[i].responseDb(rate, hz);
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
inline FilterDesign design(double rate, float hz, float gain, float q, bool kill,
                           FilterType type = FilterType::bell, int slope = 1, float tilt = 100.0f) noexcept
{
    FilterDesign d;
    q = std::clamp(q, minQ, maxQ);
    if (kill || type == FilterType::notch) d.sections[0] = Coefficients::notch(rate,hz,q);
    else if (type == FilterType::bell) d.sections[0] = Coefficients::bell(rate,hz,gain,q);
    else if (usesSlope(type))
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
// Double precision transposed direct form II. Linear interpolation between
// stable second-order denominators stays in the convex Schur-stable region.
class Section
{
public:
    void prepare(double rate) noexcept { rampLength = std::max(1, static_cast<int>(rate * 0.020)); reset(); }
    void reset() noexcept { *this = Section(rampLength); }
    void configure(bool wanted, const Coefficients& next) noexcept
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
        if (nextBlend != blendTarget) { blendTarget = nextBlend; blendRemaining = rampLength; }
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
    void configure(bool wanted,const Coefficients& next) noexcept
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
        if (nextBlend!=blendTarget) { blendTarget=nextBlend; blendRemaining=rampLength; }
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
// Cache designs at block rate. Preserve the original Bell/Kill realization;
// newer shapes use the common SVF state space and inactive sections sleep.
class Band
{
public:
    void prepare(double rate) noexcept
    {
        sampleRate=std::max(1.0,rate); rampLength=std::max(1,static_cast<int>(sampleRate*.020));
        legacy.prepare(sampleRate);
        for (auto& section : sections) section.prepare(sampleRate);
        reset();
    }
    void reset() noexcept
    {
        legacy.reset(); for (auto& section : sections) section.reset();
        valid=false; activeCount=0; mode=modeTarget=0.0; modeRemaining=0;
    }
    void configure(bool enabled,float hz,float gain,float q,bool kill=false,
                   FilterType type=FilterType::bell,int slope=1,float tilt=100.0f) noexcept
    {
        const bool wanted=enabled && (kill || !usesGain(type) || std::abs(gain)>=0.0001f);
        const bool modern=type!=FilterType::bell;
        const double nextMode=modern?1.0:0.0;
        if (!legacy.running() && activeCount==0) { mode=modeTarget=nextMode; modeRemaining=0; }
        else if (nextMode!=modeTarget) { modeTarget=nextMode; modeRemaining=rampLength; }
        if (wanted && (!valid || hz!=lastHz || gain!=lastGain || q!=lastQ || kill!=lastKill || type!=lastType || slope!=lastSlope || (type==FilterType::tilt && !kill && tilt!=lastTilt)))
        {
            cached=design(sampleRate,hz,gain,q,kill,type,slope,tilt);
            valid=true; lastHz=hz; lastGain=gain; lastQ=q; lastKill=kill; lastType=type; lastSlope=slope; lastTilt=tilt;
        }
        legacy.configure(wanted && !modern,cached.sections[0]);
        activeCount=0;
        for (int i=0;i<4;++i)
        {
            sections[i].configure(wanted && modern && i<cached.count,cached.sections[i]);
            if (sections[i].running()) activeCount=i+1;
        }
    }
    bool running() const noexcept { return legacy.running() || activeCount!=0; }
    void process(float& left,float& right) noexcept
    {
        if (modeRemaining>0) { mode+=(modeTarget-mode)/modeRemaining; if (--modeRemaining==0) mode=modeTarget; }
        if (mode==0.0 && activeCount==0) { legacy.process(left,right); return; }
        if (mode==1.0 && !legacy.running()) { for (int i=0;i<activeCount;++i) sections[i].process(left,right); return; }
        float modernL=left,modernR=right;
        legacy.process(left,right);
        for (int i=0;i<activeCount;++i) sections[i].process(modernL,modernR);
        left=static_cast<float>(left+(modernL-left)*mode); right=static_cast<float>(right+(modernR-right)*mode);
    }
private:
    double sampleRate=44100.0, mode=0,modeTarget=0;
    int rampLength=882,modeRemaining=0,activeCount=0,lastSlope=1;
    bool valid=false,lastKill=false;
    float lastHz=0,lastGain=0,lastQ=0,lastTilt=100;
    FilterType lastType=FilterType::bell;
    FilterDesign cached;
    Section legacy;
    std::array<ModernSection,4> sections;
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
                   FilterType type,int slope,ChannelMode mode,bool mono=false,float tilt=100.0f) noexcept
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
        if (needLr) lr.configure(enabled,hz,gain,q,kill,type,slope,tilt);
        else if (lrUsed) lr.reset();
        if (needMs) ms.configure(enabled,hz,gain,q,kill,type,slope,tilt);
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
