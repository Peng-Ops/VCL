#version 410 core
in vec3 v_Position;
in vec3 v_Normal;
in vec2 v_TexCoord;
in vec4 v_Shadow;
layout(location=0) out vec4 f_Color;
uniform sampler2D u_DiffuseMap;
uniform sampler2D u_ShadowMap;
uniform vec3 u_Eye;
uniform vec3 u_Sun;
uniform float u_Time;
uniform float u_Fog;
uniform float u_Exposure;
uniform int u_Scene;
uniform int u_Detail;
uniform sampler2D u_NormalMap;
uniform sampler2D u_PBRMap;
uniform bool u_Water;
uniform bool u_Monet;
uniform float u_Toon;
uniform bool u_HybridPBR;
uniform bool u_Realistic;
uniform float u_NPRMix, u_PBRSpecular;
uniform bool u_Shadows;
flat in float v_Motion;
layout(location=1) out vec4 f_Normal;
uniform sampler2D u_Mirror;
uniform mat4 u_MirrorVP;
uniform bool u_Soft, u_Reflect;
uniform float u_ClipBelow;

float waveNoise(vec2 p) {
    vec2 f=fract(p);
    f=f*f*(3.-2.*f);
    vec2 i=floor(p);
    vec4 h=fract(sin(dot(i,vec2(37.,113.))+vec4(0.,37.,113.,150.))*4375.54);
    return mix(mix(h.x,h.y,f.x),mix(h.z,h.w,f.x),f.y);
}

float ggxDistribution(float nDotH, float roughness) {
    float a=roughness*roughness;
    float a2=a*a;
    float d=nDotH*nDotH*(a2-1.)+1.;
    return a2/max(3.14159265*d*d,1e-5);
}
float smithSchlick(float nDotV, float roughness) {
    float k=(roughness+1.); k=k*k*.125;
    return nDotV/max(nDotV*(1.-k)+k,1e-5);
}
vec3 fresnelSchlick(float vDotH, vec3 f0) {
    return f0+(1.-f0)*pow(1.-clamp(vDotH,0.,1.),5.);
}

vec3 aces(vec3 x) {
    const mat3 A=mat3(0.59719,0.07600,0.02840, 0.35458,0.90834,0.13383, 0.04823,0.01566,0.83777);
    const mat3 B=mat3(1.60475,-0.10208,-0.00327, -0.53108,1.10813,-0.07276, -0.07367,-0.00605,1.07602);
    x=A*x; x=max(x,vec3(0)); x=(x*(x+.0245786)-.000090537)/(x*(.983729*x+.4329510)+.238081);
    return clamp(B*x,vec3(0),vec3(1));
}

float proceduralTerrainHeight(vec2 xz) {
    float x=xz.x, z=xz.y;
    float hill=sin(.12*x+.06*z)+.6*cos(.17*z);
    float edge=max(0.,length(xz)-46.);
    float rim=min(edge,20.)*(.14+.042*sin(.16*x)+.05*cos(.19*z));
    if(u_Scene==0) return hill*.65+rim;
    if(u_Scene==1) return 1.+clamp((4.-z)*.23,0.,4.)+max(0.,abs(x)-6.)*.29+rim
        -2.5*smoothstep(5.,8.,10.-abs(z-10.));
    if(u_Scene==2) return 12.+hill*.7-19.*smoothstep(5.,10.,x+3.*sin(z*.21)+.012*z*z);
    if(u_Scene==3) return 1.+hill*.35+rim+max(0.,-z-18.)*.25
        -2.8*(1.-smoothstep(3.,6.,abs(z-11.)));
    float bank=-2.+smoothstep(3.,26.,abs(x+3.*sin(z*.13)))*(16.+hill*2.)+rim;
    return mix(min(bank,12.24),bank,smoothstep(2.,5.,abs(z)));
}

