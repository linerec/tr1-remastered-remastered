// In city_gl.cpp, with the town's Gl, Maker and state guard. Positions in metres above the quays.
namespace downs {
namespace {
const char* const vs = R"GLSL(#version 450 core
layout(location=0) in uvec4 vertex;
layout(location=1) in uint bits;
layout(location=0) uniform vec4 frame[18];
out vec3 world, colour, norm;
out vec2 local;
out float wood, dist;
flat out float glow;
flat out int kind;
#define timeNow frame[7].w
void main() {
    world=uintBitsToFloat(vertex.xyz);
    vec4 dye=unpackUnorm4x8(vertex.w);
    colour=dye.rgb*dye.rgb;
    wood=dye.a;
    norm=unpackUnorm4x8(bits).xyz*(255./127.)-1.;
    kind=int(bits>>24u);
    local=norm.xy;
    vec3 eye=vec3(frame[0].w,frame[1].w,frame[2].w);
    glow=0.;
    if (kind==19) {                                      // the n-th vehicle now on this piece of the way: one every sixty metres, a train every 2.4 km
        uint a=vertex.w; float from=float(a&65535u)*.5, len=float((a>>16u)&255u)*2., head=float(bits&255u)*.024543693;
        float climb=(float((bits>>8u)&255u)-128.)/127.*.25; uint c=(bits>>16u)&255u; int corner=int(c&3u), sort_=int((c>>2u)&3u);
        bool train=sort_==2; float way=sort_==1?-1.:1., s0=timeNow*(train?27.:21.)*way, j=ceil((from-s0)/60.)+float(a>>24u), s=s0+60.*j-from;
        float seed=fract(sin(j*12.9898+float(sort_)*4.1)*43758.547), hour=frame[12].w;
        float busy=float(c>>4u)/15.*(hour<5.5?.10:hour<7.?.5:hour<20.?1.:hour<23.?.55:.22);
        if (s>=len || (train ? mod(j,40.)>2.5 : seed>busy)) { gl_Position=vec4(2.,2.,2.,1.); return; }
        vec2 dir=vec2(sin(head),cos(head)), left=vec2(-dir.y,dir.x); world.xz+=dir*s+left*way*(train?0.:3.4); world.y+=climb*s+(train?1.9:.9);
        bool lorry=!train && fract(seed*37.)>.86; float half_=train?29.:lorry?6.:2.2, tall=train?1.8:lorry?1.9:.72, broad=train?1.4:lorry?1.25:.85;
        vec3 v=world-eye; vec2 flat_=normalize(v.xz), side=vec2(flat_.y,-flat_.x); float away=dot(flat_,dir)*way, wide=half_*abs(dot(side,dir))+broad*abs(away), px=length(v)*frame[12].x*mix(.62,1.2,frame[8].z);
        local=vec2((corner==1||corner==2)?1.:-1.,corner>=2?1.:-1.);
        world.xz+=side*local.x*max(wide,px); world.y+=local.y*max(tall,px)+tall-.9;
        wood=min(1.,wide/px)*min(1.,tall/px);                       // smaller than a point: fainter
        glow=(train?0.:(away<0.?1.:-1.)*smoothstep(.12,.5,abs(away)))+(train?2.:0.);
        float hue=fract(seed*91.); colour=train?vec3(.055,.105,.20):lorry?vec3(.46,.47,.48):hue<.24?vec3(.30,.025,.022):hue<.42?vec3(.030,.055,.16):hue<.62?vec3(.42,.43,.45):hue<.80?vec3(.62,.62,.60):vec3(.022,.026,.030);
        norm=vec3(-flat_.x,.55,-flat_.y);
    }
    if (kind==18) {                                      // all of them turn at the same speed, whatever the wind
        float a=norm.z*6.2831853+timeNow*1.9*step(.03,frame[11].z), k=cos(a), l=sin(a); vec2 at=norm.xy*22.;
        world+=vec3(0.,at.x*l+at.y*k,at.x*k-at.y*l); norm=vec3(1.,0.,0.);
    }
    if (kind==1 && frame[12].z==0.) { gl_Position=vec4(2.,2.,2.,1.); return; }
    // Where the living sea is drawn its bed lies well under the troughs of the waves (not the river's, west of the town).
    if (kind==0 && frame[12].z==0. && world.y< -5.85 && !(world.x<.1 && world.z>0.)) world.y-=16.;
    if (kind==9 || kind==10) {
        float a=timeNow*.018;
        vec2 centre=vec2(644.,432.)*(1024./434.)+vec2(.462,.887)*275.;
        world.xz=centre+mat2(cos(a),sin(a),-sin(a),cos(a))*(world.xz-centre);
    }
    if (kind==12) {
        float id=round(wood*255.);
        world.z+=(mod(id,2.)==0.?1.:-1.)*(mod(id*53.+timeNow*22.,1200.)-600.);
    }
    if (kind==8) world.xz+=frame[11].xy*(sin(timeNow*.56+world.y*.05)*6.+wood*125.);
    if (kind==13) {
        vec2 dir=vec2(cos(timeNow*.76),sin(timeNow*.76));
        world.xz+=dir*(1.+local.x)*240.;
        world.y+=local.y*(2.+(1.+local.x)*7.);
    }
    vec3 q=world-eye;
    vec2 outside=max(max(vec2(0.,-640.)-world.xz*(434./1024.),world.xz*(434./1024.)-512.),0.);
    q.y-=dot(q.xz,q.xz)/12742000.*smoothstep(.02,55.,max(outside.x,outside.y));
    dist=length(q);
    q.y=-q.y;
    vec3 view=vec3(dot(q,frame[0].xyz),dot(q,frame[1].xyz),dot(q,frame[2].xyz))*434.;
    mat4 proj=mat4(frame[3],frame[4],frame[5],frame[6]);
    if ((kind>=4 && kind<=8) || kind==12) {
        float radius=kind==12?1.:wood*255.;
        view.xy+=local*max(radius*434.,-view.z*frame[12].x*(kind==4?1.2:2.1));
    }
    gl_Position=proj*vec4(view,1.);
    // Retain native depth through the town. Compress only the tail of a short camera frustum.
    float end=-proj[3].z/max(-1.-proj[2].z,.0000001);
    float z=max(1.,-view.z);
    if (z>.63*end) {
        float span=-proj[3].z*(1./.63-1.)/end;
        gl_Position.z=gl_Position.w*(1.-max(.00000065,span*pow(.63*end/z,.67)));
    }
}
)GLSL";

const char* const fs = R"GLSL(#version 450 core
)GLSL" AIR_LAW CLOUDS_READ R"GLSL(
layout(location=0) uniform vec4 frame[18];
layout(location=18) uniform vec4 lay;               // the country's plan: its corner in metres, one over its side; w: the rock tile of the hill
layout(binding=97) uniform sampler2DArray stones;   // the hill's ground tiles
layout(binding=98) uniform sampler2DArray fine;     // 0 woods, 1 lines (dark hedges, pale lanes)
layout(binding=99) uniform sampler2DArray plan;     // 0 what grows, 1 how light, 2 3 which way the ground looks, 4 how open it lies
in vec3 world, colour, norm;
in vec2 local;
in float wood, dist;
flat in float glow;
flat in int kind;
layout(location=0) out vec4 frag;
#define sun frame[7].xyz
#define sec frame[7].w
#define night frame[8].x
#define amber frame[8].y
#define lamps frame[8].z
#define snow frame[8].w
#define mist frame[9].rgb
#define cloudy frame[10].x
#define winter frame[10].y
#define rain frame[10].z
#define frost frame[10].w
#define dayOfYear frame[11].w
float hash(vec2 p) {
    vec3 a=fract(p.xyx*vec3(.1031,.1030,.0973));
    a+=dot(a,a.yzx+33.33);
    return fract((a.x+a.y)*a.z);
}
float noise(vec2 p) {
    vec2 i=floor(p), t=fract(p);
    t=t*t*(3.-2.*t);
    return mix(mix(hash(i),hash(i+vec2(1,0)),t.x),mix(hash(i+vec2(0,1)),hash(i+1.),t.x),t.y);
}
float span(float a,float b,float x) { return smoothstep(a,a+6.,x)*(1.-smoothstep(b,b+6.,x)); }
// Crowns of a wood from above: domes of seven to eleven metres, side by side. xy: how the crown leans, z: how high up in it.
vec3 crowns(vec2 p) {
    vec2 q=p/8.6,i=floor(q); vec3 best=vec3(0.,0.,-1.); float tone=0.;
    for (int a=-1;a<=1;a++) for (int b=-1;b<=1;b++) {
        vec2 c=i+vec2(a,b); float r=hash(c+7.); vec2 o=c+.5+.72*(vec2(hash(c),hash(c+31.))-.5)-q;
        float size=.52+.40*r, h=1.-dot(o,o)/(size*size)+.35*(r-.5);
        if (h>best.z) best=vec3(-o/size,h);
    }
    return best;
}
// What the fields wear in each season, the leaves of the woods too. grow: 0 moor, .25 grass, .5 hay, .75 corn, 1 roots.
vec3 crop(float grow,float light,vec2 p) {
    float day=dayOfYear;
    float lush=span(100.,170.,day)*(1.-smoothstep(150.,205.,day)), late=smoothstep(196.,226.,day)*(1.-smoothstep(262.,285.,day)), sere=max(smoothstep(300.,352.,day),1.-smoothstep(40.,92.,day));
    vec3 grass=mix(vec3(.142,.194,.043),vec3(.128,.232,.034),lush); grass=mix(grass,vec3(.196,.188,.064),late*.55); grass=mix(grass,vec3(.186,.168,.084),sere*.62);
    vec3 hay=mix(vec3(.170,.212,.058),vec3(.330,.310,.135),span(163.,198.,day));
    vec3 corn=vec3(.128,.200,.042);
    corn=mix(corn,vec3(.160,.208,.084),smoothstep(118.,150.,day)); corn=mix(corn,vec3(.320,.292,.104),smoothstep(168.,192.,day)*.8);
    corn=mix(corn,vec3(.440,.335,.130),smoothstep(188.,212.,day)); corn=mix(corn,vec3(.400,.335,.190),smoothstep(226.,240.,day));
    corn=mix(corn,vec3(.150,.105,.066),smoothstep(258.,276.,day)); corn=mix(corn,vec3(.110,.150,.052),smoothstep(318.,345.,day));
    corn=mix(corn,vec3(.108,.150,.046),1.-smoothstep(20.,80.,day));
    vec3 root=mix(vec3(.168,.120,.076),vec3(.096,.128,.044),span(158.,268.,day));
    // The uplands: bent and heather, bracken in the hollows. The heather is in flower in August; the bracken goes to rust and lies fox red all winter.
    float ling=smoothstep(.36,.58,noise(p*.017+9.)), fern=smoothstep(.52,.72,noise(p*.021+40.))*(1.-.7*ling);
    vec3 moor=mix(vec3(.142,.132,.060),vec3(.108,.082,.048),noise(p*.0135)); moor=mix(moor,mix(vec3(.142,.132,.060),vec3(.205,.176,.094),.6),sere);
    moor=mix(moor,vec3(.070,.056,.040),.55*ling); moor=mix(moor,vec3(.245,.088,.190),.86*ling*smoothstep(206.,226.,day)*(1.-smoothstep(250.,274.,day))); moor=mix(moor,vec3(.150,.082,.060),.6*ling*smoothstep(256.,276.,day));
    vec3 frond=mix(vec3(.090,.128,.034),vec3(.250,.118,.034),max(smoothstep(258.,290.,day),1.-smoothstep(118.,146.,day))); moor=mix(moor,frond,.78*fern);
    vec3 c=mix(moor,grass,smoothstep(.06,.19,grow)); c=mix(c,hay,smoothstep(.31,.44,grow)); c=mix(c,corn,smoothstep(.56,.69,grow)); c=mix(c,root,smoothstep(.81,.94,grow));
    return c*mix(vec3(.66,.72,.70),vec3(1.34,1.27,1.24),light);
}
// The sea's cliffs: beds, joints and fallen stone, in the hill's own rock.
vec3 cliffs(vec3 n) {
    vec3 at=vec3(world.x+world.z*.31,world.y,0.); vec2 a=vec2(abs(n.x)>abs(n.z)?world.z:world.x,world.y);
    vec3 rock=vec3(.176,.160,.138);
    if (lay.w>=0.) {
        vec3 big=texture(stones,vec3(a/31.+.17,lay.w)).rgb, small=texture(stones,vec3(a/9.3+.61,lay.w)).rgb;
        rock=big*(.42+3.2*dot(small,vec3(.333)))*vec3(1.75,1.60,1.42);
    }
    float bed=noise(vec2(a.x*.012,world.y*.21)), damp=1.-smoothstep(-5.,4.,world.y);
    rock*=.74+.52*bed;
    rock=mix(rock,vec3(.110,.140,.040),.55*smoothstep(.52,.78,noise(a*vec2(.055,.13)+3.))*smoothstep(8.,26.,world.y));
    return mix(rock,rock*vec3(.46,.50,.44),damp);
}
)GLSL"
R"GLSL(void main() {
    vec2 p=world.xz;
    vec3 day=mix(vec3(1.),vec3(.049,.078,.15),night);
    // A thin layer of sea mist near the port; the high ridges stand in clearer air above it.
    float d=dist*.001;
    float air=air_left(air_way(dist*434.,(frame[1].w+world.y+11.8)*434.,frame[17]),frame[17]);
    float haze=1.-air;
    vec3 fog=mist;                                  // the finish puts the air's real colour in its place, by the same law (rock.cpp, "beyond the town")
    if ((kind>=4 && kind<=8) || kind==12 || kind==13) {
        float r=length(local);
        float glow=lamps;
        if (kind==13) {
            frag=vec4(vec3(1.,.90,.70),.25*air*lamps*(1.-smoothstep(.0,1.,abs(local.y)))*(.5-.5*local.x));
            return;
        }
        if (kind==8) {
            // Balls of steam that turn over: white where the light falls, grey below, frayed at the rim, thinner the wider they are.
            vec2 own=world.xz*.037;
            float vapour=.52*noise(local*1.9+own-vec2(0.,sec*.17))+.31*noise(local*4.3+own.yx-vec2(sec*.08,sec*.29))+.17*noise(local*9.7-own-vec2(0.,sec*.41));
            float lit_=clamp(.52+.42*local.y+1.5*(vapour-.5),0.,1.), width=wood*255.;
            vec3 steam=day*mix(vec3(.50,.55,.62),mix(vec3(.96,.94,.90),vec3(1.05,.72,.46),amber),lit_*(1.-.55*cloudy));
            frag=vec4(mix(fog,steam,air),clamp(21./width,.12,.8)*(1.-smoothstep(.10,.98,r+.95*(vapour-.5))));
            return;
        }
        if (kind==5) glow=(.25+.75*lamps)*(.25+.75*smoothstep(.6,.88,sin(sec*3.6)));
        if (kind==6) glow=1.3+.37*sin(sec*21.);
        if (kind==7) {
            vec2 toEye=normalize(vec2(frame[0].w,frame[2].w)-p);
            glow=lamps*(.37+3.*pow(max(0.,dot(toEye,vec2(cos(sec*.76),sin(sec*.76)))),65.));
        }
        vec3 lamp_=kind==4 ? mix(colour,vec3(1.,.53,.17)*max(max(colour.r,colour.g),colour.b),.82) : colour;       // sodium light, as all of England had it in 1997
        frag=vec4(lamp_*(1.6+glow),glow*air*exp(-4.*r*r)*(1.-smoothstep(.7,1.,r)));
        return;
    }
    if (kind==19) {                                      // cars, lorries and trains: a body with glass by day, their lamps and lit windows by night
        float sun_=.35+.65*mix(1.,uCloudSet[0].x>.5?rk_cloud_shade(vec3(world.x,world.y+5.9,world.z)):1.,.8), glass=smoothstep(.05,.18,local.y)*(1.-smoothstep(.62,.75,local.y))*step(abs(local.x),.82);
        vec3 body=mix(colour,vec3(.020,.026,.032),glass*step(-1.5,glow))*day*1.7*sun_; float a=wood*(1.-.75*lamps), r2=dot(local,local);
        if (frame[13].w>0.) body=mix(body,mix(colour,vec3(.02,.026,.032),glass)*(frame[14].rgb+.6*frame[16].rgb),frame[13].w);
        if (glow>1.5) body+=lamps*glass*vec3(1.1,.72,.34); else { vec3 lamp=glow>0.?vec3(1.,.87,.64)*2.6:vec3(1.,.045,.02)*1.5; float on=lamps*abs(glow); body=mix(body,lamp,on); a=mix(a,exp(-2.6*r2),on); }
        if (glow>1.5) a=max(a,lamps*glass);
        frag=vec4(mix(fog,body,air),clamp(a,0.,1.)*mix(1.,air,.5)); return;
    }
    vec3 n=normalize(norm);
    vec3 c=colour;
    float cover=snow;
    vec3 windowLight=vec3(0.);
    bool river=kind==0 && world.x<0. && p.y>0. && world.y<-.4;
    if (kind==1 || (kind==0 && world.y < -5.89) || river) {
        vec2 w=p*vec2(.034,.226);
        float ripple=.49*noise(w+sec*.37)+.31*noise(w*vec2(3.7,1.7)-sec*.51)+.2*noise(p*.013);
        c=day*mix(vec3(.053,.109,.148),vec3(.235,.33,.41),ripple*ripple*1.5);
        if (river) {
            // Signed distance to the same channel as fit_far.river, independent of the coarse triangle edges.
            float x=-world.x*(434./1024.);
            float centre=263.25+x*.19+(62.*sin(x/129.)-104.*sin(x/347.)+154.*sin(x/720.))*smoothstep(0.,230.,x);
            float s=abs(p.y*(434./1024.)-centre)-(8.+smoothstep(0.,540.,x)*(33.+13.*sin(x/127.)));
            float silt=noise(p*.073)*.6+noise(p*.36)*.4;
            s+=smoothstep(.1,8.,x)*(3.1*silt-4.);
            vec3 mud=mix(vec3(.071,.064,.052),vec3(.217,.177,.124),silt);
            mud=mix(mud,vec3(.092,.105,.048),smoothstep(7.,33.,s+19.*silt));
            float creek=abs(s-8.*sin(x*.067+noise(p*.027))-8.);
            float shore=smoothstep(-1.,1.,s)*smoothstep(.1,1.1,creek);
            c=mix(c*vec3(1.2,1.,.84),mud*day,shore);
        }
        frag=vec4(mix(c,fog,haze),1.);
        return;
    }
)GLSL"
R"GLSL(    if (kind==0 && frame[12].y>0.) {
        vec2 q=(p-lay.xy)*lay.z, inside=min(q,1.-q);
        float own=smoothstep(.0,.03,min(inside.x,inside.y));           // beyond the plan the country goes on as in a mirror, on its own hills
        float wood_=texture(fine,vec3(q.yx,0)).r, line=texture(fine,vec3(q.yx,1)).r;
        float grow=texture(plan,vec3(q.yx,0)).r, light_=texture(plan,vec3(q.yx,1)).r;
        vec2 lean=vec2(texture(plan,vec3(q.yx,2)).r,texture(plan,vec3(q.yx,3)).r)*2.-1.; float open_=mix(.72,texture(plan,vec3(q.yx,4)).r,own);
        n=normalize(mix(n,vec3(lean.x,sqrt(max(.05,1.-dot(lean,lean))),lean.y),own*smoothstep(.03,.10,d)));
        float px=max(length(dFdx(p)),length(dFdy(p)));               // metres in a pixel
        float rough=noise(p*.031), tuft=noise(p*.17), small=noise(p*.71);
        c=crop(clamp(grow+.03*(tuft-.5),0.,1.),clamp(light_+.30*(rough-.5),0.,1.),p);
        // What this very field carries this year: rape in May, flax and poppies at midsummer, buttercups in the hay.
        float own_=fract(floor(light_*41.)*.6180+.13), arable=smoothstep(.55,.62,grow)*(1.-smoothstep(.80,.86,grow)), grassy=smoothstep(.17,.23,grow)*(1.-smoothstep(.45,.52,grow));
        float rape=arable*step(own_,.36)*smoothstep(106.,118.,dayOfYear)*(1.-smoothstep(138.,150.,dayOfYear));
        c=mix(c,vec3(.640,.500,.018)*(.82+.30*small),rape);
        float flax=arable*step(.90,own_)*smoothstep(158.,166.,dayOfYear)*(1.-smoothstep(182.,192.,dayOfYear)); c=mix(c,vec3(.190,.225,.420),flax*.72);
        float poppy=arable*step(.70,own_)*step(own_,.86)*smoothstep(156.,168.,dayOfYear)*(1.-smoothstep(192.,206.,dayOfYear)); c=mix(c,vec3(.520,.040,.018),poppy*smoothstep(.34,.72,.6*rough+.4*tuft)*.85);
        float cup=grassy*step(.58,own_)*smoothstep(128.,140.,dayOfYear)*(1.-smoothstep(158.,172.,dayOfYear)); c=mix(c,vec3(.420,.340,.030),cup*smoothstep(.30,.75,rough)*.62);
        // Drilled and mown in rows, each field its own way.
        float way=floor(light_*23.)*1.71; vec2 row=vec2(cos(way),sin(way)); float r_=dot(p,row);
        float rows=(sin(r_*1.05)*.5+.5*sin(r_*.262))*(1.-smoothstep(.5,2.2,px))*smoothstep(.36,.48,grow);
        c*=1.+.085*rows+.16*(tuft-.5)+.22*(small-.5)*(1.-smoothstep(.3,1.6,px));
        // Wet hollows are deeper green, the brows are pale.
        c*=mix(vec3(.80,.90,.76),vec3(1.10,1.05,1.02),smoothstep(.45,.85,open_));
        // Hedges, on the uplands walls; lanes.
        float wall=smoothstep(105.,150.,world.y), ragged=.72+.56*noise(p*.23);
        float hedge=clamp((.5-line)*2.*mix(ragged,1.,smoothstep(1.,3.,px)),0.,1.), lane=clamp((line-.5)*2.,0.,1.);
        vec3 bush=mix(vec3(.034,.056,.018),vec3(.062,.050,.036),winter*.8);
        bush=mix(bush,vec3(.170,.086,.030),.75*smoothstep(270.,296.,dayOfYear)*(1.-smoothstep(318.,338.,dayOfYear)));
        bush=mix(bush,vec3(.500,.500,.440),smoothstep(.36,.62,noise(p*.052+17.))*smoothstep(124.,133.,dayOfYear)*(1.-smoothstep(150.,160.,dayOfYear))*.85);     // the may is out: white along the hedges
        c=mix(c,mix(bush,vec3(.150,.146,.132),wall),min(1.,hedge*1.25));
        c=mix(c,vec3(.225,.215,.195),lane);
        // Snow in the open country: a net of dark hedges and walls, furrows that show through, lanes gone to slush, brows blown thin.
        float brow=smoothstep(.70,.94,open_)*smoothstep(70.,190.,world.y);
        cover*=(1.-.90*min(1.,hedge*1.7))*(1.-.72*lane)*(1.-.34*arable*(.5+.5*rows)*(1.-smoothstep(1.,3.,px)))*(1.-.20*arable);
        cover*=1.-brow*smoothstep(.40,.72,noise(vec2(dot(p,vec2(.83,.55))*.018,dot(p,vec2(-.55,.83))*.11)))*.85;
        cover*=1.-.42*(1.-smoothstep(.10,.26,grow))*smoothstep(.35,.65,noise(p*.043+7.));          // heather through it on the moor
        // Woods.
        float full=smoothstep(105.,132.,dayOfYear)*(1.-smoothstep(296.,326.,dayOfYear)), rust=span(268.,318.,dayOfYear);
        float rim=smoothstep(.40,.60,wood_+.22*(noise(p*.19)-.5)*(1.-smoothstep(2.,6.,px)));
        if (rim>.01) {
            vec3 k=crowns(p); float look=1.-smoothstep(2.6,7.5,px), tall=clamp(k.z,0.,1.);
            vec2 id=floor(p/8.6); float t1=noise(p*.043+5.), t2=hash(id+3.);
            vec3 leaf=mix(vec3(.040,.074,.019),vec3(.082,.118,.032),.6*t1+.4*t2);
            // Every tree in its own time: birch and ash in lemon, field maple gold, beech copper, cherry red, the oaks green the longest; firs never.
            float t3=hash(id+17.), stand=noise(p*.0125+61.), fir=smoothstep(.70,.74,stand);
            float turned=clamp((dayOfYear-270.-26.*t3-10.*t1)/16.,0.,1.);
            vec3 gold=t2<.30 ? vec3(.420,.300,.036) : t2<.58 ? vec3(.400,.190,.026) : t2<.84 ? vec3(.260,.098,.026) : vec3(.280,.046,.024);
            leaf=mix(leaf,vec3(.118,.190,.030)*(.8+.5*t2),smoothstep(106.,120.,dayOfYear)*(1.-smoothstep(142.,166.,dayOfYear))*.8);     // the first leaf is lime
            leaf=mix(leaf,gold,turned);
            float bare=1.-max(full,(1.-smoothstep(306.+14.*t3,322.+14.*t3,dayOfYear))*step(200.,dayOfYear));
            vec3 twig=mix(vec3(.094,.066,.058),vec3(.082,.058,.068),t1)*(.8+.4*t2);
            twig=mix(twig,vec3(.420,.400,.360),step(.90,t3)*smoothstep(90.,100.,dayOfYear)*(1.-smoothstep(114.,124.,dayOfYear))*.8);     // wild cherry before the leaf
            leaf=mix(leaf,twig,bare);
            leaf=mix(leaf,vec3(.026,.048,.022)*(.8+.4*t2),fir);
            vec3 m=normalize(n+vec3(k.x,0.,k.y)*-1.05*look);
            float gap=mix(.70,.30+.80*sqrt(tall),look);
            c=mix(c,leaf*gap,rim); n=normalize(mix(n,m,rim)); open_=mix(open_,1.,rim*.6);
            cover*=1.-rim*mix(.82,.60,fir)*(.75+.5*t2);
        }
        c*=.62+.46*open_;
        if (n.y<.80 && world.y<140.) c=mix(c,cliffs(norm),(1.-smoothstep(.52,.74,normalize(norm).y))*smoothstep(-5.9,-4.,world.y));
        if (world.y<-1.) { c=mix(vec3(.133,.105,.074),c,smoothstep(-4.,-1.,world.y)); cover*=smoothstep(-5.,-1.,world.y); }
        c=mix(c,vec3(.56,.61,.67),frost*(.14+tuft*.17));
        cover*=smoothstep(.0,.62,tuft+.28*n.y);
    } else if (kind==0) {
        // Windbreaks on the bounds of fields follow the contours. Fade out fine lines before they alias.
        vec2 f=mat2(.009,.002,-.003,.012)*p+.37*vec2(noise(p*.0039),noise(p*.0047+11.));
        vec2 fw=min(vec2(.48),fwidth(f));
        vec2 line=smoothstep(.468-fw,.496+fw,abs(fract(f)-.5));
        float hedge=max(line.x,line.y)*(1.-smoothstep(.55,2.9,d));
        float plot=hash(floor(f));
        float tuft=noise(p*.085);
        c*=mix(vec3(.43,.72,.36),vec3(1.28,1.09,.76),plot);
        c=mix(c,vec3(.197,.162,.086)*(.63+.69*plot),winter*.69);
        c=mix(c,mix(vec3(.033,.080,.026),vec3(.065,.059,.039),winter),max(wood,hedge*.88));
        float turf=d<.68 ? noise(p*.81)*.28+noise(p*3.2)*.31+noise(p*.24)*.41 : tuft;
        c*=(.63+.43*tuft+.34*(turf-.4));
        c=mix(c,c*.38,hedge*smoothstep(.26,.69,turf));
        if (d<.24) c*=.81+.38*noise(p*11.);
        if (n.y<.79) {
            vec2 cliff=vec2(p.y+p.x*.38,world.y);
            float streak=noise(cliff*vec2(.24,.039))*.52+.48*noise(cliff*.068);
            float ledge=smoothstep(.67,.95,sin(world.y*1.62+noise(p*.08)*5.));
            c=mix(c,vec3(.51,.46,.365)*(.52+.85*streak-.14*ledge),1.-smoothstep(.45,.79,n.y));
        }
        c=mix(c,vec3(.56,.61,.67),frost*(.14+tuft*.17));
        cover*=smoothstep(.0,.62,tuft+.28*n.y-.35*wood);
        if (world.y < -1.) {
            c=mix(vec3(.133,.105,.074),c,smoothstep(-4.,-1.,world.y));
            cover*=smoothstep(-5.,-1.,world.y);
        }
    } else if (kind==3) {
        vec3 toEye=normalize(vec3(frame[0].w,frame[1].w,frame[2].w)-world);
        float ndv=abs(dot(n,toEye));
        float lf1=noise(p*.38+world.y*.52);
        float lf2=noise(p*1.15-world.y*.92);
        float lf3=noise(p*2.85+world.y*2.15);
        float lf=lf1*.46+lf2*.32+lf3*.22;
        float spring=smoothstep(78.,128.,dayOfYear);
        float fall=1.-smoothstep(285.,338.,dayOfYear);
        float full=spring*fall;
        // Ragged silhouette edge breakup + winter bareness (never smooth rounded balls).
        float edge_cut=(1.-smoothstep(.06,.74,ndv))*.66;
        float crown_gap=smoothstep(.58,.96,n.y)*.20*(1.-lf1);
        float cut=edge_cut+crown_gap+(1.-full)*.50;
        if (lf<cut) discard;
        // Multi-toned English woodland greens: muted olive/sage in May, deeper in July, golden/russet in Oct, dark bare umber in Jan.
        float summer=smoothstep(155.,200.,dayOfYear)*(1.-smoothstep(245.,272.,dayOfYear));
        float aut=smoothstep(262.,296.,dayOfYear)*(1.-smoothstep(330.,345.,dayOfYear));
        float may=smoothstep(112.,126.,dayOfYear)*(1.-smoothstep(144.,158.,dayOfYear));
        float patch_=noise(p*.022+world.y*.014);
        float clump=noise(p*.16+world.y*.22);
        c*=mix(vec3(.74,.84,.68),vec3(1.10,1.02,.76),patch_);
        c*=mix(vec3(.80,.88,.76),vec3(1.14,1.08,.86),clump);
        c*=mix(vec3(1.),vec3(.76,.84,.72),summer*.85);
        // Subtle linear-space creamy hawthorn flecks only on fine high-frequency hedgerow spots (never big white blotches).
        if (may>.05 && wood>.88 && lf3>.78 && n.y>.22) c=mix(c,vec3(.13,.14,.10),may*.42);
        if (aut>.01) {
            float lum=dot(c,vec3(.25,.65,.10));
            vec3 autc=mix(vec3(1.48,.94,.16),vec3(1.24,.48,.14),patch_)*lum;
            c=mix(c,autc,aut*smoothstep(.16,.80,wood*.65+.35*patch_));
        }
        c=mix(vec3(.055,.048,.042)*(.7+.5*lf),c,smoothstep(.04,.32,full));
        // Deep shady underside & inner foliage crevices, sunlit ragged crown tops.
        float dapple=(.52+.72*lf2*.65+.35*lf3);
        c*=(.36+.64*smoothstep(-.30,.66,n.y))*clamp(.52+.68*lf,0.40,1.25)*(.84+.24*dapple);
        n=normalize(n+vec3(lf2-.5,(lf3-.5)*.6,lf1-.5)*.45);
        cover*=.24;
    } else if (kind==2 || kind==9 || kind>=15) {
        vec3 face=cross(dFdx(world),dFdy(world));
        if (dot(face,face)>.000001) n=normalize(face)*sign(dot(face,vec3(frame[0].w,frame[1].w,frame[2].w)-world));
        cover*=max(n.y,0.);
        if (kind>=15 && kind<=17) {
            vec2 uv=vec2(abs(n.x)>.72?p.y:p.x,world.y);
            if (kind==16) {
                c*=.68+.24*noise(p*.9)+.17*step(.78,fract(world.y*3.6));
            } else {
                bool block=kind==17;                     // mills, flats, offices: rows of windows to the top
                float up=wood*(block?85.:63.75);
                vec2 bricks=uv*vec2(4.,12.); float near_=1.-smoothstep(.3,1.1,fwidth(uv.y)*12.);
                bricks.x+=.5*mod(floor(bricks.y),2.);
                c*=.69+.18*mix(.5,hash(floor(bricks)),near_)+.19*noise(uv*.69);
                c*=mix(.43,1.,smoothstep(.1,.65,up));
                vec2 cell=vec2(uv.x/(block?2.9:3.42),up/3.04), blur=fwidth(vec2(uv.x/3.,up/3.04));
                float seen=1.-smoothstep(.22,.62,max(blur.x,blur.y)), h24=frame[12].w<12. ? frame[12].w+24. : frame[12].w;     // too small to be told apart: what they come to together
                vec3 wall=c;
                vec2 pane=abs(fract(cell)-.5);
                float slot=max(pane.x/.205,pane.y/.288);
                if (slot<1. && up>0. && (block || up<6.1)) {
                    float seed=hash(floor(cell)+floor(p*.015));
                    c=slot>.86 || min(pane.x,pane.y)<.016 ? vec3(.44,.38,.31) : vec3(.039,.058,.069);
                    float bed=21.5+3.5*fract(seed*17.3);
                    float awake=max(1.-smoothstep(bed,bed+.4,h24), step(.90,seed)*.55 + step(.65,seed)*smoothstep(29.3,31.0,h24));
                    windowLight=lamps*step(.56,seed)*awake*(block && fract(seed*7.)>.45 ? vec3(.80,.86,.82) : vec3(.96,.53,.19));
                }
                if (up>0. && (block || up<6.1)) {
                    float late=mix(.12,1.,1.-smoothstep(21.8,24.8,h24));
                    c=mix(mix(wall,vec3(.039,.058,.069),.24),c,seen); windowLight=mix(lamps*.105*late*vec3(.96,.56,.23),windowLight,seen);
                }
            }
        }
    }
    float shade=noise((p+frame[11].xy*sec*(2.+frame[11].z*8.))*.00145);
    float cloud=1.-(.17+.48*cloudy)*smoothstep(.47-.22*cloudy,.76,shade);
    if (uCloudSet[0].x>.5) cloud=.06+.94*rk_cloud_shade(vec3(world.x,world.y+5.9,world.z));     // the very clouds that stand in the sky
    vec3 beam=mix(vec3(1.04,1.,.91),vec3(1.54,.74,.37),amber);
    vec3 light=vec3(.48,.52,.61)*rk_cloud_sky()+beam*max(0.,dot(n,sun))*cloud*(1.-cloudy*.63);
    c=mix(c,vec3(dot(c,vec3(.25,.60,.15)))*vec3(.80,.94,1.22),night*.72);                  // by night the eye sees no green
    vec3 albedo=mix(c,vec3(.50,.56,.66),cover);
    c=albedo*light*day*(1.-.23*rain);
    if (frame[13].w > 0.) {
        vec3 s=frame[13].xyz;
        float facing=max(dot(n.xz,s.xz),0.);
        vec3 sky=frame[14].rgb+frame[15].rgb*facing*facing;
        vec3 direct=frame[16].rgb*max(dot(s,n),0.)*cloud;
        c=mix(c,albedo*(sky*rk_cloud_sky()+direct)*(1.-.23*rain),frame[13].w);
    }
    if (kind==14 || kind==10) {
        float ripple=noise(p*vec2(.018,.128)+sec*.47);
        c=day*mix(vec3(.047,.115,.166),vec3(.123,.218,.289),ripple);
        if (kind==14) c=day*vec3(.43,.56,.63)*(.89+ripple*.3);
        if (kind==10) c=day*vec3(.59,.73,.76);
    }
    if (frame[12].y<=0. && (kind==0 || kind==3)) {
        float hill_haze=(1.-exp(-max(0.,d-.085)*1.45))*mix(.56,.22,night);
        haze=max(haze,clamp(hill_haze,0.,.68));
    }
    frag=vec4(mix(c+windowLight,fog,haze),kind==10?.43:1.);
}
)GLSL";

