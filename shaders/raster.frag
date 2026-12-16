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
#include "common/scene_structs.glsl"
#include "common/materials.glsl"

in vec3 vWorldPos;
in vec3 vWorldNormal;
in vec4 vLightSpacePos;

uniform vec3 uCameraPos;
uniform vec3 uLightPos;
uniform vec3 uLightColor;
uniform uint uMaterialId;
uniform uint uPrimFlags;
uniform sampler2D uShadowMap;
uniform int uImperfectMaterials;

out vec4 FragColor;

float computeShadow(vec4 lightSpacePos, vec3 N, vec3 L) {
    vec3 projCoords = lightSpacePos.xyz / lightSpacePos.w;
    projCoords = projCoords * 0.5 + 0.5;
    if (projCoords.z > 1.0 || projCoords.x < 0.0 || projCoords.x > 1.0 ||
        projCoords.y < 0.0 || projCoords.y > 1.0) {
        return 0.0;
    }

    float currentDepth = projCoords.z;
    float bias = max(0.0045 * (1.0 - dot(N, L)), 0.0012);

    // 3x3 PCF for clean raster shadow edges without heavy acne
    float shadow = 0.0;
    vec2 texelSize = 1.0 / vec2(textureSize(uShadowMap, 0));
    for (int x = -1; x <= 1; ++x) {
        for (int y = -1; y <= 1; ++y) {
            float pcfDepth = texture(uShadowMap, projCoords.xy + vec2(x, y) * texelSize).r;
            shadow += (currentDepth - bias > pcfDepth) ? 1.0 : 0.0;
        }
    }
    return shadow / 9.0;
}

void main() {
    GpuMaterial mat = uMaterials[uMaterialId];

    // Emissive geometry simply outputs its emission (no GI bounce onto neighbors in rasterization)
    if (mat.type == MAT_EMISSIVE) {
        FragColor = vec4(mat.emission.rgb * min(mat.emission.a, 4.0), 1.0);
        return;
    }

    vec3 Ng = normalize(vWorldNormal);
    vec3 V = normalize(uCameraPos - vWorldPos);
    bool imperfect = (uImperfectMaterials != 0);
    SurfaceSample surf = evalSurface(vWorldPos, Ng, mat, uPrimFlags, imperfect);
    vec3 N = imperfect ? safeShadingNormal(surf.normal, Ng, V) : Ng;

    vec3 toLight = uLightPos - vWorldPos;
    float dist = length(toLight);
    vec3 L = toLight / max(dist, 0.0001);
    vec3 H = normalize(L + V);

    vec3 baseColor = surf.albedo;

    float NdotL = max(dot(N, L), 0.0);
    float NdotH = max(dot(N, H), 0.0);
    float NdotV = max(dot(N, V), 0.0);

    // Distance attenuation from ceiling point light
    float attenuation = 16.0 / (1.0 + 0.35 * dist * dist);
    float shadow = (NdotL > 0.0) ? computeShadow(vLightSpacePos, Ng, L) : 1.0;

    // Constant low ambient term in place of GI
    vec3 ambient = baseColor * 0.08;

    if (mat.type == MAT_DIELECTRIC) {
        // Fake alpha transparency + Blinn-Phong specular highlight (with Beer-Lambert tint in imperfect mode)
        float fresnel = imperfect ? evalDielectricFresnel(NdotV, mat.ior) : pow(1.0 - NdotV, 4.0);
        float spec = pow(NdotH, 160.0) * 1.4;
        vec3 glassTint = imperfect ? evalGlassAbsorption(1.32 * NdotV) : baseColor;
        vec3 color = glassTint * (0.12 + 0.25 * NdotL) + uLightColor * spec * (1.0 - shadow) + vec3(0.28) * fresnel;
        float alpha = clamp(0.18 + 0.58 * fresnel + 0.35 * spec, 0.15, 0.88);
        FragColor = vec4(color, alpha);
        return;
    }

    if (mat.type == MAT_METAL) {
        // Basic specular approximation without reflecting other scene geometry
        float shininess = mix(180.0, 12.0, clamp(surf.roughness, 0.0, 1.0));
        float spec = pow(NdotH, shininess) * mix(1.3, 0.25, surf.roughness);
        vec3 diffuse = baseColor * NdotL * 0.22;
        vec3 specular = baseColor * uLightColor * spec;
        vec3 color = ambient * 1.2 + (1.0 - shadow) * attenuation * (diffuse + specular);
        FragColor = vec4(color, 1.0);
        return;
    }

    // Diffuse (with Fresnel specular sheen on matte surfaces & floor in imperfect mode)
    vec3 diffuse = baseColor * uLightColor * NdotL;
    vec3 specular = vec3(0.0);
    if (imperfect) {
        float fresnel = evalDielectricFresnel(NdotV, surf.ior) * surf.coatWeight;
        float shininess = mix(140.0, 10.0, clamp(surf.roughness, 0.0, 1.0));
        float spec = pow(NdotH, shininess) * fresnel * mix(1.35, 0.28, surf.roughness);
        specular = uLightColor * spec;
        // Subtle grazing ambient sheen on matte dielectrics
        ambient += vec3(0.06) * fresnel * (1.0 - 0.5 * surf.roughness);
    } else if ((uPrimFlags & PRIM_FLAG_FLOOR_CHECKER) != 0u) {
        float shininess = mix(128.0, 8.0, clamp(mat.roughness, 0.0, 1.0));
        float spec = pow(NdotH, shininess) * mix(0.45, 0.04, mat.roughness);
        specular = uLightColor * spec;
    }

    vec3 color = ambient + (1.0 - shadow) * attenuation * (diffuse + specular);
    FragColor = vec4(color, 1.0);
}
