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
uniform float u_PBRSpecular;
uniform bool u_Shadows;
flat in float v_Motion;
flat in uint v_Pigment;
layout(location=1) out vec4 f_Normal;
uniform sampler2D u_Mirror;
uniform mat4 u_MirrorVP;
uniform bool u_Soft, u_Reflect;
uniform float u_ClipBelow;

uniform sampler2D u_Noise;
float waveNoise(vec2 p) {
    vec2 xy=floor(p)+smoothstep(vec2(0),vec2(1),fract(p));
    return textureLod(u_Noise,(xy+.5)/vec2(textureSize(u_Noise,0))+.5,0.).b;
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

// The tagged terrain has a shared, smoothly shaded grid. Paths use world
// coordinates so curves stay continuous across cell and material boundaries.
float laneDistance(vec2 p, vec2 a, vec2 b) {
    vec2 d=b-a;
    return length(p-a-d*clamp(dot(p-a,d)/dot(d,d),0.,1.));
}
vec3 groundColor(vec3 p, vec3 n, vec3 albedo) {
    vec2 uv=p.xz;
    float patches=waveNoise(uv*.18)+.45*waveNoise(uv*.71);
    float detail=waveNoise(uv*3.5);
    float edge=(patches-.72)*.36+(detail-.5)*.12;
    vec3 c=albedo;
    if (u_Scene==0) {
        float d=abs(p.x+4.-3.*sin(p.z*.16))+edge;
        c=mix(vec3(.65,.43,.23),vec3(.86,.66,.25),smoothstep(1.06,1.65,d));
        c*=1.-.17*exp(-22.*(d-.75)*(d-.75));
    } else if (u_Scene==1) {
        float path=1.-smoothstep(2.39,2.62,abs(p.x)+.15*edge);
        vec2 tile=uv*vec2(.8,1.04);
        tile.x+=.5*mod(floor(tile.y),2.);
        vec2 border=abs(fract(tile)-.5);
        float grout=smoothstep(.453,.5,max(border.x,border.y));
        grout*=1.-smoothstep(.1,.65,length(fwidth(tile)));
        vec3 stone=mix(vec3(.59,.56,.53),vec3(.79,.745,.697),waveNoise(floor(tile)*14.7));
        c=mix(vec3(.42,.60,.29),stone*(1.-.34*grout),path);
    } else if(u_Scene==2) {
        vec2 face=vec2(p.z+.43*p.x,p.y);
        float layers=sin(p.y*3.+sin(p.z*.78)+waveNoise(face*.67)*2.);
        vec3 chalk=vec3(.51,.465,.40)*(.73+.09*layers+.29*waveNoise(face*1.45)+.17*waveNoise(face*6.4));
        float path=laneDistance(uv,vec2(-7,6),vec2(0,1.4));
        vec3 grass=mix(vec3(.76,.64,.48),vec3(.46,.61,.29),smoothstep(.65,1.28,path+edge));
        c=mix(chalk,grass,smoothstep(10.5,11.5,p.y+edge));
    } else if(u_Scene==3) {
        float d=min(abs(p.x)+edge,abs(p.z+.2)+edge);
        float road=(1.-smoothstep(1.4,2.3,d))*smoothstep(-13.,-7.,p.z);
        c=mix(vec3(.28,.42,.36),vec3(.62,.55,.45),road);
    } else if(u_Scene==4) {
        c=mix(vec3(.49,.31,.19),vec3(.78,.52,.22),smoothstep(.17,1.15,patches));
        c=mix(vec3(.43,.37,.34),c,smoothstep(.5,.95,n.y));
    }
    if(u_Scene==5) {
        float lane=min(laneDistance(uv,vec2(-25,-43),vec2(-25,18)),
                       laneDistance(uv,vec2(-25,8),vec2(34,8)));
        lane=min(lane,laneDistance(uv,vec2(-47,-16),vec2(-12,-16)));
        lane=min(lane,laneDistance(uv,vec2(34,8),vec2(48,65)));
        vec3 earth=vec3(.67,.49,.31)*(.97+.09*detail);
        float meadow=waveNoise(.063*uv);
        vec3 grass=mix(vec3(.29,.49,.19),vec3(.56,.68,.29),meadow);
        c=mix(earth,grass,smoothstep(1.48,2.23,lane+edge));
        c=mix(vec3(.58,.51,.33),c,smoothstep(.5,1.95,p.y+.85*edge));
    }
    c*=.87+.14*patches+.08*(detail-.5);
    if (u_Scene!=0) c*=mix(.62,1.,smoothstep(.04,.68,p.y+edge));
    return c;
}

vec3 ridgeColor(vec3 p,vec3 n) {
    float seam=waveNoise(p.xz*.12)+.35*waveNoise(p.xz*.56);
    vec3 low=mix(vec3(.18,.33,.29),vec3(.33,.41,.43),smoothstep(6.,23.,p.y));
    if(u_Scene==4) low=mix(low,vec3(.56,.34,.23),.4);
    vec3 rock=mix(low,vec3(.42,.46,.52),smoothstep(13.,39.,p.y+seam*5.-n.y*4.));
    float snow=smoothstep(43.,54.,p.y+seam*7.-(1.-n.y)*16.);
    return mix(rock*(.87+.16*seam),vec3(.92,.94,.97),snow);
}

float shadow(vec3 N) {
    if (!u_Shadows || u_Detail==8) return 1.;
    vec3 p=v_Shadow.xyz/v_Shadow.w*.5+.5;
    if (any(lessThan(p,vec3(0))) || any(greaterThan(p,vec3(1)))) return 1;
    float border=smoothstep(.0,.045,min(.5-abs(p.x-.5),.5-abs(p.y-.5)));
    float bias=max(.00072*(1.-dot(N,u_Sun)),.00016);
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
        return mix(1.,visible/16.,border);
    }
    // Four gathers provide a 4x4 neighborhood. Bilinear weights across
    // its outer texels move the 3x3 PCF footprint continuously with the eye.
    vec2 grid=p.xy/texel-.5;
    vec2 f=fract(grid), a=floor(grid)*texel;
    for(int y=0;y<2;++y) for(int x=0;x<2;++x) {
        vec2 sx=x==0 ? vec2(1.-f.x,1.) : vec2(1.,f.x);
        vec2 sy=y==0 ? vec2(1.-f.y,1.) : vec2(1.,f.y);
        vec4 z=textureGather(u_ShadowMap,a+2.*vec2(x,y)*texel,0);
        visible+=dot(step(vec4(p.z-bias),z),sx.xyyx*sy.yyxx);
    }
    return mix(1.,visible/9.,border);
}

