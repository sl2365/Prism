#pragma once
#include "PrismTransientEQ.h"

namespace prismEq
{
// Independent pre-EQ peak detector, tuned to the point's frequency and Q.
// Gain movement is signed, capped by RANGE, and never changes base parameters.
struct DynamicSettings
{
    bool enabled=false;
    float threshold=-24, range=-6, attack=10, release=150;
    bool external=false;
    TimingMode timing=TimingMode::all;
};
class DynamicBand
{
public:
    void prepare(double rate) noexcept { sampleRate=std::max(1.0,rate); band.prepare(sampleRate); timingWeight.prepare(sampleRate); reset(); }
    void reset() noexcept { band.reset(); timingWeight.reset(); clearDetector(); dynamic=false; }
    void configure(bool enabled,float hz,float gain,float q,bool kill,FilterType type,float slope,ChannelMode mode,bool mono,
                   DynamicSettings settings,float tilt=100.0f,bool immediate=false) noexcept
    {
        const bool wanted=enabled && !kill && usesGain(type) && settings.enabled && settings.range!=0 && !(mono && mode==ChannelMode::side);
        if (wanted!=dynamic || (wanted && (mode!=channel || mono!=isMono || settings.external!=externalDetector))) clearDetector();
        dynamic=wanted; externalDetector=settings.external;
        base=gain; frequency=hz; quality=q; shape=type; slopeIndex=slope; channel=mode; isMono=mono; orientation=tilt;
        if (dynamic)
        {
            if (hz!=detectorHz || q!=detectorQ)
            {
                const double g=std::tan(pi*std::clamp<double>(hz,std::min<double>(minHz,frequencyLimit(sampleRate)),frequencyLimit(sampleRate))/sampleRate);
                k=1.0/std::clamp<double>(q,minQ,maxQ); a1=1.0/(1.0+g*(g+k)); a2=g*a1; a3=g*a2;
                detectorHz=hz; detectorQ=q;
            }
            if (settings.attack!=attackMs || settings.release!=releaseMs)
            {
                attackMs=settings.attack; releaseMs=settings.release;
                attackCoeff=1.0-std::exp(-1000.0/(sampleRate*std::max(0.1f,attackMs)));
                releaseCoeff=1.0-std::exp(-1000.0/(sampleRate*std::max(1.0f,releaseMs)));
            }
            threshold=settings.threshold; range=settings.range;
            updateOffset();
        }
        else offset=0;
        const bool timingEnabled=enabled && !kill && !(mono && mode==ChannelMode::side);
        timingWeight.configure(timingEnabled?settings.timing:TimingMode::all,hz,q,mode,mono,!band.running());
        band.configure(enabled,hz,std::clamp(gain+offset,minGain,maxGain),q,kill,type,slope,mode,mono,orientation,immediate);
    }
    bool running() const noexcept { return dynamic || band.running(); }
    float gainOffset() const noexcept { return std::clamp(base+offset,minGain,maxGain)-base; }
    float responseWeight() const noexcept { return timingWeight.value(); }
    bool usesExternalDetector() const noexcept { return dynamic && externalDetector; }
    void process(float& left,float& right,float inputL,float inputR,float sideL=0.0f,float sideR=0.0f) noexcept
    {
        if (dynamic)
        {
            double l=externalDetector?sideL:inputL,r=externalDetector?sideR:inputR;
            switch (effectiveChannel(channel,isMono))
            {
                case ChannelMode::left: r=l; break;
                case ChannelMode::right: l=r; break;
                case ChannelMode::mid: l=r=(l+r)*0.5; break;
                case ChannelMode::side: l=r=(l-r)*0.5; break;
                default: break;
            }
            const double peak=std::max(std::abs(tick(l,states[0])),std::abs(tick(r,states[1])));
            envelope+=(peak-envelope)*(peak>envelope?attackCoeff:releaseCoeff);
            if (++counter>=32)
            {
                counter=0; const float previous=offset; updateOffset();
                if (offset!=previous) band.configure(true,frequency,std::clamp(base+offset,minGain,maxGain),quality,false,shape,slopeIndex,channel,isMono,orientation);
            }
        }
        if (band.running())
        {
            if (!timingWeight.active()) band.process(left,right);
            else
            {
                const float dryL=left,dryR=right;
                const float weight=timingWeight.process(inputL,inputR);
                band.process(left,right);
                if (weight!=1.0f)
                {
                    left=dryL+weight*(left-dryL);
                    right=dryR+weight*(right-dryR);
                }
            }
        }
    }
private:
    struct State { double s1=0,s2=0; };
    double tick(double x,State& s) const noexcept
    {
        if (!std::isfinite(x)) x=0;
        const double v3=x-s.s2,v1=a1*s.s1+a2*v3,v2=s.s2+a2*s.s1+a3*v3;
        s.s1=2*v1-s.s1; s.s2=2*v2-s.s2;
        if (!std::isfinite(v1)||!std::isfinite(s.s1)||!std::isfinite(s.s2)) { s={}; return 0; }
        return k*v1;
    }
    void clearDetector() noexcept { states={}; envelope=0; offset=0; counter=0; detectorHz=detectorQ=0; attackMs=releaseMs=0; }
    void updateOffset() noexcept
    {
        const double level=20.0*std::log10(std::max(1e-12,envelope));
        const double amount=std::min<double>(std::abs(range),std::max(0.0,level-threshold));
        // 0.05 dB control quantisation limits redesign churn, not audio resolution.
        offset=static_cast<float>(std::copysign(std::min<double>(std::abs(range),std::round(amount*20.0)/20.0),range));
    }
    RoutedBand band;
    TransientWeight timingWeight;
    std::array<State,2> states{};
    double sampleRate=44100,a1=0,a2=0,a3=0,k=1,envelope=0,attackCoeff=0,releaseCoeff=0;
    float detectorHz=0,detectorQ=0,attackMs=0,releaseMs=0,threshold=-24,range=-6,offset=0;
    float base=0,frequency=1000,quality=.707f,orientation=100;
    FilterType shape=FilterType::bell; ChannelMode channel=ChannelMode::stereo;
    float slopeIndex=defaultSlope; int counter=0; bool dynamic=false,isMono=false,externalDetector=false;
};
}
