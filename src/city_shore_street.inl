// The street's loose water: jets from the bowls, splash, drops shaken
// from canvas and beads under the eaves. Identify their exact paints before
// the small solids pass. A glancing edge mirrors the street behind the eye.
R"GLSL(
vec4 finish(vec3 c, vec3 rel);
bool looseWater(vec3 tint,vec3 n,vec3 rel,out vec4 col) {
    ivec3 c=ivec3(sqrt(max(vec3(0.),tint))*255.+.5);
    if (c!=ivec3(188,226,239) && c!=ivec3(172,199,203) && c!=ivec3(190,223,232)) return false;
    vec3 r=normalize(rel);
    vec3 mirror=heavens(reflect(r,n));
    float f=pow(1.-abs(dot(r,n)),3.);
    float sun=pow(max(0.,dot(reflect(r,n),F.sun.xyz)),58.)*F.sun.w;
    vec3 body=mirror*.54;
    if (F.was_by.w>.5) body=textureLod(tWas,gl_FragCoord.xy*F.port.zw+.0019*n.xy,0.).rgb;
    col=finish(mix(body,mirror,.12+.69*f)+vec3(.8,.91,1.)*(.032+sun+.1*f)*(.99-.82*F.hour.x),rel);
    return true;
}
)GLSL"
