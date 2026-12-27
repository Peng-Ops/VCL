#version 410 core
in vec2 v_NDC;
layout(location=0) out vec4 f_Color;
uniform sampler2D u_Source, u_Depth, u_Normal;
uniform mat4 u_InverseVP;
uniform float u_Amount, u_Scale;

vec4 reconstruct(vec2 uv) {
    vec4 p=u_InverseVP*vec4(uv*2.-1.,textureLod(u_Depth,uv,0.).r*2.-1.,1.);
    return vec4(p.xyz,1.)/p.w;
}
void main() {
    vec2 uv=v_NDC*.5+.5;
    f_Color=texelFetch(u_Source,ivec2(gl_FragCoord.xy),0);
    if(u_Amount<=0. || texture(u_Depth,uv).r>=1.) return;
    vec4 p=reconstruct(uv);
    vec3 n=texture(u_Normal,uv).xyz*2.-1.;
    vec2 size=vec2(textureSize(u_Depth,0));
    float radius=clamp(.65*u_Scale*size.y/p.w,2.,42.);
    float sum=0.;
    vec2 dir=vec2(1,0);
    for(int i=0;i<8;++i) {
        dir=mat2(-.73737,.67549,-.67549,-.73737)*dir;
        vec3 d=reconstruct(uv+dir*(radius*(float(i)+.5)/8.)/size).xyz-p.xyz;
        float dist=length(d);
        sum+=max(0.,dot(n,d)/max(.001,dist)-.13)*(1.-smoothstep(.1,1.65,dist));
    }
    f_Color.rgb*=1.-u_Amount*min(.42,sum*.19);
}
