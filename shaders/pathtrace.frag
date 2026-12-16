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

uniform sampler2D uPrevAccum;
uniform vec3 uCameraPos;
uniform vec3 uCameraForward;
uniform vec3 uCameraRight;
uniform vec3 uCameraUp;
uniform float uFocusDist;
uniform float uApertureRadius;
uniform mat4 uInvViewProj;
uniform vec2 uResolution;
uniform int uPrimCount;
uniform int uMaxBounces;
uniform uint uFrameIndex;
uniform uint uSampleCount;
uniform int uImperfectMaterials;

uniform vec3 uAreaLightCenter;
uniform vec3 uAreaLightHalfExtents;
uniform vec3 uAreaLightEmission; // rgb * strength

out vec4 FragColor;

vec3 safeNormalize(vec3 v, vec3 fallback) {
    float lenSq = dot(v, v);
    return (lenSq > 1e-10) ? (v * inversesqrt(lenSq)) : fallback;
}

vec3 sampleAreaLightDirect(vec3 pos, vec3 geomNormal, vec3 shadingNormal, vec3 albedo, inout uint rng) {
    vec2 u = rand2(rng) * 2.0 - 1.0;
    vec3 lightPt = uAreaLightCenter + vec3(
        u.x * uAreaLightHalfExtents.x,
        -uAreaLightHalfExtents.y - 0.002,
        u.y * uAreaLightHalfExtents.z
    );

    vec3 toLight = lightPt - pos;
    float distSq = dot(toLight, toLight);
    float dist = sqrt(max(distSq, 1e-6));
    vec3 L = toLight / dist;

    float NdotL = dot(shadingNormal, L);
    if (NdotL <= 0.0 || dot(geomNormal, L) <= 0.0) {
        return vec3(0.0);
    }

    // Area light points downward (0, -1, 0)
    vec3 lightNormal = vec3(0.0, -1.0, 0.0);
    float lightCos = dot(lightNormal, -L);
    if (lightCos <= 0.0) {
        return vec3(0.0);
    }

    Ray shadowRay;
    shadowRay.origin = pos + geomNormal * 0.0015;
    shadowRay.dir = L;
    if (isOccluded(shadowRay, dist - 0.01, uPrimCount)) {
        return vec3(0.0);
    }

    float lightArea = (2.0 * uAreaLightHalfExtents.x) * (2.0 * uAreaLightHalfExtents.z);
    // Unbiased Monte Carlo estimator for Lambertian BRDF (albedo / PI) * L_e * cosTheta * cosLight * Area / dist^2
    return (albedo / PI) * uAreaLightEmission * (NdotL * lightCos * lightArea / max(distSq, 0.02));
}

