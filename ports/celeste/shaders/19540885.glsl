#version 120
// Distort.fx, Displace. The sine is two parabolas (error below 0.0011, of at most 1.3 pixels)
uniform vec4 ps_uniforms_vec4[3];          // [0].x waterSine, [1].x waterCameraY, [2].x waterAlpha
uniform sampler2D ps_s0;
uniform sampler2D ps_s1;
void main()
{
	vec2 uv = gl_TexCoord[0].xy;
	vec3 m = texture2D(ps_s1, uv).xyz;
	float a = (uv.y * 180.0 + ps_uniforms_vec4[1].x) * (0.3 * 0.15915494) + 0.5;
	a = m.z * (ps_uniforms_vec4[0].x * -0.15915494) + a;
	float t = (a - floor(a)) * 2.0 - 1.0, s = t * 4.0 - t * abs(t) * 4.0;
	s = s * (abs(s) * 0.225 + 0.775) * (ps_uniforms_vec4[2].x * 0.004);
	vec2 at = m.xy * vec2(0.088, 0.156) + (uv - vec2(0.044, 0.078));
	if (m.z > 0.0) at.x += s;
	gl_FragColor = texture2D(ps_s0, at);
}
