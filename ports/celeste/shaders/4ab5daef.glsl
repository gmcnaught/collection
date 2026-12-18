#version 120
// GaussianBlur.fx, nine samples with the weights .05 .09 .12 .15 .18 .15 .12 .09 .05, as five: a linear filter between two neighbours reads both. Needs SamplerState.LinearClamp
uniform vec4 ps_uniforms_vec4[2];          // [0].xy pixel, [1].x fade
uniform sampler2D ps_s0;
void main()
{
	vec2 uv = gl_TexCoord[0].xy, p = ps_uniforms_vec4[0].xy;
	vec4 c = texture2D(ps_s0, uv) * 0.18;
	c += texture2D(ps_s0, uv + p * 1.4444444) * 0.27;
	c += texture2D(ps_s0, uv - p * 1.4444444) * 0.27;
	c += texture2D(ps_s0, uv + p * 3.3571429) * 0.14;
	c += texture2D(ps_s0, uv - p * 3.3571429) * 0.14;
	float edge = (1.0 - length(uv - 0.5)) * ps_uniforms_vec4[1].x;
	gl_FragColor = c - c * edge;
}
