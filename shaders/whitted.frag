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
#include "common/intersections.glsl"
#include "common/materials.glsl"

in vec2 vUv;

uniform vec3 uCameraPos;
uniform mat4 uInvViewProj;
uniform int uPrimCount;
uniform int uMaxBounces;
uniform vec3 uLightPos;
uniform vec3 uLightColor;
uniform int uImperfectMaterials;

out vec4 FragColor;

struct RayTask {
    vec3 origin;
    vec3 dir;
    vec3 weight;
    int depth;
};

vec3 evalDirectLighting(HitRecord rec, SurfaceSample surf, vec3 Ns, vec3 viewDir, bool imperfect) {
    vec3 baseColor = surf.albedo;

    // Constant low ambient (no GI in Whitted RT)
    vec3 color = baseColor * 0.08;

    vec3 toLight = uLightPos - rec.pos;
    float distSq = dot(toLight, toLight);
    float dist = sqrt(max(distSq, 1e-6));
    vec3 L = toLight / dist;
    float NdotL = max(dot(Ns, L), 0.0);
    // Match the ceiling area light's downward cosine emission profile
    float lightCos = max(dot(vec3(0.0, -1.0, 0.0), -L), 0.0);

    if (NdotL > 0.0 && lightCos > 0.0 && dot(rec.normal, L) > 0.0) {
        Ray shadowRay;
        shadowRay.origin = rec.pos + rec.normal * 0.0015;
        shadowRay.dir = L;
        if (!isOccluded(shadowRay, dist - 0.01, uPrimCount)) {
            // Physically matched inverse-square falloff (targetPower / PI ~= 5.73, tuned to 6.2)
            float attenuation = (6.2 * lightCos) / (distSq + 0.25);
            vec3 H = normalize(L + viewDir);
            float NdotH = max(dot(Ns, H), 0.0);
            float spec = 0.0;
            if (imperfect) {
                float NdotV = clamp(dot(Ns, viewDir), 0.0, 1.0);
                float fresnel = evalDielectricFresnel(NdotV, surf.ior) * surf.coatWeight;
                float shininess = mix(160.0, 12.0, clamp(surf.roughness, 0.0, 1.0));
                spec = pow(NdotH, shininess) * fresnel * mix(1.4, 0.35, surf.roughness);
            } else {
                spec = pow(NdotH, 96.0) * 0.35;
            }
            color += (baseColor * NdotL + vec3(spec)) * uLightColor * attenuation;
        }
    }
    return color;
}

