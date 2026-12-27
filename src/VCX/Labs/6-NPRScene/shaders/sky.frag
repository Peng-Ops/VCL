#version 410 core
in vec2 v_NDC;
layout(location=0) out vec4 f_Color;
uniform mat4 u_InverseVP;
uniform vec3 u_Eye;
uniform vec3 u_Sun;
uniform float u_Time;
uniform float u_Paint;
uniform float u_Toon;
uniform int u_Scene;
uniform bool u_Clouds;
uniform float u_Exposure;
layout(location=1) out vec4 f_Normal;
float hash(vec2 p) {
    vec3 p3=fract(vec3(p.xyx)*.1031);
    p3+=dot(p3,p3.yzx+33.33);
    return fract((p3.x+p3.y)*p3.z);
}
float noise(vec2 p) {
    vec2 i=floor(p),f=fract(p); f=f*f*(3-2*f);
    float a=hash(i),b=hash(i+vec2(1,0)),c=hash(i+vec2(0,1)),d=hash(i+vec2(1,1));
    return mix(a,b,f.x)+(c-a)*f.y*(1-f.x)+(d-b)*f.x*f.y;
}
float fbm(vec2 p) {
    float v=0,a=.5;
    for(int i=0;i<5;++i) { v+=a*noise(p);p=p*2.03+17.1;a*=.5; }
    return v;
}
float volumeNoise(vec3 p) {
    vec2 offset=vec2(37,17)*floor(p.y);
    return mix(noise(p.xz+offset),noise(p.xz+offset+vec2(37,17)),smoothstep(0.,1.,fract(p.y)));
}
vec3 marchClouds(vec3 sky,vec3 ray) {
    if(ray.y<.035) return sky;
    vec3 sum=vec3(0);
    float transmission=1.;
    float stepSize=3./ray.y;
    for(int i=0;i<10;i++) {
        float t=(float(i)+.5)*.1;
        vec3 p=(u_Eye+ray*((95.-u_Eye.y)/ray.y+stepSize*(float(i)+.5)))*.019;
        p.x+=u_Time*.006;
        float density=.67*volumeNoise(p)+.23*volumeNoise(p*2.5)+.1*volumeNoise(p*6.);
        density=smoothstep(.47,.71,density-.56*pow(abs(t-.5),2.));
        if(density<.01) continue;
        float lit=clamp(.42+.52*t+1.3*(volumeNoise(p)-volumeNoise(p+.22*u_Sun)),0.,1.);
        lit=mix(lit,smoothstep(.55,.63,lit),u_Toon);
        vec3 tint=mix(vec3(.59,.68,.84),vec3(1.,.97,.86),lit);
        if(u_Scene==3) tint*=vec3(.22,.31,.51);
        float alpha=1.-exp(-density*stepSize*.092);
        sum+=transmission*alpha*tint;
        transmission*=1.-alpha;
        if(transmission<.03) break;
    }
    float fade=smoothstep(.035,.18,ray.y)*(1.-smoothstep(76.,95.,u_Eye.y));
    return mix(sky,sum+sky*transmission,fade*(1.-.57*u_Paint)*(u_Scene==3?.48:.9));
}
void main() {
    f_Normal=vec4(.5,.5,.5,0);
    vec4 world=u_InverseVP*vec4(v_NDC,1,1);
    vec3 ray=normalize(world.xyz/world.w-u_Eye);
    float h=max(ray.y,0);
    vec3 color=mix(vec3(.82,.90,.88),vec3(.25,.55,.82),pow(h,.48));
    if(u_Scene==0 || u_Scene==4)
        color=mix(vec3(1,.78,.56),vec3(.19,.46,.79),pow(h,.65));
    if(u_Scene==1) color=mix(vec3(1,.88,.89),vec3(.37,.7,.94),pow(h,.6));
    float sun=max(dot(ray,u_Sun),0);
    color+=vec3(1,.76,.39)*pow(sun,80)*.22;
    color+=vec3(1,.84,.55)*pow(sun,1800)*2.5;
    color=mix(color,vec3(1,.96,.79),smoothstep(.9992,.9997,sun));
    if(ray.y>.015) {
        vec2 p=ray.xz/(ray.y+.14)*1.6+vec2(u_Time*.004,0);
        float density=fbm(p);
        float clouds=smoothstep(.47,.67,density)*smoothstep(.015,.18,ray.y);
        color=mix(color,mix(vec3(.75,.81,.83),vec3(1,.98,.91),smoothstep(.45,.72,density)),clouds*.9);
    }
    if(u_Scene==3) {
        color=mix(vec3(.26,.37,.61),vec3(.018,.042,.17),pow(h,.48))+color*.075;
        vec2 st=vec2(atan(ray.z,ray.x),asin(ray.y))*42.;
        vec2 cell=floor(st);
        float lum=hash(cell);
        vec2 delta=fract(st)-.2-.6*vec2(hash(cell+12.),hash(cell+36.));
        float star=(1.-smoothstep(.0,.045+.05*lum,length(delta)))*step(.81,lum);
        color+=star*smoothstep(.01,.13,h)*(.85+.15*sin(3.*u_Time+lum*180.));
        float d=distance(ray,normalize(vec3(-.04,.27,-1)));
        color+=vec3(1,.81,.39)*(.4*exp(-13.*d)+1.-smoothstep(.044,.046,d));
    }
    if(u_Toon>0. && u_Scene!=3) {
        vec3 sky=mix(vec3(.79,.94,1.),vec3(.035,.41,.89),pow(h,.58));
        if(u_Scene==0 || u_Scene==4)
            sky=mix(sky,vec3(1.,.79,.52),.82*exp(-h*6.));
        vec2 pos=ray.xz/(h+.21)*1.32+vec2(u_Time*.004,0);
        float cloud=fbm(pos);
        vec3 puff=mix(vec3(.67,.81,1.),vec3(1.,.99,.95),smoothstep(.57,.593,cloud));
        sky=mix(sky,puff,smoothstep(.505,.53,cloud)*smoothstep(.015,.135,h));
        color=mix(color,sky+vec3(1.,.93,.74)*pow(sun,90.),.88*u_Toon);
    }
    if (u_Paint > 0.) {
        // Warp a cylindrical sky chart around two vortices in each sector.
        vec2 p=vec2(atan(ray.x,-ray.z),asin(clamp(ray.y,-1.,1.)));
        float sector=6.2831853/4.;
        vec2 q=vec2(mod(p.x+1.05,sector)-.55,p.y-.215);
        vec2 w=p;
        bool night=u_Scene==3;
        float curl=night ? 1. : .76;
        for(int i=0;i<2;i++) {
            vec2 d=q-(i==0 ? vec2(0) : vec2(.34,-.09));
            float a=i==0 ? 5.8*exp(-dot(d,d)*30.) : -4.*exp(-dot(d,d)*93.);
            a*=curl*(1.-smoothstep(.36,.53,length(d)));
            w+=mat2(cos(a),sin(a),-sin(a),cos(a))*d-d;
        }
        // Evaluate textures on a continuous projection across sector and longitude seams.
        vec2 chart=vec2(sin(w.x),cos(w.x));
        float cloud=noise(chart*5.+vec2(w.y*6.,-w.y*4.));
        float band=w.y+.030*sin(13.*w.x+4.*w.y)+.014*sin(25.*w.x)+.047*cloud;
        float streak=noise(chart*10.+vec2(band*87.,band*54.));
        float crest=.5+.5*cos(band*38.+1.4*sin(9.*w.x));
        float v=.37*crest+.33*streak+.30*cloud;
        vec3 oil=mix(vec3(.025,.27,.63),vec3(1.,.98,.76),smoothstep(.13,.82,v));
        oil=mix(oil,vec3(1.,.84,.4),.8*exp(-h*8.));
        oil=mix(oil,color,.24);
        if(u_Scene==3) {
            oil=mix(vec3(.018,.055,.24),vec3(.28,.70,.93),pow(v,1.55));
            oil+=vec3(.34,.33,.12)*smoothstep(.71,.95,v);
            // Stars and moon share luminous, broken concentric halos.
            vec2 grid=p*vec2(6.3661977,6.);
            vec2 id=floor(grid);
            vec2 delta=fract(grid)-.25-.5*vec2(hash(id+8.),hash(id+19.));
            float d=length(delta)/(.57+.58*hash(id+23.));
            if(hash(id)<.55 || id.y<0.) d=9.;
            float moon=distance(ray,normalize(vec3(-.04,.27,-1.)));
            if(moon<.145) d=moon*3.1;
            float glow=exp(-5.*d)*(.84+.32*cos(68.*d+streak*3.));
            oil+=glow*vec3(1.,.86,.23);
            oil=mix(oil,vec3(1.,.79,.15)+.22*streak,1.-smoothstep(.086,.135,d));
            oil=mix(oil,vec3(1.,1.,.76),1.-smoothstep(.025,.08,d));
        }
        color=mix(color,oil,u_Paint*(1.-smoothstep(.90,1.,h)));
    }
    if(u_Clouds) color=marchClouds(color,ray);
    f_Color=vec4(color*u_Exposure,1);
}
