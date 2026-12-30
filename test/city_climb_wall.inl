// Independent checks on the segments the controller has elected to pin.
namespace inspect {
char note[96] = "";
int marks[4] = {}, issues = 0, checks = 0;
float worst_wrist = 0, worst_plane = 0, worst_length = 0;
Point sub(Point a,Point b) { return {a.x-b.x,a.y-b.y,a.z-b.z}; }
Point add(Point a,Point b) { return {a.x+b.x,a.y+b.y,a.z+b.z}; }
Point mul(Point a,float k) { return {a.x*k,a.y*k,a.z*k}; }
float dot(Point a,Point b) { return a.x*b.x+a.y*b.y+a.z*b.z; }
float size(Point a) { return std::sqrt(dot(a,a)); }
Point normalized(Point a) { return mul(a,1/size(a)); }
Point cross(Point a,Point b) { return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x}; }
void check(bool yes,const char* label) {
    ++checks;
    if (!yes && ++issues < 12) std::printf("FAIL %s%s\n",label,note);
}
void validate(const Motion& actor) {
    const Plants& pins = actor.effort.plants;
    const float pitch = actor.move == Wall ? -actor.effort.lean : actor.move == Swing ? actor.angle : 0;
    const Point f = add(mul(actor.face,std::cos(pitch)),{0,std::sin(pitch),0});
    const Point r{actor.face.z,0,-actor.face.x}, up = cross(f,r);
    for (int i = 0; i < 4; ++i) if (pins.fixed & (1u<<i)) {
        ++marks[i];
        const Bend& j = pins.limb[i];
        // A hand closed round a bar, a rung, a pipe or a rope: the wrist stands the hand's own length before the thing,
        // in the line of the arm. Flat on a ledge or a wall it is at the mark.
        const float palm = i > 1 ? 0.f : actor.move == Swing ? 52.f : actor.move == Clinging ? 42.f : 0.f;
        const Point end = palm > 0 ? j.end : pins.point[i];
        std::snprintf(note,sizeof note," (move %d kind %d turning %d live %d age %d: %.1f)",int(actor.move),int(actor.grip.h.kind),actor.turning,int(actor.column.live),actor.age,size(sub(pins.point[i],j.end)));
        if (palm > 0) check(std::fabs(size(sub(pins.point[i],j.end))-palm) < .1f &&
            dot(normalized(sub(pins.point[i],j.end)),normalized(sub(j.end,j.root))) > .999f,"wrist before the hold");
        const Point upper = sub(j.joint,j.root), lower = sub(end,j.joint);
        const Point chord = normalized(sub(end,j.root));
        const Point side = normalized(sub(upper,mul(chord,dot(chord,upper))));
        const float ax[] = {-58,58,-42,43}, ay[] = {192,191,-20,-20};
        const Point socket = add(pins.hips,add(mul(r,ax[i]),add(mul(up,ay[i]),mul(f,i < 2 ? -1.f : 2.f))));
        const Point a[] = {{9,-98,2},{-10,-95,2},{9,-185,3},{-10,-185,2}};
        const Point b[] = {{1,-99,1},{-1,-101,1},{1,-192,-8},{0,-193,-2}};
        const float error = (std::max)(std::fabs(size(upper)-size(a[i])),std::fabs(size(lower)-size(b[i])));
        worst_length = (std::max)(worst_length,error);
        check(error < .14f && size(sub(j.root,socket)) < .16f && size(sub(j.end,end)) < .01f,"socket / segment length");
        const Point pole = add(mul(f,i < 2 ? -1.f : 1.f),mul(r,(i%2 ? 1.f : -1.f)*(i < 2 ? .48f : .35f)));
        const Point plane = normalized(cross(chord,pole));
        const float deviation = std::asin((std::min)(1.f,std::fabs(dot(plane,normalized(upper)))))*57.29578f;
        worst_plane = (std::max)(worst_plane,deviation);
        check(dot(side,pole) > 0 && dot(plane,cross(lower,upper)) > 0 &&
            deviation < (i < 2 ? 5.4f : 2.f),"hinge sign or plane");
        if (i < 2) {
            const float angle = std::acos((std::min)(1.f,dot(j.tip,normalized(lower))))*57.29578f;
            worst_wrist = (std::max)(worst_wrist,angle);
            check(angle < 80 && dot(side,f) < .09f,"wrist or elbow");
        } else {
            check(dot(j.tip,normalized({upper.x,0,upper.z})) > .64278f && dot(j.tip,f) > .64278f,"toe vs knee");
        }
    }
}
struct Actor : Motion {
    void step(const Space& w,const Tick& t) { Motion::step(w,t); validate(*this); }
    void leap(const Space& w,Tick t) { // JOY climb: align the old assertions to departure.
        step(w,t);
        t.key.jump = false;
        for (int j = 0; j < 5 && load.gather; ++j) step(w,t);
    }
};

