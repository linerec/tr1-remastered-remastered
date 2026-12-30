// The matrices here are relative to the item, in world axes, y down.
// Leave the sampled gait and its own boot turns in charge of the swing.
namespace trmod { namespace stride {
namespace {
using street::Mat;
using street::V;
using posture::Joint;
void knee(Joint* j,V target,int leg,Mat chest) {
    const V upper=j[1].p-j[0].p,lower=j[2].p-j[1].p;
    const float a=norm(upper),b=norm(lower);
    if (a<2 || b<2) return;
    const V line=target-j[0].p,axis=unit(line,unit(upper+lower));
    const float d=bound(norm(line),std::fabs(a-b)+.1f,a+b-.05f);
    const float u=(a*a-b*b+d*d)/(2*d);
    const V bend=joint_limits::flat(upper,axis);
    const V face=joint_limits::side(chest.z,axis);
    const V pole=unit(bend+face*std::fmax(0.f,14-norm(bend)),face);
    const V mid=axis*u+pole*std::sqrt(std::fmax(0.f,a*a-u*u));
    const V shin=axis*d-mid;
    j[0].r=street::swing(upper,mid)*j[0].r;
    j[1].r=street::swing(lower,shin)*j[1].r;
    j[1].p=j[0].p+mid;
    j[2].p=j[0].p+axis*d;
    joint_limits::limb(j,leg+2,chest);
}
float tread(uint8_t* it,V ball,float y) {
    if (tick.s.glide.on || tick.cabin) return y; // JOY winter
    if (tick.town && !city::tops::on_something()) {
        auto u=cityphys::under(ball.x-west,2560-y,ball.z-south,195.3f,7);
        cityphys::treads(ball.x-west,2560-y,ball.z-south,195.3f,u.y);
        return 2560-u.y;
    }
    if (city::tops::on_something()) return y;
    int16_t room=word(it,tr1::ITEM_ROOM);
    const int x=int(std::lround(ball.x)),z=int(std::lround(ball.z));
    const int type=at<int32_t>(g_base,tr1::RVA_HEIGHT_TYPE);
    auto* trigger=at<void*>(g_base,tr1::RVA_TRIGGER_INDEX);
    using Floor=void*(*)(int,int,int,int16_t*);
    using Height=int(*)(void*,int,int,int);
    auto* sector=reinterpret_cast<Floor>(g_base+tr1::RVA_GET_FLOOR)(x,int(y)-256,z,&room);
    const float h=sector ? float(reinterpret_cast<Height>(g_base+tr1::RVA_GET_HEIGHT)(sector,x,int(y)-256,z)) : y;
    at<int32_t>(g_base,tr1::RVA_HEIGHT_TYPE)=type;
    at<void*>(g_base,tr1::RVA_TRIGGER_INDEX)=trigger;
    return h;
}
void lay(uint8_t* it) {
    if (!it || tick.item!=it || !tick.i.full || !tick.weight.live || tick.w.roll || tick.w.recovery ||
        !ground(word(it,tr1::ITEM_STATE)) || air(it) || !free_to_move(it) || city::crowd_guard().kind>=0 ||
        (at<uint32_t>(tr1::lara_info(),tr1::INFO_FLAGS_40)&0x200)) return;
    Joint j[15];
    if (!posture::read(it,j)) return;
    if (tick.cabin && !tick.move) return;
    const auto& m=tick.weight;
    if (!tick.own && std::fabs(2560-pos(it,tr1::ITEM_POS_Y)-m.body)<1 &&
        std::fabs(m.pitch.at)+std::fabs(m.bank.at)+std::fabs(m.twist.at)<.1f &&
        std::fabs(tick.boot[0].behind[0])+std::fabs(tick.boot[0].behind[1])+std::fabs(tick.boot[1].behind[0])+std::fabs(tick.boot[1].behind[1])<2) {
        tick.boot[0]=tick.boot[1]={};
        return;
    }
    const V origin{pos(it,tr1::ITEM_POS_X),pos(it,tr1::ITEM_POS_Y),pos(it,tr1::ITEM_POS_Z)};
    const V forward{tick.s.x,0,tick.s.z},right{forward.z,0,-forward.x};
    const float deg=street::pi/180;
    const Mat tilt=posture::spin(forward,m.bank.at*deg)*posture::spin(right,-(m.pitch.at+5.f*tick.stairs)*deg);
    const Mat turn=posture::spin({0,1,0},m.twist.at*deg);
    const V offset{0,bound(2560-origin.y-m.body,-175,175),0};
    const V root=j[0].p;
    for (int k=0;k<15;++k) {
        j[k].p=root+offset+tilt*(j[k].p-root);
        j[k].r=tilt*j[k].r;
    }
    const V waist=j[7].p;
    for (int k=7;k<15;++k) {
        j[k].p=waist+turn*(j[k].p-waist);
        j[k].r=turn*j[k].r;
    }
    for (int leg=0;leg<2;++leg) {
        Joint* chain=j+1+3*leg;
        auto& boot=tick.boot[leg];
        // The sole under the ball of her foot: fifty-five under the ankle. (It was looked for at eight, inside the boot, where it never comes
        // to the ground: no boot ever held its place, and whenever she leaned both were pushed a hand's breadth down.)
        const V pad=chain[2].r.y*55+chain[2].r.z*32;
        const V original=root+tilt.inv()*(chain[2].p-root-offset+pad);
        V ball=origin+original;
        const bool planted=!tick.cabin && !tick.s.glide.on && original.y> -14 && !city::tops::on_something();
        // JOY winter. Let the soles slide over the ice.
        if (planted && boot.down) {
            const float dx=ball.x-boot.x,dz=ball.z-boot.z,d=std::hypot(dx,dz);
            // It stands where it stands; when the step moves on under it, it gives a little, more the further it is left behind, and never jumps.
            if (d>12) {
                const float loose=bound((d-36)/58,0,1), t=(12+(d-12)*loose*loose*(3-2*loose))/d;
                ball.x=boot.x+dx*t; ball.z=boot.z+dz*t;
            } else {
                ball.x=boot.x; ball.z=boot.z;
            }
            boot.behind[0]=ball.x-boot.x-dx; boot.behind[1]=ball.z-boot.z-dz;
        } else {
            // Lifted, it catches up in the swing.
            for (float& v:boot.behind) v*=.55f;
            ball.x+=boot.behind[0]; ball.z+=boot.behind[1];
        }
        const float h=tread(it,ball,origin.y);
        const float rise=std::fabs(h-origin.y)<=198 ? h-origin.y : 0;
        const float contact=bound((original.y+76)/68,0,1);
        // On the way up the toe already needs to clear the riser.
        ball.y=origin.y+original.y*(1-contact)+rise*(rise<0 ? 1.f : contact);
        if (tick.stairs>0 && !planted && contact<1.f) {
            // Sample the next riser during the swing, before the toe is
            // above its edge. Release that extra lift as the sole plants.
            const float ahead=tread(it,ball+forward*82.f,origin.y);
            const float lip=bound(h-ahead,0,90);
            ball.y-=tick.stairs*(1-contact)*(20.f+lip*.72f);
        }
        knee(chain,ball-origin-pad,leg,j[7].r);
        const V actual=origin+chain[2].p+chain[2].r.y*55+chain[2].r.z*32;
        boot.x=actual.x; boot.z=actual.z; boot.down=planted;
    }
    posture::write(it,j,0);
}
} } }