vec3 tracePath(Ray ray, inout uint rng) {
    vec3 radiance = vec3(0.0);
    vec3 throughput = vec3(1.0);
    bool lastBounceSpecular = true;
    const vec3 bgColor = vec3(0.03, 0.035, 0.045);
    const bool imperfect = (uImperfectMaterials != 0);

    for (int bounce = 0; bounce <= uMaxBounces; ++bounce) {
        HitRecord rec;
        if (!intersectScene(ray, EPS, INF, uPrimCount, rec)) {
            radiance += throughput * bgColor;
            break;
        }

        GpuMaterial mat = uMaterials[rec.materialId];

        if (mat.type == MAT_EMISSIVE) {
            bool isPrimaryAreaLight = (rec.flags & PRIM_FLAG_AREA_LIGHT) != 0u;
            // Avoid double-counting the primary area light after a diffuse NEE bounce,
            // while always capturing non-area emissive geometry (e.g. neon pillar) and specular reflections.
            if (!isPrimaryAreaLight || lastBounceSpecular) {
                radiance += throughput * mat.emission.rgb * mat.emission.a;
            }
            break;
        }

        vec3 Ng = rec.normal;
        vec3 V = -ray.dir;
        SurfaceSample surf = evalSurface(rec.pos, Ng, mat, rec.flags, imperfect);
        vec3 Ns = imperfect ? safeShadingNormal(surf.normal, Ng, V) : Ng;

        if (mat.type == MAT_DIELECTRIC) {
            // Beer-Lambert volume absorption for path segments traveling inside the glass
            if (imperfect && !rec.frontFace) {
                throughput *= evalGlassAbsorption(rec.t);
            }

            float eta = rec.frontFace ? (1.0 / mat.ior) : mat.ior;
            float cosTheta = clamp(dot(V, Ns), 0.0, 1.0);
            float sin2Theta = max(0.0, 1.0 - cosTheta * cosTheta);
            float eta2Sin2 = eta * eta * sin2Theta;
            bool cannotRefract = eta2Sin2 > 1.0;

            float fresnelCos = rec.frontFace ? cosTheta : sqrt(max(0.0, 1.0 - eta2Sin2));
            float reflectProb = cannotRefract ? 1.0 : schlickFresnel(fresnelCos, mat.ior);
            if (rand01(rng) < reflectProb) {
                vec3 reflDir = reflect(ray.dir, Ns);
                if (imperfect && surf.roughness > 0.001) {
                    float fuzz = surf.roughness * surf.roughness;
                    reflDir = safeNormalize(reflDir + fuzz * sampleUniformSphere(rng), reflDir);
                }
                if (dot(reflDir, Ng) <= 0.0) {
                    reflDir = reflect(ray.dir, Ng);
                }
                ray.dir = reflDir;
                ray.origin = rec.pos + Ng * 0.0015;
            } else {
                vec3 refrDir = refract(ray.dir, Ns, eta);
                if (imperfect && surf.roughness > 0.001) {
                    float fuzz = surf.roughness * surf.roughness * 0.5;
                    refrDir = safeNormalize(refrDir + fuzz * sampleUniformSphere(rng), refrDir);
                }
                if (dot(refrDir, Ng) >= 0.0 || dot(refrDir, refrDir) < 1e-8) {
                    refrDir = refract(ray.dir, Ng, eta);
                }
                if (dot(refrDir, Ng) >= 0.0 || dot(refrDir, refrDir) < 1e-8) {
                    ray.dir = reflect(ray.dir, Ng);
                    ray.origin = rec.pos + Ng * 0.0015;
                } else {
                    ray.dir = normalize(refrDir);
                    ray.origin = rec.pos - Ng * 0.0015;
                    if (!imperfect) {
                        throughput *= mat.albedo.rgb;
                    }
                }
            }
            lastBounceSpecular = true;
            continue;
        }

        if (mat.type == MAT_METAL) {
            vec3 reflected = reflect(ray.dir, Ns);
            float fuzz = surf.roughness * surf.roughness;
            vec3 scattered = safeNormalize(reflected + fuzz * sampleUniformSphere(rng), reflected);
            if (dot(scattered, Ng) <= 0.0) {
                if (imperfect) {
                    vec3 reflG = reflect(ray.dir, Ng);
                    scattered = safeNormalize(reflG + fuzz * sampleUniformSphere(rng), reflG);
                }
                if (dot(scattered, Ng) <= 0.0) {
                    break;
                }
            }
            throughput *= surf.albedo;
            ray.origin = rec.pos + Ng * 0.0015;
            ray.dir = scattered;
            lastBounceSpecular = true;
            continue;
        }

        // Diffuse (and glossy floor / dielectric Fresnel coat in imperfect mode)
        vec3 baseColor = surf.albedo;
        bool isFloor = (rec.flags & PRIM_FLAG_FLOOR_CHECKER) != 0u;

        if (imperfect) {
            // Physically based dielectric Fresnel specular on both floor and matte surfaces
            float NdotV = clamp(dot(Ns, V), 0.0, 1.0);
            float fresnel = evalDielectricFresnel(NdotV, surf.ior) * surf.coatWeight;
            float specProb = clamp(fresnel, 0.0, 0.95);
            if (rand01(rng) < specProb) {
                vec3 reflected = reflect(ray.dir, Ns);
                float fuzz = surf.roughness * surf.roughness;
                vec3 scattered = safeNormalize(reflected + fuzz * sampleUniformSphere(rng), reflected);
                if (dot(scattered, Ng) <= 0.0) {
                    vec3 reflG = reflect(ray.dir, Ng);
                    scattered = safeNormalize(reflG + fuzz * sampleUniformSphere(rng), reflG);
                }
                if (dot(scattered, Ng) <= 0.0) {
                    break;
                }
                ray.origin = rec.pos + Ng * 0.0015;
                ray.dir = scattered;
                lastBounceSpecular = true;
                continue;
            }
        } else if (isFloor) {
            // Original glossy clearcoat lobe on floor controlled by roughness
            float glossyProb = 0.35;
            if (rand01(rng) < glossyProb) {
                vec3 reflected = reflect(ray.dir, Ng);
                float fuzz = mat.roughness * mat.roughness;
                vec3 scattered = safeNormalize(reflected + fuzz * sampleUniformSphere(rng), reflected);
                if (dot(scattered, Ng) <= 0.0) {
                    break;
                }
                ray.origin = rec.pos + Ng * 0.0015;
                ray.dir = scattered;
                lastBounceSpecular = true;
                continue;
            }
        }

        // Direct area light sampling (NEE) for smooth, low-noise soft shadows
        radiance += throughput * sampleAreaLightDirect(rec.pos, Ng, Ns, baseColor, rng);

        // Indirect diffuse bounce (cosine-weighted hemisphere -> PDF = cosTheta / PI cancels out)
        vec3 diffDir = sampleCosineHemisphere(Ns, rng);
        if (dot(diffDir, Ng) <= 0.0) {
            diffDir = sampleCosineHemisphere(Ng, rng);
        }
        throughput *= baseColor;
        ray.origin = rec.pos + Ng * 0.0015;
        ray.dir = diffDir;
        lastBounceSpecular = false;

        // Russian roulette termination after bounce 2 to reduce wasted paths
        if (bounce >= 2) {
            float p = clamp(max(throughput.r, max(throughput.g, throughput.b)), 0.05, 0.95);
            if (rand01(rng) > p) {
                break;
            }
            throughput /= p;
        }
    }

    // Gentle firefly clamp to keep Monte Carlo variance stable
    return min(radiance, vec3(25.0));
}

