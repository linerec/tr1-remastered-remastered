// Game-thread bridge. Kept out of the generic constraint and contact solvers.
namespace dressing {
propfx::Cable phone;
furniture::Track movement;
void reset(){phone={}; movement={}; furniture::shown().store(0);}

void loadScenery(bool home) {
    auto& field=contacts::field();
    field.clear();
    yard::get().clear(); // JOY ground
    movement={};
    if(!home) return;
    try {
        yard::get().load(country::field()); // JOY ground
        const auto path=std::wstring(module_dir())+L"\\DATA\\GYM.";
        auto f=contacts::openFile(path+L"WCL");
        if(!f) return;
        if(!field.load(f.get(),contacts::fingerprint(path+L"PHD"),contacts::fingerprint(path+L"TRG")))
            log("Home contacts: ignored invalid or stale WCL");
        else if(cfg_testing()) log("Home contacts: %zu strips",field.size());
    } catch(...) { field.clear(); log("Home contacts: unable to load WCL"); }
}

bool tableInRoom() {
    const auto* ui = *reinterpret_cast<uint8_t**>(g_base + tr1::RVA_IFACE_PTR);
    return furniture::hallReady().load() && ui && (ui[tr1::IFACE_FLAGS] & tr1::IFACE_NEW_GFX);
}

// Run after actor pushes, before checking telephone and wardrobe prompts.
// Never change the engine's floor, animation, velocity or room for a prop.
void avoidFurniture(uint8_t* actor, bool home, bool freeMove) {
    const unsigned mask = home ? furniture::visible(home, rock_mod.on, props::modelsReady().load(),
                                                    tableInRoom()) : 0;
    if (furniture::shown().load() != mask) furniture::shown().store(mask);
    auto& field=contacts::field();
    const auto* ui=*reinterpret_cast<uint8_t**>(g_base+tr1::RVA_IFACE_PTR);
    field.active=home && field.size() && ui && (ui[tr1::IFACE_FLAGS] & tr1::IFACE_NEW_GFX);
    auto& stones=yard::get().sides; // JOY ground: also there in the classic picture
    auto& rails=yard::get().rails; // JOY home
    if ((!mask && !field.active && !stones.active && !rails.active) || !freeMove || fly_mod.on || filmplay::live()) { movement = {}; return; }
    auto& x = at<int32_t>(actor, tr1::ITEM_POS_X);
    auto& z = at<int32_t>(actor, tr1::ITEM_POS_Z);
    const int y = at<int32_t>(actor, tr1::ITEM_POS_Y);
    const int16_t room = at<int16_t>(actor, tr1::ITEM_ROOM);
    const auto old = movement;
    auto next = field.move(old,room,y,movement.move(mask, room, y, {x,z}));
    if (home && room==yard::room) next=stones.move(old,room,y,next); // JOY ground
    if (home && rails.active) next=rails.move(old,room,y,next); // JOY home
    movement.last=next;
    if (next.x == x && next.z == z) return;
    int16_t dest = room;
    const int h = floor_at(next.x, y-256, next.z, &dest);
    if (dest == room && h != tr1::NO_HEIGHT && std::abs(h - y) <= 760) {
        x = next.x;
        z = next.z;
    } else if (old.room == room && old.y == y && std::abs(double(old.last.x)-x) <= 256 && std::abs(double(old.last.z)-z) <= 256) {
        x = old.last.x;
        z = old.last.z;
        movement = old;
    } else movement = {};
}
// Use the authored handset fit on frame zero as the palm-local reference.
// Transform the grip with the staged right wrist, including torso acting.
bool wristOffset(uint8_t* actor,float yaw,street::V& result,props::Fit* fit=nullptr){
    using namespace street;
    const auto& sample=home_draw::cache().sample[home_draw::player];
    const auto clip=poses::bank().find(0,"stage.phone");
    if(sample.item!=actor || sample.tick!=home_draw::tick() || !clip || !clip->size())return {};
    Frame current{};
    std::memcpy(&current,sample.data,bytes(15));
    auto bones=*reinterpret_cast<int32_t**>(g_base+tr1::RVA_BONES_PTR);
    if(!bones || current.n!=15 || clip->at(0).n!=15)return {};
    posture::Joint seen[posture::Pieces];                                 // the hand as she carries herself: at her ear it goes with the head
    if(!posture::pieces(current,seen))return {};
    if (!sample.cinema || sample.upright != 0) posture::with(seen);
    if (sample.cinema) filmcontact::finish(seen);
    auto palm=[&](const Frame& f,Mat* turn=nullptr){
        if(&f==&current){if(turn)*turn=seen[posture::ArmR+2].r;return seen[posture::ArmR+2].p+seen[posture::ArmR+2].r*V{0,42,0};}
        V pos{float(f.root[0]),float(f.root[1]),float(f.root[2])};
        Mat rot=decode(f.rot[0]);
        for(int j:{7,8,9,10}){
            const auto b=bones+4*(j-1);
            pos=pos+rot*V{float(b[1]),float(b[2]),float(b[3])};
            rot=rot*decode(f.rot[j]);
        }
        if(turn)*turn=rot;
        return pos+rot*V{0,42,0};
    };
    V delta=palm(current)-palm(clip->at(0));
    if(norm(delta)>390 && !(sample.cinema && filmstudy::current().held))return false;
    float c=std::cos(yaw),s=std::sin(yaw);
    result={delta.x*c+delta.z*s,delta.y,delta.z*c-delta.x*s};
    if(fit){
        Mat now,then;
        palm(current,&now);
        const Mat room{{c,0,-s},{0,1,0},{s,0,c}};
        fit->handle=room*(seen[10].p+seen[10].r*filmstudy::pad);
        fit->palm=room*palm(clip->at(0),&then);
        fit->turn=room*(now*then.inv())*room.inv();
        auto head=[](const Frame& f){return decode(f.rot[0])*decode(f.rot[7])*decode(f.rot[14]);};
        fit->ear=room*(head(current)*head(clip->at(0)).inv())*V{1,0,0};
    }
    return true;
}
void update(props::Scene& scene){
    bool desk=false;
    for(int i=0;i<scene.meshes;++i)if(scene.mesh[i].id==props::Braid)desk=true;
    if(!desk)phone.ready=false;
}
void inspect(){
    log("props: cable %d still %d",int(phone.ready),phone.still);
    if(phone.ready){
        for(int i:{0,9,18})log("props: knot %d xyz %.1f %.1f %.1f",i,phone.x[i].x,phone.x[i].y,phone.x[i].z);
    }
}
} // namespace dressing
