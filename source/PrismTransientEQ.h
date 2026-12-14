#pragma once
#include "PrismEQ.h"

namespace prismEq
{
// A complementary, causal transient/sustain weighting of the EQ correction.
// This is envelope-based, not a look-ahead or a source-separation algorithm.
enum class TimingMode { all, transient, sustain };
constexpr std::array<const char*,3> timingNames {{ "All", "Transient", "Sustain" }};
inline TimingMode timingMode(int index) noexcept { return static_cast<TimingMode>(std::clamp(index,0,2)); }
inline Complex weightedTransfer(Complex response,double weight) noexcept
{ return 1.0 + weight*(response-1.0); }

class TransientWeight
{
public:
    void prepare(double rate) noexcept
    {
        sampleRate=std::max(1.0,rate);
        smoothing=1.0-std::exp(-1.0/(.003*sampleRate));
        reset();
    }
    void reset() noexcept { clearDetector(); mode=TimingMode::all; weight=1.0; }
    void configure(TimingMode next,float hz,float q,ChannelMode channel,bool mono,bool fresh) noexcept
    {
        channel=effectiveChannel(channel,mono);
        if (next!=TimingMode::all)
        {
            if (mode==TimingMode::all || channel!=routing) clearDetector();
            if (hz!=lastHz || q!=lastQ)
            {
                const double centre=std::clamp<double>(hz,std::min<double>(minHz,frequencyLimit(sampleRate)),frequencyLimit(sampleRate));
                const double g=std::tan(pi*centre/sampleRate);
                // A broad detector follows the point while avoiding excessive
                // detector ringing at high Q, which obscures short attacks.
                k=1.0/std::clamp<double>(q,0.5,2.0);
                a1=1.0/(1.0+g*(g+k)); a2=g*a1; a3=g*a2;
                const double fastSeconds=std::max(.002,0.5/centre);
                const double slowSeconds=std::max(.050,3.0/centre);
                fastRise=coefficient(fastSeconds); fastFall=coefficient(std::max(.012,fastSeconds));
                slowRise=coefficient(slowSeconds); slowFall=coefficient(std::max(.080,slowSeconds));
                lastHz=hz; lastQ=q;
            }
        }
        if (fresh) weight=next==TimingMode::transient?0.0:1.0;
        mode=next; routing=channel;
    }
    bool active() const noexcept { return mode!=TimingMode::all || weight!=1.0; }
    float value() const noexcept { return static_cast<float>(weight); }
    float process(float inputL,float inputR) noexcept
    {
        double target=1.0;
        if (mode!=TimingMode::all)
        {
            double l=inputL,r=inputR;
            switch (routing)
            {
                case ChannelMode::left: r=l; break;
                case ChannelMode::right: l=r; break;
                case ChannelMode::mid: l=r=(l+r)*.5; break;
                case ChannelMode::side: l=r=(l-r)*.5; break;
                default: break;
            }
            const double amplitude=std::max(std::abs(tick(l,states[0])),std::abs(tick(r,states[1])));
            fast+=(amplitude-fast)*(amplitude>fast?fastRise:fastFall);
            slow+=(amplitude-slow)*(amplitude>slow?slowRise:slowFall);
            // Ignore numerical noise; a sustained envelope converges to zero
            // transient weight. A sudden rise increases the attack weight.
            const double ratio=fast/std::max(1e-6,slow);
            const double attack=fast>1e-5?std::clamp((ratio-1.25)/2.25,0.0,1.0):0.0;
            target=mode==TimingMode::transient?attack:1.0-attack;
        }
        weight+=(target-weight)*smoothing;
        if (std::abs(target-weight)<1e-7) weight=target;
        return value();
    }
private:
    struct State { double s1=0,s2=0; };
    double coefficient(double seconds) const noexcept { return 1.0-std::exp(-1.0/(seconds*sampleRate)); }
    double tick(double input,State& state) const noexcept
    {
        if (!std::isfinite(input)) input=0;
        const double v3=input-state.s2,v1=a1*state.s1+a2*v3,v2=state.s2+a2*state.s1+a3*v3;
        state.s1=2*v1-state.s1; state.s2=2*v2-state.s2;
        if (!std::isfinite(v1)||!std::isfinite(state.s1)||!std::isfinite(state.s2)) { state={}; return 0; }
        return k*v1;
    }
    void clearDetector() noexcept { states={}; fast=slow=0; lastHz=lastQ=0; }
    std::array<State,2> states{};
    double sampleRate=44100,smoothing=1,weight=1,fast=0,slow=0;
    double fastRise=0,fastFall=0,slowRise=0,slowFall=0,a1=0,a2=0,a3=0,k=1;
    float lastHz=0,lastQ=0;
    TimingMode mode=TimingMode::all;
    ChannelMode routing=ChannelMode::stereo;
};
}
