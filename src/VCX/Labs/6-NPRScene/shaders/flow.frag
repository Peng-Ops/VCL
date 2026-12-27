#version 410 core
in vec2 v_NDC;
layout(location=0) out vec4 f_Flow;
uniform sampler2D u_Source;
uniform float u_Radius;
uniform int u_Scene;

vec3 readAt(vec2 uv, vec2 pixel) {
    return textureLod(u_Source,clamp(uv,.5*pixel,1.-.5*pixel),0.).rgb;
}

void main() {
    vec2 uv=.5*v_NDC+.5;
    vec2 px=1./vec2(textureSize(u_Source,0));
    vec2 stepUV=px*max(1.,1.65*u_Radius);
    vec2 dx=vec2(stepUV.x,0), dy=vec2(0,stepUV.y);
    // A central RGB gradient captures chromatic edges with four texture reads.
    // The prior 3x3 tensor integration repeated this work nine times per pixel.
    vec3 gx=readAt(uv+dx,px)-readAt(uv-dx,px);
    vec3 gy=readAt(uv+dy,px)-readAt(uv-dy,px);
    vec3 J=vec3(dot(gx,gx),dot(gx,gy),dot(gy,gy));
    // Encode the tangent at twice its angle, so opposite signs interpolate identically.
    vec2 tangent=vec2(J.z-J.x,-2.*J.y);
    float trace=J.x+J.z;
    float coherence=length(tangent)/(trace+.00045);
    float wind=.4*sin(16.*uv.x+9.*uv.y)+.45*cos(23.*uv.y-6.*uv.x);
    if(u_Scene==0) wind+=1.2*(1.-smoothstep(.31,.47,uv.y));
    vec2 axis=mix(vec2(cos(2.*wind),sin(2.*wind)),tangent/max(length(tangent),1e-7),
                  smoothstep(.04,.47,coherence));
    f_Flow=vec4(.5+.5*axis/max(length(axis),.001),coherence,smoothstep(.025,.25,sqrt(trace)));
}