vec2 sampleUnitDisk(inout uint state) {
    vec2 u = rand2(state);
    float r = sqrt(u.x);
    float theta = 2.0 * PI * u.y;
    return vec2(r * cos(theta), r * sin(theta));
}

void main() {
    uvec2 pixel = uvec2(gl_FragCoord.xy);
    uint rng = pcgHash(pixel.x + pcgHash(pixel.y + pcgHash(uFrameIndex)));

    // Sub-pixel jitter for antialiasing
    vec2 jitter = (rand2(rng) - 0.5) / max(uResolution, vec2(1.0));
    Ray primary = generateCameraRay(vUv + jitter, uCameraPos, uInvViewProj);

    // Thin-lens depth of field: planar focal plane through the center between the two spheres
    if (uApertureRadius > 1e-5) {
        float cosView = max(dot(primary.dir, uCameraForward), 0.001);
        vec3 focusPt = primary.origin + primary.dir * (uFocusDist / cosView);
        vec2 lensOffset = sampleUnitDisk(rng) * uApertureRadius;
        primary.origin = uCameraPos + uCameraRight * lensOffset.x + uCameraUp * lensOffset.y;
        primary.dir = normalize(focusPt - primary.origin);
    }

    vec3 currentSample = tracePath(primary, rng);
    if (any(isnan(currentSample)) || any(isinf(currentSample))) {
        currentSample = vec3(0.0);
    }

    if (uSampleCount <= 1u) {
        FragColor = vec4(currentSample, 1.0);
    } else {
        vec3 prevColor = texelFetch(uPrevAccum, ivec2(gl_FragCoord.xy), 0).rgb;
        vec3 accumulated = mix(prevColor, currentSample, 1.0 / float(uSampleCount));
        FragColor = vec4(accumulated, 1.0);
    }
}
