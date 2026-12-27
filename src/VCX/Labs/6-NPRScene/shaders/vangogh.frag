#version 410 core
layout(location=0) out vec4 f_Color;
uniform sampler2D u_Flow, u_Source;
uniform float u_Impasto;
uniform float u_Radius, u_Mix;

vec3 random3(vec2 p) {
    vec3 h=fract(p.xyx*vec3(.1031,.1030,.0973));
    h+=dot(h,h.yxz+33.33);
    return fract((h.xxy+h.yzz)*h.zyx);
}
vec4 field(vec2 uv) {
    vec2 pad=.5/vec2(textureSize(u_Flow,0));
    return textureLod(u_Flow,clamp(uv,pad,1.-pad),0.);
}
vec2 tangent(vec4 f) {
    // Invert the double angle directly. The 8-bit field cannot represent
    // (0.5,0.5) exactly, but filtering can, so give a flat patch a safe axis.
    vec2 t=f.rg*2.-1.;
    float x=clamp(t.x*inversesqrt(max(dot(t,t),1e-8)),-1.,1.);
    vec2 axis=sqrt(.5+.5*vec2(x,-x));
    return vec2(axis.x,t.y<0. ? -axis.y : axis.y);
}
vec3 paintColor(vec3 c,float edge) {
    float value=dot(c,vec3(.26,.62,.12));
    vec3 oil=mix(vec3(value),c,1.37);
    oil+=mix(vec3(-.045,.015,.095),vec3(.094,.045,-.09),value);
    return mix(oil,vec3(.022,.052,.18),edge*.25*(1.-smoothstep(.56,.96,value)));
}

vec3 layer(vec2 p,vec2 px,float pitch,vec3 center,bool fine,out float height) {
    height=0.;
    vec2 grid=p/pitch;
    vec3 sum=.16*center;
    float total=.16;
    for(int j=-2;j<=2;j++) for(int i=-2;i<=2;i++) {
        vec2 cell=floor(grid)+vec2(i,j);
        vec3 seed=random3(cell+float(fine)*37.);
        vec2 anchor=cell+.1+.8*seed.xy;
        vec2 delta=grid-anchor;
        if(dot(delta,delta)>4.41) continue;
        vec2 uv=anchor*pitch*px;
        vec4 f=field(uv);
        vec2 axis=tangent(f);
        vec2 side=vec2(-axis.y,axis.x);
        float x=dot(delta,axis);
        float y=dot(delta,side);
        if(abs(y)>1.2) continue;
        // Estimate signed curvature from a midpoint tangent on each half stroke.
        vec2 mid=tangent(field(uv+axis*(.5*x*pitch)*px));
        if(dot(mid,axis)<0.) mid=-mid;
        float bend=clamp(dot(mid,side),-.35,.35);
        y-=x*(bend+.13*(seed.x-.5));
        // Coherent regions support longer marks. Near edges, keep marks short
        // so the coarse-to-fine pass can preserve important color boundaries.
        float strokeLength=mix(1.25,2.25,smoothstep(.08,.7,f.b));
        x/=strokeLength*mix(.88,1.12,seed.y);
        float r=x*x+5.*y*y;
        if(r>=1.) continue;
        vec3 ink=paintColor(textureLod(u_Source,clamp(uv,.5*px,1.-.5*px),0.).rgb,f.a);
        vec3 diff=ink-center;
        float weight=(1.-smoothstep(.46,1.,r))/(1.+10.*dot(diff,diff));
        float ridge=sin(34.*y+2.*seed.x+.6*sin(x*6.));
        vec3 pigment=ink+(seed.z-.5)*vec3(.24,.21,.15)+.055*ridge-.058*r;
        height+=weight*(1.-r)*(.75+.25*ridge);
        sum+=weight*pigment;
        total+=weight;
    }
    height/=total;
    return sum/total;
}

void main() {
    vec2 p=gl_FragCoord.xy;
    vec2 px=1./vec2(textureSize(u_Source,0));
    vec3 base=texelFetch(u_Source,ivec2(p),0).rgb;
    float edge=field(p*px).a;
    vec3 center=paintColor(base,edge);
    float height,fineHeight;
    vec3 oil=layer(p,px,max(2.,9.2*u_Radius),center,false,height);
    float error=length(center-oil);
    float detail=smoothstep(.095,.36,error+.17*edge);
    if(detail>.01) {
        vec3 fine=layer(p,px,max(1.35,3.85*u_Radius),center,true,fineHeight);
        height=mix(height,fineHeight,detail*.88);
        oil=mix(oil,fine,detail*.88);
    }
    vec3 normal=normalize(vec3(-dFdx(height),-dFdy(height),.55));
    vec3 light=normalize(vec3(-.55,.65,.74));
    float shine=pow(max(0.,dot(normal,normalize(light+vec3(0,0,1)))),32.);
    oil+=u_Impasto*(oil*.34*(dot(normal,light)-light.z)+vec3(.15,.13,.10)*shine);
    oil+=.026*(random3(floor(p)).x-.5);
    f_Color=vec4(mix(base,oil,u_Mix),1.);
}
