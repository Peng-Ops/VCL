#version 410 core
layout(location=0) in vec3 a_Position;
layout(location=1) in vec3 a_Normal;
layout(location=2) in vec2 a_TexCoord;
out vec3 v_Position;
out vec3 v_Normal;
out vec2 v_TexCoord;
out vec4 v_Shadow;
flat out float v_Motion;
flat out uint v_Pigment;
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
    if(u_Detail==12 && u_Scene==4 && a_TexCoord.x==2.) p.x+=26.*sin(.19*u_Time);
    if(u_Detail==12 && u_Scene==2 && a_TexCoord.x>=5.) {
        float phase=a_TexCoord.x*2.4;
        p.y+=.084*sin(1.2*u_Time+phase)+.032*sin(2.*u_Time+phase);
    }
    if(u_Detail==10) {
        float gust=sin(.44*p.x+.72*p.z+1.57*u_Time)+.43*sin(1.28*p.x-.54*p.z+2.1*u_Time);
        p.xz+=a_TexCoord.x*gust*(u_Scene==0?.105:.045)*vec2(1.,.39);
    }
    return p;
}
void main() {
    v_Motion=u_Detail==10 ? .17 : 0.;
    if(u_Detail==2 && a_Position.z>3.36) v_Motion=.33;
    if(u_Detail==12 && u_Scene==4 && a_TexCoord.x==2.) v_Motion=.67;
    if(u_Detail==12 && u_Scene==2 && a_TexCoord.x>=5.) v_Motion=.17;
    // Pack the per-face tag with the color. A perspective-interpolated
    // floating tag can miss exact equality, leaving holes in lit windows.
    v_Pigment=u_Detail==12 ? (uint(a_TexCoord.x)<<24) | uint(a_TexCoord.y) : 0u;
    v_Position=animate(a_Position);
    v_Normal=a_Normal;
    if(u_Detail==2 && a_Position.z>3.36) v_Normal.xy=spin()*v_Normal.xy;
    if(u_Detail==11) {
        float phase=a_TexCoord.x;
        float t=u_Time*(.073+.04*phase)+phase;
        float a=phase*92.+t*31.;
        vec2 corner=a_Normal.xy;
        v_Position+=vec3(1.46*sin(a*.28),a_TexCoord.y*(1.-fract(t)),1.23*cos(a*.39));
        v_Position+=vec3(corner.x*cos(a),corner.y,corner.x*sin(a));
        v_Normal=normalize(vec3(-sin(a),.7,cos(a)));
        v_Motion=.17;
    }
    v_TexCoord=a_TexCoord;
    v_Shadow=u_LightMatrix*vec4(v_Position,1);
    gl_Position=u_VP*vec4(v_Position,1);
}
