// SPDX-License-Identifier: GPL-2.0-or-later
uniform sampler2D sampler;
uniform float animationProgress;

in vec2 texcoord0;
out vec4 fragColor;

void main()
{
    vec2 delta = vec2(dFdx(texcoord0.x), dFdy(texcoord0.y)) * 1.6;
    vec4 original = texture(sampler, texcoord0);
    vec4 filtered = original * 0.25;
    filtered += texture(sampler, texcoord0 + vec2(delta.x, 0.0)) * 0.125;
    filtered += texture(sampler, texcoord0 - vec2(delta.x, 0.0)) * 0.125;
    filtered += texture(sampler, texcoord0 + vec2(0.0, delta.y)) * 0.125;
    filtered += texture(sampler, texcoord0 - vec2(0.0, delta.y)) * 0.125;
    filtered += texture(sampler, texcoord0 + delta) * 0.0625;
    filtered += texture(sampler, texcoord0 - delta) * 0.0625;
    filtered += texture(sampler, texcoord0 + vec2(delta.x, -delta.y)) * 0.0625;
    filtered += texture(sampler, texcoord0 + vec2(-delta.x, delta.y)) * 0.0625;

    float luminance = dot(filtered.rgb, vec3(0.2126, 0.7152, 0.0722));
    vec3 veil = mix(filtered.rgb, vec3(luminance), 0.18);
    fragColor = vec4(mix(original.rgb, veil, animationProgress), original.a);
}
