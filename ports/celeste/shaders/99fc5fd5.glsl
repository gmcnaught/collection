#version 120
// ColorGrade.fx, one table, which CelestePatches has made 256x256: 16 by 16 squares, one for each value that blue can have, of 16 by 16 texels for red and green.
// As in the game, red goes from the first texel's centre to the last one's, while green goes a texel further and stops at the last
uniform sampler2D ps_s0;
uniform sampler2D ps_s1;
void main()
{
	vec4 c = texture2D(ps_s0, gl_TexCoord[0].xy);
	float z = floor(c.z * 255.0 + 0.5) * (1.0 / 16.0), row = floor(z);       // exact in the GPU's 24-bit numbers: the squares' edges must not mix
	vec2 at = min(c.xy * vec2(15.0 / 256.0, 16.0 / 256.0), vec2(15.0 / 256.0)) + vec2(z - row, row * (1.0 / 16.0));
	gl_FragColor = vec4(texture2D(ps_s1, at + vec2(0.502 / 256.0)).xyz, 1.0);
}
