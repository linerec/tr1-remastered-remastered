// JOY climb. The grip frame stays square to the wall. Only the upper
// body turns to follow the free hand. Compression comes from the spring.
static void load_chest(Pose& p,const Want& w,Mat face) {
    const Mat turn=posture::spin(face.y,w.look_side*.36f);
    const Mat load=posture::spin(face.x,-(std::max)(w.lean_out,w.coil*(.18f+w.pull_room*.0025f))); // JOY climb
    // The hip over the long leg drops and the other turns in to the wall; the shoulders answer the other way.
    const Mat hips=posture::spin(face.z,-.13f*w.lead)*posture::spin(face.y,-.14f*w.lead);
    const Mat chest=posture::spin(face.z,.05f*w.lead)*posture::spin(face.y,.10f*w.lead);
    p.j[0].r=hips*posture::spin(face.x,-w.lean_out*.85f)*mix(face,p.j[0].r,.14f);
    p.j[7].r=turn*chest*load*mix(face,p.j[7].r,.12f);
    p.j[14].r=posture::spin(face.y,w.look_side)*posture::spin(face.x,w.look_up)*
        mix(face,p.j[14].r,.16f);
}

static void check_climb(Pose& p,const Rig& rig,const Want& w,V origin,Mat facade) {
    const Mat chest=p.j[7].r;
    for (int i=0;i<2;++i) {
        const int k=limb[i];
        Joint* arm=p.j+k;
        const V axis=unit(arm[1].p-arm[0].p);
        const float cosine=dot(axis,chest.y);
        if (cosine<std::cos(174*joint_limits::degree)) {
            const V side=joint_limits::side(axis,chest.y);
            const V limited=side*std::sin(174*joint_limits::degree)+chest.y*std::cos(174*joint_limits::degree);
            const Mat turn=street::swing(axis,limited);
            for (int j=0;j<3;++j) arm[j].r=turn*arm[j].r;
            fk(p,rig,k+1); fk(p,rig,k+2);
        }
        // The target is the ball. Leave space for the leather at ankle
        // and toe too, even when the ankle cone has turned the sole.
        const int leg=limb[2+i];
        if (!(w.held&(4<<i))) continue;
        const Joint& boot=p.j[leg+2];
        const V toe=contact(p,i+2)+boot.r.z*21;
        const V plane=mark(w,i+2)-origin+facade.z*(climb_toe-4);
        const float excess=(std::max)(dot(toe-plane,facade.z)+19,dot(boot.p-plane,facade.z)+24);
        if (excess>0) {
            const V goal=boot.p-facade.z*(excess+.05f);
            Joint* j=p.j+leg;
            solve(j,j,goal,j[1].p-j->p,{});
            // The joint pass reads the way of the bend from the thigh's own axis: set it, or it folds the knee backwards.
            const V u=unit(j[1].p-j->p), v=unit(j[2].p-j[1].p);
            j->r=joint_limits::orient(j->r,u,u,unit(cross(u,v),j->r.x)*(-1));
            joint_limits::limb(j,i+2,chest);
        }
    }
}
