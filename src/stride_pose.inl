// Inside moves::detail, before the sampled rotations reach the skeleton.
// The stop and pivot takes plant on the left. Reflect across local X and
// exchange limbs for a right plant. Conjugation preserves handedness.
static void right_plant(Turns& pose,uint8_t& contacts) {
    static constexpr int other[]={0,4,5,6,1,2,3,7,11,12,13,8,9,10,14};
    const Turns old=pose;
    for (int j=0;j<15;++j) {
        Mat& m=pose.r[j];
        m=old.r[other[j]];
        m.x.y=-m.x.y; m.x.z=-m.x.z;
        m.y.x=-m.y.x; m.z.x=-m.z.x;
    }
    contacts=uint8_t(((contacts&5)<<1)|((contacts&10)>>1));
}