struct Tile {
    float centre[3], radius;
    unsigned first, count, soft;
};
struct Vertex { float p[3]; unsigned colour, normal; };
// country.look (laras_home/city/country.py): the plan of the fields, woods and lanes round the town.
struct Lay {
    char name[8];
    float corner[2], cell;
    unsigned fine, fineLayers, fineLevels, plan, planLayers, planLevels;
};
struct Patch {
    GLuint vao = 0, buffers[2] = {}, paint = 0, maps[2] = {};
    float lay[4] = {};
    std::vector<Tile> tiles;
    std::vector<float> edge;
    std::vector<int> counts;
    std::vector<const void*> offsets;
    void (__stdcall* multi)(unsigned, const int*, unsigned, const void* const*, int) = nullptr;
#ifdef FAR_PROFILE
    GLuint stamps[16] = {};
    int frame = 0;
#endif
};
Patch patch;
} // namespace

bool ready() { return patch.vao != 0; }

void shut() {
    if (patch.vao) {
        gl.DeleteVertexArrays(1, &patch.vao);
        gl.DeleteBuffers(2, patch.buffers);
        if (patch.maps[0]) gl.DeleteTextures(2, patch.maps);
#ifdef FAR_PROFILE
        gl.DeleteQueries(16, patch.stamps);
#endif
    }
    patch = {};
}

