// JOY sound. Once per take on the loading thread. Do not move a mouth or a word.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace trmod { namespace voicelevel {
struct Filter {
    double a,b,c,d,e,u=0,v=0;
    double run(double x) {
        const double y=a*x+u;
        u=b*x-d*y+v;
        v=c*x-e*y;
        return y;
    }
};
inline Filter stage(int rate,bool shelf) {
    const double k=std::tan(3.141592653589793*(shelf?1681.974450955533:38.13547087602444)/rate);
    const double q=k/(shelf?.7071752369554196:.5003270373238773);
    const double h=std::pow(10.,3.999843853973347/20), b=std::pow(h,.4996667741545416);
    const double r=1/(1+q+k*k), d=2*(k*k-1)*r, e=(1-q+k*k)*r;
    if (!shelf) return {1,-2,1,d,e};
    return {(h+b*q+k*k)*r,2*(k*k-h)*r,(h-b*q+k*k)*r,d,e};
}
inline void fit(int16_t* pcm,size_t n,int rate) {
    if (n<16) return;
    Filter pre=stage(rate,true), hp=stage(rate,false);
    double slow=0, power=0, recent[4]={};
    const double pole=1-std::exp(-6.283185307*21/rate);
    std::vector<double> blocks;
    // No second encoding. High pass below speech and ease the first and last 2 ms.
    for (size_t i=0,j=0;i<n;++i) {
        slow+=pole*(pcm[i]-slow);
        const double edge=(std::min)(1.,double((std::min)(i,n-1-i))*500/rate);
        const double y=(pcm[i]-slow)*edge;
        pcm[i]=int16_t(std::clamp(y,-32767.,32767.));
        const double z=hp.run(pre.run(y/32768.));
        power+=z*z;
        if (i+1==(j+1)*rate/10) {
            recent[j%4]=power;
            power=0;
            if (j>=3) blocks.push_back((recent[0]+recent[1]+recent[2]+recent[3])/((j+1)*rate/10-(j-3)*rate/10));
            ++j;
        }
    }
    if (blocks.empty()) blocks.push_back((power+recent[0]+recent[1]+recent[2])/n);
    double gate=1.1725e-7, avg=0;
    for (int pass=0;pass<2;++pass) {
        double sum=0; int count=0;
        for (double e:blocks) if (e>=gate) {sum+=e; ++count;}
        if (!count) return;
        avg=sum/count;
        gate=(std::max)(gate,.1*avg);
    }
    // Keep the original dynamics inside the dialogue window. Telephone and inner
    // voice colour and level still belong to the renderer.
    const double lu=10*std::log10(avg)-.691;
    const double gain=std::pow(10.,std::clamp(std::clamp(lu,-24.,-18.)-lu,-8.,14.)/20.);
    for (size_t i=0;i<n;++i) {
        double x=pcm[i]*gain;
        const double high=std::abs(x)-24000;
        if (high>0) x=std::copysign(24000+high/(1+high/5200),x);
        pcm[i]=int16_t(std::round(x));
    }
}
} }
