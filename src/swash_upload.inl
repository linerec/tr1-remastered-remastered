// Do the format conversion on the card. Some drivers stage two
// TextureSubImage calls on the calling thread even with a mapped buffer.
R"GLSL(#version 450 core
layout(local_size_x=16,local_size_y=8) in;
layout(std430,binding=14) readonly buffer Upload { uint pixel[]; };
layout(binding=4,rgba16) writeonly uniform image2DArray depthField;
layout(binding=5,rgba8) writeonly uniform image2DArray skinField;
layout(location=0) uniform uvec2 from;
void main() {
    ivec2 p=ivec2(gl_GlobalInvocationID.xy);
    uint i=uint(p.y*288+p.x);
    uint a=from.x+2u*i;
    vec4 w=vec4(unpackUnorm2x16(pixel[a]),unpackUnorm2x16(pixel[a+1u]));
    vec4 s=unpackUnorm4x8(pixel[from.x+2u*288u*832u+i]);
    ivec3 dest=ivec3(p,int(from.y+gl_GlobalInvocationID.z));
    imageStore(depthField,dest,w);
    imageStore(skinField,dest,s);
}
)GLSL"