// One byte a texel in blocks of eight bytes (BC4), so that what grows, woods and lines do not run into one another.
void country_plan(const wchar_t* folder) {
    auto& m = patch;
    FILE* f = nullptr;
    if (_wfopen_s(&f, (std::wstring(folder) + L"\\country.look").c_str(), L"rb") || !f) { log("downs: no country.look"); return; }
    Lay h = {};
    bool ok = fread(&h, sizeof h, 1, f) == 1 && !memcmp(h.name, "KMSLAND1", 8) && h.cell > 0 && h.fineLayers == 2 && h.planLayers == 5 &&
              (h.fine == 4096 || h.fine == 2048) && (h.plan == 2048 || h.plan == 1024) && h.fineLevels <= 13 && h.planLevels <= 12;
    std::vector<uint8_t> data;
    if (ok) gl.CreateTextures(ARRAY2D, 2, m.maps);
    for (int k = 0; k < 2 && ok; ++k) {
        const unsigned side = k ? h.plan : h.fine, layers = k ? h.planLayers : h.fineLayers, levels = k ? h.planLevels : h.fineLevels;
        const GLuint t = m.maps[k];
        gl.TextureStorage3D(t, GLsizei(levels), 0x8DBB, GLsizei(side), GLsizei(side), GLsizei(layers));
        for (unsigned level = 0; level < levels && ok; ++level) {
            const unsigned w = (std::max)(1u, side >> level), b = (w + 3) / 4;
            data.resize(size_t(b) * b * 8 * layers);
            ok = fread(data.data(), 1, data.size(), f) == data.size();
            if (ok) gl.CompressedTextureSubImage3D(t, GLint(level), 0, 0, 0, GLsizei(w), GLsizei(w), GLsizei(layers), 0x8DBB, GLsizei(data.size()), data.data());
        }
        gl.TextureParameteri(t, 0x2801, 0x2703);
        gl.TextureParameteri(t, 0x2800, 0x2601);
        gl.TextureParameterf(t, 0x84FE, 8.f);
        for (GLenum e : {0x2802u, 0x2803u}) gl.TextureParameteri(t, e, 0x8370);     // beyond it the same country in a mirror
    }
    fclose(f);
    if (!ok) { if (m.maps[0]) gl.DeleteTextures(2, m.maps); m.maps[0] = m.maps[1] = 0; log("downs: refused country.look"); return; }
    m.lay[0] = h.corner[0]; m.lay[1] = h.corner[1]; m.lay[2] = 1.f / (h.cell * float(h.fine));
    log("downs: the country's plan, %.1f km", h.cell * float(h.fine) * .001f);
}

