float dive_depth(const double* cam) {
    const float x=(float(cam[0])-459*1024)/434, z=(float(cam[2])-72*1024)/434;
    const float down=(tide::sea(float(cam[0]),float(cam[2]))-float(cam[1]))/434;
    return std::clamp((std::min)({(down-5)*.5f,(29-fabsf(x))*.2f,(24-fabsf(z))*.2f}),0.f,1.f);
}
void dive_light(const View& v,const Keep& keep,const FrameBlock& b,const double* cam) {
    const float x=(float(cam[0])-459*1024)/434, z=(float(cam[2])-72*1024)/434;
    const float y=(float(cam[1])+2560)/434+10.8f;
    if (!st.p_dive || y>=5.8f || fabsf(x)>29 || fabsf(z)>24 || st.was_never ||
        !v.proj[0] || !v.proj[5] || !v.proj[11]) return;
    if (!st.was_there) keep_picture(GLuint(keep.fb),keep.view,b,cam,true);
    if (st.was_never || !st.was[1]) return;
    const float* p=v.proj;
    float axes[3][4]={};
    for (int k=0;k<3;++k) {
        axes[0][k]=v.rows[k]/p[0]; axes[1][k]=v.rows[4+k]/p[5];
        axes[2][k]=(v.rows[8+k]-axes[0][k]*p[8]-axes[1][k]*p[9])/p[11];
    }
    const auto torchlight=torch::read();
    const float strength=dive_depth(cam);
    const float params[][4]={{float(keep.view[0]),float(keep.view[1]),p[10]/p[11],p[14]/434},
        {x,y,z,float(v.seconds)},{strength,v.night,b.body_at[3]>0 ? dive::reflection.load() : 0.f,0}};
    const float light[][4]={{x+(torchlight.source[0]-v.rows[3])/434,y-(torchlight.source[1]-v.rows[7])/434,
                             z+(torchlight.source[2]-v.rows[11])/434,0},
                            {torchlight.way[0],-torchlight.way[1],torchlight.way[2],float(torch::burning.load())}};
    gl.BindVertexArray(st.vao[2]); gl.BindTextureUnit(82,st.was[1]); gl.BindSampler(82,0);
    gl.UseProgram(st.p_dive);
    gl.ProgramUniform4fv(st.p_dive,0,3,axes[0]);
    for (int i=0;i<3;++i) gl.ProgramUniform4fv(st.p_dive,3+i,1,params[i]);
    gl.ProgramUniform4fv(st.p_dive,6,30,b.body[0]);
    for (int i=0;i<2;++i) gl.ProgramUniform4fv(st.p_dive,36+i,1,light[i]);
    gl.Disable(DEPTH); gl.Disable(CULL); gl.DepthMask(0);
    gl.Enable(BLEND); gl.BlendFuncSeparate(1,0x88F9,0,1); // ONE, SRC1_COLOR
    gl.DrawArraysInstanced(TRIS,0,3,1);
    gl.Disable(BLEND); gl.DepthMask(1); gl.Enable(DEPTH);
}
