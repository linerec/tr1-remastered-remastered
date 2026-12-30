// The bank holds independent takes. Keep the report dry and close, and let one tail carry a burst.
bool fast(Gun g) { return g==Magnums || g==Uzis || g==Rifle; }
// BANG. FireWeapon owns hers, even if tracing the shot fails.
void report(uint32_t who,Gun gun,const float* p) {
    if (gun==ServicePistol && hunted()>=5 && minds::sent_for(who)==minds::Constable) gun=Rifle;
    city::other_shot(gun,p);
}
void hit_sound(int m,const float* p,bool car,float incidence) {
    using namespace cityphys;
    const char* name=m==GLASS?"impact_glass_crack":car?"impact_car_body":m==STEEL?"impact_sheet_metal":
        m==WOOD?"impact_wood":m==BRICK?"impact_brick":m==WATER?"impact_water":m==SAND?"impact_sand":
        m==EARTH || m==GRASS?"impact_earth":"impact_stone";
    if(!citysound::play(name,p,1.02f)) citysound::hit(p,uint8_t(m),22,80,false,-1);
    if(m==GLASS) citysound::play("impact_glass_falling",p,.74f);
    if((m==STEEL || m==STONE) && incidence>-.42f) citysound::play("ricochet",p,.49f);
}
bool whizz(const float* p,const float* d,float end,Gun gun) {
    if(!her) return false;
    const float ear[]={her->x-p[0],her->y+643-p[1],her->z-p[2]};
    const float t=dot(d,ear);
    if(t<M || t>end) return false;
    float q[3]; point(q,ear,d,-t);
    const float distance=std::sqrt(dot(q,q))/M;
    if(distance>1.8f) return false;
    point(q,p,d,t);
    return citysound::play(fast(gun)?"whizz_supersonic":"whizz_subsonic",q,1.25f-.52f*distance);
}