void start(const wchar_t* folder, Loader load) {
    auto& m = patch;
    m.multi = reinterpret_cast<decltype(m.multi)>(load("glMultiDrawElements"));
    if (!m.multi) return;
    std::wstring path = std::wstring(folder) + L"\\far";
#ifdef FAR_PROFILE
    path = L"far";
#endif
    FILE* file_ = nullptr;
    if (_wfopen_s(&file_, path.c_str(), L"rb")) return;
    std::unique_ptr<FILE, decltype(&fclose)> closer(file_, fclose);
    struct Header { char name[8]; unsigned nv, ni, nt, rim; } h = {};
    static_assert(sizeof(Tile) == 28 && sizeof(Vertex) == 20);
    if (fread(&h, sizeof h, 1, file_) != 1 || memcmp(h.name, "KMSFAR01", 8) || h.rim != 6656 ||
        h.nv < h.rim || h.nv > 1300000 || h.ni > 7000000 || !h.nt || h.nt > 16384) return;
    std::vector<Tile> tiles(h.nt);
    std::vector<Vertex> vertices(h.nv);
    std::vector<unsigned> indices(h.ni);
    if (fread(tiles.data(), sizeof(Tile), h.nt, file_) != h.nt ||
        fread(vertices.data(), sizeof(Vertex), h.nv, file_) != h.nv ||
        fread(indices.data(), 4, h.ni, file_) != h.ni) return;
    for (const auto& tile : tiles) if (tile.first > h.ni || tile.count > h.ni - tile.first) return;
    for (unsigned i : indices) if (i >= h.nv) return;
    const GLuint a = shader(0x8B31, {vs}, "downs"), b = shader(0x8B30, {fs}, "downs");
    program(m.paint, {a, b}, "downs");
    if (!made.settle({&m.paint})) return;
    m.tiles.swap(tiles);
    m.counts.resize(h.nt);
    m.offsets.resize(h.nt);
    m.edge.resize(h.rim);
    for (unsigned i = 0; i < h.rim; ++i) m.edge[i] = 2560.f - vertices[i].p[1] * 434.f;
    gl.CreateVertexArrays(1, &m.vao);
    gl.CreateBuffers(2, m.buffers);
    gl.NamedBufferData(m.buffers[0], GLintptr(h.nv * sizeof(Vertex)), vertices.data(), STATIC);
    std::vector<Vertex>().swap(vertices);
    gl.NamedBufferData(m.buffers[1], GLintptr(h.ni * 4), indices.data(), STATIC);
    std::vector<unsigned>().swap(indices);
    gl.VertexArrayVertexBuffer(m.vao, 0, m.buffers[0], 0, sizeof(Vertex));
    gl.VertexArrayElementBuffer(m.vao, m.buffers[1]);
    for (unsigned i = 0; i < 2; ++i) {
        gl.EnableVertexArrayAttrib(m.vao, i);
        gl.VertexArrayAttribBinding(m.vao, i, 0);
        gl.VertexArrayAttribIFormat(m.vao, i, i ? 1 : 4, U32, i * 16);
    }
#ifdef FAR_PROFILE
    gl.GenQueries(16, m.stamps);
#endif
    log("downs: %u vertices, %u triangles, %u tiles", h.nv, h.ni/3, h.nt);
    country_plan(folder);
}

