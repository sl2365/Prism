#pragma once
#include "PrismEQ.h"

namespace prismEq::killBands
{
constexpr int minBands=3, maxBands=7;
constexpr std::array<const char*,3> slopeNames{{"Soft","Sharp","Max"}};
// 0.1 dB ripple, 112 dB stopband elliptic analog lowpass prototypes.
// Generated from scipy.signal.ellipap; positive-imaginary poles/zeros only.
struct PrototypePair { double re, im, zero; };
constexpr std::array<PrototypePair,5> prototype10 {{
    {-0.29912032726304605, 0.19359847835780097, 8.0510229936861712},
    {-0.24434149736451446, 0.54012695693016821, 2.8569491132661637},
    {-0.1659045729525776, 0.79272036176612037, 1.9199994821206514},
    {-0.091555407188342874, 0.94560267016556943, 1.5915131737111674},
    {-0.028783059511761414, 1.0153230755975078, 1.4734145478374625},
}};
constexpr std::array<PrototypePair,6> prototype12 {{
    {-0.27602647347698783, 0.17828405278183071, 7.333580388857885},
    {-0.2274273563634322, 0.49851293685620696, 2.5957657875691269},
    {-0.15904696308309507, 0.73556082860894934, 1.7339477744535967},
    {-0.097198078581298128, 0.8867121518253136, 1.4202958880906522},
    {-0.050460022858163131, 0.97125195446970369, 1.2858639757467989},
    {-0.015436411365382711, 1.0083302014481721, 1.2336525997018766},
}};
constexpr std::array<PrototypePair,8> prototype16 {{
    {-0.25738442834200009, 0.16611284940763477, 6.8045530972402828},
    {-0.21276118131882796, 0.46487434932346039, 2.4061867751411175},
    {-0.15043561813478837, 0.68731650387335053, 1.6036106371896399},
    {-0.095245386829060974, 0.83186013711817763, 1.307598866694974},
    {-0.055951689554753728, 0.91801655256322467, 1.1738165827264659},
    {-0.030812451239273349, 0.96641535545074664, 1.108570852491612},
    {-0.015121254757405984, 0.99171826006810726, 1.0768338209148016},
    {-0.0045148880448746802, 1.0024661028028841, 1.0638038176106399},
}};

inline double crossover(int count,int edge) noexcept
{ return static_cast<double>(minHz)*std::pow(static_cast<double>(maxHz/minHz),static_cast<double>(edge+1)/count); }
struct Range { double low=0, high=0; };
inline Range range(double rate,float low,float high) noexcept
{
    const double nyquist=rate*.5;
    if (low>high) std::swap(low,high);
    return {low<=minHz?0.0:std::min<double>(low,nyquist),high>=maxHz?nyquist:std::min<double>(high,nyquist)};
}
inline float centre(float low,float high) noexcept { return std::sqrt(low*high); }
inline bool coversAll(double rate,std::array<Range,pointCount> ranges,size_t count) noexcept
{
    if (!count) return false;
    std::sort(ranges.begin(),ranges.begin()+count,[](Range a,Range b){return a.low<b.low;});
    double end=0;
    for (size_t i=0;i<count;++i) { if (ranges[i].low>end) return false; end=std::max(end,ranges[i].high); }
    return end>=rate*.5;
}
struct Design
{
    std::array<Coefficients,16> sections{};
    int count=0;
    bool mute=false;
    Complex transfer(Complex z) const noexcept
    {
        if (mute) return {};
        Complex h{1,0}; const auto z2=z*z;
        for (int i=0;i<count;++i) { const auto& c=sections[i]; h*=(c.b0+c.b1*z+c.b2*z2)/(1.0+c.a1*z+c.a2*z2); }
        return h;
    }
    double responseDb(double rate,double hz) const noexcept
    { return 10.0*std::log10(std::max(1.0e-30,std::norm(transfer(std::polar(1.0,-2.0*pi*hz/rate))))); }
};
inline Design design(double rate,float low,float high,int slope) noexcept
{
    Design result;
    const auto r=range(rate,low,high);
    const double nyquist=rate*.5;
    if (!(r.high>r.low)) return result;
    if (r.low==0 && r.high>=nyquist) { result.mute=true; return result; }
    const bool hp=r.low==0, lp=r.high>=nyquist;
    const auto prewarp=[rate](double hz){return std::tan(pi*hz/rate);};
    const double a=hp?0:prewarp(r.low), b=lp?0:prewarp(r.high);
    const double ratio=slope<=0?1.46028362120443:slope==1?1.22771008634006:1.06229435522604;
    const auto bilinear=[](Complex x){return (1.0+x)/(1.0-x);};
    // Normalise each SOS at the passband endpoint; avoids a large gain in
    // one section and preserves the prototype's bounded passband ripple.
    const auto append=[&](Complex pole,Complex zero)
    {
        const auto p=bilinear(pole),z=bilinear(zero);
        const double a1=-2*p.real(),a2=std::norm(p),b1=-2*z.real(),b2=std::norm(z);
        const double ref=hp?-1.0:1.0;
        const double k=std::norm(1.0-ref*p)/std::norm(1.0-ref*z);
        result.sections[static_cast<size_t>(result.count++)]={k,k*b1,k*b2,a1,a2};
    };
    const auto build=[&](const auto& prototype)
    {
        for (auto t:prototype)
        {
            const Complex p{t.re,t.im},z{0,t.zero};
            if (hp) append(b*ratio/p,b*ratio/z);
            else if (lp) append(a/ratio*p,a/ratio*z);
            else
            {
                const double bandwidth=(b-a)*ratio, centreSquared=a*b;
                const auto u=bandwidth/(2.0*p),v=bandwidth/(2.0*z);
                const auto pr=std::sqrt(u*u-centreSquared),zr=std::sqrt(v*v-centreSquared);
                // Pair each lower/upper pole with its corresponding zero.
                auto p1=u+pr,p2=u-pr,z1=v+zr,z2=v-zr;
                if (std::abs(p1)>std::abs(p2)) std::swap(p1,p2);
                if (std::abs(z1)>std::abs(z2)) std::swap(z1,z2);
                append(p1,z1); append(p2,z2);
            }
        }
    };
    if (slope<=0) build(prototype10); else if (slope==1) build(prototype12); else build(prototype16);
    std::sort(result.sections.begin(),result.sections.begin()+result.count,[](const auto& x,const auto& y){return x.a2<y.a2;});
    return result;
}
// Audition the selected range directly, rather than subtracting a causal
// band-stop output (whose passband phase would leak unrelated frequencies).
// LOW/HIGH are the passband edges; use the same elliptic slope prototypes.
inline Design monitorDesign(double rate,float low,float high,int slope) noexcept
{
    Design result;
    const auto r=range(rate,low,high);
    const double nyquist=rate*.5;
    if (!(r.high>r.low)) { result.mute=true; return result; }
    if (r.low==0 && r.high>=nyquist) return result;
    const bool lp=r.low==0, hp=r.high>=nyquist;
    const auto prewarp=[rate](double hz){return std::tan(pi*hz/rate);};
    const double a=lp?0:prewarp(r.low), b=hp?0:prewarp(r.high);
    const auto bilinear=[](Complex x){return (1.0+x)/(1.0-x);};
    const auto ref=lp?Complex{1,0}:hp?Complex{-1,0}:bilinear(Complex{0,-std::sqrt(a*b)});
    const auto append=[&](Complex pole,Complex zero)
    {
        const auto p=bilinear(pole),z=bilinear(zero);
        const double a1=-2*p.real(),a2=std::norm(p),b1=-2*z.real(),b2=std::norm(z);
        const double k=std::abs((1.0-ref*p)*(1.0-ref*std::conj(p)))
                     / std::abs((1.0-ref*z)*(1.0-ref*std::conj(z)));
        result.sections[static_cast<size_t>(result.count++)]={k,k*b1,k*b2,a1,a2};
    };
    const auto build=[&](const auto& prototype)
    {
        for (auto t:prototype)
        {
            const Complex p{t.re,t.im},z{0,t.zero};
            if (lp) append(b*p,b*z);
            else if (hp) append(a/p,a/z);
            else
            {
                const auto u=(b-a)*p/2.0,v=(b-a)*z/2.0;
                const auto pr=std::sqrt(u*u-a*b),zr=std::sqrt(v*v-a*b);
                auto p1=u+pr,p2=u-pr,z1=v+zr,z2=v-zr;
                if (std::abs(p1)>std::abs(p2)) std::swap(p1,p2);
                if (std::abs(z1)>std::abs(z2)) std::swap(z1,z2);
                append(p1,z1); append(p2,z2);
            }
        }
    };
    if (slope<=0) build(prototype10); else if (slope==1) build(prototype12); else build(prototype16);
    std::sort(result.sections.begin(),result.sections.begin()+result.count,[](const auto& x,const auto& y){return x.a2<y.a2;});
    return result;
}
// A complete filter path, with whole-path 20 ms transitions. Coefficients
// never interpolate between unrelated high-order designs. No heap allocation.
template<bool Monitor=false>
class RangeBank
{
    struct Path
    {
        Design filter;
        struct State { double z1=0,z2=0; };
        std::array<std::array<State,16>,2> states{};
        double tick(double x,int ch) noexcept
        {
            if (filter.mute) return 0;
            for (int i=0;i<filter.count;++i)
            {
                auto& st=states[ch][i]; const auto& c=filter.sections[i];
                const double y=c.b0*x+st.z1;
                st.z1=c.b1*x-c.a1*y+st.z2; st.z2=c.b2*x-c.a2*y;
                if (std::abs(st.z1)<1.0e-30) st.z1=0;
                if (std::abs(st.z2)<1.0e-30) st.z2=0;
                if (!std::isfinite(y) || !std::isfinite(st.z1) || !std::isfinite(st.z2)) { st={}; return 0; }
                x=y;
            }
            return x;
        }
        void process(double& l,double& r,ChannelMode mode) noexcept
        {
            switch(mode)
            {
                case ChannelMode::left: l=tick(l,0); break;
                case ChannelMode::right: r=tick(r,1); break;
                case ChannelMode::mid: { const double m=(l+r)*.5,s=(l-r)*.5, v=tick(m,0); l=v+s;r=v-s; break; }
                case ChannelMode::side: { const double m=(l+r)*.5,s=(l-r)*.5, v=tick(s,0); l=m+v;r=m-v; break; }
                default: l=tick(l,0);r=tick(r,1); break;
            }
        }
    };
    struct Settings { float low=0,high=0; int slope=-1; ChannelMode mode=ChannelMode::stereo;
        bool operator==(const Settings& b) const noexcept { return low==b.low&&high==b.high&&slope==b.slope&&mode==b.mode; } };
public:
    void prepare(double sr) noexcept { rate=sr; ramp=std::max(1,static_cast<int>(sr*.020)); reset(); }
    void reset() noexcept { paths={}; settings={}; current=0; changing=0; mix=0; target=0; remaining=0; }
    void configure(bool wanted,float low,float high,int slope,ChannelMode mode,bool immediate=false) noexcept
    {
        const double next=wanted?1.0:0.0;
        const Settings s{low,high,slope,mode};
        if(immediate)
        {
            if(!wanted) { reset(); return; }
            if(!(s==settings[current]))
            {
                if(changing>0 && s==settings[1-current]) current=1-current;
                else { paths[current]={};if constexpr(Monitor) paths[current].filter=monitorDesign(rate,low,high,slope);else paths[current].filter=design(rate,low,high,slope);settings[current]=s; }
            }
            mix=target=next;changing=remaining=0;return;
        }
        if (wanted && changing==0 && !(s==settings[current]))
        {
            const auto nextDesign=[&] { if constexpr (Monitor) return monitorDesign(rate,low,high,slope); else return design(rate,low,high,slope); };
            if (!running()) { paths[current]={}; paths[current].filter=nextDesign();settings[current]=s; }
            else { const int other=1-current; paths[other]={};paths[other].filter=nextDesign();settings[other]=s;changing=ramp; }
        }
        if (next!=target)
        {
            // BandSolo supplies the outer fade for the monitor branch.
            if constexpr (Monitor) { mix=target=next;remaining=0; }
            else { target=next;remaining=ramp; }
        }
    }
    bool running() const noexcept { return mix!=0 || remaining!=0; }
    void process(float& left,float& right) noexcept
    {
        if (!running()) return;
        if (remaining>0) { mix+=(target-mix)/remaining; if (--remaining==0) mix=target; }
        if (mix==0) { reset();return; }
        double l=left,r=right; paths[current].process(l,r,settings[current].mode);
        if (changing>0)
        {
            const int other=1-current;double a=left,b=right;paths[other].process(a,b,settings[other].mode);
            const double t=1.0-static_cast<double>(changing-1)/ramp;l+=(a-l)*t;r+=(b-r)*t;
            if (--changing==0) current=other;
        }
        left=static_cast<float>(left+(l-left)*mix);right=static_cast<float>(right+(r-right)*mix);
    }
private:
    double rate=44100,mix=0,target=0;
    int ramp=882,remaining=0,current=0,changing=0;
    std::array<Path,2> paths{};
    std::array<Settings,2> settings{};
};
using Bank=RangeBank<>;
using MonitorBank=RangeBank<true>;
// Exact silence for a union that covers DC..Nyquist; ramp separately so
// a change in membership never introduces an instantaneous hard mute.
class Mute
{
public:
    void prepare(double rate) noexcept { ramp=std::max(1,static_cast<int>(rate*.020));reset(); }
    void reset() noexcept { gain=target=1;remaining=0; }
    void configure(bool mute,bool immediate=false) noexcept { const double next=mute?0:1; if(immediate){gain=target=next;remaining=0;} else if (next!=target) { target=next;remaining=ramp; } }
    bool running() const noexcept { return gain!=1||remaining!=0; }
    void process(float& l,float& r) noexcept { if (remaining>0) {gain+=(target-gain)/remaining;if (--remaining==0) gain=target;} l*=static_cast<float>(gain);r*=static_cast<float>(gain); }
private:
    int ramp=882,remaining=0;double gain=1,target=1;
};
}
