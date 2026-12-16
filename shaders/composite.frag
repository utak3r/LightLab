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
uniform sampler2D uBloomTex;
uniform int uSplitScreen;
uniform float uSplitPos;
uniform int uToneMap;
uniform int uBloom;
uniform float uBloomIntensity;
uniform vec2 uResolution;

out vec4 FragColor;

vec3 acesFilmic(vec3 x) {
    const float a = 2.51;
    const float b = 0.03;
    const float c = 2.43;
    const float d = 0.59;
    const float e = 0.14;
    return clamp((x * (a * x + b)) / (x * (c * x + d) + e), 0.0, 1.0);
}

void main() {
    vec3 hdrColor;
    if (uSplitScreen != 0) {
        hdrColor = (vUv.x < uSplitPos)
            ? texture(uTexLeft, vUv).rgb
            : texture(uTexRight, vUv).rgb;
    } else {
        hdrColor = texture(uTexLeft, vUv).rgb;
    }

    if (uBloom != 0) {
        // Subtle, physically scaled HDR bloom before tone mapping
        vec3 bloom = texture(uBloomTex, vUv).rgb;
        hdrColor += bloom * (0.056 * uBloomIntensity);

        // Very faint optical lens vignetting (linear HDR)
        vec2 centered = vUv * 2.0 - 1.0;
        float r2 = dot(centered, centered);
        float vignette = 1.0 - smoothstep(0.45, 2.2, r2) * 0.20;
        hdrColor *= vignette;
    }

    // Tone mapping
    vec3 mapped;
    if (uToneMap == 0) {
        mapped = acesFilmic(max(hdrColor, vec3(0.0)));
    } else {
        mapped = clamp(hdrColor, 0.0, 1.0);
    }

    // Gamma correction
    vec3 srgb = pow(mapped, vec3(1.0 / 2.2));

    // Crisp vertical split-screen divider line (2 px white core + 1 px dark outline)
    if (uSplitScreen != 0) {
        float dividerX = uSplitPos * uResolution.x;
        float distPx = abs(gl_FragCoord.x - dividerX);
        if (distPx <= 1.0) {
            srgb = vec3(1.0);
        } else if (distPx <= 2.2) {
            srgb = vec3(0.08);
        }
    }

    FragColor = vec4(srgb, 1.0);
}
