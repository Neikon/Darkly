// SPDX-License-Identifier: GPL-2.0-or-later
uniform sampler2D sampler;
uniform float veilLeft;
uniform float veilTop;
uniform float veilRight;
uniform float veilBottom;
uniform float veilAnchorLeft;
uniform float veilAnchorTop;
uniform float veilAnchorRight;
uniform float veilAnchorBottom;
uniform float veilFloor;
uniform float veilAmount;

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
    vec2 pixel = max(fwidth(texcoord0), vec2(0.00001));
    vec2 lower = vec2(veilLeft, veilTop);
    vec2 upper = vec2(veilRight, veilBottom);
    // KWin window rectangles start at the top, while the offscreen texture starts at the bottom.
    vec2 position = vec2(texcoord0.x, 1.0 - texcoord0.y);
    vec2 distanceInPixels = max(max(lower - position, position - upper), vec2(0.0)) / pixel;
    float proximity = 1.0 - smoothstep(0.0, 200.0, length(distanceInPixels));
    float strength = veilAmount * mix(veilFloor, 1.0, proximity);
    if (veilAnchorRight > veilAnchorLeft) {
        vec2 anchorStart = vec2(veilAnchorLeft, veilAnchorTop);
        vec2 anchorEnd = vec2(veilAnchorRight, veilAnchorBottom);
        vec2 anchorDistance = max(max(anchorStart - position, position - anchorEnd), vec2(0.0)) / pixel;
        strength *= smoothstep(0.0, 6.0, length(anchorDistance));
    }
    vec4 original = texture(sampler, texcoord0);
    if (strength <= 0.001) {
        fragColor = original;
        return;
    }

    vec2 horizontal = vec2(pixel.x, 0.0);
    vec2 inner = vec2(0.0, pixel.y * 1.448740);
    vec2 middle = vec2(0.0, pixel.y * 3.382226);
    vec2 outer = vec2(0.0, pixel.y * 5.319851);
    vec4 filtered = blurRow(texcoord0, horizontal) * centerWeight
        + (blurRow(texcoord0 + inner, horizontal) + blurRow(texcoord0 - inner, horizontal)) * innerWeight
        + (blurRow(texcoord0 + middle, horizontal) + blurRow(texcoord0 - middle, horizontal)) * middleWeight
        + (blurRow(texcoord0 + outer, horizontal) + blurRow(texcoord0 - outer, horizontal)) * outerWeight;

    vec3 softened = filtered.rgb * (original.a / max(filtered.a, 0.0001));
    float luminance = dot(softened, vec3(0.2126, 0.7152, 0.0722));
    vec3 veil = mix(softened, vec3(luminance), 0.12);
    fragColor = vec4(mix(original.rgb, veil, strength), original.a);
}
