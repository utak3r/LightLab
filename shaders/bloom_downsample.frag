#version 450 core

// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 Piotr 'utak3r' Borys <piotr.borys@gmail.com>
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0
//
// Unless required by applicable law or agreed to in writing, software
// distributed under the License is distributed on an "AS IS" BASIS,
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
// See the License for the specific language governing permissions and
// limitations under the License.
in vec2 vUv;

uniform sampler2D uTexLeft;
uniform sampler2D uTexRight;
uniform int uSplitScreen;
uniform float uSplitPos;
uniform int uPassIndex;
uniform vec2 uTexelSize;

out vec4 FragColor;

float luminance(vec3 c) {
    return dot(c, vec3(0.2126, 0.7152, 0.0722));
}

// Soft-knee HDR bright-pass extraction with gentle firefly compression
vec3 prefilterBright(vec3 c) {
    c = max(c, vec3(0.0));
    float br = max(c.r, max(c.g, c.b));

    // Softly compress extreme single-pixel spikes (e.g. tiny high-flux area light / PT fireflies)
    const float maxPeak = 12.0;
    if (br > maxPeak) {
        c *= (maxPeak / br);
        br = maxPeak;
    }

    const float threshold = 1.15;
    const float knee = 0.55;
    float soft = clamp(br - threshold + knee, 0.0, 2.0 * knee);
    soft = (soft * soft) / (4.0 * knee + 1e-5);
    float contrib = max(soft, br - threshold) / max(br, 1e-5);
    return c * contrib;
}

vec3 sampleSource(vec2 uv) {
    uv = clamp(uv, vec2(0.0), vec2(1.0));
    if (uPassIndex == 0) {
        vec3 c;
        if (uSplitScreen != 0) {
            c = (uv.x < uSplitPos)
                ? texture(uTexLeft, uv).rgb
                : texture(uTexRight, uv).rgb;
        } else {
            c = texture(uTexLeft, uv).rgb;
        }
        return prefilterBright(c);
    }
    return texture(uTexLeft, uv).rgb;
}

void main() {
    float x = uTexelSize.x;
    float y = uTexelSize.y;

    // 13-tap Jimenez (2014) downsample pattern
    vec3 a = sampleSource(vUv + vec2(-2.0 * x,  2.0 * y));
    vec3 b = sampleSource(vUv + vec2( 0.0,      2.0 * y));
    vec3 c = sampleSource(vUv + vec2( 2.0 * x,  2.0 * y));

    vec3 d = sampleSource(vUv + vec2(-2.0 * x,  0.0));
    vec3 e = sampleSource(vUv);
    vec3 f = sampleSource(vUv + vec2( 2.0 * x,  0.0));

    vec3 g = sampleSource(vUv + vec2(-2.0 * x, -2.0 * y));
    vec3 h = sampleSource(vUv + vec2( 0.0,     -2.0 * y));
    vec3 i = sampleSource(vUv + vec2( 2.0 * x, -2.0 * y));

    vec3 j = sampleSource(vUv + vec2(-x,  y));
    vec3 k = sampleSource(vUv + vec2( x,  y));
    vec3 l = sampleSource(vUv + vec2(-x, -y));
    vec3 m = sampleSource(vUv + vec2( x, -y));

    vec3 g0 = (j + k + l + m) * 0.25;
    vec3 g1 = (a + b + d + e) * 0.25;
    vec3 g2 = (b + c + e + f) * 0.25;
    vec3 g3 = (d + e + g + h) * 0.25;
    vec3 g4 = (e + f + h + i) * 0.25;

    vec3 result;
    if (uPassIndex == 0) {
        // Karis average on first downsample prevents firefly flickering during Path Tracing
        float w0 = 0.5   / (1.0 + luminance(g0));
        float w1 = 0.125 / (1.0 + luminance(g1));
        float w2 = 0.125 / (1.0 + luminance(g2));
        float w3 = 0.125 / (1.0 + luminance(g3));
        float w4 = 0.125 / (1.0 + luminance(g4));
        float wSum = max(w0 + w1 + w2 + w3 + w4, 1e-5);
        result = (g0 * w0 + g1 * w1 + g2 * w2 + g3 * w3 + g4 * w4) / wSum;
    } else {
        result = g0 * 0.5 + (g1 + g2 + g3 + g4) * 0.125;
    }

    FragColor = vec4(max(result, vec3(0.0)), 1.0);
}
