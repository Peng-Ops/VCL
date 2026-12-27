#version 410 core
layout(location=0) in vec2 a_Position;
out vec2 v_NDC;
void main() { v_NDC=a_Position; gl_Position=vec4(a_Position,1,1); }
