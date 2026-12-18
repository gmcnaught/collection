#version 120
// Dither.fx, InvertDither: alpha - light * alpha + ((table - 0.5) / 256). The 4x4 table is a texture (unit 1, nearest, repeated) with 15 * entry in 255ths, in place of the arithmetic that looks it up.
// CelestePatches puts into "size" x: -alpha and y: alpha - 0.5 / 256. The target is 320x180
uniform vec4 ps_uniforms_vec4[1];
uniform sampler2D ps_s0;
uniform sampler2D ps_s1;
void main()
{
	vec2 uv = gl_TexCoord[0].xy;
	vec4 c = texture2D(ps_s0, uv) * ps_uniforms_vec4[0].x + ps_uniforms_vec4[0].y;
	gl_FragColor = texture2D(ps_s1, uv * vec2(80.0, 45.0)).xxxx * (17.0 / 4096.0) + c;
}
