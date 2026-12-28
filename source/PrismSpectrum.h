#pragma once
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <complex>
#include <cstdint>
#include <vector>
#include "PrismPianoKeyboard.h"

namespace prismSpectrum
{
// Visual analyser settings; one tightly packed atomic snapshot per instance.
struct Settings
{
    // 1 is reserved for the musical-note mode, not a literal FFT size.
    // All existing physical sizes and packed host-state values stay intact.
    static constexpr int keysMode=1;
    static constexpr std::array<int,9> blockSizes{{0,keysMode,512,1024,2048,4096,8192,16384,32768}};
    constexpr bool isKeysMode() const noexcept { return blockSize==keysMode; }
    static constexpr int defaultAverageMs=400, maxAverageMs=10000;
    int blockSize=0, averageMs=defaultAverageMs;
    bool antiAlias=true;
    constexpr uint32_t pack() const noexcept
    {
        return static_cast<uint32_t>(blockSize) | (static_cast<uint32_t>(averageMs)<<16u)
            | (antiAlias ? (1u<<30u) : 0u);
    }
    static Settings normalised(Settings v) noexcept
    {
        if (std::find(blockSizes.begin(),blockSizes.end(),v.blockSize)==blockSizes.end()) v.blockSize=0;
        v.averageMs=std::clamp(v.averageMs,0,maxAverageMs);
        return v;
    }
    static Settings unpack(uint32_t v) noexcept
    {
        return normalised({static_cast<int>(v&0xffffu),static_cast<int>((v>>16u)&0x3fffu),(v&(1u<<30u))!=0});
    }
    size_t resolvedSize(double rate) const noexcept
    {
        if (isKeysMode()) return rate<=48000.0?65536u:rate<=96000.0?131072u:262144u;
        return blockSize!=0 ? static_cast<size_t>(blockSize) : rate<=48000.0?8192u:rate<=96000.0?16384u:32768u;
    }
    // Power-domain time constant: after averageMs without energy, fall 20 dB.
    float retention(double elapsedSeconds) const noexcept
    {
        return averageMs==0 ? 0.0f : static_cast<float>(std::exp(-std::log(100.0)*elapsedSeconds*1000.0/static_cast<double>(averageMs)));
    }
};

// Single producer (audio callback), single consumer (editor message thread).
// A complete dry/wet block is published once, never while it is being written.
// UI and audio never reset each other's indices. Epochs discard stale frames
// on close/reopen and prepare/release; serial gaps discard discontinuous FFTs.
class Capture
{
public:
    static constexpr uint32_t capacity = 65536;
    struct Frame { float inL, inR, outL, outR; uint32_t request, stream, serial; };
    struct Block { uint32_t start=0, count=0; };
    static_assert(std::atomic<uint32_t>::is_always_lock_free, "Spectrum requires lock-free indices");
    void setEnabled(bool enabled) noexcept // message thread only
    {
        const auto old = request.load(std::memory_order_relaxed);
        if (static_cast<bool>(old & 1u) != enabled) request.store(old+1u,std::memory_order_release);
    }
    uint32_t requested() const noexcept { return request.load(std::memory_order_acquire); }
    uint32_t streamId() const noexcept { return stream.load(std::memory_order_acquire); }
    void resetStream() noexcept { stream.fetch_add(1u,std::memory_order_release); } // audio lifecycle
    Block begin(const float* l, const float* r, int samples) noexcept
    {
        const auto token = requested();
        if (!(token & 1u) || samples<=0) return {};
        const auto count = static_cast<uint32_t>(samples);
        const auto first = serial; serial += count;
        const auto w = write.load(std::memory_order_relaxed);
        if (count > capacity - (w-read.load(std::memory_order_acquire))) return {};
        const auto generation = streamId();
        for (uint32_t i=0;i<count;++i)
            frames[(w+i)&(capacity-1)] = {l[i],r?r[i]:l[i],0,0,token,generation,first+i};
        return {w,count};
    }
    void finish(Block b, const float* l, const float* r) noexcept
    {
        if (!b.count) return;
        for (uint32_t i=0;i<b.count;++i)
        {
            auto& f=frames[(b.start+i)&(capacity-1)]; f.outL=l[i]; f.outR=r?r[i]:l[i];
        }
        write.store(b.start+b.count,std::memory_order_release);
    }
    template<class Consumer> void drain(Consumer consume) noexcept
    {
        auto r=read.load(std::memory_order_relaxed);
        const auto w=write.load(std::memory_order_acquire);
        for (;r!=w;++r) consume(frames[r&(capacity-1)]);
        read.store(r,std::memory_order_release);
    }
private:
    std::array<Frame,capacity> frames {};
    std::atomic<uint32_t> write {0}, read {0}, request {0}, stream {0};
    uint32_t serial=0;
};

// Editor-only analysis. Stereo is packed into one complex transform per tap,
// then separated to calculate mean channel power without phase cancellation.
// Hann coherent-gain correction: a full-scale bin-centred sine reads 0 dBFS.
class AnalysisWindow
{
public:
    static constexpr float floorDb=-90.0f, ceilingDb=12.0f;
    void configure(double rate,size_t fftSize,bool noteMode,int lowNote=0,int highNote=143)
    {
        sampleRate=rate;
        size=fftSize;
        keyMode=noteMode;
        firstNote=lowNote; lastNote=highNote;
        history.resize(size); work.resize(size); window.resize(size); reverse.resize(size); twiddle.resize(size/2);
        for (size_t i=0,j=0;i<size;++i)
        {
            reverse[i]=j;
            for (size_t bit=size/2;bit>0;bit/=2) { j^=bit; if (j&bit) break; }
            window[i]=static_cast<float>(0.5-0.5*std::cos(2.0*3.14159265358979323846*static_cast<double>(i)/static_cast<double>(size)));
        }
        for (size_t i=0;i<size/2;++i)
        {
            const double a=-2.0*3.14159265358979323846*static_cast<double>(i)/static_cast<double>(size);
            twiddle[i]={static_cast<float>(std::cos(a)),static_cast<float>(std::sin(a))};
        }
        for (auto& p:power) p.assign(size/2+1,0.0f);
        clear();
    }
    void clear() noexcept
    {
        pos=filled=fresh=0; valid=false;
        for (auto& p:power) std::fill(p.begin(),p.end(),0.0f);
        for (auto& p:notePower) p.fill(0.0f);
    }
    void push(const Capture::Frame& frame) noexcept
    {
        history[pos]=frame; pos=(pos+1)&(size-1); filled=std::min(size,filled+1); ++fresh;
    }
    bool run(Settings settings,size_t hop) noexcept
    {
        if (!size || filled!=size || fresh==0 || (valid && fresh<hop)) return false;
        const float retain=settings.retention(static_cast<double>(fresh)/std::max(1.0,sampleRate));
        transform(0,retain); transform(1,retain); fresh=0; valid=true;
        return true;
    }
    bool fade(float retain) noexcept
    {
        if (!valid) return false;
        bool audible=false;
        if (keyMode)
            for (auto& p:notePower) for (auto& v:p) { v*=retain; audible|=v>1.0e-9f; }
        else
            for (auto& p:power) for (auto& v:p) { v*=retain; audible|=v>1.0e-9f; }
        return audible;
    }
    bool available() const noexcept { return valid; }
    double binHz() const noexcept { return size?sampleRate/static_cast<double>(size):1.0; }
    float binPower(int tap,size_t bin) const noexcept
    {
        if (!size || tap<0 || tap>=2) return 0.0f;
        return power[static_cast<size_t>(tap)][std::min(bin,size/2)];
    }
    float noteLevel(int tap,int note) const noexcept
    {
        if (!valid || !keyMode || tap<0 || tap>=2 || note<0 || note>=static_cast<int>(notePower[0].size()))
            return floorDb;
        const float p=notePower[static_cast<size_t>(tap)][static_cast<size_t>(note)];
        return std::clamp(10.0f*std::log10(std::max(p,1.0e-12f)),floorDb,ceilingDb);
    }
    float level(int tap,double hz,double low,double high) const noexcept
    {
        if (!valid || hz>sampleRate*0.5) return floorDb;
        const double scale=binHz();
        const double b=std::clamp(hz/scale,0.0,static_cast<double>(size/2));
        const auto k=static_cast<size_t>(b);
        const float frac=static_cast<float>(b-static_cast<double>(k));
        float p=binPower(tap,k)*(1-frac)+binPower(tap,k+1)*frac;
        // At high frequencies retain narrow peaks between display columns.
        const auto first=static_cast<size_t>(std::ceil(std::clamp(low/scale,1.0,static_cast<double>(size/2))));
        const auto last=static_cast<size_t>(std::floor(std::clamp(high/scale,1.0,static_cast<double>(size/2))));
        for (size_t i=first;i<=last;++i) p=std::max(p,binPower(tap,i));
        return std::clamp(10.0f*std::log10(std::max(p,1.0e-12f)),floorDb,ceilingDb);
    }
private:
    using Complex=std::complex<float>;
    std::vector<Capture::Frame> history;
    std::vector<Complex> work,twiddle;
    std::vector<float> window;
    std::vector<size_t> reverse;
    std::array<std::vector<float>,2> power;
    // Includes partial edge keys and the octave above MIDI note 127.
    static constexpr size_t noteCount=144;
    std::array<std::array<float,noteCount>,2> notePower {};
    size_t size=0,pos=0,filled=0,fresh=0;
    double sampleRate=0;
    bool valid=false,keyMode=false;
    int firstNote=0,lastNote=143;
    static float safe(float x) noexcept { return std::isfinite(x)?std::clamp(x,-64.0f,64.0f):0.0f; }
    void collectNotes(int tap,float retain) noexcept
    {
        std::array<float,noteCount> peaks {};
        const auto& bins=power[static_cast<size_t>(tap)];
        const double scale=binHz();
        // Use interpolated local peaks, rather than assigning each leaked
        // Hann bin to a separate note. In particular, a low single-frequency
        // tone should peak over its nearest piano key, not several neighbours.
        const double low=std::max<double>(prismEq::minHz,prismEq::keyboard::frequency(firstNote-0.5));
        const double high=std::min<double>(prismEq::maxHz,prismEq::keyboard::frequency(lastNote+0.5));
        // Keep one bin of margin for sub-bin interpolation at octave boundaries.
        const auto begin=static_cast<size_t>(std::max(1.0,std::floor(low/scale)-1.0));
        const auto end=static_cast<size_t>(std::min(static_cast<double>(bins.size()-2),std::ceil(high/scale)+1.0));
        for (size_t i=begin;i<=end;++i)
        {
            const float peak=bins[i];
            if (peak<1.0e-12f || peak<bins[i-1] || peak<=bins[i+1]) continue;
            const double left=std::log(std::max(static_cast<double>(bins[i-1]),1.0e-20));
            const double middle=std::log(static_cast<double>(peak));
            const double right=std::log(std::max(static_cast<double>(bins[i+1]),1.0e-20));
            const double curvature=left-2.0*middle+right;
            const double shift=curvature < -1.0e-8 ? std::clamp(0.5*(left-right)/curvature,-0.5,0.5) : 0.0;
            const double hz=(static_cast<double>(i)+shift)*scale;
            if (hz<prismEq::minHz || hz>prismEq::maxHz) continue;
            const int note=prismEq::keyboard::nearest(hz);
            if (note<firstNote || note>lastNote) continue;
            const float refined=static_cast<float>(std::exp(middle-0.25*(left-right)*shift));
            auto& target=peaks[static_cast<size_t>(note)];
            target=std::max(target,refined);
        }
        auto& values=notePower[static_cast<size_t>(tap)];
        for (size_t i=0;i<values.size();++i)
            values[i]=valid ? peaks[i]+(values[i]-peaks[i])*retain : peaks[i];
    }
    void transform(int tap,float retain) noexcept
    {
        for (size_t i=0;i<size;++i)
        {
            const auto& f=history[(pos+i)&(size-1)];
            work[reverse[i]]={safe(tap?f.outL:f.inL)*window[i],safe(tap?f.outR:f.inR)*window[i]};
        }
        for (size_t len=2;len<=size;len*=2)
        {
            const size_t half=len/2, stride=size/len;
            for (size_t i=0;i<size;i+=len) for (size_t j=0;j<half;++j)
            {
                const auto a=work[i+j], b=work[i+j+half]*twiddle[j*stride];
                work[i+j]=a+b; work[i+j+half]=a-b;
            }
        }
        const float normal=4.0f/static_cast<float>(size); // Hann coherent gain 0.5
        auto& result=power[static_cast<size_t>(tap)];
        for (size_t i=0;i<=size/2;++i)
        {
            const auto a=work[i], b=std::conj(work[(size-i)&(size-1)]);
            const float scale=(i==0 || i==size/2)?normal*0.5f:normal;
            const float p=(std::norm(a+b)+std::norm(a-b))*scale*scale*0.125f;
            result[i]=valid && !keyMode?p+(result[i]-p)*retain:p;
        }
        if (keyMode) collectNotes(tap,retain);
    }
};

// One capture reader, with independent rolling windows in Keys mode.
// The fixed-size modes retain their original single FFT. Keys uses the
// longest window only for the deepest octave and much shorter windows for
// higher notes; all windows receive the same timestamped stereo frames.
class Analysis
{
public:
    static constexpr float floorDb=AnalysisWindow::floorDb, ceilingDb=AnalysisWindow::ceilingDb;
    void configure(double rate,Settings settings={})
    {
        sampleRate=rate;
        size=settings.resolvedSize(rate);
        keyMode=settings.isKeysMode();
        if (keyMode)
        {
            windows[0].configure(rate,size,true,0,35);        // below C2
            windows[1].configure(rate,size/2,true,36,47);     // C2–B2
            windows[2].configure(rate,size/4,true,48,59);     // C3–B3
            windows[3].configure(rate,size/8,true,60,143);    // C4 and up
        }
        else windows[0].configure(rate,size,false);
        clear();
    }
    void clear() noexcept
    {
        hasSerial=false; idle=0;
        for (size_t i=0;i<windowCount();++i) windows[i].clear();
    }
    bool tick(Capture& capture,double rate,Settings settings={})
    {
        const auto token=capture.requested(),stream=capture.streamId();
        bool changed=false;
        if (rate!=sampleRate || size!=settings.resolvedSize(rate) || keyMode!=settings.isKeysMode())
        { configure(rate,settings); changed=true; }
        if (token!=lastToken || stream!=lastStream)
        { clear(); lastToken=token; lastStream=stream; changed=true; }
        bool received=false;
        capture.drain([&](const Capture::Frame& f)
        {
            if (!(token&1u) || f.request!=token || f.stream!=stream) return;
            if ((!received && idle>6) || (hasSerial && f.serial!=nextSerial)) { clear(); changed=true; }
            received=true; hasSerial=true; nextSerial=f.serial+1u;
            for (size_t i=0;i<windowCount();++i) windows[i].push(f);
        });
        if (!(token&1u)) return changed;
        bool transformed=false;
        constexpr std::array<double,4> refreshHz{{6.0,10.0,15.0,30.0}};
        for (size_t i=0;i<windowCount();++i)
        {
            const auto windowSize=size>>i;
            const size_t hop=keyMode
                ? std::max(windowSize/16,static_cast<size_t>(std::max(1.0,rate)/refreshHz[i]))
                : size/16;
            if (windows[i].run(settings,hop)) transformed=true;
        }
        if (transformed) { idle=0; return true; }
        // Same discontinuity/transport-stop handling as the single FFT.
        if (received) idle=0; else ++idle;
        if (idle>6 && available())
        {
            bool audible=false;
            const float retain=settings.retention(1.0/30.0);
            for (size_t i=0;i<windowCount();++i) audible|=windows[i].fade(retain);
            if (!audible) clear();
            return true;
        }
        if (idle>6 && !available()) clear();
        return changed;
    }
    bool available() const noexcept
    {
        for (size_t i=0;i<windowCount();++i) if (windows[i].available()) return true;
        return false;
    }
    double binHz() const noexcept { return windows[0].binHz(); }
    float binPower(int tap,size_t bin) const noexcept { return windows[0].binPower(tap,bin); }
    float level(int tap,double hz,double low,double high) const noexcept
    { return windows[0].level(tap,hz,low,high); }
    float noteLevel(int tap,int note) const noexcept
    {
        if (!keyMode || note<0 || note>=144) return floorDb;
        const size_t index=note<36?0u:note<48?1u:note<60?2u:3u;
        return windows[index].noteLevel(tap,note);
    }
private:
    std::array<AnalysisWindow,4> windows;
    size_t size=0;
    double sampleRate=0;
    uint32_t lastToken=0,lastStream=0,nextSerial=0;
    bool hasSerial=false,keyMode=false;
    int idle=0;
    size_t windowCount() const noexcept { return keyMode?windows.size():1u; }
};
}
