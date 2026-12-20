// Short-horizon motion search at a choreographed contact. The caller projects
// each rig onto the same landmarks in the shared interaction coordinate system.
#pragma once
#include "street_ragdoll.h"

namespace trmod { namespace motionkit {
struct MotionSample {
    street::V root{}, forward{}, foot[2]{}, hand[2]{};
};

template<class Packed>
struct MotionMatch {
    Packed last{};
    MotionSample previous{}, current{};
    bool observed=false;
    int selected=-1, elapsed=0;

    void observe(const Packed& pose,const MotionSample& sample) {
        previous=observed ? current : sample;
        current=sample;
        last=pose;
        observed=true;
    }
    int lead(int fallback)const{return selected<0?fallback:selected;}

    // Compare both foot phase and planted-foot velocity. Compare translations
    // separately so corrective root alignment does not dominate pose scoring.
    float cost(const MotionSample& a,const MotionSample& b)const{
        auto sq=[](street::V v){return street::dot(v,v);};
        const auto delta=a.root-current.root;
        float score=.6f*sq(delta)+12000.f*sq(a.forward-current.forward);
        score+=2.f*sq((b.root-a.root)-(current.root-previous.root));
        for(int i=0;i<2;++i){
            const auto v=current.foot[i]-previous.foot[i];
            const float w=sq(v)<18.f*18.f?2.f:1.f;
            score+=w*sq(a.foot[i]-current.foot[i]-delta);
            score+=w*.65f*sq((b.foot[i]-a.foot[i])-v);
            score+=.28f*sq(a.hand[i]-current.hand[i]-delta);
        }
        return score;
    }

    // Never search across a contact/event marker. Keep frame zero as the
    // untrimmed fallback and bound root correction to 112 world units.
    template<class Project>
    bool choose(int nominal,int event,int count,Project project){
        selected=-1;
        elapsed=0;
        if(!observed || nominal<1 || event<5 || nominal>event-4 || event>=count)return false;
        float best=0;
        MotionSample a{};
        const int first=nominal>6?nominal-6:1;
        if(!project(first,a))return false;
        for(int i=first;i<=event-4 && i<=nominal+3;++i){
            MotionSample b{};
            if(!project(i+1,b)){selected=-1;return false;}
            const float score=cost(a,b)+48.f*float((i-nominal)*(i-nominal));
            if(street::norm(a.root-current.root)<=112.f && std::isfinite(score) &&
               (selected<0 || score<best)){
                best=score;
                selected=i;
            }
            a=b;
        }
        return selected>=0;
    }

    // Blend by simulation time, even if the synchronized action retimes the
    // incoming clip or repeats a frame. Keep its horizontal target offsets.
    void transition(Packed& target){
        if(selected<0 || elapsed>=8)return;
        const float u=float(++elapsed)/8.f;
        if(elapsed>=8 || target.n!=last.n || target.n<=0 ||
           size_t(target.n)>sizeof(target.rot)/sizeof(target.rot[0]))return;
        const float t=u*u*(3.f-2.f*u);
        const int dy=int(std::lround((1.f-t)*(last.root[1]-target.root[1])));
        target.root[1]=int16_t(target.root[1]+dy);
        target.bounds[2]=int16_t(target.bounds[2]+dy);
        target.bounds[3]=int16_t(target.bounds[3]+dy);
        using namespace street::blend_detail;
        for(int i=0;i<target.n;++i){
            if(last.rot[i]==target.rot[i])continue;
            const auto qa=matToQuat(street::decode(last.rot[i]));
            const auto qb=matToQuat(street::decode(target.rot[i]));
            target.rot[i]=street::encode(quatToMat(slerpQuat(qa,qb,t)));
        }
    }
};
}} // namespace trmod::motionkit
