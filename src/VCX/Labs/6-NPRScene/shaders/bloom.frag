#version 410 core
in vec2 v_NDC;
layout(location=0) out vec4 f_Color;
uniform sampler2D u_Base, u_Bright, u_Blur;
uniform int u_Pass;
uniform float u_Strength;
uniform bool u_Night;

vec3 blur(sampler2D img,vec2 uv,vec2 axis) {
    vec2 d=axis/vec2(textureSize(img,0));
    vec3 sum=texture(img,uv).rgb*.227027;
    sum+=.316216*(texture(img,uv+d*1.3846).rgb+texture(img,uv-d*1.3846).rgb);
    sum+=.070270*(texture(img,uv+d*3.2308).rgb+texture(img,uv-d*3.2308).rgb);
    return sum;
}
void main() {
    vec2 uv=v_NDC*.5+.5;
    vec3 c=vec3(0);
    if(u_Pass==0) {
        vec2 px=1./vec2(textureSize(u_Base,0));
        for(int i=-1;i<=1;i+=2) for(int j=-1;j<=1;j+=2) {
            vec3 v=texture(u_Base,uv+px*vec2(i,j)).rgb;
            float l=dot(v,vec3(.30,.59,.11));
            c+=.25*v*smoothstep(u_Night?.53:.81,u_Night?.85:.99,l);
        }
    } else if(u_Pass==1) c=blur(u_Bright,uv,vec2(1,0));
    else {
        c=texture(u_Base,uv).rgb;
        if(u_Strength>0.) c+=u_Strength*(1.-c)*blur(u_Blur,uv,vec2(0,1));
    }
    f_Color=vec4(c,1);
}
