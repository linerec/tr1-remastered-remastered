// Home only. A transaction is owned by both residents. The coin, fruit
// and receiver are not inventory items and never affect a save game.
#pragma once
#include "home_props.h"

namespace trmod { namespace errands {
constexpr int customer=30,caller=78;
constexpr int pick=42,pass=134,pay=204,bite=300,saleEnd=360;
constexpr int lift=32,hang=354,callEnd=388;
constexpr int price=30; // pence, Westborough market
enum class Owner { Counter, Vendor, Shopper, Pocket };
struct Sale {
    int wallet=1200,receipts[2]{},paid=0;
    int vendor=-1,preferred=32;
    // Start counting only once the shopper is actually ready to leave.
    bool waitForTurn(bool busy,int elapsed) const {
        return paid && busy && elapsed<210;
    }
    bool settled=false;
    bool start(int i) {
        if(vendor>=0 || wallet<price || (i!=32 && i!=33))return false;
        vendor=i;settled=false;return true;
    }
    bool advance(int t){
        if(vendor<0 || settled || t<pay)return false;
        wallet-=price;receipts[vendor-32]+=price;
        settled=true;++paid;
        preferred=vendor==32?33:32;
        return true;
    }
    void close(){vendor=-1;settled=false;}
    Owner fruit(int t) const {
        if(vendor<0 || t<pick)return Owner::Counter;
        if(t<pass)return Owner::Vendor;
        return t<346?Owner::Shopper:Owner::Pocket;
    }
    Owner cash(int t) const {
        if(vendor<0 || t<164 || t>=244)return Owner::Pocket;
        return t<pay?Owner::Shopper:Owner::Vendor;
    }
};
inline float ease(float u){
    u=std::fmin(1.f,std::fmax(0.f,u));return u*u*(3-2*u);
}
inline float phase(int t,int start,int end){return ease(float(t-start)/(end-start));}
inline street::V lerp(street::V a,street::V b,float t){return a+(b-a)*t;}
inline int counter(int vendor){return vendor==32?11776:14336;}
inline int sign(int vendor){return vendor==32?1:-1;}
inline int sellerX(int vendor){return counter(vendor)+420*sign(vendor);}
inline int buyerX(int vendor){return sellerX(vendor)+638*sign(vendor);}
inline street::V pile(int vendor){return {float(sellerX(vendor)-32),1930,51794};}
constexpr street::V cradle{19324,1807,39565};
inline float receiver(int t){
    return phase(t,lift,70)*(1-phase(t,313,hang));
}
// Locate the actual wrist after the take has been retargeted and packed.
// Use the same 44-unit forearm extension as the builder, including after blending.
inline street::V grip(const street::Rig& rig,const street::Frame& pose,street::Pose actor,int chain) {
    using namespace street;
    const int last=rig.joint[chain+2];
    V origin{float(pose.root[0]),float(pose.root[1]),float(pose.root[2])};
    V p[27]; Mat r[27];
    p[0]=origin;r[0]=decode(pose.rot[0]);
    for(int k=1;k<=last;++k){
        auto b=rig.bones[k];
        p[k]=p[b.parent]+r[b.parent]*V{float(b.x),float(b.y),float(b.z)};
        r[k]=r[b.parent]*decode(pose.rot[k]);
    }
    V v=p[last]+unit(p[last]-p[rig.joint[chain+1]])*44;
    const float c=std::cos(actor.yaw),s=std::sin(actor.yaw);
    return {actor.x+v.x*c+v.z*s,actor.y+v.y,actor.z-v.x*s+v.z*c};
}
} }