vec3 proceduralTerrainNormal(vec3 p) {
    float e=.18;
    float hx=proceduralTerrainHeight(p.xz+vec2(e,0.))-proceduralTerrainHeight(p.xz-vec2(e,0.));
    float hz=proceduralTerrainHeight(p.xz+vec2(0,e))-proceduralTerrainHeight(p.xz-vec2(0,e));
    return normalize(vec3(-hx/(2.*e),1.,-hz/(2.*e)));
}

float shadow(vec3 N) {
    if (!u_Shadows) return 1;
    vec3 p=v_Shadow.xyz/v_Shadow.w*.5+.5;
    if (any(lessThan(p,vec3(0))) || any(greaterThan(p,vec3(1)))) return 1;
    float bias=max(.003*(1-dot(N,u_Sun)),.0009);
    vec2 texel=1.0/textureSize(u_ShadowMap,0);
    float visible=0;
    if(u_Soft) {
        // Orthographic blocker search: depth differences are linear.
        vec2 dir=vec2(1,0);
        mat2 spiral=mat2(-.73737,.67549,-.67549,-.73737);
        float gap=0.,count=0.;
        for(int i=0;i<9;i++) {
            float z=textureLod(u_ShadowMap,p.xy+dir*texel*sqrt(float(i))*1.6,0.).r;
            if(z<p.z-bias) { gap+=p.z-z; count+=1.; }
            dir=spiral*dir;
        }
        if(count==0.) return 1.;
        float radius=clamp(1.15+gap/count*105.,1.15,5.);
        for(int i=0;i<16;i++) {
            vec2 offset=dir*texel*radius*sqrt((float(i)+.5)/16.);
            float z=textureLod(u_ShadowMap,p.xy+offset,0.).r;
            visible+=smoothstep(-.00036,.00036,z-p.z+bias);
            dir=spiral*dir;
        }
        return visible/16.;
    }
    for (int x=-1;x<=1;++x) for (int y=-1;y<=1;++y)
        visible+=p.z-bias<=texture(u_ShadowMap,p.xy+vec2(x,y)*texel).r?1:0;
    return visible/9;
}

// Piecewise RGB ramps in linear light. Detail tags come from World::detail.
// Flat kit batches share pigments, so classify their colors at the surface.
vec3 materialRamp(vec3 albedo,float ndl,float visibility) {
    vec3 dark=vec3(.34,.43,.70), mid=vec3(1.19,1.15,1.10), high=vec3(1.58,1.46,1.30);
    vec2 cuts=vec2(.10,.71);
    bool green=albedo.g>max(albedo.r*1.07,albedo.b*1.15);
    bool pink=albedo.r>albedo.g*1.08 && albedo.b>albedo.g*.98;
    if((u_Detail==4 || u_Detail==0) && pink) {
        dark=vec3(.62,.43,.88); mid=vec3(1.18,.99,1.12); high=vec3(1.63,1.31,1.26);
        cuts=vec2(-.24,.57);
    } else if(u_Detail==3 || ((u_Detail==0 || u_Detail==5) && green)) {
        dark=vec3(.22,.48,.72); mid=vec3(1.13,1.14,.79); high=vec3(1.75,1.47,.82);
        cuts=vec2(-.14,.49);
    } else if(u_Detail==5 || (u_Detail==0 && abs(albedo.r-albedo.b)<.08)) {
        dark=vec3(.31,.42,.66); mid=vec3(1.03,1.11,1.20); high=vec3(1.65,1.49,1.22);
        cuts=vec2(.17,.64);
    } else if(u_Detail==2 || u_Detail==6 || (u_Detail==0 && albedo.r>albedo.g*1.12)) {
        dark=vec3(.49,.34,.57); mid=vec3(1.28,1.06,.93); high=vec3(1.78,1.43,1.1);
        cuts=vec2(.03,.68);
    }
    float width=clamp(fwidth(ndl)*.65,.035,.105);
    vec2 bands=smoothstep(cuts-width,cuts+width,vec2(ndl));
    float sun=smoothstep(.28,.73,visibility);
    return mix(dark,mix(mid,high,bands.y),sun*bands.x);
}

