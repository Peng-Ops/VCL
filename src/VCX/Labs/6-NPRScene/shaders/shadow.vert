#version 410 core
layout(location=0) in vec3 a_Position;
uniform mat4 u_LightMatrix;
layout(location=2) in vec2 a_TexCoord;
uniform int u_Scene;
uniform int u_Detail;
uniform float u_Time;
mat2 spin() {
    float t=u_Time*.36;
    return mat2(cos(t),sin(t),-sin(t),cos(t));
}
vec3 animate(vec3 p) {
    if(u_Detail==2 && a_Position.z>3.36) p.xy=spin()*(p.xy-vec2(0,9.0))+vec2(0,9.0);
    if(u_Detail==0 && u_Scene==4 && a_TexCoord.x==2.) p.x+=26.*sin(.19*u_Time);
    return p;
}
void main() { gl_Position=u_LightMatrix*vec4(animate(a_Position),1); }