trmod::city::File cityfile;
const void* get(const char* tag,size_t& n) { return cityfile.get<uint8_t>(tag,n); }
void fitted(const char* path) {
    using namespace trmod::city;
    std::string why;
    assert(cityfile.load(std::wstring(path,path+std::strlen(path)).c_str(),why));
    size_t bytes, cells, plat, nf;
    const void* h = get("HOLD",bytes);
    const void* index = get("HCEL",cells);
    get("PLAT",plat);
    Table table;
    assert(table.bind(h,bytes,index,cells));
    int route = 0, kinds[8] = {}, exact = 0, acquired = 0;
    for (int i = 0; i < table.count; ++i) {
        Hold row;
        if (!table.read(i,row)) { check(false,"HOLD decode"); continue; }
        ++kinds[row.kind];
        if (row.flags & Route) ++route;
        const Point mid = mul(add(row.a,row.b),.5f);
        const int cell = int(mid.x/4096)+table.side*int(mid.z/4096);
        if (cell >= 0 && size_t(cell+1) < cells/4 && table.first[cell] <= unsigned(i) && table.first[cell+1] > unsigned(i)) ++exact;
        if (row.kind != Ledge && row.kind != Ladder && row.kind != Pipe) continue;
        Tick t;
        t.face = {-row.nx,0,-row.nz}; t.key.action = t.air = true;
        t.p = sub(sub(mid,mul(t.face,110)),{0,870,0});
        Actor actor;
        actor.step({table},t);
        if (actor.held()) ++acquired;
    }
    std::printf("HOLD %d at %d bytes, %d route, %zu roof/ground PLAT, HCEL pitch %d, %d indexed, %d midpoint grabs\n",
        table.count,table.stride,route,plat/48,table.side,exact,acquired);
    const bool layout = (table.count == 39573 && route == 559) || (table.count == 44783 && route == 1465); // JOY climb
    check(layout && table.stride == 48 && plat > 0 && acquired > 30000,"fitted data");
    compare_table(table); // JOY climb
    for (int n : kinds) check(n > 0,"grip kind");
    grain::load(cityfile); fronts(get);
    const auto* fac = cityfile.get<Facade>("FACD",nf);
    int wall = 0, glass = 0, shop = 0, mixed = 0;
    for (size_t i = 0; i < nf; ++i) {
        const auto& fr = fac[i];
        bool smooth = false, rough = false;
        for (float u : {.06f,.35f,.5f,.94f}) for (float y : {.12f,.45f,.75f,1.48f}) {
            Contact c;
            c.at = {fr.o[0]+fr.along[0]*fr.cell[0]*u,fr.o[1]+fr.cell[1]*y,fr.o[2]+fr.along[1]*fr.cell[0]*u};
            c.n = {fr.along[1],0,-fr.along[0]}; c.matter = 9;
            if (!finish_surface(c)) continue;
            if (c.material == 4 || c.material == 5) {
                check(!c.quality,"glazing"); smooth = true;
                if (c.material == 4) ++glass; else ++shop;
            } else if (c.quality > 0) { ++wall; rough = true; }
        }
        if (smooth && rough) ++mixed;
    }
    std::printf("FACD %zu, climbable samples %d, windows %d, shop glass %d, mixed fronts %d\n",nf,wall,glass,shop,mixed);
    check(glass > 0 && shop > 0 && mixed > 0,"shader samples");
    fronts(nullptr); cityfile = {};
}

