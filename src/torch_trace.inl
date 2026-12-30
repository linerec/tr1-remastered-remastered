// The engine knows only one floor for the whole town, including the tunnels.
// Ask the walls in the same axes as the camera. Do not clip the whole beam
// at the spot where its centre grazes the road.
namespace torch {
Beam trace(const float* pos, const float* dir, float power, bool halogen) {
    Beam b;
    b.halogen = halogen;
    const float distance = reach(halogen);
    const float from[] = {pos[0]-city::kX*1024, 2560-pos[1], pos[2]-city::kZ*1024};
    float to[3];
    for (int i=0; i<3; ++i) {
        b.source[i] = pos[i];
        b.way[i] = dir[i];
        to[i] = from[i] + dir[i]*(i==1 ? -distance : distance);
    }
    b.source[3] = power;
    b.inside = city::rooms_here() >= 0;
    const float open = b.inside ? city::rooms_seen(from,to) : 1.f;
    const auto hit = cityphys::ray(from,to,cityphys::SEE_FIXED & ~(1u<<cityphys::GROUND));
    b.way[3] = distance;
    if (hit.hit && hit.t <= open && hit.matter != cityphys::GLASS) {
        b.way[3] *= hit.t;
        for (int i=0; i<3; ++i) {
            b.wall[i] = i==1 ? -hit.normal[i] : hit.normal[i];
            b.wall[3] -= b.wall[i]*dir[i]*b.way[3];
        }
    } else if (open < 1) {
        b.way[3] *= open;
        for (int i=0; i<3; ++i) b.wall[i] = -dir[i];
        b.wall[3] = b.way[3];
    }
    return b;
}
}
