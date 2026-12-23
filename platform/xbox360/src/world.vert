#version 450
// The explorer renderer's vertex: screen pixels plus view depth (as decompilation/cpp/shaders/vs_world.sc).
layout(location = 0) in vec3 a_position;
layout(location = 1) in vec4 a_color;
layout(location = 2) in vec2 a_uv;
layout(location = 0) out vec2 v_uv;
layout(location = 1) out vec4 v_color;
layout(location = 2) out vec2 v_fog;
layout(push_constant) uniform Push { vec4 screen; } pc;   // width, height, fog on

void main()
{
	float z = a_position.z;
	gl_Position = vec4((a_position.x * 2.0 / pc.screen.x - 1.0) * z, (1.0 - a_position.y * 2.0 / pc.screen.y) * z, z - 32.0, z);
	v_uv = a_uv;
	v_color = a_color;
	v_fog = vec2(z, pc.screen.z);
}
