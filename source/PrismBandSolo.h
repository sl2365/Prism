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
                   bool range=false,float low=200,float high=2000,int slope=1,float eqSlope=defaultSlope) noexcept
    {
        if (enabled)
        {
            if (range) rangeFilter.configure(true,low,high,slope,ChannelMode::stereo);
            else
            {
                filter.configure(true,hz,0.0f,q,false,FilterType::bandPass,eqSlope);
                valid=true;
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
    double envelope() const noexcept { return amount; }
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
    Band filter;
    killBands::MonitorBank rangeFilter;
    std::array<double,4> weights{1,1,0,0},routeTarget{1,1,0,0};
};
// Parallel audition of independent bands. Each retains the original 20 ms
// envelope and routing; normalize summed contributions to leave headroom.
class MultiBandSolo
{
public:
    void prepare(double rate) noexcept { for(auto& b:bands) b.prepare(rate); count=0; }
    void reset() noexcept { for(auto& b:bands) b.reset(); count=0; }
    void beginBlock() noexcept { count=0; }
    void configure(size_t i,bool enabled,float hz,float q,ChannelMode mode,bool mono,
                   bool range,float low,float high,int slope,float eqSlope) noexcept
    {
        auto& b=bands[i];
        // Side on mono has no audible output, but preserve the existing
        // single-solo behaviour (silent audition) rather than leaking dry EQ.
        b.configure(enabled,hz,q,mode,mono,range,low,high,slope,eqSlope);
        if(b.running()) active[count++]=&b;
    }
    bool running() const noexcept { return count!=0; }
    void process(float inputL,float inputR,float& wetL,float& wetR) noexcept
    {
        // Preserve the existing single-band path, including exact rounding.
        if(count==1) { active[0]->process(inputL,inputR,wetL,wetR); return; }
        if(count==0) return;
        double l=0,r=0,total=0;
        for(size_t i=0;i<count;++i)
        {
            float a=0,b=0;
            active[i]->process(inputL,inputR,a,b);
            total+=active[i]->envelope(); l+=a; r+=b;
        }
        const double dry=1.0-std::min(1.0,total), norm=std::max(1.0,total);
        wetL=static_cast<float>(dry*wetL+l/norm);
        wetR=static_cast<float>(dry*wetR+r/norm);
    }
private:
    std::array<BandSolo,pointCount> bands;
    std::array<BandSolo*,pointCount> active{};
    size_t count=0;
};

}
