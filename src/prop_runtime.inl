// Game-thread bridge. Kept out of the generic constraint and contact solvers.
namespace dressing {
market::Square square;
propfx::Cable phone;
int frames=0;
void reset(){
    square=market::Square{};
    phone={};frames=0;
}
void vehicle(int model,street::Pose a,street::Pose b){
    if(!square.nearby || !rock_mod.on || !story::state().inHome)return;
    auto box=street::spec(model);
    if(square.strike({{a.x,a.y,a.z},{b.x,b.y,b.z},b.yaw,box.width,box.front,box.rear,
                      model==118?82.f:model==182?190.f:1200.f}) && cfg_testing())
        log("props: vehicle %d contacts %d",model,square.hits);
}
// Use the authored handset fit on frame zero as the palm-local reference.
// Transform the grip with the staged right wrist, including torso acting.
bool wristOffset(uint8_t* actor,float yaw,street::V& result){
    using namespace street;
    const auto& sample=home_draw::cache().sample[home_draw::player];
    const auto clip=poses::bank().find(0,"stage.phone");
    if(sample.item!=actor || sample.tick!=home_draw::tick() || !clip || !clip->size())return {};
    Frame current{};
    std::memcpy(&current,sample.data,bytes(15));
    auto bones=*reinterpret_cast<int32_t**>(g_base+tr1::RVA_BONES_PTR);
    if(!bones || current.n!=15 || clip->at(0).n!=15)return {};
    auto palm=[&](const Frame& f){
        V pos{float(f.root[0]),float(f.root[1]),float(f.root[2])};
        Mat rot=decode(f.rot[0]);
        for(int j:{7,8,9,10}){
            const auto b=bones+4*(j-1);
            pos=pos+rot*V{float(b[1]),float(b[2]),float(b[3])};
            rot=rot*decode(f.rot[j]);
        }
        return pos+rot*V{0,42,0};
    };
    V delta=palm(current)-palm(clip->at(0));
    if(norm(delta)>390)return false;
    float c=std::cos(yaw),s=std::sin(yaw);
    result={delta.x*c+delta.z*s,delta.y,delta.z*c-delta.x*s};
    return true;
}
void update(props::Scene& scene){
    bool desk=false;
    for(int i=0;i<scene.meshes;++i)if(scene.mesh[i].id==props::Braid)desk=true;
    if(!desk)phone.ready=false;
    if(!story::state().inHome || !rock_mod.on || !street::state().ready){
        square.nearby=square.walking=false;
        return;
    }
    const auto p=street_pose(tr1::lara_item());
    int before=square.hits;
    const auto shift=square.tick({p.x,p.y,p.z},!g_scene.on && !g_run.on && !street::state().rider.model &&
        !bike_riding() && !veh_rt::is_riding() && at<int16_t>(tr1::lara_item(),tr1::ITEM_ROOM)==103,
        [](street::V from,street::V to,float& y){
            int16_t room=103;
            int h=floor_at(int(to.x),int(from.y)-32,int(to.z),&room);
            if(h==tr1::NO_HEIGHT || h<from.y-96 || h>3072)return false;
            y=float(h);
            return true;
        });
    if(shift.x || shift.z){
        at<int32_t>(tr1::lara_item(),tr1::ITEM_POS_X)+=int(shift.x);
        at<int32_t>(tr1::lara_item(),tr1::ITEM_POS_Z)+=int(shift.z);
    }
    square.draw(scene);
    if(cfg_testing() && square.hits!=before)log("props: on foot %d contacts",square.hits-before);
    ++frames;
}
void inspect(){
    auto& w=square.world;
    log("props: tick %d near %d hits %d active %d awake %d probes %d cable %d still %d",
        frames,int(square.nearby),square.hits,w.active,square.awake,square.steps,int(phone.ready),phone.still);
    for(int i=0;i<w.count;++i)if(auto b=w.body(i))
        log("props: site %d xyz %.0f %.0f %.0f angle %.2f sleep %d",i,b->p.x,b->p.y,b->p.z,b->angle,int(b->asleep()));
    if(phone.ready){
        for(int i:{0,9,18})log("props: knot %d xyz %.1f %.1f %.1f",i,phone.x[i].x,phone.x[i].y,phone.x[i].z);
    }
}
} // namespace dressing
