#version 410 core
in vec2 v_NDC;
layout(location=0) out vec4 f_Color;
uniform sampler2D u_Source, u_Depth, u_Normal, u_History;
uniform mat4 u_InverseVP, u_PreviousVP;
uniform vec3 u_EyeDelta;
uniform vec2 u_Times;
uniform bool u_Valid;

// Store log view distance in the history alpha channel for disocclusion tests.
float encode(float z) { return log2(1.+max(z,0.))*.1; }
void main() {
    vec2 uv=v_NDC*.5+.5;
    float depth=texture(u_Depth,uv).r;
    vec4 world=u_InverseVP*vec4(v_NDC,depth*2.-1.,1.);
    vec3 p=world.xyz/world.w;
    vec3 c=texture(u_Source,uv).rgb;
    f_Color=vec4(c,encode(1./world.w));
    if(!u_Valid) return;
    // Alpha identifies rigid motion groups. Reject partially covered pixels.
    float tag=texture(u_Normal,uv).a;
    if(depth>=1.) p+=u_EyeDelta;
    else if(abs(tag-.33)<.04) {
        float a=.36*(u_Times.y-u_Times.x);
        p.xy=mat2(cos(a),sin(a),-sin(a),cos(a))*(p.xy-vec2(0,9))+vec2(0,9);
    } else if(abs(tag-.67)<.04) {
        p.x+=26.*(sin(.19*u_Times.y)-sin(.19*u_Times.x));
    } else if(tag>.04 && tag<.96) return;
    vec4 prev=u_PreviousVP*vec4(p,1);
    if(prev.w<=0.) return;
    vec2 motion=uv-(prev.xy/prev.w*.5+.5);
    vec2 oldUV=uv-motion;
    if(any(greaterThan(abs(oldUV-.5),vec2(.5)))) return;
    vec4 old=textureLod(u_History,oldUV,0.);
    if(abs(old.a-encode(prev.w))>.008) return;
    vec2 px=1./vec2(textureSize(u_Source,0));
    vec3 lo=c,hi=c;
    for(int i=0;i<4;i++) {
        vec2 axis=i<2 ? vec2(1,0) : vec2(0,1);
        float signOffset=(i%2==0) ? -1. : 1.;
        vec3 v=textureLod(u_Source,uv+axis*signOffset*px,0.).rgb;
        lo=min(lo,v);
        hi=max(hi,v);
    }
    float trust=(tag>.96 ? .32 : .79)*exp(-4.*length(motion));
    trust*=1.-smoothstep(.16,.52,length(old.rgb-c));
    f_Color.rgb=mix(c,clamp(old.rgb,lo-.025,hi+.025),trust);
}
