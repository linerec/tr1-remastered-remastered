// The rain may already have copied the depth. On a clear day or on the
// downs alone borrow its target without changing the mirror for next time.
void shine_torch(const View& v, const Keep& keep, const FrameBlock& b, const double* cam, bool copied, bool sample=false) {
    if (!st.p_torch || st.was_never || keep.view[2]<16 || keep.view[3]<16) return;
    const auto beam = sample ? account::sample_beam() : torch::read(); // JOY counter
    const bool inside = beam.inside || under_town;
    const float day = inside || v.under ? 0.f : 1-v.night;
    const float power = beam.source[3]*(1-(sample?.64f:.9985f)*day);
    if (power<=0 || !v.proj[0] || !v.proj[5] || !v.proj[11]) return;
    card::part(card::Fill);
    if (!copied) keep_picture(GLuint(keep.fb),keep.view,b,cam,true);
    if (!st.was[1] || st.was_never) return;
    if (!copied) {
        const int* r = keep.view;
        gl.BlitNamedFramebuffer(GLuint(keep.fb),st.was_fb[0],r[0],r[1],r[0]+r[2],r[1]+r[3],0,0,r[2]/2,r[3]/2,0x4000,0x2601);
    }
    constexpr float m = torch::metre;
    float axes[3][4] = {}, bulb[4] = {0,0,0,power};
    const float* p = v.proj;
    for (int k=0; k<3; ++k) {
        axes[0][k] = v.rows[k]/p[0];
        axes[1][k] = v.rows[4+k]/p[5];
        axes[2][k] = (v.rows[8+k]-axes[0][k]*p[8]-axes[1][k]*p[9])/p[11];
        bulb[k] = (beam.source[k]-v.rows[4*k+3])/m;
    }
    const float lens[] = {float(keep.view[0]),float(keep.view[1]),p[10]/p[11],p[14]/m};
    const float axis[] = {beam.way[0],beam.way[1],beam.way[2],beam.way[3]/m};
    const float wall[] = {beam.wall[0],beam.wall[1],beam.wall[2],beam.wall[3]/m};
    const float air[] = {v.under ? .055f : inside ? .022f : .0006f+.066f*v.fog+.029f*v.rain+.014f*v.snow,
                         inside || v.under ? 0.f : v.wet,v.under ? 1-dive_depth(cam) : 0.f,float(copied)}; // JOY dive
    gl.BindVertexArray(st.vao[2]);
    for (GLuint i=0; i<2; ++i) { gl.BindTextureUnit(81+i,st.was[i]); gl.BindSampler(81+i,0); }
    gl.UseProgram(st.p_torch);
    gl.ProgramUniform1i(st.p_torch,9,int(beam.halogen));
    gl.ProgramUniform4fv(st.p_torch,0,3,axes[0]);
    gl.ProgramUniform4fv(st.p_torch,3,1,lens);
    gl.ProgramUniform4fv(st.p_torch,4,1,bulb);
    gl.ProgramUniform4fv(st.p_torch,5,1,axis);
    gl.ProgramUniform4fv(st.p_torch,6,1,wall);
    gl.ProgramUniform4fv(st.p_torch,7,1,air);
    float q[4] = {};
    for (int i=0;i<3;++i) for (int k=0;k<3;++k) q[i]+=v.rows[4*i+k]*bulb[k];
    const float w=p[11]*q[2];
    const float clip[] = {.5f*(p[0]*q[0]+p[8]*q[2]+w),.5f*(p[5]*q[1]+p[9]*q[2]+w),w,
                          b.coast[0][2]>1.5f ? (5120.f-v.rows[7])/m : 1000.f};
    gl.ProgramUniform4fv(st.p_torch,8,1,clip);
    gl.Disable(DEPTH); gl.Disable(CULL); gl.DepthMask(0);
    gl.Enable(BLEND); gl.BlendFuncSeparate(1,1,0,1);
    gl.DrawArraysInstanced(TRIS,0,3,1);
    gl.Disable(BLEND); gl.DepthMask(1); gl.Enable(DEPTH);
}
