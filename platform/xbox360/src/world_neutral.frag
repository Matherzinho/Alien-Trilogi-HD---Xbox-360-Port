#version 450
// Mesmo recorte, iluminação e neblina de world.frag com brilho e curva neutros.
layout(location = 0) in vec2 v_uv;
layout(location = 1) in vec4 v_color;
layout(location = 2) in vec2 v_fog;
layout(location = 0) out vec4 o_color;
layout(set = 0, binding = 0) uniform sampler2D u_texture;
layout(push_constant) uniform Push { vec4 light; } pc;

void main()
{
    vec4 t = texture(u_texture, v_uv);
    if (t.a < 0.5)
        discard;
    float fog = (255.0 - clamp(floor(v_fog.x / (12.0 * max(pc.light.y, 1.0))) - 170.0, 0.0, 255.0)) / 256.0;
    o_color = vec4(max(t.rgb * v_color.rgb * mix(1.0, fog, v_fog.y), vec3(0.0)), t.a * v_color.a);
}
