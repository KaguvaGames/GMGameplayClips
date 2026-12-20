// GMGameplayClips: a picture to the bytes a video encoder wants (NV12: rows of light, then rows of U V pairs at half size; BT.709, 16 .. 235).
// Four bytes fit in one pixel of the target, so it is a quarter as wide and one and a half times as high as the video.
#ifdef GL_ES
precision highp float;
#endif
varying vec2 v_uv;

uniform vec2 u_size;      // of the video
uniform vec2 u_packed;    // of this target
uniform vec2 u_fit;       // more than 1: bars at the sides, or above and below
uniform vec2 u_turn;      // x: the picture stands on its head. y: surfaces keep blue first here

const vec3 LUMA = vec3(0.2126, 0.7152, 0.0722);

vec3 pixel(vec2 p)
{
    vec2 uv = (p / u_size - 0.5) * u_fit + 0.5;
    if (uv.x < 0.0 || uv.y < 0.0 || uv.x > 1.0 || uv.y > 1.0) return vec3(0.0);
    if (u_turn.x > 0.5) uv.y = 1.0 - uv.y;
    return texture2D(gm_BaseTexture, uv).rgb;
}

float luma(float x, float y) { return 16.0 / 255.0 + dot(pixel(vec2(x, y) + 0.5), LUMA) * (219.0 / 255.0); }

vec2 chroma(float x, float y)
{
    vec3 c = pixel(vec2(x, y) * 2.0 + 1.0);    // between four pixels: their average
    float l = dot(c, LUMA);
    return 128.0 / 255.0 + vec2((c.b - l) / 1.8556, (c.r - l) / 1.5748) * (224.0 / 255.0);
}

void main()
{
    vec2 t = floor(v_uv * u_packed);
    vec4 o;
    if (t.y < u_size.y - 0.5)
    {
        float x = t.x * 4.0;
        o = vec4(luma(x, t.y), luma(x + 1.0, t.y), luma(x + 2.0, t.y), luma(x + 3.0, t.y));
    }
    else
    {
        float y = t.y - u_size.y;
        o = vec4(chroma(t.x * 2.0, y), chroma(t.x * 2.0 + 1.0, y));
    }
    gl_FragColor = u_turn.y > 0.5 ? o.bgra : o;
}
