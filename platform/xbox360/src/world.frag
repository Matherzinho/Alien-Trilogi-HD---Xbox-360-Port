#version 450
// As decompilation/cpp/shaders/fs_world.sc: colour key cut-out, PS1 distance fog, brightness and tone curve.
layout(location = 0) in vec2 v_uv;
layout(location = 1) in vec4 v_color;
layout(location = 2) in vec2 v_fog;
layout(location = 0) out vec4 o_color;
layout(set = 0, binding = 0) uniform sampler2D u_texture;
layout(set = 0, binding = 1) uniform sampler2D u_grade;
layout(push_constant) uniform Push { vec4 light; } pc;    // brightness exponent, fog scale, tone curve on

void main()
{
	vec4 t = texture(u_texture, v_uv);
	if (t.a < 0.5)
		discard;
	float fog = (255.0 - clamp(floor(v_fog.x / (12.0 * max(pc.light.y, 1.0))) - 170.0, 0.0, 255.0)) / 256.0;
	vec3 c = pow(max(t.rgb * v_color.rgb * mix(1.0, fog, v_fog.y), vec3(0.0)), vec3(pc.light.x));
	if (pc.light.z > 0.5) {
		vec3 g = clamp(c, 0.0, 1.0) * (255.0 / 256.0) + vec3(0.5 / 256.0);
		c = vec3(texture(u_grade, vec2(g.r, 0.5)).r, texture(u_grade, vec2(g.g, 0.5)).g, texture(u_grade, vec2(g.b, 0.5)).b);
	}
	o_color = vec4(c, t.a * v_color.a);
}
