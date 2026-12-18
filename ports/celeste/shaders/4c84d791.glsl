#version 120
// Dust.fx: the same with vectors. The noise textures repeat by their sampler, and CelestePatches keeps the offsets within 0 to 1
uniform vec4 ps_uniforms_vec4[7];
uniform sampler2D ps_s0;
uniform sampler2D ps_s1;
uniform sampler2D ps_s2;
void main()
{
	vec2 uv = gl_TexCoord[0].xy, p = ps_uniforms_vec4[6].xy;
	vec4 h = uv.xyxy + vec4(p.x, 0.0, -p.x, 0.0), v = uv.xyxy + vec4(0.0, p.y, 0.0, -p.y);
	float seen = max(max(texture2D(ps_s0, h.xy).w, texture2D(ps_s0, h.zw).w), max(texture2D(ps_s0, v.xy).w, texture2D(ps_s0, v.zw).w));
	float from = texture2D(ps_s1, uv + ps_uniforms_vec4[4].xy).x, to = texture2D(ps_s2, uv + ps_uniforms_vec4[5].xy).x;
	float ease = mix(from, to, ps_uniforms_vec4[3].x);
	vec3 c = ease < 1.0 / 3.0 ? ps_uniforms_vec4[0].xyz : ps_uniforms_vec4[1].xyz;
	c = ease < 2.0 / 3.0 ? c : ps_uniforms_vec4[2].xyz;
	gl_FragColor = vec4(c, 1.0) * seen;
}
