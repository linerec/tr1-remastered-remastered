// The wall in a pool comes from the round room picture where the screen
// trace ends. A lamp smaller than a texel there gets an image of its own.
R"GLSL(
vec3 bead(int i,vec3 q,vec3 rel,vec2 uv,bool crown) {
    float x=uv.x, y=uv.y;
    float r=x*x+y*y;
    if (crown) {
        float tip=.43+.45*cos(x*24.)+.12*sin(x*13.);
        if (abs(x)>.96 || abs(x)<.37+.23*y || y>tip) discard;
    } else if (r>1.) discard;
    vec2 at=gl_FragCoord.xy*F.port.zw;
    vec3 wash=room_knee(room_shine(i,q,reflect(normalize(room_way(i,rel)),normalize(vec3(x,1.,y))),.094));
    if (F.was_by.w>.5) wash=mix(wash,textureLod(tWas,at+vec2(.0016*x,.0025*y),0.).rgb,.79);
    float beadLight=exp(-17.*((x+.46)*(x+.46)+(y-.32)*(y-.32)))+.49*smoothstep(.57,1.,r);
    return wash*.88+vec3(.53,.60,.62)*(.084+beadLight)*(.14+.86*rooms[i].o.w);
}
vec3 roomFilm(int i,vec3 q,vec3 rel,vec3 floorColour,float wet,vec2 tilt,float rim,float flash) {
    vec3 up=normalize(vec3(tilt.x,1.,tilt.y));
    vec3 eye=room_way(i,normalize(-rel)), ray=reflect(-eye,up);
    vec4 seen=glimpsed(rel,vec3(0.,1.,0.),room_out(i,ray),.065);
    vec3 image=room_knee(room_shine(i,q,ray,.071));
    image=mix(image,seen.rgb,seen.a*.91);
    if (rooms[i].a.w==-2. || rooms[i].a.w==-4.) {
        float y=rooms[i].a.w==-2. ? -2. : 0.;
        vec3 lamp=vec3(1.65,y+1.39,-5.57)-q;
        vec3 bulb=vec3(.24,y+2.56,-4.1)-q;
        float amber=bracket_image(eye,lamp,tilt)+bracket_image(eye,bulb,tilt);
        image+=vec3(1.,.58,.23)*amber*rooms[i].o.w;
    }
    float f=.21+.67*pow(1.-clamp(dot(eye,up),0.,1.),3.);
    vec3 result=mix(floorColour*.64,image*1.42,f);
    result+=vec3(.27,.32,.34)*(flash+.41*length(tilt))*(.14+.86*rooms[i].o.w);
    return mix(floorColour*(1.-.39*rim),result,wet);
}
vec3 dampFloor(int i,vec3 q,vec3 rel,vec3 colour,float film,bool pipe,bool gate) {
    vec2 p=q.xz;
    float t=F.cam.w;
    float g=noise(p*4.7)+.32*noise(p*23.)+.13*noise(p*99.)-.73;
    float edge=film;
    if (pipe) {
        vec2 a=(p+vec2(2.72,6.09))/vec2(1.15,.73);
        edge=.91-length(a)+.41*g+.075*sin(11.*a.x+2.*a.y);
        // The trickle follows a board joint towards the rails.
        edge=max(edge,min(.078-abs(a.x-.36+.04*g),min(a.y+1.31,.7-a.y))*2.);
    }
    if (gate) {
        float x=clamp(round((p.x+3.16)/.83),0.,6.);
        edge=.42-length((p-drip(false,x).xy)*vec2(.87,1.32))+.24*g;
    }
    if (edge<-.16) return colour;
    float wet=smoothstep(-.02,.045,edge), rim=smoothstep(-.15,.0,edge);
    vec2 slope=vec2(g,noise(p*11.)-.5)*.012;
    float flash=0.;
    if (pipe || gate) {
        for (int j=0;j<(pipe ? 3 : 7);++j) {
            vec4 d=drip(pipe,float(j));
            vec2 v=p-d.xy;
            if (dot(v,v)>.56 || d.z>1.) continue;
            float r=length(v)-d.z*.69;
            slope+=ringSlope(v,d.z,.69,.14);
            flash+=.18*exp(-r*r*142.)*(1.-d.z)*smoothstep(.08,.98,cos(r*114.));
        }
    }
    return roomFilm(i,q,rel,colour,wet,slope,rim,flash);
}
)GLSL"
