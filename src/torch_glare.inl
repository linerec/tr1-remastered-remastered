// Called where the street already gives a passer-by a face and a voice.
// Check the eyes on the conversation census beat. At most one witness,
// no extra street search, and no strike against her for a collision.
void in_the_light(const walkers::Walker& w,city::PersonState& s) {
    static uint32_t who=hum::None;
    static double start=-100.;
    const auto& n=t.now;
    if(n.seconds<start){who=hum::None;start=-100.;}
    if(!torch::burning || n.dark<.65f || n.busy || n.room>=0 || w.hid || w.id==hum::None)return;
    if(w.doing!=walkers::Walk && w.doing!=walkers::Stand && w.doing!=walkers::WaitKerb)return;
    if(n.seconds-start>=12. && humTick%7==1 && std::abs(w.now.x-n.x)<9*kM && std::abs(w.now.z-n.z)<9*kM) {
        if(minds::sent_for(w.id)==minds::Constable || hum::engaged(w.id))return;
        const auto b=torch::read();
        if(b.inside || b.source[3]<.35f)return;
        const float from[]={b.source[0]-city::kX*1024,2560-b.source[1],b.source[2]-city::kZ*1024};
        const float eye[]={w.now.x,w.now.y+655,w.now.z};
        float x=eye[0]-from[0],y=eye[1]-from[1],z=eye[2]-from[2];
        float a=x*b.way[0]-y*b.way[1]+z*b.way[2];
        float d2=x*x+y*y+z*z;
        if(a<.4f*kM || a>b.way[3] || a*a<.92f*d2 || d2>(b.halogen?64:25)*kM*kM ||
           x*std::sin(w.now.yaw)+z*std::cos(w.now.yaw)>-.42f*a)return;
        hum::Person p;
        if(!chat_person(w.id,p) || p.indoors || p.vendor || p.busy || p.telephone || wall(from,eye))return;
        who=w.id;start=n.seconds;
        hum::answer(w.id,hum::Stares);
    }
    if(w.id!=who || n.seconds-start>1.15)return;
    // Leave the stride alone. Only a free, standing hand goes to the brow.
    s.mien=city::MienPain;s.felt=210;
    if(!w.extra && (s.act==city::ActStand || s.act==city::ActWait))s.act=city::ActAghast;
}
