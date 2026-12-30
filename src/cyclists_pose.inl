R"GLSL(
// Solve in the bike's frame (metres, x left). Positions are those of the
// actual joints in the seated clip, including this person's build.
void cycleReach(int j, int last, vec3 goal, vec3 pole) {
    vec3 h=at[j], a=at[j+1], b=at[j+2];
    float upper=length(a-h), lower=length(b-a);
    vec3 u=normalize(goal-h);
    float d=clamp(length(goal-h),abs(upper-lower)+.001,(upper+lower)*.9995);
    float x=(upper*upper-lower*lower+d*d)/(2.*d);
    vec3 bend=h+u*x+normalize(pole-u*dot(u,pole))*sqrt(max(0.,upper*upper-x*x));
    goal=h+u*d;
    vec4 r=arc(b-a,goal-bend);
    q[j]=turn(arc(a-h,bend-h),q[j]);
    q[j+1]=turn(r,q[j+1]);
    at[j+1]=bend;
    for(int i=j+2;i<=last;++i) {
        at[i]=goal+spin(r,at[i]-b);
        q[i]=turn(r,q[i]);
    }
}
void seatedRide(Folk e,float tall,float lift) {
    // motion: -1 with helmet, crank, -scale, -(2+type). injury: pitch, roll, steering, foot.
    // ride: signed hand signal and shoulder check. These channels are free on ActChairStill.
    int type=int(round(-e.motion.w))-2;
    bool motor=type==1, scooter=type==2, pedals=!motor&&!scooter;
    float size=-e.motion.z/tall, down=e.injury.w, angle=e.motion.y;
    vec3 seat=motor?vec3(0,.88,-.33):scooter?vec3(0,.8,-.33):vec3(0,.985,-.29);
    vec3 head=motor?vec3(0,.96,.362):scooter?vec3(0,.94,.342):vec3(0,.83,.33);
    vec3 grip=motor?vec3(.34,1.056,.27):scooter?vec3(.31,1.002,.256):
              type==3?vec3(.245,.98,.33):type==4?vec3(.21,.97,.411):vec3(.252,1.025,.188);
    float rake=motor?.4922:scooter?.2967:.3124;
    vec4 steering=about(vec3(0,-cos(rake),sin(rake)),e.injury.z);
    vec3 centre=(at[22]+at[26])*.5;
    vec3 sit=seat*size+vec3(0,.067,.011)/tall;
    // Come off the nose of the saddle to put the left foot down.
    sit+=vec3(.062,pedals?-.184:-.068,pedals?.197:.055)*down/tall;
    for(int j=0;j<BONES;++j) at[j]+=sit-centre;
    float bend=(type==4?.64:type==3?.49:motor?.41:scooter?.17:.30)*(1.-.43*down);
    pivotLimb(1,21,sit,about(vec3(1,0,0),bend));
    pivotLimb(4,5,at[4],turn(about(vec3(0,1,0),-e.ride.y*1.17),about(vec3(1,0,0),-bend*.83)));
    for(int i=0;i<2;++i) {
        int j=22+i*4;
        float s=sign(at[j].x-sit.x);
        vec3 peg=motor?vec3(.21*s,.312,-.126):scooter?vec3(.118*s,.318,.17):
                    vec3(.118*s,.29+s*.163*sin(angle),-.07-s*.163*cos(angle));
        vec3 sole=peg*size+vec3(0,.012,0)/tall;
        if(s>0.) sole=mix(sole,vec3(.25,-.008,-.06)/tall,down);
        vec3 ankle=sole+vec3(0,.073,-.095)/tall;
        cycleReach(j,j+3,ankle,vec3(s*(motor?.42:.115),0.,1.));
        pivotLimb(j+2,j+3,at[j+2],arc(at[j+3]-at[j+2],vec3(.035*s,-.43,1.)));
        j=7+i*8;
        s=sign(at[j].x-sit.x);
        vec3 hold=(head+spin(steering,grip*vec3(s,1,1)-head))*size;
        float signal=max(0.,-s*e.ride.x);
        vec3 wrist=mix(hold+vec3(0,.024,-.061)/tall,at[j]+vec3(s*.68,.018,.026)/tall,signal);
        cycleReach(j,j+6,wrist,vec3(s*.48,-.81,-.42));
        // Fingers, then tips, then the thumb. Lay the palm across the
        // grip before curling the two finger segments down around it.
        vec3 finger=mix(vec3(0,-.22,1),vec3(s,.02,0),signal);
        pivotLimb(j+2,j+6,at[j+2],arc(at[j+3]-at[j+2],finger));
        pivotLimb(j+3,j+4,at[j+3],arc(at[j+4]-at[j+3],mix(vec3(0,-1,.12),finger,signal)));
        q[j+4]=turn(about(vec3(1,0,0),.8*(1.-signal)),q[j+4]);
    }
    // A closed visor. Locate the head joint inside the shell even for
    // a tall courier. Match the mount on the TWOS drawing.
    if(!pedals && e.motion.x < -.5)
        at[5]=vec3(.062*down,(motor?1.60:1.56)-.061*down-.055,
                   motor?-.198-.043*down:-.252+.020*down)/tall;
    vec4 leanBike=turn(about(vec3(1,0,0),-e.injury.x),about(vec3(0,0,1),e.injury.y));
    pivotLimb(0,BONES-1,vec3(0.),leanBike);
    for(int j=0;j<BONES;++j) at[j].y-=lift;
}
)GLSL"
