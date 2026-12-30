// A level's exclusions are rebuilt from its live rooms on entry and flip.
// map_core.cpp each_trigger describes the floor data. Never simulate a key,
// a pad, a switch, a secret, or the end of a level. A closed door is already
// a wall in GetFloor. A switch's own tile stays a place for hands, not rope.
static_assert(game::MAX_ROOMS_SANITY<=4096,"room flags");
Level level;
void resetLevel(World&) {
    level.number=-1; level.count=0; level.flown=0; level.tracking=level.full=false;
    for (auto& k:level.first) k=0;
}
void levelStart(World& w) {
    if (game::level()==0) return;
    resetLevel(w);
    level.number=game::level(); level.flip=field<int>(game::RVA_FLIP_STATUS);
    auto* fd=field<uint16_t*>(game::RVA_FLOOR_DATA);
    auto* items=field<uint8_t*>(game::RVA_ITEMS_PTR);
    bool doors[1024]={};
    auto& other=level.other;
    for (bool& b:other) b=false;
    for (int h=0;h<rooms();++h) {
        auto* r=roomAt(h);
        int twin=read<int16_t>(r,game::ROOM_FLIPPED);
        if (twin>=0 && twin<rooms()) other[twin]=true;
        int id=read<int16_t>(r,game::ROOM_ITEM_LIST);
        for (int i=0;items && id>=0 && id<1024 && i<1024;++i) {
            auto* it=items+size_t(id)*game::ITEM_STRIDE;
            int obj=read<int16_t>(it,game::ITEM_OBJECT);
            if (obj>=game::O_DOOR1 && obj<=game::O_TRAPDOOR2) doors[id]=true;
            id=read<int16_t>(it,game::ITEM_NEXT_ITEM);
        }
    }
    int edges=0,barred=0;
    for (int h=0;h<rooms();++h) {
        if (other[h]) continue;
        auto* r=roomAt(h);
        auto* sectors=read<uint8_t*>(r,game::ROOM_SECTORS);
        int nx=read<int16_t>(r,game::ROOM_NX),nz=read<int16_t>(r,game::ROOM_NZ);
        if (!sectors || nx<=0 || nz<=0 || nx>256 || nz>256) continue;
        for (int i=0;i<nx;++i) for (int j=0;j<nz;++j) {
            auto* q=sectors+size_t(i*nz+j)*game::SECTOR_STRIDE;
            int y=read<int8_t>(q,game::SECTOR_FLOOR)*256;
            int c=read<int8_t>(q,game::SECTOR_CEILING)*256;
            if (y<=c || y==game::NO_HEIGHT) continue;
            int x=(read<int>(r,game::ROOM_X)>>10)+i,z=(read<int>(r,game::ROOM_Z)>>10)+j;
            int index=read<uint16_t>(q,game::SECTOR_FD_INDEX);
            Rule rule=decode(fd && index?fd+index:nullptr,doors,eng::two());
            if (rule.cut || rule.replay) level.add(x,z,c,y,h,rule.replay);
            if (slope(q) || y-c<400) continue;
            for (int k : {i>0?-nz:0,i+1<nx?nz:0,j>0?-1:0,j+1<nz?1:0}) {
                if (!k) continue;
                auto* b=q+k*int(game::SECTOR_STRIDE);
                if (read<int8_t>(b,game::SECTOR_FLOOR)*256>y) {
                    ++edges;
                    int entry=read<uint16_t>(b,game::SECTOR_FD_INDEX);
                    if (rule.cut || decode(fd && entry?fd+entry:nullptr,doors,eng::two()).cut) ++barred;
                }
            }
        }
    }
    log("hook: level %d, %d edges, %d barred",level.number,edges,barred);
}
bool World::dormant(int h) const { return level.number>=0 && level.other[h]; }
bool World::forbidden(V a,V b,int16_t) const {
    if (town || level.number<0) return false;
    return level.full || level.trace(a,b,[](const Volume& q){return q.trigger==nullptr;});
}
void crossed(World& w,V p) {
    if (w.town || level.number<0 || eng::two()) return;
    V a=level.tracking?level.last:w.feet;
    level.last=p; level.tracking=true;
    level.trace(a-down*32,p-down*32,[](const Volume& q) {
        if (!q.trigger) return false;
        for (int i=0;i<level.flown;++i) if (level.pending[i]==q.trigger) return false;
        if (level.flown<64) level.pending[level.flown++]=q.trigger;
        return false;
    });
}
void landed() {
    if (!level.tracking || eng::two() || game::level()!=level.number) return;
    level.tracking=false;
    int count=level.flown; level.flown=0;
    for (int i=0;i<count;++i) {
        // Same call as the motorbike and stage gates. Only ordinary walk
        // triggers can reach this list. A flip invalidates all sector data.
        if (field<int>(game::RVA_FLIP_STATUS)!=level.flip) break;
        reinterpret_cast<void(__fastcall*)(uint16_t*,int)>(g_base+0xA100)(level.pending[i],0);
    }
}
