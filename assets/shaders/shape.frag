// shape.frag: fragment shader for flat-coloured shapes.
// Runs once per pixel covered by a triangle and outputs its colour.
#version 450

layout(location = 0) in vec4 v_color;
layout(location = 0) out vec4 out_color;

void main()
{
    out_color = v_color;
}
