// Called from hook.cpp. Use the plan's exposed edges and the same exclusions
// as fixed rays. The visitor only scores edges, never takes the lock again.
void hook_edges(float x, float y, float z, float d, void* user,
                void (*edge)(void*,float,float,float,float,float,float,float,int,int,bool)) {
    const std::lock_guard<std::mutex> hold(g_gate);
    if (!g) return;
    World& w=*g;
    const auto& plan=w.plan;
    for (const auto& o:w.machinery) {
        if (fabsf(o.high-y)>d) continue;
        for (int j=0;j<o.n;++j) {
            int k=(j+1)%o.n;
            edge(user,o.x[j],o.z[j],o.x[k],o.z[k],o.high,o.nx[j],o.nz[j],o.matter,o.index,true);
        }
    }
    plan.look(x-d,z-d,x+d,z+d,y-d,y+d,[&](uint32_t i) {
        const Piece& p=plan.piece[i];
        if (y>w.buried_low && y<w.buried_high && (p.high>w.buried_high || p.high<w.buried_low)) return;
        if (p.kind==GROUND || p.high>y+d || p.high<y-d || p.high-p.low<40) return;
        if (p.kind==PROP) {
            int s=w.slot_of[size_t(p.index)];
            if (row_of(w,p.index).kind==LOOSE || (s>=0 && w.slot[s].moved)) return;
        }
        if (p.n==1) {
            const auto& a=plan.corner[p.first];
            float dx=x-a.x,dz=z-a.z,l=hypotf(dx,dz);
            if (l<1 || p.r<20) return;
            dx/=l; dz/=l;
            float u=a.x+p.r*dx,v=a.z+p.r*dz;
            edge(user,u,v,u,v,p.high,dx,dz,p.matter,p.index,false);
            return;
        }
        for (int j=0;j<p.n;++j) {
            const auto& a=plan.corner[p.first+j];
            const auto& b=plan.corner[p.first+(j+1)%p.n];
            if (a.cover>=p.high || (x-a.x)*a.nx+(z-a.z)*a.nz<0) continue;
            edge(user,a.x,a.z,b.x,b.z,p.high,a.nx,a.nz,p.matter,p.index,p.kind==BUILDING ||
                (p.x1-p.x0>230 && p.z1-p.z0>230));
        }
    });
}