struct Fixture {
    int material = 7, corner = 0;
    float slope = 0, top = 1e6f, lip = 0, curvature = 0;
} scene;
bool probe(Point a,Point b,Contact& hit) {
    const Point d = sub(b,a);
    float nearest = 2;
    const auto try_plane = [&](float t,Point normal) {
        if (t < 0 || t > 1 || nearest <= t || dot(normal,d) >= 0) return;
        nearest = t; hit = {};
        hit.at = add(a,mul(d,t)); hit.n = normalized(normal); hit.matter = 9;
        hit.material = scene.material; hit.quality = hold(hit); hit.ivy = hit.material == 67;
    };
    if (d.y < 0 && a.z > 0) try_plane((scene.top-a.y)/d.y,{0,1,0});
    if (scene.corner && std::fabs(d.x) > .001f) {
        const float t = (225-a.x)/d.x;
        if (scene.corner < 0 || a.z+d.z*t >= -.01f) try_plane(t,{float(scene.corner),0,0});
    }
    const float surface_z = a.y*scene.slope+(a.y >= 2200 ? -scene.lip : 0)+scene.curvature*a.x*a.x;
    const float delta = d.z-d.y*scene.slope;
    if (a.y < scene.top && delta > .001f) {
        float t = (surface_z-a.z)/delta;
        for (int i = 0; i < 4 && scene.curvature; ++i) {
            const float x = a.x+d.x*t;
            t = (surface_z+scene.curvature*(x*x-a.x*a.x)-a.z)/delta;
        }
        if (scene.corner != 1 || a.x+d.x*t <= 225.01f)
            try_plane(t,{2*scene.curvature*(a.x+d.x*t),scene.slope,-1});
    }
    return nearest <= 1;
}
void walls_test() {
    check(!zone(0,3,false) && !zone(1,253,true) && zone(0,253,false) && zone(0,84,true),"level exclusion");
    Space w;
    w.probe = probe;
    Tick t;
    t.face = {0,0,1}; t.p = {0,1000,-125}; t.key.action = true;
    Actor m;
    const auto run = [&](int n) { for (int i = 0; i < n; ++i) m.step(w,t); };
    const auto start = [&] { m = {}; t.run = true; run(1); check(m.move == Wall,"attach"); };
    const int initial = allocations;
    Space flat_wall;
    flat_wall.probe = [](Point a,Point b,Contact& hit) {
        const Point n = normalized({-std::sin(scene.slope),0,-std::cos(scene.slope)});
        const float x = dot(a,n), y = dot(b,n);
        if (x < 0 || y > 0 || x-y < .01f) return false;
        hit = {}; hit.n = n; hit.quality = 1; hit.matter = 9;
        hit.at = add(a,mul(sub(b,a),x/(x-y)));
        return true;
    };
    for (int k = 0; k < 360; ++k) {
        scene.slope = .0174532925f*k;
        Tick a = t;
        a.face = {std::sin(scene.slope),0,std::cos(scene.slope)};
        a.p = add(mul(a.face,-125),{0,1000,0});
        a.run = true;
        Actor test;
        test.step(flat_wall,a);
        a.key.up = a.key.side = 1;
        for (int j = 0; j < 12; ++j) test.step(flat_wall,a);
        check(test.move == Wall && test.p.y > 1160,"free wall azimuth");
    }
    scene = {};
    run(1); check(!m.held(),"brushing");
    t.run = true; t.key.action = false; run(1); check(!m.held(),"no action");
    t.key.action = true;
    for (int mat : {4,5,18,19,20,21,45,64}) {
        scene.material = mat; run(1); check(!m.held(),"smooth start");
    }
    scene = {};
    t.run = false; t.air = true; t.fall = -30; run(1); check(m.move == Wall,"jump catch");
    t.hook = true; run(1); check(!m.held() && !m.launch,"hook takeover");
    t.hook = t.air = t.key.action = false; t.from_rope = true;
    run(1); check(m.move == Wall,"rope handoff");
    t.from_rope = false; t.key.action = true; t.key.up = 1;
    start(); run(600);
    std::printf("Brick 600 ticks %.3f m, remaining %.6f\n",(m.p.y-t.p.y)/434,m.effort.strength);
    check(std::fabs(m.p.y-13152) < 1 && m.effort.strength < .001f,"28 metres");
    run(3); check(m.move == Wall && m.effort.spent && m.p.y < 13152 && !m.launch,"safe slide");
    Hold ledge{{-500,m.p.y+870,0},{500,m.p.y+870,0},0,-1,Ledge,Hands,0};
    w.table = {&ledge,nullptr,1}; run(1); check(m.move == Hang,"catch on slide");
    t.key.up = 0; run(30); check(m.effort.strength > .999f,"ledge recovery");
    t.key.up = 1; run(1); check(m.move == Wall,"continue above ledge");
    w.table = {};
    for (int kind : {Pipe,Ladder}) {
        start(); run(5);
        Hold rail{{0,1000,0},{0,4200,0},0,-1,uint16_t(kind)};
        w.table = {&rail,nullptr,1}; run(1); check(m.move == Clinging,"wall to rail");
        run(5); t.key.side = 1; run(1); check(m.move == Wall,"rail to wall");
        t.key.side = 0; w.table = {};
    }
    start(); t.key.jump = true; m.leap(w,t); t.key.jump = false; run(13); // JOY climb
    check(std::fabs(m.p.y-1694.4f) < .2f && std::fabs(m.effort.strength-.85f) < .0001f,"lunge");
    t.key.up = -1; t.key.jump = true; m.leap(w,t); // JOY climb
    check(m.launch && m.face.z < 0 && m.fall < 0,"backwards");
    t.key.jump = false; start(); run(60); check(std::fabs(m.effort.strength-.975f) < .001f,"down cost");
    t.key.up = 0; t.key.side = 1; start(); run(60);
    check(std::fabs(m.effort.strength-.95f) < .001f && m.p.x > 1200,"lateral");
    t.key.up = 1; start(); run(30); check(m.p.x > 400 && m.p.y > 1400,"diagonal");
    t.key.side = 0;
    for (int mat : {11,14,24}) {
        scene.material = mat; start(); run(60);
        check(m.p.y < 2100 && m.p.y > 1500 && m.effort.strength < .9f,"smooth pace");
    }
    scene = {}; t.key.wet = true; start(); run(145);
    const float dry = m.p.y;
    run(4); check(std::fabs(dry-m.p.y-44) < .1f && m.effort.strength < .52f,"rain slip");
    t.chalk = true; start(); run(149);
    check(m.p.y > dry && m.effort.strength > .68f,"chalk");
    t.chalk = false; scene.material = 67; start(); run(149);
    check(m.p.y > dry && m.effort.strength > .75f,"ivy");
    t.key.wet = false; t.key.up = 0; scene = {}; start(); run(60);
    check(m.effort.easing && m.effort.strength > .98f && m.effort.strength < 1,"idle");
    t.key.side = 1;
    for (int corner : {-1,1}) {
        scene.corner = corner; start(); run(34);
        check(m.move == Wall && m.face.x*corner < -.95f,"round corner");
    }
    scene = {}; scene.curvature = .00027f; start(); run(22);
    check(m.p.x > 300 && m.face.x < -.14f,"tower");
    scene = {}; t.key.side = 0; t.key.up = 1;
    scene.slope = .32f; t.p.z += 320; start(); run(35);
    check(m.p.y > 1500 && m.p.z > t.p.z+140,"leaning rock");
    t.p.z -= 320; scene = {}; scene.lip = 260; start(); run(70);
    check(m.p.z < -375 && m.p.y > 1980,"60 cm eave");
    scene.lip = 270; start(); run(70); check(m.p.y < 1500,"overwide eave");
    scene = {}; scene.top = 2400; start(); run(32); check(m.move == Pull,"mantle");
    t.done = true; run(1); check(m.stand && m.p.y == scene.top,"clear top");
    check(allocations == initial,"warm allocations");
    Bend impossible;
    check(!bend({},{0,0,1},{0,900,0},0,impossible),"no stretch");
}
}
