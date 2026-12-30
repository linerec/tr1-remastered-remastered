// Part of the people pose shader. Keep the recorded seated gestures,
// with the same two-bone leg solver as the street and fixed palm targets.
R"GLSL(
void in_seat(vec3 seat, float scale, float sole) {
    for (int side=0;side<2;++side) {
        int a = 22+4*side;
        vec3 goal = at[a+2];
        goal.y = max(goal.y,-seat.x/scale-sole);
        goal.z = max(goal.z,at[a].z+245./scale);
        leg(a,goal,vec4(0.,0.,0.,1.));
        if (seat.y <= 0.) continue;
        int j = 7+8*side;
        vec3 shoulder = at[j], elbow = at[j+1], wrist = at[j+2];
        vec3 rim = vec3(sign(shoulder.x)*69.,seat.y+26.,seat.z-21.)/scale;
        rim.y -= sole;
        vec3 u = normalize(rim-shoulder);
        float b = length(elbow-shoulder), c = length(wrist-elbow);
        float d = clamp(length(rim-shoulder),abs(b-c)+.01,(b+c)*.998);
        float t = (b*b-c*c+d*d)/(2.*d);
        vec3 pole = elbow-shoulder+vec3(0.,-.07,0.);
        vec3 aim = u*t+normalize(pole-u*dot(pole,u))*sqrt(max(0.,b*b-t*t));
        reachLimb(j,j+6,aim,1.);
        reachLimb(j+1,j+6,shoulder+u*d-at[j+1],1.);
    }
}
)GLSL"
