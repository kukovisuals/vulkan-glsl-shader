#version 460 

layout(location = 0) in vec2 I;
layout(location = 0) out vec4 O;

void main(void)
{
    O = vec4(smoothstep(0.1,0.5, I), .5 ,1);
}
