#pragma once
#include "street_ragdoll.h"
namespace trmod { namespace street {
// Staged in actor coordinates. Y down. The guard carries the tool in the
// right fist. During the power stroke keep the whole hand on the handle
// and rotate the elbow and wrist, not the mesh offset from the palm.
inline bool tool_stroke(const Rig& rig,Frame& frame,int tool,int age,int style=0){
    if(tool<1 || tool>7 || age<2 || age>13 || rig.n!=15 || frame.n!=15 ||
       rig.bones[7].parent!=0 || rig.bones[8].parent!=7 ||
       rig.bones[9].parent!=8 || rig.bones[10].parent!=9) return false;
    const float t=float(age), arc=ramp(t,1,7)*(1-ramp(t,8,14));
    const bool block=tool==1 || tool==7, sweep=tool==4 || tool==5 || (tool==2 && style);
    const bool loaded=tool==6 || style>=2;
    const float side=(style==1?-1.f:1.f)*(1-2*ramp(t,4,10));
    const float follow=ramp(t,4,11);
    // The shoulder goes back before the arm comes through. Preserve world
    // gaze and foot placement. Clockwise and backhand cuts have opposite leads.
    const float turn=sweep ? .49f*side-.16f : .31f-.72f*ramp(t,3,8);
    const float lean=(loaded?.255f:.176f)*ramp(t,3,8)-.065f;
    const Mat yaw{{std::cos(turn),0,-std::sin(turn)},{0,1,0},{std::sin(turn),0,std::cos(turn)}};
    const Mat pitch{{1,0,0},{0,std::cos(lean),-std::sin(lean)},{0,std::sin(lean),std::cos(lean)}};
    const Mat hips=decode(frame.rot[0]), before=hips*decode(frame.rot[7]);
    const Mat chest=yaw*pitch*before;
    Mat upper=chest*decode(frame.rot[8]), lower=upper*decode(frame.rot[9]), hand=lower*decode(frame.rot[10]);
    auto offset=[&](int i){const auto b=rig.bones[i]; return V{float(b.x),float(b.y),float(b.z)};};
    const V a=upper*offset(9),b=lower*offset(10);
    const float la=norm(a),lb=norm(b);
    if(!(la>1 && lb>1))return false;
    // Follow through to the inside. Avoid elbow lock at extension, even
    // when the leading shoulder is close to the target.
    const float cross=sweep?.86f*side:0.f;
    V along=unit({.15f-.54f*follow+cross,.045f+.08f*follow+(tool==6?.58f*(2*follow-1):0.f),1.f});
    const float lead=ramp(t,3,7)*(1-ramp(t,8,12));
    const float reach=(la+lb)*(.69f+.28f*lead);
    const float x=(reach*reach+la*la-lb*lb)/(2*reach);
    const V pole={.75f,1.f,0};
    const V elbow=along*x+unit(pole-along*dot(pole,along))*std::sqrt(std::fmax(0.f,la*la-x*x));
    const Mat shoulder=swing(a,elbow)*upper, forearm=swing(b,along*reach-elbow)*lower;
    V hit=unit({.16f-.52f*follow,-.67f+1.32f*follow,1.f});
    if(sweep)hit=unit({1.42f*side,-.14f+.22f*follow,1.f});
    if(block)hit=unit({.14f*side,-.04f,1.f});
    if(tool==6)hit=unit({-.055f,-1.3f+2.5f*ramp(t,4,10),1.f});
    // +Z runs up the timber and the brick. +X is the shield normal.
    const Mat palm=swing(block?hand.x:hand.z,hit)*hand;
    Frame to=frame;
    to.rot[7]=encode(hips.inv()*chest);
    if(rig.bones[14].parent==7)to.rot[14]=encode(chest.inv()*before*decode(frame.rot[14]));
    to.rot[8]=encode(chest.inv()*shoulder);
    to.rot[9]=encode(shoulder.inv()*forearm);
    to.rot[10]=encode(forearm.inv()*palm);
    blend(frame,frame,to,arc);
    return true;
}
} }