// Piecewise RGB ramps in linear light. Detail tags come from World::detail.
// Flat kit batches share pigments, so classify their colors at the surface.
vec3 materialRamp(vec3 albedo,float ndl,float visibility) {
    vec3 dark=vec3(.34,.43,.70), mid=vec3(1.19,1.15,1.10), high=vec3(1.58,1.46,1.30);
    vec2 cuts=vec2(.10,.71);
    bool green=albedo.g>max(albedo.r*1.07,albedo.b*1.15);
    bool kit=u_Detail==0 || u_Detail==12;
    bool pink=albedo.r>albedo.g*1.08 && albedo.b>albedo.g*.98;
    if((u_Detail==4 || kit) && pink) {
        dark=vec3(.62,.43,.88); mid=vec3(1.18,.99,1.12); high=vec3(1.63,1.31,1.26);
        cuts=vec2(-.24,.57);
    } else if(u_Detail==3 || ((kit || u_Detail==5) && green)) {
        dark=vec3(.22,.48,.72); mid=vec3(1.13,1.14,.79); high=vec3(1.75,1.47,.82);
        cuts=vec2(-.14,.49);
    } else if(u_Detail==5 || (kit && abs(albedo.r-albedo.b)<.08)) {
        dark=vec3(.31,.42,.66); mid=vec3(1.03,1.11,1.20); high=vec3(1.65,1.49,1.22);
        cuts=vec2(.17,.64);
    } else if(u_Detail==2 || u_Detail==6 || (kit && albedo.r>albedo.g*1.12)) {
        dark=vec3(.49,.34,.57); mid=vec3(1.28,1.06,.93); high=vec3(1.78,1.43,1.1);
        cuts=vec2(.03,.68);
    }
    float width=clamp(fwidth(ndl)*.65,.035,.105);
    vec2 bands=smoothstep(cuts-width,cuts+width,vec2(ndl));
    float sun=smoothstep(.28,.73,visibility);
    return mix(dark,mix(mid,high,bands.y),sun*bands.x);
}

