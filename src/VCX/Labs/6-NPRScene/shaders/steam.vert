#version 410 core
// The same unit triangle as the sky. Each instance covers one camera-facing
// puff, oldest first. Locate its origin on the train's path at emission time.
layout(location=0) in vec2 a_Position;
uniform mat4 u_VP;
uniform vec2 u_Scale;
uniform float u_Time;
out vec2 v_Local;
flat out float v_Fade;
flat out vec2 v_Drift;

void main() {
    const float interval=.1;
    float age=(31.-float(gl_InstanceID))*interval+mod(u_Time,interval);
    float birth=u_Time-age;
    float seed=sin(4.37*birth);
    // Newly emitted steam retains some of the locomotive's velocity.
    float x=15.94+26.*sin(.19*birth)+1.23*cos(.19*birth)*(1.-exp(-4.*age));
    vec3 center=vec3(x-1.15*age,17.08+2.27*age,0.);
    center+=age*vec3(.17*seed,.13*cos(5.*birth),.26*sin(birth*3.1));
    float radius=.38+age*(.76+.08*seed);
    v_Local=a_Position;
    v_Drift=vec2(9.5*birth,3.4*birth-.45*age);
    gl_Position=u_VP*vec4(center,1.);
    gl_Position.xy+=a_Position*radius*u_Scale;
    v_Fade=smoothstep(0.,.07,age)*(1.-smoothstep(.6,3.24,age))*smoothstep(.1,2.,gl_Position.w);
}
