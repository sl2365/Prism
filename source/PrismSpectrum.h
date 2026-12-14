#pragma once
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <complex>
#include <cstdint>
#include <vector>

namespace prismSpectrum
{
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
class Analysis
{
public:
    static constexpr float floorDb=-90.0f, ceilingDb=12.0f;
    void configure(double rate)
    {
        sampleRate=rate;
        size=rate<=48000.0?8192u:rate<=96000.0?16384u:32768u;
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
        pos=filled=fresh=0; hasSerial=false; valid=false; idle=0;
        for (auto& p:power) std::fill(p.begin(),p.end(),0.0f);
    }
    bool tick(Capture& capture, double rate)
    {
        const auto token=capture.requested(), stream=capture.streamId();
        bool changed=false;
        if (rate!=sampleRate || !size) { configure(rate); changed=true; }
        if (token!=lastToken || stream!=lastStream)
        { clear(); lastToken=token; lastStream=stream; changed=true; }
        bool received=false;
        capture.drain([&](const Capture::Frame& f)
        {
            if (!(token&1u) || f.request!=token || f.stream!=stream) return;
            if ((!received && idle>6) || (hasSerial && f.serial!=nextSerial)) { clear(); changed=true; }
            received=true;
            hasSerial=true; nextSerial=f.serial+1u;
            history[pos]=f; pos=(pos+1)&(size-1); filled=std::min(size,filled+1); ++fresh;
        });
        if (!(token&1u)) return changed;
        if (filled==size && fresh>=size/16)
        {
            transform(0); transform(1); fresh=0; valid=true; idle=0; return true;
        }
        // If the host stops calling the processor, fade rather than displaying
        // stale audio indefinitely. Clear partial history before restarting.
        if (received) idle=0; else ++idle;
        if (idle>6 && valid)
        {
            bool audible=false;
            for (auto& p:power) for (auto& v:p) { v*=0.70f; audible|=v>1.0e-9f; }
            if (!audible) clear();
            return true;
        }
        if (idle>6 && !valid) { pos=filled=fresh=0; hasSerial=false; idle=0; }
        return changed;
    }
    bool available() const noexcept { return valid; }
    double binHz() const noexcept { return size?sampleRate/static_cast<double>(size):1.0; }
    float binPower(int tap,size_t bin) const noexcept { return power[static_cast<size_t>(tap)][std::min(bin,size/2)]; }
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
    size_t size=0,pos=0,filled=0,fresh=0;
    double sampleRate=0;
    uint32_t lastToken=0,lastStream=0,nextSerial=0;
    bool hasSerial=false,valid=false;
    int idle=0;
    static float safe(float x) noexcept { return std::isfinite(x)?std::clamp(x,-64.0f,64.0f):0.0f; }
    void transform(int tap) noexcept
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
            result[i]=valid?std::max(p,result[i]*0.70f):p;
        }
    }
};
}
