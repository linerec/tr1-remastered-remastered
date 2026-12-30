// Both stages use this clock. z is seconds since impact, w the interval.
// The three beads on the split joint share one lip. The shutter has seven.
R"GLSL(
vec4 drip(bool pipe,float j) {
    float dt=pipe ? 1.64 : 1.69+.071*j;
    float age=fract(F.cam.w/dt+j*(pipe ? .368 : .317))*dt;
    vec2 at=pipe ? vec2(-2.925,-6.18)+vec2(-.006,.018)*(j-1.) :
                   vec2(-3.16+.83*j,-6.335);
    return vec4(at,age,dt);
}
float lip(bool pipe) { return pipe ? -1.033 : 1.617; }
float landing(bool pipe,float x) { return pipe ? -2.818 : (abs(x-.28)<.14 ? -.52 : -.818); }
)GLSL"
