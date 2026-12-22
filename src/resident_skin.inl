// The water variant (11) ignores GYM.MAP on this engine. Its stock mesh
// reads 21 joints from a 15-joint resident, including transforms left by the
// previous draw. Borrow only the matching constable's HD geometry at draw time.
namespace resident_skin {
constexpr int mesh=0x68, ranges=0x70, materials=0xB0;
DrawFn original[190]{};
using ContactFn=void(__fastcall*)(int16_t,uint8_t*,uint8_t*);
ContactFn contact[190]{};
// Native creature contact inserts a full-body flinch even during a successful
// attack. Bound pedestrians already have their spacing handled by npcs_push.
// Seated drivers share the car's collision volume until they reach the pavement.
void __fastcall resident_contact(int16_t i,uint8_t* lara,uint8_t* coll) {
    if (i<0) return;
    const int id=at<int16_t>(item_at(i),tr1::ITEM_OBJECT);
    if (id<0 || id>=190 || !contact[id]) return;
    const auto& s=street::state();
    if (global<int32_t>(tr1::RVA_LEVEL_NUMBER)==0 && street::person(i) && s.slots[i].oid==id &&
        (s.partner==i || s.pedestrian[i] || (street::driver(i) && !s.drivers[i-street::firstDriver].outside))) return;
    contact[id](i,lara,coll);
}
bool fixUniform=false;
uint8_t* object(int slot) { return g_base+tr1::RVA_OBJECTS+slot*tr1::OBJECT_STRIDE; }
int indices(uint8_t* o) {
    auto list=at<const uint32_t*>(o,materials);
    return list && at<int>(o,ranges)==1 ? int(list[6]) : 0;
}
void __fastcall draw(uint8_t* item) {
    int id=at<int16_t>(item,tr1::ITEM_OBJECT);
    if (id<0 || id>=190 || !original[id]) return;
    auto render=original[id];
    auto first=global<uint8_t*>(tr1::RVA_ITEMS_PTR);
    const auto n=(reinterpret_cast<uintptr_t>(item)-reinterpret_cast<uintptr_t>(first))/tr1::ITEM_STRIDE;
    if (!street::state().ready || n>=street::capacity || global<int32_t>(tr1::RVA_LEVEL_NUMBER)!=0) {
        render(item);
        return;
    }
    const bool person=street::person(int(n)) && street::state().slots[n].oid==id;
    const bool car=(street::fleet(int(n)) && street::trafficModel(id)) || (n==street::wagon && id==140);
    if ((person || car) && !street::inDrawRange(camera_render_eye(),at<int32_t>(item,tr1::ITEM_POS_X),
            at<int32_t>(item,tr1::ITEM_POS_Y),at<int32_t>(item,tr1::ITEM_POS_Z))) return;
    if (!person) {
        render(item);
        return;
    }
    // The Northwatch technician wears the short-sleeved work shirt.
    // The two rigs share all 15 joint indices. Only borrow the HD draw
    // buffers for this call, never the donor's animation or item slot.
    bool technician=false;
    if(id==7 && at<int16_t>(item,tr1::ITEM_ROOM)==247 && original[20]){
        const auto& rigs=street::state().rigs;
        auto source=object(20);
        technician=rigs[7].n==15 && rigs[20].n==15 &&
            !std::memcmp(rigs[7].joint,rigs[20].joint,sizeof(rigs[7].joint)) &&
            indices(object(7))==10620 && indices(source)==36798 &&
            !at<int>(source,tr1::OBJECT_SKIN_BONES) && !at<int>(object(7),tr1::OBJECT_SKIN_BONES) &&
            at<void*>(source,mesh)!=nullptr;
    }
    if (!technician && (!fixUniform || id!=11)) {
        home_draw::render(int(n),item,render);
        return;
    }
    auto a=object(id), b=object(technician?20:10);
    auto& data=at<void*>(a,mesh);
    auto& group=at<void*>(a,materials);
    auto old=data, previous=group;
    data=at<void*>(b,mesh);
    group=at<void*>(b,materials);
    __try { home_draw::render(int(n),item,render); }
    __finally { data=old; group=previous; }
}
void clear() {
    home_draw::clear();
    for (int id=0;id<190;++id) if (original[id]) {
        auto& fn=at<DrawFn>(object(id),tr1::OBJECT_DRAW);
        if (fn==draw) fn=original[id];
        original[id]=nullptr;
        auto& c=at<ContactFn>(object(id),tr1::OBJECT_COLLISION);
        if (c==resident_contact) c=contact[id];
        contact[id]=nullptr;
    }
    fixUniform=false;
}
void load() {
    if (!street::state().ready) return;
    for (int id=1;id<190;++id) {
        const int n=street::trafficModel(id) ? (street::state().cabinBytes?3:1) : id==140 ? 6 : street::state().rigs[id].n;
        if (!n) continue;
        auto o=object(id);
        auto& fn=at<DrawFn>(o,tr1::OBJECT_DRAW);
        if (cfg_testing()) log("Home rig %d joints %d skin %d solid %d",id,
            int(at<int16_t>(o,tr1::OBJECT_NMESHES)),at<int>(o,tr1::OBJECT_SKIN_BONES),indices(o));
        if (!fn || fn==draw || at<int16_t>(o,tr1::OBJECT_NMESHES)!=n) continue;
        original[id]=fn;
        fn=draw;
        auto& c=at<ContactFn>(o,tr1::OBJECT_COLLISION);
        if (street::state().rigs[id].n && c && c!=resident_contact) {
            contact[id]=c;
            c=resident_contact;
        }
    }
    for (int id:{10,11}) {
        auto o=object(id);
        if (street::state().rigs[id].n!=15 || !original[id] ||
            at<int>(o,tr1::OBJECT_SKIN_BONES) || !at<void*>(o,mesh)) return;
    }
    if (indices(object(11))!=11040 || indices(object(10))!=9654) return;
    fixUniform=true;
    log("Home: corrected the sergeant's 21-joint model on the 15-joint rig");
}
}
