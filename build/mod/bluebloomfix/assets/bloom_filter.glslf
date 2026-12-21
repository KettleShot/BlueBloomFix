in vec2 vertex_coord0_out;
out vec4 color_out;
uniform sampler2D texture_diffuse;

#define BRIGHTNESS_THRESHOLD 0.75
#define CHANNEL_FAIRNESS 1.0            // 0 = vanilla luma, 1 = brightest channel
#define BLOOM_GAIN vec3(1.0, 0.7, 2.0)  // boost for saturated R, G, B; white stays 1.0

void main()
{
    vec3 c = texture(texture_diffuse, vertex_coord0_out).rgb;
    float luma = dot(c, vec3(0.299, 0.587, 0.114));
    float maxc = max(c.r, max(c.g, c.b));
    float minc = min(c.r, min(c.g, c.b));
    float b = mix(luma, maxc, CHANNEL_FAIRNESS);
    if (b > BRIGHTNESS_THRESHOLD) {
        vec3 share = c / max(c.r + c.g + c.b, 1e-4);
        float saturation = 1.0 - minc / max(maxc, 1e-4);
        float gain = mix(1.0, dot(share, BLOOM_GAIN), saturation);
        color_out = vec4(c * gain * (min(b, 1.5) - BRIGHTNESS_THRESHOLD), 1.0);
    } else {
        color_out = vec4(0.0, 0.0, 0.0, 1.0);
    }
}