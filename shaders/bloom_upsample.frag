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

uniform sampler2D uSrcTex;
uniform vec2 uTexelSize;
uniform float uFilterRadius;

out vec4 FragColor;

void main() {
    float x = uTexelSize.x * uFilterRadius;
    float y = uTexelSize.y * uFilterRadius;

    // 9-tap 3x3 tent filter (Jimenez 2014)
    vec3 a = texture(uSrcTex, vUv + vec2(-x,  y)).rgb;
    vec3 b = texture(uSrcTex, vUv + vec2( 0.0, y)).rgb;
    vec3 c = texture(uSrcTex, vUv + vec2( x,  y)).rgb;

    vec3 d = texture(uSrcTex, vUv + vec2(-x,  0.0)).rgb;
    vec3 e = texture(uSrcTex, vUv).rgb;
    vec3 f = texture(uSrcTex, vUv + vec2( x,  0.0)).rgb;

    vec3 g = texture(uSrcTex, vUv + vec2(-x, -y)).rgb;
    vec3 h = texture(uSrcTex, vUv + vec2( 0.0, -y)).rgb;
    vec3 i = texture(uSrcTex, vUv + vec2( x, -y)).rgb;

    vec3 result = e * 4.0
                + (b + d + f + h) * 2.0
                + (a + c + g + i);
    result *= (1.0 / 16.0);

    FragColor = vec4(max(result, vec3(0.0)), 1.0);
}
