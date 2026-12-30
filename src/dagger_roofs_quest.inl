// DAGGER roofs. This side alone touches the session or the script.
namespace pursuit {
int part=0;
bool practice=false,recorded=false;
constexpr const char* stages[]={"","roofs_pier","roofs_wheel","roofs_front","roofs_lofts","roofs_mole"};
struct Start { float u,v; int h,turn; };
constexpr Start starts[]={{},{418,81.86f,477,-87},{340,87,477,-90},{334,93,1,90},{344,128.8f,4514,0},{348,152,0,90}};
void clear() {
    part=0; practice=recorded=false;
    roofs::reset();
}
void start(const std::string& name) {
    if (name.size()!=1 || name[0]<'1' || name[0]>'5') return;
    int k=name[0]-'0';
    const auto& a=starts[k];
    if (!set_down(tr1::lara_item(),a.u-180,a.v+488,2560-a.h,a.turn)) return;
    clear();
    practice=true;
    for (auto i=g_flags.begin();i!=g_flags.end();)
        if (i->compare(0,6,"roofs_")==0) i=g_flags.erase(i); else ++i;
    for (auto i=g_seen.begin();i!=g_seen.end();)
        if (i->compare(0,6,"roofs_")==0) i=g_seen.erase(i); else ++i;
    g_flags.erase("dagger_dragon");
    g_flags.insert(stages[k]);
}
void zone(const char* id,roofs::Point p) {
    int i=g_script.zone_index(id);
    if (i<0) return;
    Zone& z=g_script.zones[i];
    const double x=p.x/1024.-180,v=p.z/1024.+488;
    z.x0=x-.68; z.x1=x+.68; z.z0=v-.68; z.z1=v+.68;
    z.pin=int(2560-p.y); z.y0=z.pin-516; z.y1=z.pin+516;
}
void flag(const char* id,bool on) {
    if (on) { if (!g_flags.count(id)) g_flags.insert(id); }
    else g_flags.erase(id);
}
void tick(uint8_t* lara) {
    auto a=street_pose(lara);
    roofs::Point p{a.x+180*1024,2560-a.y,a.z-488*1024};
    const int guns=at<int16_t>(tr1::lara_info(),tr1::INFO_GUN_STATUS);
    const bool done=g_flags.count("dagger_dragon")!=0;
    if ((!part && done) || (!practice && !g_flags.count("dagger_play"))) {
        if (part) clear();
        roofs::keeper(p,guns==2 || guns==4);
        return;
    }
    flag("roofs_live",true);
    int savedTicks=0,savedGround=0;
    if (!part) {
        for (int k=1;k<=5;++k) if (g_flags.count(stages[k])) part=k;
        if (!part && (p.x>419.35f*1024 || p.x<405*1024 || std::fabs(p.z-82*1024)>11*1024)) {
            roofs::keeper(p,guns==2 || guns==4);
            return;
        }
        if (!part) part=1;
        flag(stages[part],true);
        recorded=g_flags.count("roofs_gone")!=0;
        if (!practice && keep::book.roofsTicks<0) {
            savedTicks=-keep::book.roofsTicks;
            savedGround=keep::book.roofsGround;
        }
    }
    const bool taken=g_flags.count("roofs_taken")!=0;
    const auto r=roofs::step({p,part,afoot(lara),guns==2 || guns==4,taken,done,recorded,g_flags.count("roofs_gun")!=0,
                               weather::wind(),(std::max)(weather::wet(),weather::snow_cover()),savedTicks,savedGround});
    if (r.part>part) {
        flag(stages[part],false); part=r.part; flag(stages[part],true);
        if (!practice && !recorded) {
            keep::book.roofsTicks=-r.ticks; keep::book.roofsGround=r.ground; keep::dirty=true;
        }
    }
    flag("roofs_pose",r.posing);
    flag("roofs_lost",r.lost);
    if (r.scared) flag("roofs_gun",true);
    if (r.shot) flag("roofs_flash",true);
    if (r.down) { zone("roofs_hide",r.drop); flag("roofs_down",true); }
    zone("roofs_trail",r.down && !taken?r.drop:r.landmark);
    if (r.over && !recorded) {
        recorded=true;
        flag("roofs_gone",true);
        flag("roofs_fine",r.bold && r.ground<=3 && r.ticks<5400 && !r.scared);
        if (!practice) {
            keep::book.roofsTicks=r.ticks; keep::book.roofsGround=r.ground; keep::dirty=true;
        }
    }
    if (r.touch && afoot(lara) && !guns) {
        const bool low=r.touch>0;
        const float phase=1-std::abs(r.touch)/(low?42.f:38.f);
        moves::Want w;
        w.move=low?moves::SnowScoop:moves::TakeChest;
        w.phase=phase;
        w.stand=true; w.ground=a.y;
        w.body[0]=a.x; w.body[1]=a.y-386; w.body[2]=a.z;
        roofs::Point q=low?r.drop:roofs::Point{405.72f*1024,223,183.71f*1024};
        if (low) {
            const float lift=(std::max)(0.f,(phase-.3f)/.7f);
            q.x+=(p.x-q.x)*lift; q.z+=(p.z-q.z)*lift;
            q.y+=125+(p.y+470-q.y-125)*lift;
        }
        w.yaw=std::atan2(q.x-p.x,q.z-p.z);
        if (phase>.21f && phase<.76f && std::hypot(q.x-p.x,q.z-p.z)<510) {
            w.held=2;
            w.hand[1][0]=q.x-180*1024; w.hand[1][1]=2560-q.y; w.hand[1][2]=q.z+488*1024;
        }
        moves::want(w);
    }
    if (done && !r.touch) clear();
}
} // namespace pursuit
