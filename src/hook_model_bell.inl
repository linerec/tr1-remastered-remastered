// The house's existing first_bell plays four strokes. Repeat twice and
// damp the last pull before its second stroke. The player keeps walking.
namespace line_bell {
// testctl, only with a test ini. Use the same floor and room checks as a
// cut in a story. No flag, door or piece of equipment is changed here.
void place(const std::string& name){
    static const struct {const char* id;double x,z;int y;double yaw;} stops[]={
        {"organ",116.5,83.5,-3072,-90},{"landing",113.5,81.5,-9216,90},
        {"library",43.5,48.35,-1280,180},{"photo",43.28,45.04,-1280,90},
        {"list",43.28,44.16,-1280,90},{"six",43.28,44.74,-1280,90},
        {"seven",43.28,44.43,-1280,90},{"sill",112.26,81.48,-8192,180},
        {"south",112.26,78.45,-2304,0}
    };
    for(const auto& t:stops)if(name==t.id){
        if(!set_down(tr1::lara_item(),t.x,t.z,t.y,t.yaw))log("museum: no footing at %s",t.id);
        return;
    }
}
void hush(){sound::stop("bell");sound::stop("bell_house");}
// Out of doors it comes from the tower; in the house she must still understand that it is the church.
bool stroke(){
    hush();
    return (!sound::open_air() && sound::play("bell_house")) || sound::play("bell");
}
void tick(bool home,bool restart,int timer){
    hook_kept::tick();
    hook_model::atHome()=home;
    static int start=-1,stage=0;
    if(restart){
        start=-1;stage=0;hook_model::chiming()=false;
        hook_model::publish({});
        hook_model::sheaveSet()=false;
        return;
    }
    if(!home)return;
    if(hook_model::chiming().exchange(false)){
        stroke();
        start=timer;stage=4;
    }
    if(start<0 && !hook_kept::has() && g_seen.count("first_bell"))start=timer;
    // A new game: its first tick is before the mixer runs, and she has hardly looked round. The church begins a moment later,
    // and the count goes from the stroke that is really heard.
    if(start<0 && g_seen.count("bell_wakes") && !g_flags.count("museum_seen") && timer>=75 && timer%15==0 && stroke()){
        start=timer;
        g_flags.insert("bell_heard");
    }
    if(start<0 || stage==5)return;
    const int elapsed=timer-start;
    if(stage<3 && elapsed>=(stage+1)*270){
        stroke();
        ++stage;
    }else if((stage==3 && elapsed>=866) || (stage==4 && elapsed>=56)){
        hush();
        if(stage==3)g_flags.insert("line_extra");
        stage=5;
    }
}
}
