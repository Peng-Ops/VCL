#version 410 core
layout(location=0) in vec3 a_Position;
layout(location=1) in vec3 a_Normal;
layout(location=2) in vec2 a_TexCoord;
out vec3 v_Position;
out vec3 v_Normal;
out vec2 v_TexCoord;
out vec4 v_Shadow;
flat out float v_Motion;
uniform mat4 u_VP;
uniform mat4 u_LightMatrix;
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
void main() {
    v_Motion=0.;
    if(u_Detail==2 && a_Position.z>3.36) v_Motion=.33;
    if(u_Detail==0 && u_Scene==4 && a_TexCoord.x==2.) v_Motion=.67;
    v_Position=animate(a_Position);
    v_Normal=a_Normal;
    if(u_Detail==2 && a_Position.z>3.36) v_Normal.xy=spin()*v_Normal.xy;
    v_TexCoord=a_TexCoord;
    v_Shadow=u_LightMatrix*vec4(v_Position,1);
    gl_Position=u_VP*vec4(v_Position,1);
}