void main() {
    uint tag=v_Pigment>>24;
    vec4 albedo=u_Detail==12 ? vec4(unpackUnorm4x8(v_Pigment).bgr,1.)
                             : texture(u_DiffuseMap,v_TexCoord);
    if (v_Position.y<u_ClipBelow || albedo.a<.2) discard;
    vec3 N=normalize(v_Normal);
    if (u_Detail>0 && u_Detail<=6) {
        // Construct the tangent frame from UV derivatives, including mirrored islands.
        vec3 dx=dFdx(v_Position),dy=dFdy(v_Position);
        vec2 tx=dFdx(v_TexCoord),ty=dFdy(v_TexCoord);
        vec3 T=cross(dy,N)*tx.x+cross(N,dx)*ty.x;
        vec3 B=cross(dy,N)*tx.y+cross(N,dx)*ty.y;
        float k=inversesqrt(max(max(dot(T,T),dot(B,B)),1e-18));
        vec3 m=texture(u_NormalMap,v_TexCoord).rgb*2.-1.;
        N=normalize(N*max(.2,m.z)+.72*k*(T*m.x+B*m.y));
    }
    if(u_Detail==5 && u_Scene==2) {
        // Desaturate the coast into warm chalk, keeping the scanned strata
        // and dark tideline visible beneath the lighter rock face.
        float rock=dot(albedo.rgb,vec3(.24,.63,.13));
        float dry=smoothstep(-.24,2.9,v_Position.y);
        vec3 lime=vec3(1.,.97,.89)*pow(max(rock,.01),.61);
        albedo.rgb=mix(albedo.rgb,lime*(.77+.47*dry),.79);
    }
    if(u_Detail==7) albedo.rgb=groundColor(v_Position,N,albedo.rgb);
    if(u_Detail==8) albedo.rgb=ridgeColor(v_Position,N);
    if(u_Scene==4 && tag==4u) {
        vec2 wall=vec2(abs(N.z)>.48 ? v_Position.x : v_Position.z,v_Position.y);
        wall*=vec2(1.3,2.6);
        wall.x+=.5*mod(floor(wall.y),2.);
        float variation=waveNoise(floor(wall)*1.82);
        float mortar=smoothstep(.43,.5,max(abs(fract(wall.x)-.5),abs(fract(wall.y)-.5)));
        mortar*=1.-smoothstep(.22,1.,length(fwidth(wall)));
        albedo.rgb*=.81+.27*variation-.18*mortar;
    }
    vec3 V=normalize(u_Eye-v_Position);
    vec3 base=pow(max(albedo.rgb,vec3(0)),vec3(2.2));
    // A cool sky fill separates occluded planes from warm directional light.
    float visibility=shadow(N);
    float diffuse=max(dot(N,u_Sun),0.);
    vec3 ambient=mix(vec3(.15,.125,.108),vec3(.38,.49,.69),N.y*.5+.5);
    vec4 orm=(u_Detail>0 && u_Detail<=6) ? texture(u_PBRMap,v_TexCoord) : vec4(0.);
    bool hasPBR=orm.a>.5;
    float ao=hasPBR?orm.r:1.;
    float roughness=hasPBR?clamp(orm.g,.12,1.):.73;
    float metallic=hasPBR?orm.b:0.;
    vec3 direct=vec3(1.12,1.03,.85)*visibility;
    vec3 color=base*(ambient*ao+direct*diffuse);
    vec3 specular=vec3(0);
    if ((u_Realistic || u_HybridPBR) && !u_Water) {
        float nv=max(dot(N,V),.025);
        vec3 H=normalize(V+u_Sun);
        float nh=clamp(dot(N,H),0.,1.);
        vec3 F=fresnelSchlick(dot(V,H),mix(vec3(.04),base,metallic));
        float D=ggxDistribution(nh,roughness);
        float G=smithSchlick(nv,roughness)*smithSchlick(diffuse,roughness);
        specular=D*G*F/max(4.*nv,1e-4);
        if (u_Realistic) {
            vec3 sun=vec3(1.71,1.50,1.20)*visibility;
            color=base*(1.-metallic)*(ambient*ao*.88+(1.-F)*sun*diffuse)+specular*sun;
            color+=F*mix(vec3(.11,.12,.15),ambient,.6)*ao;
        }
    }
    if (u_Detail==9) {
        float transmission=pow(max(dot(-V,u_Sun),0.),3.);
        color+=base*(.08+.23*transmission)*visibility;
        color*=mix(.62,1.11,v_TexCoord.y);
    }
    if (u_Detail==10) {
        // Soft transmission through thin, double-sided grass and wheat.
        float light=.44+.56*visibility;
        color=base*mix(.46,1.36,v_TexCoord.y)*light*vec3(1.08,1.,.85);
        color+=base*.23*smoothstep(.74,1.,v_TexCoord.y);
    }
    if (u_Water) {
        // Different wave directions and speeds break the repeating checkerboard.
        // Filter short waves before they become sub-pixel at grazing angles.
        vec2 p=v_Position.xz;
        float t=u_Time;
        float scale=length(fwidth(p));
        float fine=1.-smoothstep(.04,.68,scale);
        float swell=waveNoise(p*.28+vec2(.18*t,-.11*t));
        vec2 slope=vec2(sin(dot(p,vec2(.43,1.23))+t*.81+swell*3.),
                        sin(dot(p,vec2(-.87,.49))+t*.74-swell*4.));
        vec2 ripple=vec2(waveNoise(p*vec2(1.2,3.8)+vec2(.5*t,1.9*t)),
                         waveNoise(p*vec2(2.3,1.6)+vec2(1.6*t,-.5*t)))-.5;
        float amplitude=u_Scene==2?.056:.026;
        N=normalize(vec3(0,1,0)+vec3(slope.x+3.*ripple.x,0,slope.y+3.*ripple.y)*amplitude*fine);
        float grazing=1.-clamp(dot(N,V),0.,1.);
        vec3 shallow=vec3(.031,.285,.26);
        vec3 deep=vec3(.015,.105,.126);
        float waterDepth=.55+.17*swell;
        float foam=0.;
        if(u_Scene==2) {
            float shore=p.x+3.*sin(p.y*.21)+.012*p.y*p.y;
            waterDepth=smoothstep(9.,36.,shore+7.*swell);
            shallow=vec3(.012,.41,.39);
            deep=vec3(.005,.081,.176);
            float crest=abs(shore-10.-swell*2.-.54*sin(.75*p.y-t)-ripple.x);
            foam=(1.-smoothstep(0.,2.2,crest))*smoothstep(.15,.72,swell+1.3*ripple.y);
        }
        color=mix(shallow,deep,waterDepth)*(.71+.42*swell+.24*ripple.x);
        color=mix(color,vec3(.36,.59,.76),pow(grazing,4.)*.7);
        color+=vec3(.17,.22,.25)*smoothstep(.75,.95,.5+ripple.y+.21*ripple.x)*fine;
        color+=vec3(.92,.97,.98)*foam;
        color+=vec3(1,.85,.59)*pow(max(dot(normalize(V+u_Sun),N),0.),250.)*visibility*1.4;
        color*=.54+.46*visibility;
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
    if(u_HybridPBR && !u_Water) {
        vec3 n=normalize(mix(normalize(v_Normal),N,.27));
        vec3 ramp=materialRamp(albedo.rgb,dot(n,u_Sun),visibility);
        color=base*ramp+u_PBRSpecular*specular*direct;
    }
    if (u_Detail==11) color=base*(1.32+.44*visibility);
    vec3 haze=vec3(.52,.72,.89);
    if(u_Scene==3) {
        color*=vec3(.145,.235,.51);
        haze=vec3(.047,.091,.22);
        if (!u_Water) {
            // Four low lanterns around the bridge. Fold the symmetric layout
            // into a single distance query and light the adjacent stonework.
            vec3 d=vec3(abs(v_Position.x)-2.9,v_Position.y-3.6,abs(v_Position.z-11.)-7.);
            float pool=1./(1.+dot(d,d)*.44);
            color+=base*vec3(3.2,1.32,.34)*pool;
            if (tag==1u) color+=vec3(3.7,1.37,.24);
        }
    } else if(u_Scene==0 || u_Scene==4) {
        color*=vec3(1.14,.95,.82);
        haze=mix(vec3(.28,.39,.62),vec3(.86,.60,.38),smoothstep(.0,.6,u_Sun.y)*.42);
    } else if(u_Scene==1) {
        haze=vec3(.76,.69,.86);
        if(tag==1u) color+=vec3(1.25,.58,.16);
    }
    float distanceToEye=length(u_Eye-v_Position);
    float fog=1.-exp(-pow(max(distanceToEye-15.,0.)*u_Fog,1.95));
    if (u_Detail==8) {
        fog=clamp(.14+smoothstep(80.,286.,distanceToEye)*.59+.21*exp(-max(v_Position.y,0.)*.065),.16,.9);
        color*=vec3(.74,.87,1.09);
    }
    if (u_Scene==2 && u_Water) {
        fog=smoothstep(85.,435.,distanceToEye);
        haze=vec3(.62,.77,.88);
    }
    if(u_Scene!=3) haze=mix(haze,vec3(.41,.64,.94),.67*u_Toon);
    color=mix(color,haze,clamp(fog*(1.+.26*u_Toon),0.,.94));
    if(u_Realistic) color=aces(color*u_Exposure*1.08);
    if(u_Water && u_Reflect) {
        vec4 clip=u_MirrorVP*vec4(v_Position,1.);
        vec2 uv=clip.xy/clip.w*.5+.5+N.xz*vec2(.055,.12);
        uv=clamp(uv,vec2(.001),vec2(.999));
        float facing=clamp(dot(N,V),0.,1.);
        float fresnel=.18+.61*pow(1.-facing,3.);
        // Mist softens the reflection at the sea horizon.
        if (u_Scene==2) fresnel*=1.-smoothstep(86.,390.,distanceToEye);
        vec3 image=pow(texture(u_Mirror,uv).rgb,vec3(2.2));
        color=mix(color,image,fresnel);
    }
    f_Normal=vec4(N*.5+.5,u_Water ? 1. : v_Motion);
    color=pow(max(color,vec3(0)),vec3(1./2.2));
    f_Color=vec4(color,(u_Monet && u_Water) ? 0. : 1.);
}
