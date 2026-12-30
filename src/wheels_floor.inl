// JOY wheels. Cache only the absence of furniture. Heights are always
// sampled at the soles, never borrowed from a square or the previous step.
struct Paving {
    unsigned key = ~0u, step = 0;
    float base = 0;
    bool open = false;
};
Paving paving[16384];
bool bare_paving(float x, float y, float z) {
    if (x < 0 || z < 0 || x >= 1024*1024 || z >= 1024*1024) return false; // JOY grid
    const unsigned u = unsigned(x)/256, v = unsigned(z)/256, key = (u << 12) | v;
    auto& p = paving[(key * 2654435761u) >> 18];
    if (p.key != key || t.steps - p.step >= 18 || fabsf(y-p.base) > 35) {
        // Half the diagonal plus the foot probe. A tread, a plinth or
        // a seat entering this square keeps the full outline query.
        const float a = u*256.f+128, b = v*256.f+128;
        p = {key, t.steps, y, cityphys::space(a, y+22, b, 680, 218)};
    }
    return p.open;
}

// A single swept body sees both the bench seat and its back, or the
// underside of a ramp with room for a shin but not a shoulder. A negative
// walker number makes this a query only, with no impulse to loose things.
bool body_ahead(float x, float y, float z, float dx, float dz, float& nx, float& nz) {
    cityphys::Walk w;
    w.from[0] = x; w.from[1] = y; w.from[2] = z;
    w.to[0] = x+dx; w.to[1] = y; w.to[2] = z+dz;
    w.climb = 135; w.radius = 54; w.height = 675; w.who = -1;
    const auto hit = cityphys::slide(w);
    nx = hit.normal[0]; nz = hit.normal[2];
    return hit.kind != cityphys::NOTHING && hit.kind != cityphys::GROUND;
}

