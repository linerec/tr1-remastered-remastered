// Offline only. Decode the same bits as the game. All levels refer to full-scale PCM.
#include "city_mix.cpp"
#include "vorbis.h"
#include "voice_level.h"
#include <numeric>
#define EXPORT extern "C" __declspec(dllexport)

EXPORT void voice(int16_t* x, int n, int rate) { trmod::voicelevel::fit(x,size_t(n),rate); }
EXPORT void ima(const uint8_t* p, int n, int16_t* x) {
    trmod::citymix::unpack(p, size_t(n), x);
}
EXPORT int ogg(const uint8_t* p, int bytes, int rate, int n, int16_t* x) {
    int error = 0;
    auto* v = stb_vorbis_open_memory(p, bytes, &error, nullptr);
    if (!v) return 0;
    auto info = stb_vorbis_get_info(v);
    int got = 0;
    if (rate == 44100 && info.sample_rate == 44100) got = stb_vorbis_get_samples_short_interleaved(v, 2, x, 2*n);
    else if (info.channels == 1 && info.sample_rate == unsigned(rate))
        got = stb_vorbis_get_samples_short_interleaved(v, 1, x, n);
    stb_vorbis_close(v);
    return got;
}

namespace {
constexpr double pi = 3.141592653589793;
struct Filter {
    double a, b, c, d, e, u = 0, v = 0;
    double run(double x) {
        const double y = a*x + u;
        u = b*x - d*y + v;
        v = c*x - e*y;
        return y;
    }
};
// BS.1770 K weighting, with the two corner frequencies mapped to the input rate.
Filter stage(int rate, bool shelf) {
    const double k = tan(pi * (shelf ? 1681.974450955533 : 38.13547087602444) / rate);
    const double q = k / (shelf ? .7071752369554196 : .5003270373238773);
    const double h = pow(10., 3.999843853973347 / 20), b = pow(h, .4996667741545416);
    const double r = 1/(1+q+k*k), d = 2*(k*k-1)*r, e = (1-q+k*k)*r;
    if (!shelf) return {1,-2,1,d,e};
    return {(h+b*q+k*k)*r,2*(k*k-h)*r,(h-b*q+k*k)*r,d,e};
}
// Four phases of a 96-tap Blackman-windowed sinc. The integer phase is the original.
struct Interpolate {
    __m128 tap[24];
    Interpolate() {
        for (int i=0; i<24; ++i) {
            float a[4]{};
            for (int j=1; j<4; ++j) {
                const double t = pi*(i-11-j*.25);
                a[j] = float((sin(t)/t)*(.42+.5*cos(t/12)+.08*cos(t/6)));
            }
            tap[i] = _mm_loadu_ps(a);
        }
    }
};
const Interpolate fir;
}

EXPORT void meter(const int16_t* x, int n, int rate, int loop, double* m, double* env) {
    auto pre = stage(rate,true), hp = stage(rate,false);
    int peak=0, run=0, longest=0, runs=0, jump=0, at=0;
    double sum=0, diff=0, energy=0;
    std::vector<float> buf(size_t(n)+24);
    for (int i=0;i<n;++i) {
        const int y=x[i], d=i ? abs(y-x[i-1]) : 0;
        buf[i+11]=float(y);
        peak=std::max(peak,abs(y));
        if (y==32767 || y==-32768) {
            if (!run) ++runs;
            longest=std::max(longest,++run);
        } else run=0;
        if (d>jump) {jump=d; at=i;}
        sum+=y; diff+=double(d)*d;
        const double v=y/32768., k=hp.run(pre.run(v));
        energy+=k*k;
        env[int(int64_t(i)*100/rate)]+=v*v;
    }
    if(loop) {
        for(int i=0;i<11;++i) buf[i]=x[n-11+i];
        for(int i=0;i<12;++i) buf[n+11+i]=x[i];
    }
    __m128 best=_mm_setzero_ps();
    for(int i=0;i<n;++i) {
        __m128 y=_mm_setzero_ps();
        for(int j=0;j<24;++j)
            y=_mm_add_ps(y,_mm_mul_ps(_mm_set1_ps(buf[i+j]),fir.tap[j]));
        best=_mm_max_ps(best,_mm_max_ps(y,_mm_sub_ps(_mm_setzero_ps(),y)));
    }
    float v[4];
    _mm_storeu_ps(v,best);
    int first=0,end=n,gate=std::max(32,peak/100);
    while(first<n && abs(x[first])<gate) ++first;
    while(end && abs(x[end-1])<gate) --end;
    // Isolated clicks have little high-frequency energy on either side.
    m[18]=0;
    for (int i=10; i<n-10; ++i) {
        const int y=abs(x[i]-x[i-1]);
        if(y<4000 || y<8*sqrt(diff/n)) continue;
        double local=0;
        for(int j=3; j<=9; ++j) {
            const double left=x[i-j]-x[i-j-1], right=x[i+j]-x[i+j-1];
            local+=left*left+right*right;
        }
        m[18]=std::max(m[18],y/sqrt(400.+local/14));
    }
    m[0]=peak; m[1]=std::max(double(peak),double(*std::max_element(v,v+4)));
    m[2]=sum/n; m[3]=runs; m[4]=longest; m[5]=first; m[6]=n-end;
    m[7]=jump; m[8]=at; m[9]=sqrt(diff/n); m[10]=energy/n;
    // Count full 400 ms blocks only. A shorter effect has one actual-duration estimate.
    std::vector<double> blocks;
    if(n<rate*.4) blocks.push_back(energy/n);
    else {
        pre=stage(rate,true); hp=stage(rate,false);
        double bins[4]={}, acc=0;
        int next=rate/10,j=0;
        for(int i=0;i<n;++i) {
            double k=hp.run(pre.run(x[i]/32768.));
            acc+=k*k;
            if(i+1==next) {
                bins[j%4]=acc; acc=0;
                if(j>=3) blocks.push_back(std::accumulate(bins,bins+4,0.)/(next-(j-3)*rate/10));
                next=(++j+1)*rate/10;
            }
        }
    }
    for (size_t i=0; i<blocks.size(); ++i) m[19+i]=blocks[i];
    double threshold=pow(10.,(-70+.691)/10), avg=0;
    for(int i=0;i<2;++i) {
        double total=0; int count=0;
        for(double e:blocks) if(e>=threshold) {total+=e; ++count;}
        avg=count ? total/count : 0;
        threshold=std::max(threshold,avg*.1);
    }
    m[11]=avg ? -.691+10*log10(avg) : -120;
    // Coherent line and adjacent bins at mains frequencies.
    for(int j=0;j<6;++j) {
        double w=2*pi*((j/3?60:50)+(j%3-1)*3.)/rate, a=2*cos(w), b=0,c=0;
        for(int i=0;i<n;++i) {
            double t=x[i]+a*b-c; c=b; b=t;
        }
        m[12+j]=2*std::max(0.,b*b+c*c-a*b*c)/(double(n)*n*32768*32768);
    }
}