// Retain all the real field and the mountain. Replace only the hills that ran on beyond it.
void bounds(std::vector<int>& xs, std::vector<int>& zs) {
    if (!ready()) return;
    auto cut = [](std::vector<int>& v, int a, int b) {
        v.erase(std::remove_if(v.begin(), v.end(), [&](int x) { return x < a || x > b; }), v.end());
        for (int x = a; x <= b; x += 4) v.push_back(x);
        std::sort(v.begin(), v.end());
        v.erase(std::unique(v.begin(), v.end()), v.end());
    };
    cut(xs, kX, kX+kSide);
    cut(zs, kZ-640, kZ+kSide);
}
void meet(int x, int z, float& y) {
    if (!ready()) return;
    x -= kX; z -= kZ;
    if (z == -640) y = patch.edge[2*x];
    else if (x == 0) y = patch.edge[6656-2*(z+640)];
    else if (x == 512) y = patch.edge[1024+2*(z+640)];
    else if (z == 512) y = patch.edge[3328+2*(512-x)];
    else return;
    // Under the living sea both sides of the seam go down together (the vertex program, the same sixteen metres).
    if (y > 2560.f+5.85f*434.f && !(x == 0 && z > 0)) y += 16.f*434.f;
}

void paint(const View& v) {
    auto& m = patch;
    if (!ready() || v.under) return;
#ifdef FAR_PROFILE
    const int slot = (m.frame++ % 8)*2;
    if (m.frame > 8) {
        GLuint64 lo = 0, hi = 0;
        gl.GetQueryObjectui64v(m.stamps[slot], 0x8866, &lo);
        gl.GetQueryObjectui64v(m.stamps[slot+1], 0x8866, &hi);
        printf("far_gpu %.5f\n", double(hi-lo)*1e-6);
    }
    gl.QueryCounter(m.stamps[slot], 0x8E28);
    const auto before = std::chrono::steady_clock::now();
#endif
    float f[18][4] = {};
    memcpy(f, v.rows, 12*sizeof(float));
    memcpy(f+3, v.proj, sizeof v.proj);
    for (int i = 0; i < 3; ++i) f[i][3] = float((f[i][3] - st.origin[i]) / (i == 1 ? -434. : 434.));
    if (v.sun[1] < 0) { memcpy(f[7], v.sun, sizeof v.sun); unit3(f[7]); }
    else sun_of(v.day, f[7]);
    f[7][1] *= -1;
    f[7][3] = float(v.seconds);
    f[8][0] = v.night; f[8][1] = v.amber; f[8][2] = v.lamps; f[8][3] = v.snow;
    memcpy(f[9], v.mist, sizeof v.mist);
    air::law(v.clear, st.film, f[17]);
    f[10][0] = v.cloud; f[10][1] = country::pale(v.day); f[10][2] = v.rain;
    f[10][3] = country::frost(v.day, v.hour, v.wet, v.snow);
    f[11][0] = -v.from[0]; f[11][1] = -v.from[1]; f[11][2] = v.wind; f[11][3] = float(v.day);
    f[12][0] = 2.f/std::max(1.f, v.height*std::abs(v.proj[5]));

    f[12][1] = m.maps[0] ? 1.f : 0.f;
    f[12][2] = st.origin[0] == 0. ? 1.f : 0.f; // cityview has no Home ocean
    f[12][3] = v.hour;
    if (!st.film && !v.under && v.sun[1] >= 0) {
        const auto low = twilight::light(v.day,v.hour,(std::max)(v.cloud,v.rain),v.wind,v.fog);
        twilight::put(f[13],low.dir); f[13][1] *= -1; f[13][3] = low.weight;
        twilight::put(f[14],low.fill);
        twilight::put(f[15],low.sideLight);
        twilight::put(f[16],low.disc*(low.beam*1.32f));
    }

    // Four side planes; a sphere is deliberately conservative near a tile boundary.
    const float px = std::abs(v.proj[0]), py = std::abs(v.proj[5]);
    const float rx = sqrtf(1+px*px), ry = sqrtf(1+py*py);
    int n = 0, solid = 0;
    unsigned base = 0, end = 0, layer = 2;
    const float turn_ = 4000.f/3325.f*.5f*(std::max)(1.f, v.height*py);     // so far the fuller one of two is drawn (telescopes: always)
    for (const auto& tile : m.tiles) {
        const float x = tile.centre[0]-f[0][3], y = f[1][3]-tile.centre[1], z = tile.centre[2]-f[2][3];
        const auto dot = [&](int i) { return x*f[i][0]+y*f[i][1]+z*f[i][2]; };
        const float ahead = -dot(2), radius = tile.radius + (x*x+z*z)*.00000008f;
        const unsigned kind = tile.soft & 1u, level = tile.soft >> 1 & 3u;
        if (level && (level == 1) != (x*x+y*y+z*z < (turn_+tile.radius)*(turn_+tile.radius))) { layer = 2; continue; }      // a span must not run over it
        if (ahead < -radius || std::abs(dot(0))*px > ahead+radius*rx || std::abs(dot(1))*py > ahead+radius*ry) continue;
        // One span across short gaps costs less than a separate driver command for every tile.
        if (layer != kind || tile.first > end + 4800u || tile.first < end) {
            base = tile.first;
            layer = kind;
            m.offsets[n++] = reinterpret_cast<const void*>(size_t(base)*4);
        }
        end = tile.first + tile.count;
        m.counts[n-1] = int(end-base);
        if (!kind) solid = n;
    }
    gl.UseProgram(m.paint); clouds::bind(m.paint);
    gl.ProgramUniform4fv(m.paint, 0, 18, f[0]);
    GLuint rock = 0;
    m.lay[3] = hillside::rock_tile(rock);
    gl.ProgramUniform4fv(m.paint, 18, 1, m.lay);
    if (m.maps[0]) {
        gl.BindTextureUnit(97, rock ? rock : m.maps[0]);
        gl.BindTextureUnit(98, m.maps[0]);
        gl.BindTextureUnit(99, m.maps[1]);
        for (GLuint unit : {97u, 98u, 99u}) gl.BindSampler(unit, 0);
    }
    gl.BindVertexArray(m.vao);
    gl.Disable(CULL);
    gl.Disable(BLEND);
    gl.Disable(OFFSET);
    gl.Enable(DEPTH);
    gl.DepthMask(1);
    gl.DepthFunc(0x0203);
    if (solid) m.multi(TRIS, m.counts.data(), U32, m.offsets.data(), solid);
    if (n > solid) {
        gl.DepthMask(0);
        gl.Enable(BLEND);
        gl.BlendFuncSeparate(0x0302, 0x0303, 0, 1);
        m.multi(TRIS, m.counts.data()+solid, U32, m.offsets.data()+solid, n-solid);
        gl.Disable(BLEND);
        gl.DepthMask(1);
    }
#ifdef FAR_PROFILE
    const double elapsed = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now()-before).count();
    gl.QueryCounter(m.stamps[slot+1], 0x8E28);
    printf("far_cpu %.5f tiles %d\n", elapsed, n);
#endif
}
void alone(const View& v) {
    if (!ready()) return;
    Keep keep;
    gl.Disable(SCISSOR);
    gl.Disable(STENCIL);
    paint(v);
    hillside::alone(v); // JOY look
    if (torch::burning) shine_torch(v,keep,{},nullptr,false); // JOY torch
}
} // namespace downs