void main() {
    Ray primary = generateCameraRay(vUv, uCameraPos, uInvViewProj);

    const int MAX_STACK = 24;
    RayTask stack[MAX_STACK];
    int sp = 0;

    stack[sp++] = RayTask(primary.origin, primary.dir, vec3(1.0), 0);

    vec3 totalColor = vec3(0.0);
    const vec3 bgColor = vec3(0.03, 0.035, 0.045);

    while (sp > 0) {
        RayTask task = stack[--sp];
        if (task.depth > uMaxBounces || max(task.weight.r, max(task.weight.g, task.weight.b)) < 0.002) {
            continue;
        }

        Ray ray;
        ray.origin = task.origin;
        ray.dir = task.dir;

        HitRecord rec;
        if (!intersectScene(ray, EPS, INF, uPrimCount, rec)) {
            totalColor += task.weight * bgColor;
            continue;
        }

        GpuMaterial mat = uMaterials[rec.materialId];

        if (mat.type == MAT_EMISSIVE) {
            totalColor += task.weight * mat.emission.rgb * min(mat.emission.a, 4.0);
            continue;
        }

        vec3 V = -ray.dir;
        bool imperfect = (uImperfectMaterials != 0);
        vec3 Ng = rec.normal;
        SurfaceSample surf = evalSurface(rec.pos, Ng, mat, rec.flags, imperfect);
        vec3 Ns = imperfect ? safeShadingNormal(surf.normal, Ng, V) : Ng;

        if (mat.type == MAT_DIELECTRIC) {
            if (imperfect && !rec.frontFace) {
                task.weight *= evalGlassAbsorption(rec.t);
            }

            float eta = rec.frontFace ? (1.0 / mat.ior) : mat.ior;
            float cosTheta = clamp(dot(V, Ns), 0.0, 1.0);
            float sin2Theta = max(0.0, 1.0 - cosTheta * cosTheta);
            float eta2Sin2 = eta * eta * sin2Theta;
            bool cannotRefract = eta2Sin2 > 1.0;

            float fresnelCos = rec.frontFace ? cosTheta : sqrt(max(0.0, 1.0 - eta2Sin2));
            float fresnel = cannotRefract ? 1.0 : schlickFresnel(fresnelCos, mat.ior);

            // Ideal reflection ray
            if (sp < MAX_STACK && fresnel > 0.005) {
                vec3 reflDir = reflect(ray.dir, Ns);
                if (dot(reflDir, Ng) <= 0.0) {
                    reflDir = reflect(ray.dir, Ng);
                }
                stack[sp++] = RayTask(rec.pos + Ng * 0.0015, reflDir,
                                      task.weight * fresnel, task.depth + 1);
            }

            // Ideal refraction ray
            if (!cannotRefract && sp < MAX_STACK && (1.0 - fresnel) > 0.005) {
                vec3 refrDir = refract(ray.dir, Ns, eta);
                if (dot(refrDir, Ng) >= 0.0 || dot(refrDir, refrDir) < 1e-8) {
                    refrDir = refract(ray.dir, Ng, eta);
                }
                if (dot(refrDir, Ng) < 0.0 && dot(refrDir, refrDir) > 1e-8) {
                    vec3 refrTint = imperfect ? vec3(1.0) : mat.albedo.rgb;
                    stack[sp++] = RayTask(rec.pos - Ng * 0.0015, normalize(refrDir),
                                          task.weight * refrTint * (1.0 - fresnel), task.depth + 1);
                }
            }
            continue;
        }

        if (mat.type == MAT_METAL) {
            // Ideal mirror reflection (with perturbed normal & modulated reflectance in imperfect mode)
            if (sp < MAX_STACK) {
                vec3 reflDir = reflect(ray.dir, Ns);
                if (dot(reflDir, Ng) <= 0.0) {
                    reflDir = reflect(ray.dir, Ng);
                }
                float reflScale = imperfect ? mix(0.94, 0.55, surf.roughness) : 0.92;
                stack[sp++] = RayTask(rec.pos + Ng * 0.0015, reflDir,
                                      task.weight * surf.albedo * reflScale, task.depth + 1);
            }
            // Add slight direct specular highlight
            vec3 toLight = uLightPos - rec.pos;
            float distSq = dot(toLight, toLight);
            float dist = sqrt(max(distSq, 1e-6));
            vec3 L = toLight / dist;
            float NdotL = max(dot(Ns, L), 0.0);
            float lightCos = max(dot(vec3(0.0, -1.0, 0.0), -L), 0.0);
            if (NdotL > 0.0 && lightCos > 0.0 && dot(Ng, L) > 0.0) {
                Ray shadowRay = Ray(rec.pos + Ng * 0.0015, L);
                if (!isOccluded(shadowRay, dist - 0.01, uPrimCount)) {
                    float attenuation = (6.2 * lightCos) / (distSq + 0.25);
                    vec3 H = normalize(L + V);
                    float shininess = imperfect ? mix(256.0, 18.0, surf.roughness) : 256.0;
                    float spec = pow(max(dot(Ns, H), 0.0), shininess);
                    totalColor += task.weight * surf.albedo * uLightColor * spec * attenuation * 1.5;
                }
            }
            continue;
        }

        // Diffuse surface (checkerboard floor also gets reflection in Whitted RT)
        if ((rec.flags & PRIM_FLAG_FLOOR_CHECKER) != 0u) {
            float reflWeight = 0.35;
            if (imperfect) {
                float NdotV = clamp(dot(Ns, V), 0.0, 1.0);
                float fresnel = evalDielectricFresnel(NdotV, surf.ior);
                reflWeight = clamp(fresnel * 1.4, 0.04, 0.85) * surf.coatWeight * (1.0 - 0.65 * surf.roughness);
            }
            totalColor += task.weight * (1.0 - reflWeight) * evalDirectLighting(rec, surf, Ns, V, imperfect);
            if (sp < MAX_STACK && reflWeight > 0.01) {
                vec3 reflDir = reflect(ray.dir, Ns);
                if (dot(reflDir, Ng) <= 0.0) {
                    reflDir = reflect(ray.dir, Ng);
                }
                stack[sp++] = RayTask(rec.pos + Ng * 0.0015, reflDir,
                                      task.weight * reflWeight, task.depth + 1);
            }
        } else {
            totalColor += task.weight * evalDirectLighting(rec, surf, Ns, V, imperfect);
        }
    }

    FragColor = vec4(totalColor, 1.0);
}
