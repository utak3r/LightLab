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
// Analytical intersections, PCG RNG, BRDF & Fresnel helpers

const float PI = 3.14159265359;
const float INF = 1e20;
const float EPS = 1e-4;

struct Ray {
    vec3 origin;
    vec3 dir;
};

struct HitRecord {
    float t;
    vec3 pos;
    vec3 normal;      // Always oriented against the incoming ray
    bool frontFace;
    uint primIdx;
    uint materialId;
    uint flags;
};

// Fast PCG 32-bit hash RNG
uint pcgHash(uint v) {
    uint state = v * 747796405u + 2891336453u;
    uint word = ((state >> ((state >> 28u) + 4u)) ^ state) * 277803737u;
    return (word >> 22u) ^ word;
}

float rand01(inout uint state) {
    state = pcgHash(state);
    return float(state) * (1.0 / 4294967296.0);
}

vec2 rand2(inout uint state) {
    return vec2(rand01(state), rand01(state));
}

// Orthonormal basis (Duff et al., 2017)
void buildONB(vec3 n, out vec3 t, out vec3 b) {
    float s = (n.z >= 0.0) ? 1.0 : -1.0;
    float a = -1.0 / (s + n.z);
    float c = n.x * n.y * a;
    t = vec3(1.0 + s * n.x * n.x * a, s * c, -s * n.x);
    b = vec3(c, s + n.y * n.y * a, -n.y);
}

vec3 sampleCosineHemisphere(vec3 n, inout uint state) {
    vec2 u = rand2(state);
    float r = sqrt(u.x);
    float phi = 2.0 * PI * u.y;
    vec3 localDir = vec3(r * cos(phi), r * sin(phi), sqrt(max(0.0, 1.0 - u.x)));
    vec3 t, b;
    buildONB(n, t, b);
    return normalize(localDir.x * t + localDir.y * b + localDir.z * n);
}

vec3 sampleUniformSphere(inout uint state) {
    vec2 u = rand2(state);
    float z = 1.0 - 2.0 * u.x;
    float r = sqrt(max(0.0, 1.0 - z * z));
    float phi = 2.0 * PI * u.y;
    return vec3(r * cos(phi), r * sin(phi), z);
}

float schlickFresnel(float cosine, float ior) {
    float r0 = (1.0 - ior) / (1.0 + ior);
    r0 = r0 * r0;
    return r0 + (1.0 - r0) * pow(clamp(1.0 - cosine, 0.0, 1.0), 5.0);
}

bool intersectSphere(Ray ray, vec3 center, float radius, float tMin, float tMax,
                     out float tHit, out vec3 outwardNormal) {
    vec3 oc = ray.origin - center;
    float b = dot(oc, ray.dir);
    float c = dot(oc, oc) - radius * radius;
    float disc = b * b - c;
    if (disc < 0.0) {
        return false;
    }
    float sqrtD = sqrt(disc);
    float t = -b - sqrtD;
    if (t < tMin || t > tMax) {
        t = -b + sqrtD;
        if (t < tMin || t > tMax) {
            return false;
        }
    }
    tHit = t;
    outwardNormal = (ray.origin + ray.dir * t - center) / radius;
    return true;
}

bool intersectBox(Ray ray, vec3 center, vec3 halfExtents, float tMin, float tMax,
                  out float tHit, out vec3 outwardNormal) {
    vec3 boxMin = center - halfExtents;
    vec3 boxMax = center + halfExtents;
    vec3 safeDir = mix(ray.dir, vec3(1e-8), lessThan(abs(ray.dir), vec3(1e-8)));
    vec3 invDir = 1.0 / safeDir;

    vec3 t0 = (boxMin - ray.origin) * invDir;
    vec3 t1 = (boxMax - ray.origin) * invDir;

    vec3 tSmall = min(t0, t1);
    vec3 tBig   = max(t0, t1);

    float tEnter = max(max(tSmall.x, tSmall.y), tSmall.z);
    float tExit  = min(min(tBig.x, tBig.y), tBig.z);

    if (tExit < max(tEnter, tMin) || tEnter > tMax) {
        return false;
    }

    float t = (tEnter >= tMin) ? tEnter : tExit;
    if (t < tMin || t > tMax) {
        return false;
    }

    tHit = t;
    vec3 localP = (ray.origin + ray.dir * t - center) / max(halfExtents, vec3(1e-6));
    vec3 absP = abs(localP);
    if (absP.x >= absP.y && absP.x >= absP.z) {
        outwardNormal = vec3(sign(localP.x), 0.0, 0.0);
    } else if (absP.y >= absP.z) {
        outwardNormal = vec3(0.0, sign(localP.y), 0.0);
    } else {
        outwardNormal = vec3(0.0, 0.0, sign(localP.z));
    }
    return true;
}

bool intersectScene(Ray ray, float tMin, float tMax, int primCount, out HitRecord rec) {
    bool hitAnything = false;
    float closest = tMax;

    for (int i = 0; i < primCount; ++i) {
        GpuPrimitive prim = uPrimitives[i];
        float tHit;
        vec3 outwardNormal;
        bool hit = false;

        if (prim.type == PRIM_SPHERE) {
            hit = intersectSphere(ray, prim.position.xyz, prim.position.w, tMin, closest, tHit, outwardNormal);
        } else {
            hit = intersectBox(ray, prim.position.xyz, prim.halfExtents.xyz, tMin, closest, tHit, outwardNormal);
        }

        if (hit) {
            hitAnything = true;
            closest = tHit;
            rec.t = tHit;
            rec.pos = ray.origin + ray.dir * tHit;
            rec.frontFace = dot(ray.dir, outwardNormal) < 0.0;
            rec.normal = rec.frontFace ? outwardNormal : -outwardNormal;
            rec.primIdx = uint(i);
            rec.materialId = prim.materialId;
            rec.flags = prim.flags;
        }
    }
    return hitAnything;
}

bool isOccluded(Ray ray, float maxDist, int primCount) {
    for (int i = 0; i < primCount; ++i) {
        GpuPrimitive prim = uPrimitives[i];
        if ((prim.flags & PRIM_FLAG_AREA_LIGHT) != 0u) {
            continue;
        }
        float tHit;
        vec3 n;
        bool hit = false;
        if (prim.type == PRIM_SPHERE) {
            hit = intersectSphere(ray, prim.position.xyz, prim.position.w, EPS, maxDist, tHit, n);
        } else {
            hit = intersectBox(ray, prim.position.xyz, prim.halfExtents.xyz, EPS, maxDist, tHit, n);
        }
        if (hit) {
            return true;
        }
    }
    return false;
}

Ray generateCameraRay(vec2 uv, vec3 camPos, mat4 invViewProj) {
    vec2 ndc = uv * 2.0 - 1.0;
    vec4 nearPt = invViewProj * vec4(ndc, -1.0, 1.0);
    vec4 farPt  = invViewProj * vec4(ndc,  1.0, 1.0);
    nearPt /= nearPt.w;
    farPt  /= farPt.w;

    Ray r;
    r.origin = camPos;
    r.dir = normalize(farPt.xyz - nearPt.xyz);
    return r;
}
