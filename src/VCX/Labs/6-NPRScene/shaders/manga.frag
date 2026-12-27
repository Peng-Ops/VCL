#version 410 core
in vec2 v_NDC;
layout(location=0) out vec4 f_Color;
uniform sampler2D u_Source, u_Depth, u_Normal;
uniform vec2 u_Clip;
uniform float u_ToneSize, u_Ink, u_Hatching;

float linearDepth(ivec2 p) {
    float z=texelFetch(u_Depth,p,0).r;
    return u_Clip.x*u_Clip.y/max(u_Clip.y-u_Clip.y*z+u_Clip.x*z,1e-5);
}

void main() {
    ivec2 p=ivec2(gl_FragCoord.xy);
    ivec2 size=textureSize(u_Source,0);
    vec3 source=texelFetch(u_Source,p,0).rgb;
    float luma=dot(source,vec3(.2126,.7152,.0722));

    float depth=linearDepth(p);
    vec3 normal=texelFetch(u_Normal,p,0).rgb*2.-1.;
    float edge=0.;
    int radius=max(1,int(round(float(size.y)/1050.)));
    ivec2 offsets[4]=ivec2[4](ivec2(1,0),ivec2(-1,0),ivec2(0,1),ivec2(0,-1));
    for(int i=0;i<4;i++) {
        ivec2 q=clamp(p+radius*offsets[i],ivec2(0),size-1);
        float otherDepth=linearDepth(q);
        float relative=max(0.,(otherDepth-depth)/max(depth,.001));
        float depthLine=smoothstep(.025,.105,relative);
        vec3 otherNormal=texelFetch(u_Normal,q,0).rgb*2.-1.;
        float crease=smoothstep(.48,1.12,length(normal-otherNormal));
        crease*=1.-smoothstep(.012,.065,abs(otherDepth-depth)/max(depth,.001));
        edge=max(edge,max(depthLine,.72*crease));
    }
    edge*=exp(-depth*.0065)*float(depth<u_Clip.y*.999);

    // Black-and-white manga. Use clean gray value bands, then add sparse
    // diagonal hatching only in darker regions. The pattern is screen-fixed,
    // so it does not crawl when the camera moves.
    float level=luma<.22 ? .22 : luma<.48 ? .48 : luma<.74 ? .74 : 1.;
    float darkness=1.-level;
    vec2 screen=gl_FragCoord.xy/max(u_ToneSize,.1);
    float hatchA=smoothstep(.94,.995,abs(sin((screen.x+screen.y)*.19)));
    float hatchB=smoothstep(.95,.998,abs(sin((screen.x-screen.y)*.14)));
    float hatching=max(hatchA,hatchB)*smoothstep(.08,.78,darkness)*.18*u_Hatching;
    float gray=clamp(level-hatching,0.,1.);
    gray*=1.-clamp(edge*u_Ink*1.45,0.,.92);
    f_Color=vec4(vec3(gray),1.);
}
