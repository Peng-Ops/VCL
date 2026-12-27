#version 410 core
layout(location=0) out vec4 f_Color;
uniform sampler2D u_Source, u_Depth, u_Normal;
uniform vec2 u_Clip;
uniform float u_Outline, u_Mix;

float depthAt(ivec2 p) {
    float z=texelFetch(u_Depth,p,0).x;
    return u_Clip.x*u_Clip.y/mix(u_Clip.y,u_Clip.x,z);
}

void main() {
    ivec2 p=ivec2(gl_FragCoord.xy), size=textureSize(u_Source,0);
    vec3 c=texelFetch(u_Source,p,0).rgb;
    float depth=depthAt(p);
    int radius=max(1,int(round(float(size.y)/980.)));
    ivec2 offsets[4]=ivec2[4](ivec2(1,0),ivec2(-1,0),ivec2(0,1),ivec2(0,-1));
    float edge=0.;
    vec3 n=texelFetch(u_Normal,p,0).rgb*2.-1.;
    for(int i=0;i<4;i++) {
        ivec2 q=clamp(p+radius*offsets[i],ivec2(0),size-1);
        // Ink on the nearer side only, with weaker lines in the distance.
        float relativeDepth=max(0.,(depthAt(q)-depth)/max(depth,.001));
        float depthAA=max(fwidth(relativeDepth),.0015);
        edge=max(edge,smoothstep(.035-depthAA,.14+depthAA,relativeDepth));
        vec3 neighbor=texelFetch(u_Normal,q,0).rgb*2.-1.;
        float crease=smoothstep(.55,1.28,length(n-neighbor));
        edge=max(edge,.62*crease*(1.-smoothstep(.01,.06,abs(depthAt(q)-depth)/depth)));
    }
    vec3 graded=mix(vec3(dot(c,vec3(.25,.63,.12))),c,1.16);
    c=mix(c,graded,u_Mix);
    c=mix(c,c*.31+vec3(.042,.052,.105),edge*u_Outline*exp(-depth*.009)*float(depth<u_Clip.y*.999));
    f_Color=vec4(c,1.);
}
