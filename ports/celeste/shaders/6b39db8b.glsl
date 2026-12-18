#version 120
// In place of Dither.fx, technique Dither, which the game never uses: what ColorGrade.fx makes of the table "none". Red stays, green and blue times 16/15
uniform vec4 ps_uniforms_vec4[1];
uniform sampler2D ps_s0;
void main() { gl_FragColor = texture2D(ps_s0, gl_TexCoord[0].xy) * vec4(1.0, 16.0 / 15.0, 16.0 / 15.0, 1.0); }
