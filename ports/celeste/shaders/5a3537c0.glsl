#version 120
// Glitch.fx. What depends on the row alone comes with the row's own quad (Fast.Glitch_Apply): gl_TexCoord[0] is the place in blocks, already shifted, gl_Color.rgb what is added, gl_Color.a the block's size in pixels.
// Adding the size to alpha does nothing: the picture is opaque, as the original also adds to its alpha
uniform sampler2D ps_s0;
void main()
{
	vec2 at = max(floor(gl_TexCoord[0].xy), 0.0) + 0.5, size = gl_Color.a * vec2(255.0 / 320.0, 255.0 / 180.0);
	gl_FragColor = texture2D(ps_s0, at * size) + gl_Color;
}
