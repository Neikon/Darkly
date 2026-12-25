// SPDX-License-Identifier: GPL-2.0-or-later
uniform sampler2D sampler;
uniform float animationProgress;

in vec2 texcoord0;
out vec4 fragColor;

// Pair neighbouring taps with linear filtering for a Gaussian blur in screen pixels.
const float centerWeight = 0.150078;
const float innerWeight = 0.254199;
const float middleWeight = 0.131040;
const float outerWeight = 0.039723;

vec4 blurRow(vec2 uv, vec2 pixel)
{
    vec2 inner = pixel * 1.448740;
    vec2 middle = pixel * 3.382226;
    vec2 outer = pixel * 5.319851;
    return texture(sampler, uv) * centerWeight
        + (texture(sampler, uv + inner) + texture(sampler, uv - inner)) * innerWeight
        + (texture(sampler, uv + middle) + texture(sampler, uv - middle)) * middleWeight
        + (texture(sampler, uv + outer) + texture(sampler, uv - outer)) * outerWeight;
}

void main()
{
    vec2 pixel = fwidth(texcoord0);
    vec2 horizontal = vec2(pixel.x, 0.0);
    vec2 inner = vec2(0.0, pixel.y * 1.448740);
    vec2 middle = vec2(0.0, pixel.y * 3.382226);
    vec2 outer = vec2(0.0, pixel.y * 5.319851);
    vec4 original = texture(sampler, texcoord0);
    vec4 filtered = blurRow(texcoord0, horizontal) * centerWeight
        + (blurRow(texcoord0 + inner, horizontal) + blurRow(texcoord0 - inner, horizontal)) * innerWeight
        + (blurRow(texcoord0 + middle, horizontal) + blurRow(texcoord0 - middle, horizontal)) * middleWeight
        + (blurRow(texcoord0 + outer, horizontal) + blurRow(texcoord0 - outer, horizontal)) * outerWeight;

    vec3 softened = filtered.rgb * (original.a / max(filtered.a, 0.0001));
    float luminance = dot(softened, vec3(0.2126, 0.7152, 0.0722));
    vec3 veil = mix(softened, vec3(luminance), 0.24);
    fragColor = vec4(mix(original.rgb, veil, animationProgress), original.a);
}
