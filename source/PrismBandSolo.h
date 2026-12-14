#pragma once
#include "PrismEQ.h"

namespace prismEq
{
// Temporary monitoring branch. The main EQ continues running so releasing
// solo returns to its continuously updated response without resetting states.
class BandSolo
{
public:
    void prepare(double sampleRate) noexcept
    {
        rate=std::max(1.0,sampleRate);
        ramp=std::max(1,static_cast<int>(rate*.020));
        filter.prepare(rate); reset();
    }
    void reset() noexcept
    {
        filter.reset(); amount=target=0; remaining=routeRemaining=0;
        weights=routeTarget={1,1,0,0}; valid=false;
    }
    void configure(bool enabled,float hz=1000,float q=.70710678f,
                   ChannelMode mode=ChannelMode::stereo,bool mono=false) noexcept
    {
        if (enabled)
        {
            if (!valid || hz!=lastHz || q!=lastQ)
            {
                coeff=design(rate,hz,0,q,false,FilterType::bandPass).sections[0];
                lastHz=hz; lastQ=q; valid=true;
            }
            filter.configure(true,coeff);
            std::array<double,4> next{};
            if (!(mono && mode==ChannelMode::side))
                switch (effectiveChannel(mode,mono))
                {
                    case ChannelMode::stereo: next={1,1,0,0}; break;
                    case ChannelMode::left: next[0]=1; break;
                    case ChannelMode::right: next[1]=1; break;
                    case ChannelMode::mid: next[2]=1; break;
                    case ChannelMode::side: next[3]=1; break;
                }
            if (!running()) { weights=routeTarget=next; routeRemaining=0; }
            else if (next!=routeTarget) { routeTarget=next; routeRemaining=ramp; }
        }
        const double next=enabled?1.0:0.0;
        if (next!=target) { target=next; remaining=ramp; }
    }
    bool running() const noexcept { return amount!=0 || remaining!=0; }
    void process(float inputL,float inputR,float& wetL,float& wetR) noexcept
    {
        if (!running()) return;
        if (routeRemaining>0)
        {
            for (size_t i=0;i<weights.size();++i) weights[i]+=(routeTarget[i]-weights[i])/routeRemaining;
            if (--routeRemaining==0) weights=routeTarget;
        }
        if (remaining>0) { amount+=(target-amount)/remaining; if (--remaining==0) amount=target; }
        if (amount==0 && target==0) { filter.reset(); valid=false; return; }
        filter.process(inputL,inputR);
        const double l=inputL,r=inputR,m=(l+r)*.5,s=(l-r)*.5;
        const double a=weights[0]*l+weights[2]*m+weights[3]*s;
        const double b=weights[1]*r+weights[2]*m-weights[3]*s;
        if (amount==1.0) { wetL=static_cast<float>(a); wetR=static_cast<float>(b); }
        else
        {
            wetL=static_cast<float>(wetL+(a-wetL)*amount);
            wetR=static_cast<float>(wetR+(b-wetR)*amount);
        }
    }
private:
    double rate=44100,amount=0,target=0;
    int ramp=882,remaining=0,routeRemaining=0;
    bool valid=false;
    float lastHz=0,lastQ=0;
    Coefficients coeff;
    ModernSection filter;
    std::array<double,4> weights{1,1,0,0},routeTarget{1,1,0,0};
};
}
