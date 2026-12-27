#version 410 core
layout(location=0) out vec4 f_Color;
uniform sampler2D u_Source, u_Wash, u_Flow;
uniform float u_Size, u_Mix;
uniform bool u_Night;

vec3 seed(vec2 p) {
    vec3 q=fract(p.xyx*vec3(.1031,.1030,.0973));
    q+=dot(q,q.yxz+33.33);
    return fract((q.xxy+q.yzz)*q.zyx);
}

vec3 pigment(vec3 c) {
    // Keep the source hue and value. Oil-paint variation comes from layered
    // opaque marks and subtle pigment temperature, rather than a Monet palette.
    float value=dot(c,vec3(.26,.61,.13));
    vec3 shade=u_Night ? vec3(.035,.025,.09) : vec3(.025,.035,.055);
    vec3 light=u_Night ? vec3(.10,.055,.015) : vec3(.075,.045,.018);
    float darken=1.-smoothstep(.08,.62,value);
    float lighten=smoothstep(.58,.98,value);
    return c*(1.-.10*darken)+shade*darken+light*lighten;
}

void main() {
    ivec2 size=textureSize(u_Source,0);
    vec2 p=gl_FragCoord.xy;
    // Source alpha stores water coverage following MSAA resolve.
    vec4 src=texelFetch(u_Source,ivec2(p),0);
    float water=1.-src.a;
    vec2 pitch=max(u_Size, .32)*mix(vec2(8.,4.4),vec2(14.,3.2),water);
    // Naturalistic oil strokes follow image structure with modest local variation.
    vec2 uv=p/vec2(size);
    float wind=.13*sin(19.*uv.x+12.*uv.y)+.11*cos(28.*uv.y-6.*uv.x);
    vec4 field=texture(u_Flow,uv);
    vec2 t=field.rg*2.-1.;
    float angle=.5*atan(t.y,t.x);
    float turn=angle-wind;
    wind+=.5*atan(sin(2.*turn),cos(2.*turn))*smoothstep(.10,.72,field.b);
    vec3 wash=texture(u_Wash,uv).rgb;
    vec2 grid=p/pitch;
    vec3 sum=vec3(0);
    float total=0.;
    // Two scales of broken color, with independent warm and cool flecks.
    for(int layer=0;layer<2;layer++) {
        float scale=layer==0 ? 1.85 : 1.;
        vec2 g=grid/scale;
        vec2 origin=floor(g);
        for(int j=-1;j<=1;j++) for(int i=-1;i<=1;i++) {
            vec2 cell=origin+vec2(i,j);
            vec3 s=seed(cell+float(layer)*47.);
            vec2 q=cell+.13+.74*s.xy;
            float a=(.19+wind+.83*(s.z-.5))*(1.-water);
            vec2 local=mat2(cos(a),-sin(a),sin(a),cos(a))*(g-q);
            local.y+=.11*sin(local.x*4.+s.z*6.);
            float r=dot(local*local,vec2(.67,2.4));
            float coverage=1.-smoothstep(.29,1.,r);
            if(coverage<=0.) continue;
            vec2 halfPixel=.5/vec2(textureSize(u_Wash,0));
            vec4 dab=textureLod(u_Source,clamp(q*pitch*scale/vec2(size),halfPixel,1.-halfPixel),0.);
            vec3 diff=src.rgb-dab.rgb;
            float weight=coverage/(1.+5.*dot(diff,diff)+3.*abs(src.a-dab.a));
            weight*=layer==0 ? 1. : .28+field.a;
            vec3 c=pigment(dab.rgb);
            c+=(.35+.35*field.a)*(s.x-.5)*vec3(.075,.045,-.055)+(s.y-.5)*vec3(.035,.045,.035);
            float bristle=sin(32.*local.y+s.x*9.)*.5+.5;
            c+=.022*(bristle-.5)+.018*(s.z-.5);
            c+=water*smoothstep(.80,.98,s.z)*vec3(.14,.11,.065);
            sum+=weight*c;
            total+=weight;
        }
    }
    // Preserve small lights and thin rails without putting fine grain everywhere.
    vec3 oil=(sum+.48*pigment(wash))/(total+.48);
    oil=mix(oil,pigment(src.rgb),.18*field.a+.33*smoothstep(.18,.6,length(src.rgb-wash)));
    oil+=.023*(seed(floor(p)).z-.5);
    f_Color=vec4(mix(src.rgb,oil,u_Mix),1.);
}
