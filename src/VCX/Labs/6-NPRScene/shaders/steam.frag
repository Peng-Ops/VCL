#version 410 core
in vec2 v_Local;
flat in float v_Fade;
flat in vec2 v_Drift;
uniform sampler2D u_Noise;
layout(location=0) out vec4 f_Color;

void main() {
    float r2=dot(v_Local,v_Local);
    if(r2>=1.) discard;
    vec2 p=v_Local*2.3+v_Drift;
    vec2 scale=1./vec2(textureSize(u_Noise,0));
    float finer=textureLod(u_Noise,p*3.1*scale,0.).b;
    float cloud=.67*textureLod(u_Noise,p*scale,0.).r+.33*finer;
    float alpha=v_Fade*(1.-smoothstep(.12,.94,r2+.68*(cloud-.5)));
    vec3 tint=mix(vec3(.73,.71,.70),vec3(1.,.97,.89),.54+.32*v_Local.y+.22*(finer-.5));
    f_Color=vec4(tint,.42*alpha*(1.-smoothstep(.76,1.,r2)));
}
