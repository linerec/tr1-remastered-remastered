// A disc along the chine. Same solids as walking, including the underside
// of a low pontoon. Water under a bridge has its own bed.
float boat_bed(float x,float z,bool& sand) {
    const std::lock_guard<std::mutex> hold(g_gate);
    if(!g) return 0;
    sand=g->beach.covers(x,z) && bed(*g,x,z)>tide::sea(x,z)-230;
    return bed(*g,x,z);
}
bool boat_push(float x,float z,float r,float& dx,float& dz) {
    const std::lock_guard<std::mutex> hold(g_gate);
    if(!g) return false;
    World& w=*g;
    float best=0;
    gather(w,x-r,z-r,x+r,z+r,tide::sea(x,z)-152,tide::sea(x,z)+715,x,z);
    for(int i=0;i<w.cands;++i) {
        float nx,nz;
        const auto& c=w.cand[i];
        if(c.soft) continue;
        float q=walls::sunk(c.o,0,0,r,walls::kHidden,nx,nz);
        if(q>best) { best=q; dx=q*nx; dz=q*nz; }
    }
    // SURF also has vertical edges without a wall, e.g. the ends of quays.
    for(int i=int(floorf((x-r)/256));i<=int((x+r)/256);++i)
        for(int j=int(floorf((z-r)/256));j<=int((z+r)/256);++j) {
            const int m=surface(w,i,j);
            if(wet(m) || (m&32)) continue;
            float a=256.f*i,b=256.f*j;
            if(w.beach.covers(a+128,b+128) && bed(w,a+128,b+128)<tide::sea(a,b)+420) continue;
            float u=x-std::clamp(x,a,a+256),v=z-std::clamp(z,b,b+256);
            float d=hypotf(u,v);
            if(r-d>best) {
                best=r-d;
                dx=d>.01f ? u*best/d : (x<a+128?-r:r);
                dz=d>.01f ? v*best/d : 0;
            }
        }
    return best>0;
}