void main() {
    vec4 albedo=texture(u_DiffuseMap,v_TexCoord);
    if (v_Position.y<u_ClipBelow || albedo.a<.2) discard;
    vec3 N=normalize(v_Normal);
    if (u_Detail!=0) {
        // Construct the tangent frame from UV derivatives, including mirrored islands.
        vec3 dx=dFdx(v_Position),dy=dFdy(v_Position);
        vec2 tx=dFdx(v_TexCoord),ty=dFdy(v_TexCoord);
        vec3 T=cross(dy,N)*tx.x+cross(N,dx)*ty.x;
        vec3 B=cross(dy,N)*tx.y+cross(N,dx)*ty.y;
        float k=inversesqrt(max(max(dot(T,T),dot(B,B)),1e-18));
        vec3 m=texture(u_NormalMap,v_TexCoord).rgb*2.-1.;
        N=normalize(N*max(.2,m.z)+.72*k*(T*m.x+B*m.y));
    }
    if(u_Realistic && u_Detail==0 && u_Scene<5)
        N=normalize(mix(N,proceduralTerrainNormal(v_Position),.82));
    vec3 V=normalize(u_Eye-v_Position);
    vec3 base=pow(albedo.rgb,vec3(2.2));
    if(u_Realistic) {
        float luma=dot(base,vec3(.2126,.7152,.0722));
        base=mix(base,vec3(luma),.10);
    }
    if(u_Scene==2 && v_TexCoord.x>2.5) {
        float bands=sin(v_Position.y*3.+sin(v_Position.z*.78));
        vec3 chalk=vec3(.91,.85,.69)*(.92+.045*bands);
        base=mix(chalk,base,smoothstep(10.6,11.35,v_Position.y));
    }
    float visibility=shadow(N);
    float diffuse=max(dot(N,u_Sun),0);
    vec3 ambient=mix(vec3(.24,.25,.16),vec3(.45,.57,.69),N.y*.5+.5);
    vec4 ormSample=texture(u_PBRMap,v_TexCoord);
    vec3 orm=ormSample.rgb;
    float ao=ormSample.a>.5?clamp(orm.r,0.,1.):1.;
    float roughness=ormSample.a>.5?clamp(orm.g,.08,1.):.72;
    float metallic=ormSample.a>.5?clamp(orm.b,0.,1.):0.;
    if(u_Realistic && u_Detail==0) {
        vec2 microUV=v_Position.xz*.42+vec2(u_Scene*13.7,4.1);
        float micro=waveNoise(microUV)*.62+waveNoise(microUV*3.7+8.2)*.28+waveNoise(microUV*11.0)*.10;
        base*=mix(.88,1.12,micro);
        roughness=clamp(roughness+(.5-micro)*.16,.25,.96);
    }
    vec3 color=base*(ambient*ao+vec3(1.12,1.03,.85)*diffuse*visibility);
    if(u_Realistic) {
        float nDotL=max(dot(N,u_Sun),0.);
        float nDotV=max(dot(N,V),.025);
        vec3 H=normalize(V+u_Sun);
        float nDotH=max(dot(N,H),0.);
        float vDotH=max(dot(V,H),0.);
        vec3 F0=mix(vec3(.04),base,metallic);
        vec3 F=fresnelSchlick(vDotH,F0);
        float D=ggxDistribution(nDotH,roughness);
        float G=smithSchlick(nDotV,roughness)*smithSchlick(nDotL,roughness);
        vec3 spec=D*G*F/max(4.*nDotV*max(nDotL,.001),1e-4);
        vec3 direct=vec3(1.72,1.52,1.25)*mix(.72,1.,visibility);
        vec3 diffusePBR=base*(1.-metallic)*(1.-F)*direct*nDotL;
        vec3 ambientPBR=base*(1.-metallic)*ambient*ao*2.15;
        color=ambientPBR+diffusePBR+spec*direct;
    }
    if (u_Water) {
        vec2 p=v_Position.xz;
        vec2 wave=vec2(sin(p.x*1.7+p.y*.65+u_Time*.9),cos(p.y*1.2-p.x*.4-u_Time*1.1));
        N=normalize(vec3(wave.x*.09,1,wave.y*.09));
        float fresnel=pow(1-max(dot(N,V),0),3);
        color=mix(vec3(.035,.30,.31),vec3(.33,.60,.66),.3+fresnel*.6);
        float ripple=pow(max(0,sin(p.y*3.5+p.x*1.4+sin(p.x*.7)+u_Time*1.4)),28);
        if(u_Scene!=5) {
            float wavelet=sin(p.x*2.3+p.y*.82+u_Time)+sin(p.y*3.4+sin(p.x*1.1)-u_Time);
            ripple=pow(max(0.,wavelet*.5),8.);
            color*=.95+.045*wavelet;
            if(u_Scene==2) {
                float shore=p.x+3.*sin(p.y*.21)+.012*p.y*p.y;
                float surf=1.-smoothstep(0.,2.6,abs(shore-8.6+.35*wavelet));
                color=mix(color,vec3(.92,.99,1.),surf*(.62+.18*wavelet));
            }
        }
        color+=vec3(.12,.20,.18)*ripple;
        color+=vec3(1,.87,.59)*pow(max(dot(normalize(V+u_Sun),N),0),180)*visibility*.8;
        color*=.72+.28*visibility;
    }
    if(u_Toon>0.) {
        vec3 n=normalize(mix(normalize(v_Normal),N,.27));
        float ndl=dot(n,u_Sun);
        vec3 ramp=materialRamp(albedo.rgb,ndl,visibility);
        float sunlit=smoothstep(.50,1.12,ramp.g);
        float rim=smoothstep(.62,.88,1.-abs(dot(n,V)))*smoothstep(-.2,.5,ndl);
        vec3 cel=base*ramp+vec3(.014,.024,.053)*(1.-sunlit)+vec3(.24,.23,.17)*rim;
        if(u_Water) {
            vec2 p=v_Position.xz;
            float swell=waveNoise(p*.42+u_Time*.12);
            float glint=waveNoise(p*vec2(1.1,5.3)+vec2(u_Time*.42,3.*swell-u_Time));
            float sparkle=smoothstep(.73,.86,glint*.74+swell*.26);
            sparkle*=1.-smoothstep(.55,2.,length(fwidth(p)*vec2(1.1,5.3)));
            cel=mix(vec3(.01,.37,.49),vec3(.28,.83,.85),smoothstep(.25,.87,1.-abs(dot(N,V))));
            cel+=sparkle*vec3(.72,.88,.95);
            cel=mix(cel,color,.21);
        }
        color=mix(color,cel,u_Toon);
    }
    if(u_HybridPBR) {
        float nDotL=max(dot(N,u_Sun),0.);
        float nDotV=max(dot(N,V),.025);
        vec3 H=normalize(V+u_Sun);
        float nDotH=max(dot(N,H),0.);
        float vDotH=max(dot(V,H),0.);
        vec4 ormSample=texture(u_PBRMap,v_TexCoord);
        bool hasPBR=ormSample.a>.5;
        vec3 orm=ormSample.rgb;
        float ambientOcclusion=clamp(orm.r,0.,1.);
        float metallic=clamp(orm.b,0.,1.);
        float roughness=clamp(orm.g,.08,1.);
        if(!hasPBR) {
            ambientOcclusion=1.;
            roughness=.72;
            metallic=0.;
            if(u_Detail==5) roughness=.88;
            else if(u_Detail==3) roughness=.9;
            else if(u_Detail==2) roughness=.58;
            else if(u_Detail==6) roughness=.76;
            else if(u_Detail==0) {
            float hi=max(max(albedo.r,albedo.g),albedo.b);
            float lo=min(min(albedo.r,albedo.g),albedo.b);
            metallic=.18*smoothstep(.68,.94,dot(albedo.rgb,vec3(.299,.587,.114)))
                        *(1.-smoothstep(.035,.17,hi-lo));
            roughness=.66;
            }
        }
        float alpha=roughness*roughness;
        vec3 f0=mix(vec3(.04),base,metallic);
        vec3 F=fresnelSchlick(vDotH,f0);
        float D=ggxDistribution(nDotH,roughness);
        float G=smithSchlick(nDotV,roughness)*smithSchlick(max(nDotL,.001),roughness);
        vec3 specular=D*G*F/max(4.*nDotV*max(nDotL,.001),1e-4);
        vec3 direct=vec3(1.12,1.03,.85)*visibility;
        vec3 diffusePBR=base*(1.-metallic)*(1.-F)*direct*nDotL/3.14159265;
        vec3 ambientPBR=base*(1.-metallic)*ambient*.62*ambientOcclusion;
        // This project has no IBL probe. The small Fresnel-tinted ambient term
        // is a neutral approximation rather than claiming full image-based PBR.
        vec3 pbr=ambientPBR+diffusePBR+u_PBRSpecular*specular*direct*nDotL;
        vec3 n=normalize(mix(normalize(v_Normal),N,.27));
        vec3 ramp=materialRamp(albedo.rgb,dot(n,u_Sun),visibility);
        vec3 nprDiffuse=base*ramp;
        color=mix(pbr,nprDiffuse+u_PBRSpecular*specular*direct*nDotL,u_NPRMix);
    }
    vec3 haze=vec3(.64,.76,.78);
    if(u_Scene==3) {
        if(u_Realistic) {
            vec3 moonDir=normalize(vec3(-.18,.58,-.42));
            color*=vec3(.48,.62,.95);
            color+=base*max(dot(N,moonDir),0.)*vec3(.16,.21,.38);
            haze=vec3(.08,.14,.30);
        } else {
            color*=vec3(.115,.19,.41);
            if(u_Detail==0) color+=v_TexCoord.y*vec3(1,.53,.11);
            haze=vec3(.06,.11,.26);
        }
    } else if(u_Scene==0 || u_Scene==4) {
        color*=vec3(1.17,.94,.77);
        haze=vec3(.96,.66,.44);
    } else if(u_Scene==1) {
        haze=vec3(.92,.79,.83);
    } else if(u_Scene==2 && u_Water) {
        color*=vec3(.52,1.04,1.51);
    }
    float distanceToEye=length(u_Eye-v_Position);
    float fog=1-exp(-pow(distanceToEye*u_Fog,1.6));
    if(u_Scene!=3) haze=mix(haze,vec3(.41,.64,.94),.67*u_Toon);
    color=mix(color,haze,clamp(fog*(1.+.38*u_Toon),0,.94));
    if(u_Water && u_Reflect) {
        vec4 clip=u_MirrorVP*vec4(v_Position,1.);
        vec2 uv=clip.xy/clip.w*.5+.5+N.xz*vec2(.055,.12);
        float border=min(min(uv.x,uv.y),min(1.-uv.x,1.-uv.y));
        float facing=clamp(dot(N,V),0.,1.);
        float fresnel=.23+.57*pow(1.-facing,3.);
        vec3 image=pow(texture(u_Mirror,uv).rgb,vec3(2.2));
        color=mix(color,image,fresnel*smoothstep(0.,.025,border));
    }
    f_Normal=vec4(N*.5+.5,u_Water ? 1. : v_Motion);
    color=u_Realistic?aces(color*u_Exposure):pow(max(color,vec3(0)),vec3(1/2.2));
    f_Color=vec4(color,(u_Monet && u_Water) ? 0. : 1.);
}
