// Saint-Venant on square cells, SI units. Only the east face is open.
#include "swash.h"
#include <algorithm>
#include <cmath>
#include <immintrin.h>
#include <condition_variable>
#include <thread>
#include <mutex>
#include <cstring>
#include <memory>
#include <atomic>
#include "swash_worker.inl"

namespace trmod::swash {
Field::Field(int n): h(n),u(n),v(n),foam(n) {}
Grid::Grid(int x,int z): nx(x),nz(z),stride((nx+11)&~3),end(nz,nx),
    bed(stride*(nz+2),10.f),film(bed.size()),damp(bed.size()),bore(bed.size()),bottom(bed.size()),
    a(int(bed.size())),b(int(bed.size())),flux(4*stride) {
    for (int j=0;j<nz;j++) std::fill_n(&bed[index(0,j)],nx,0.f);
}
void Grid::fill(float level) {
    std::vector<int> wet;
    auto visit=[&](int k) {
        if (bed[k]<level && !a.h[k]) {
            a.h[k]=level-bed[k];
            film[k]=damp[k]=1;
            wet.push_back(k);
        }
    };
    for (int j=0;j<nz;j++) visit(index(end[j]-1,j));
    for (size_t i=0;i<wet.size();i++) {
        int k=wet[i];
        visit(k-1); visit(k+1); visit(k-stride); visit(k+stride);
    }
}
void Grid::stir(int x,int z,float vx,float vz,float strength) {
    if (x<1 || x>=nx-1 || z<1 || z>=nz-1 || a.h[index(x,z)]<.003f) return;
    for (int i=-1;i<=1;i++) for (int j=-1;j<=1;j++) {
        int k=index(x+i,z+j);
        if (a.h[k]<.003f) continue;
        float f=strength/(1+i*i+j*j);
        a.u[k]=std::clamp(a.u[k]+f*(vx*.35f+i),-4.f,4.f);
        a.v[k]=std::clamp(a.v[k]+f*(vz*.35f+j),-4.f,4.f);
    }
}

void Grid::inlet(const Sea& sea) {
    const float gale=sea.storm, s=float(std::fmod(seconds,86400.));
    for (int j=0;j<nz;j++) {
        const int k=index(end[j]-1,j);
        if (bed[k]>=sea.tide || bed[k-1]>8) continue;
        float z=j*dx, t=s+z*(.031f+.043f*sea.wind);
        float group=.69f+.22f*std::sin(t*.217f-.061f*z)+.09f*std::cos(.343f*t+.093f*z);
        float p=1.04f*t+.64f*std::sin(.213f*t-.19f*z);
        float crest=.63f*std::cos(p)+.24f*std::sin(1.317f*t-.142f*z)+.13f*std::cos(.887f*t+.18f*z);
        // Storm surge and infrequent long waves riding on the shorter train.
        float surge=gale*gale*gale*gale;
        float arrival=std::max(0.f,std::sin(.128f*t+.021f*z));
        float target=sea.tide+surge*(.38f+.85f*arrival*arrival*arrival)+
            (.125f+.13f*std::abs(sea.wind)+.67f*gale)*group*(crest+.28f*crest*crest);
        // Prescribe u-2c for a left-running simple wave. Pass u+2c from
        // the interior, including the returning pulse, out to sea.
        float c0=std::sqrt(9.81f*(sea.tide-bed[k]));
        float incoming=2*c0-4*std::sqrt(9.81f*std::max(.04f,target-bed[k]));
        float outgoing=a.u[k-1]+2*std::sqrt(9.81f*std::max(0.f,a.h[k-1]+bed[k-1]-bed[k]));
        float c=std::clamp(.25f*(outgoing-incoming),.1f,8.f);
        a.h[k]=c*c/9.81f;
        a.u[k]=std::clamp(.5f*(outgoing+incoming),-5.f,5.f);
        a.v[k]=a.u[k]<0 ? -a.u[k]*sea.wind*.13f : a.v[k-1];
        a.foam[k]=a.u[k]<0 ? 0 : a.foam[k-1];
    }
}

namespace {
// Four adjacent faces. Symmetric HLL speeds (+/- the largest signal
// speed), upwind contact for foam and transverse momentum. Subtract each
// cell's own reconstructed hydrostatic pressure before differencing.
// Thus a lake at rest gives zero on BOTH sides, even at a dry step.
using V=__m128;
inline V val(float f) { return _mm_set1_ps(f); }
inline V read(const float* p) { return _mm_loadu_ps(p); }
inline V add(V a,V b) { return _mm_add_ps(a,b); }
inline V sub(V a,V b) { return _mm_sub_ps(a,b); }
inline V mul(V a,V b) { return _mm_mul_ps(a,b); }
inline V hi(V a,V b) { return _mm_max_ps(a,b); }
inline V lo(V a,V b) { return _mm_min_ps(a,b); }
inline V pos(V a) { return hi(a,val(0)); }
inline V absV(V a) { return _mm_andnot_ps(val(-0.f),a); }
inline V unit(V a) { return lo(val(1),pos(a)); }
struct Face { V water,minus,plus,side,froth; };
inline Face face(V h,V u,V v,V f,V bed,V H,V U,V W,V F,V B) {
    V l=pos(sub(h,pos(sub(B,bed)))), r=pos(sub(H,pos(sub(bed,B))));
    V speed=add(hi(absV(u),absV(U)),_mm_sqrt_ps(mul(val(9.81f),hi(l,r))));
    V left=mul(l,add(u,speed)),right=mul(r,sub(U,speed));
    V q=mul(val(.5f),add(left,right)), ql=pos(q), qr=sub(q,ql);
    V p=mul(val(2.4525f),mul(sub(r,l),add(l,r)));
    V m=mul(val(.5f),add(mul(left,u),mul(right,U)));
    // At a closed face mirror the normal momentum. A pressure-only
    // wall would trap the jet and let its momentum grow indefinitely.
    V leftWall=_mm_and_ps(_mm_cmpgt_ps(B,val(8)),mul(mul(h,u),add(u,speed)));
    V rightWall=_mm_and_ps(_mm_cmpgt_ps(bed,val(8)),mul(mul(H,U),sub(U,speed)));
    return {q,add(add(m,p),leftWall),add(sub(m,p),rightWall),add(mul(ql,v),mul(qr,W)),add(mul(ql,f),mul(qr,F))};
}
inline V prev(V a,V b) {
    return _mm_castsi128_ps(_mm_alignr_epi8(_mm_castps_si128(b),_mm_castps_si128(a),12));
}
}
void Grid::step(const Sea* sea,bool sand) {
    if (sea) inlet(*sea);
    seconds+=dt;
    std::fill(flux.begin(),flux.end(),0.f);
    const V ratio=val(dt/dx),zero=val(0);
    for (int j=0;j<nz;j++) {
        Face last={};
        int l=index(0,j);
        if (j && end[j]<end[j-1]) std::fill(flux.begin()+16*((end[j]+3)/4),flux.end(),0.f);
        for (int i=0;i<end[j];i+=4) {
            int k=l+i,n=k+stride;
            float* z=flux.data()+4*i;
            V h=read(&a.h[k]), down=read(&a.h[n]);
            V in=read(z);
            if (!_mm_movemask_ps(_mm_cmpgt_ps(hi(h,down),zero)) &&
                !_mm_movemask_ps(_mm_cmpneq_ps(in,zero)) &&
                !_mm_movemask_ps(_mm_cmpgt_ps(read(&b.h[k]),zero)) && a.h[k-1]==0 && a.h[k+4]==0 && !_mm_movemask_ps(_mm_cmpgt_ps(read(&damp[k]),zero))) {
                last=Face{};
                continue;
            }
            V u=read(&a.u[k]),v=read(&a.v[k]),f=read(&a.foam[k]),y=read(&bed[k]);
            Face east=face(h,u,v,f,y,read(&a.h[k+1]),read(&a.u[k+1]),read(&a.v[k+1]),read(&a.foam[k+1]),read(&bed[k+1]));
            Face north=face(h,v,u,f,y,down,read(&a.v[n]),read(&a.u[n]),read(&a.foam[n]),read(&bed[n]));
            if (!i) {
                float vel=a.u[k],wall=a.h[k]*vel*(vel-std::abs(vel)-std::sqrt(9.81f*a.h[k]));
                last.plus=val(wall);
            }
            if (!j) _mm_storeu_ps(z+8,mul(mul(h,v),sub(v,add(absV(v),_mm_sqrt_ps(mul(val(9.81f),h))))));
            V dh=add(sub(prev(last.water,east.water),east.water),sub(in,north.water));
            V du=add(sub(prev(last.plus,east.plus),east.minus),sub(read(z+4),north.side));
            V dv=add(sub(prev(last.side,east.side),east.side),sub(read(z+8),north.minus));
            V df=add(sub(prev(last.froth,east.froth),east.froth),sub(read(z+12),north.froth));
            _mm_storeu_ps(z,north.water); _mm_storeu_ps(z+4,north.side);
            _mm_storeu_ps(z+8,north.plus); _mm_storeu_ps(z+12,north.froth);
            last=east;
            V depth=pos(add(h,mul(ratio,dh)));
            V wet=unit(mul(depth,val(333.333f)));
            V inverse=_mm_div_ps(val(1),hi(depth,val(.0005f)));
            V x=mul(add(mul(h,u),mul(ratio,du)),inverse);
            V w=mul(add(mul(h,v),mul(ratio,dv)),inverse);
            V speed=_mm_sqrt_ps(add(mul(x,x),mul(w,w)));
            // Semi-implicit Manning n=.021, h^(-1/3) approximated by
            // h^(-1/4) with extra drag in the last few millimetres.
            V drag=mul(val(sand ? dt*9.81f*.021f*.021f : 0.f),
                mul(speed,mul(inverse,_mm_sqrt_ps(_mm_sqrt_ps(inverse)))));
            V scale=_mm_div_ps(unit(mul(depth,val(1500))),hi(add(val(1),drag),mul(speed,val(1.f/6))));
            _mm_storeu_ps(&b.u[k],mul(x,scale)); _mm_storeu_ps(&b.v[k],mul(w,scale));
            V damp0=read(&damp[k]);
            V loss=mul(val(sand ? dt*.00017f : 0),sub(val(1),mul(damp0,val(.86f))));
            _mm_storeu_ps(&b.h[k],pos(sub(depth,loss)));
            // A bore also entrains air where it spills into very shallow
            // water. Use the fractional rise there, not just its height.
            V rise=mul(pos(dh),_mm_div_ps(val(1),add(depth,val(.019f))));
            V surge=mul(unit(hi(mul(sub(dh,val(.014f)),val(3.4f)),mul(sub(rise,val(.08f)),val(.78f)))),
                unit(mul(speed,val(1.8f))));
            V hit=hi(surge,pos(sub(read(&bore[k]),val(dt*2.4f))));
            V carried=mul(add(mul(h,f),mul(ratio,df)),inverse);
            V froth=hi(hit,mul(hi(carried,mul(f,sub(val(1),wet))),val(1-dt*.42f)));
            // Stranded bubbles stay where the sheet emptied. Lose the
            // last invisible traces before they can turn into denormals.
            V strand=_mm_and_ps(_mm_cmplt_ps(depth,val(.004f)),mul(f,val(1-dt*.84f)));
            froth=hi(strand,froth);
            _mm_storeu_ps(&b.foam[k],_mm_and_ps(_mm_cmpgt_ps(froth,val(.0001f)),unit(froth)));
            _mm_storeu_ps(&bore[k],hit);
            _mm_storeu_ps(&film[k],hi(wet,pos(sub(read(&film[k]),val(dt/6)))));
            _mm_storeu_ps(&damp[k],hi(wet,pos(sub(damp0,val(dt/175)))));
        }
    }
    std::swap(a,b);
}
}
