#pragma once
#include "PrismEQ.h"
#include "PrismKillBands.h"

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
        filter.prepare(rate); rangeFilter.prepare(rate); reset();
    }
    void reset() noexcept
    {
        filter.reset(); rangeFilter.reset(); amount=target=rangeMix=rangeTarget=0; remaining=routeRemaining=rangeRemaining=0;
        weights=routeTarget={1,1,0,0}; valid=false;
    }
    void configure(bool enabled,float hz=1000,float q=.70710678f,
                   ChannelMode mode=ChannelMode::stereo,bool mono=false,
                   bool range=false,float low=200,float high=2000,int slope=1) noexcept
    {
        if (enabled)
        {
            if (range) rangeFilter.configure(true,low,high,slope,ChannelMode::stereo);
            else
            {
                if (!valid || hz!=lastHz || q!=lastQ)
                {
                    coeff=design(rate,hz,0,q,false,FilterType::bandPass).sections[0];
                    lastHz=hz; lastQ=q; valid=true;
                }
                filter.configure(true,coeff);
            }
            const double nextRange=range?1.0:0.0;
            if (!running()) { rangeMix=rangeTarget=nextRange; rangeRemaining=0; }
            else if (nextRange!=rangeTarget) { rangeTarget=nextRange; rangeRemaining=ramp; }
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
        if (amount==0 && target==0) { reset(); return; }
        if (rangeRemaining>0) { rangeMix+=(rangeTarget-rangeMix)/rangeRemaining; if (--rangeRemaining==0) rangeMix=rangeTarget; }
        float rangeL=inputL,rangeR=inputR;
        if (rangeMix>0.0 || rangeRemaining!=0) rangeFilter.process(rangeL,rangeR);
        else if (rangeFilter.running()) rangeFilter.reset();
        if (rangeMix<1.0 || rangeRemaining!=0) filter.process(inputL,inputR);
        else if (valid) { filter.reset(); valid=false; }
        if (rangeMix==1.0) { inputL=rangeL;inputR=rangeR; }
        else if (rangeMix!=0.0)
        {
            inputL=static_cast<float>(inputL+(rangeL-inputL)*rangeMix);
            inputR=static_cast<float>(inputR+(rangeR-inputR)*rangeMix);
        }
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
    int ramp=882,remaining=0,routeRemaining=0,rangeRemaining=0;
    double rangeMix=0,rangeTarget=0;
    bool valid=false;
    float lastHz=0,lastQ=0;
    Coefficients coeff;
    ModernSection filter;
    killBands::MonitorBank rangeFilter;
    std::array<double,4> weights{1,1,0,0},routeTarget{1,1,0,0};
};
}
