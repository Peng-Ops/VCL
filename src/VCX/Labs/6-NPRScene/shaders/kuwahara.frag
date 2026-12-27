#version 410 core
in vec2 v_NDC;
layout(location=0) out vec4 f_Wash;
uniform sampler2D u_Source, u_Flow;
uniform float u_Radius;

void main() {
    vec2 uv=v_NDC*.5+.5;
    vec2 pixel=1./vec2(textureSize(u_Source,0));
    vec4 center=texture(u_Source,uv);
    vec4 field=texelFetch(u_Flow,ivec2(gl_FragCoord.xy),0);
    vec2 t=field.rg*2.-1.;
    float angle=.5*atan(t.y,t.x);
    vec2 axis=vec2(cos(angle),sin(angle));
    float stretch=1.+.95*field.b;
    mat2 ellipse=mat2(axis*stretch,vec2(-axis.y,axis.x)/stretch);
    float radius=max(2.,5.6*u_Radius);
    vec3 sum=vec3(0);
    float weight=0.;
    // Eight overlapping sectors. Suppress sectors spanning a color boundary.
    const mat2 rotate45=mat2(.707107,.707107,-.707107,.707107);
    vec2 dir=vec2(1,0);
    for(int i=0;i<8;i++) {
        vec3 avg=center.rgb, moment=avg*avg;
        float mass=1.;
        vec2 n=vec2(-dir.y,dir.x);
        // Two radial taps plus the center keep sector variance edge-aware at
        // roughly half the texture traffic of the five-tap version.
        for(int k=0;k<2;k++) {
            vec2 o=(k==0 ? .48*dir : .92*dir)+.12*n*(k==0 ? 1. : -1.);
            vec2 q=uv+pixel*radius*(ellipse*o);
            vec4 c=textureLod(u_Source,clamp(q,.5*pixel,1.-.5*pixel),0.);
            float w=(1.-.55*dot(o,o))*(1.-abs(center.a-c.a));
            avg+=w*c.rgb;
            moment+=w*c.rgb*c.rgb;
            mass+=w;
        }
        avg/=mass;
        float variance=max(0.,dot(moment/mass-avg*avg,vec3(.33333)));
        float w=1./(1.+pow(variance*420.,2.));
        sum+=w*avg;
        weight+=w;
        dir=rotate45*dir;
    }
    f_Wash=vec4(sum/max(weight,1e-8),center.a);
}
