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
// Procedural imperfect materials: 3D noise/fBM, normal perturbation,
// modulated roughness, recessed floor grout, matte Fresnel specular, and Beer-Lambert glass absorption.

struct SurfaceSample {
    vec3 albedo;
    vec3 normal;
    float roughness;
    float coatWeight;
    float ior;
};

// Classic soda-lime glass absorption coefficient (per meter):
// Red absorbs strongest, green least -> realistic subtle emerald-aqua thickness tint.
const vec3 GLASS_ABSORPTION_SIGMA = vec3(0.45, 0.11, 0.21);

vec3 evalGlassAbsorption(float distanceThroughGlass) {
    return exp(-GLASS_ABSORPTION_SIGMA * max(distanceThroughGlass, 0.0));
}

float evalDielectricFresnel(float cosTheta, float ior) {
    float r0 = (1.0 - ior) / (1.0 + ior);
    r0 = r0 * r0;
    return r0 + (1.0 - r0) * pow(clamp(1.0 - cosTheta, 0.0, 1.0), 5.0);
}

// Fast deterministic lattice hash in [0, 1]
float hash31(vec3 p) {
    p = fract(p * vec3(0.1031, 0.1030, 0.0973));
    p += dot(p, p.yxz + 33.33);
    return fract((p.x + p.y) * p.z);
}

float hash21(vec2 p) {
    p = fract(p * vec2(123.34, 456.21));
    p += dot(p, p + 45.32);
    return fract(p.x * p.y);
}

// Smooth quintic 3D value noise returning vec4(value, d/dx, d/dy, d/dz)
vec4 valueNoise3DGrad(vec3 x) {
    vec3 i = floor(x);
    vec3 f = fract(x);

    // Quintic Hermite interpolation and its derivative
    vec3 u  = f * f * f * (f * (f * 6.0 - 15.0) + 10.0);
    vec3 du = 30.0 * f * f * (f * (f - 2.0) + 1.0);

    float a = hash31(i + vec3(0.0, 0.0, 0.0));
    float b = hash31(i + vec3(1.0, 0.0, 0.0));
    float c = hash31(i + vec3(0.0, 1.0, 0.0));
    float d = hash31(i + vec3(1.0, 1.0, 0.0));
    float e = hash31(i + vec3(0.0, 0.0, 1.0));
    float g = hash31(i + vec3(1.0, 0.0, 1.0));
    float h = hash31(i + vec3(0.0, 1.0, 1.0));
    float k = hash31(i + vec3(1.0, 1.0, 1.0));

    float k0 = a;
    float k1 = b - a;
    float k2 = c - a;
    float k3 = e - a;
    float k4 = a - b - c + d;
    float k5 = a - c - e + h;
    float k6 = a - b - e + g;
    float k7 = -a + b + c - d + e - g - h + k;

    float val = k0 + k1 * u.x + k2 * u.y + k3 * u.z
              + k4 * u.x * u.y + k5 * u.y * u.z + k6 * u.z * u.x
              + k7 * u.x * u.y * u.z;

    vec3 grad = du * vec3(
        k1 + k4 * u.y + k6 * u.z + k7 * u.y * u.z,
        k2 + k5 * u.z + k4 * u.x + k7 * u.z * u.x,
        k3 + k6 * u.x + k5 * u.y + k7 * u.x * u.y
    );

    return vec4(val, grad);
}

// 3-octave fBM returning vec4(value in ~[0,1], analytical gradient)
vec4 fbm3DGrad(vec3 p) {
    vec4 n0 = valueNoise3DGrad(p);
    vec4 n1 = valueNoise3DGrad(p * 2.07 + vec3(13.1, 7.7, 5.3));
    vec4 n2 = valueNoise3DGrad(p * 4.19 + vec3(29.4, 19.2, 11.8));

    float val = (n0.x * 0.58 + n1.x * 0.28 + n2.x * 0.14);
    vec3 grad = (n0.yzw * 0.58 + n1.yzw * (0.28 * 2.07) + n2.yzw * (0.14 * 4.19));
    return vec4(val, grad);
}

// Perturb normal by projecting a 3D scalar field gradient onto the tangent plane
vec3 perturbNormal(vec3 Ng, vec3 grad, float strength) {
    vec3 tGrad = grad - Ng * dot(grad, Ng);
    return normalize(Ng - tGrad * strength);
}

// Prevent perturbed normals from pointing away from the viewer at grazing silhouettes
vec3 safeShadingNormal(vec3 Ns, vec3 Ng, vec3 V) {
    float ndotv = dot(Ns, V);
    if (ndotv < 0.04) {
        float t = clamp((0.04 - ndotv) / max(dot(Ng, V) - ndotv, 0.001), 0.0, 1.0);
        Ns = normalize(mix(Ns, Ng, t));
    }
    return Ns;
}

SurfaceSample evalImperfectFloor(vec3 worldPos, vec3 Ng, GpuMaterial mat) {
    SurfaceSample s;
    const float tileSize = 0.75;
    vec2 tileCoord = worldPos.xz / tileSize;
    vec2 cell = floor(tileCoord);
    vec2 f = fract(tileCoord);

    float parity = mod(cell.x + cell.y, 2.0);
    float tileRand = hash21(cell);
    float tileRand2 = hash21(cell + vec2(17.3, 41.9));

    // Distance to nearest tile edge in normalized tile units [0, 0.5]
    float dx = min(f.x, 1.0 - f.x);
    float dz = min(f.y, 1.0 - f.y);
    float edgeDist = min(dx, dz);

    // Recessed grout joint + beveled chamfer transition
    const float groutHalf = 0.017;
    const float bevelEnd  = 0.046;
    float groutMask = 1.0 - smoothstep(groutHalf - 0.004, groutHalf + 0.005, edgeDist);

    // Stone veining and subtle macro smudges
    vec4 stoneFbm = fbm3DGrad(vec3(worldPos.x * 3.8 + tileRand * 11.0, 0.35, worldPos.z * 3.8 + tileRand2 * 11.0));
    vec4 smudge   = fbm3DGrad(vec3(worldPos.x * 1.15, 1.7, worldPos.z * 1.15));
    vec4 groutGrain = valueNoise3DGrad(worldPos * 42.0);

    // Physically plausible linear tile albedos (travertine light, honed basalt dark)
    vec3 lightTile = vec3(0.51, 0.48, 0.43) * (0.91 + 0.14 * tileRand) * (0.93 + 0.13 * stoneFbm.x);
    vec3 darkTile  = vec3(0.056, 0.060, 0.066) * (0.88 + 0.20 * tileRand) * (0.90 + 0.18 * stoneFbm.x);
    vec3 tileAlbedo = mix(darkTile, lightTile, parity);

    // Recessed mortar grout albedo with cavity darkening
    vec3 groutAlbedo = vec3(0.145, 0.140, 0.132) * (0.82 + 0.28 * groutGrain.x);
    float cavityAO = mix(1.0, 0.56, groutMask);
    // Subtle edge darkening right along the chamfer lip
    float bevelAO = mix(0.88, 1.0, smoothstep(groutHalf, bevelEnd, edgeDist));

    s.albedo = clamp(mix(tileAlbedo * bevelAO, groutAlbedo * cavityAO, groutMask), vec3(0.03), vec3(0.65));

    // Modulated roughness around the user's floor roughness slider; grout stays very rough
    float tileRough = clamp(mat.roughness + (smudge.x - 0.5) * 0.22 + (tileRand2 - 0.5) * 0.08 + (stoneFbm.x - 0.5) * 0.06, 0.04, 0.85);
    s.roughness = mix(tileRough, 0.92, groutMask);
    s.coatWeight = mix(1.0, 0.12, groutMask);
    s.ior = 1.52;

    // Beveled edge normals dipping into the recessed grout + stone micro-relief
    vec3 N = Ng;
    if (abs(Ng.y) > 0.5) {
        float sx = (f.x < 0.5) ? -1.0 : 1.0;
        float sz = (f.y < 0.5) ? -1.0 : 1.0;
        float bevelX = smoothstep(bevelEnd, groutHalf, dx) * (1.0 - groutMask);
        float bevelZ = smoothstep(bevelEnd, groutHalf, dz) * (1.0 - groutMask);
        vec3 bevelTilt = vec3(sx * bevelX, 0.0, sz * bevelZ) * 0.42;
        N = normalize(Ng + bevelTilt);

        vec3 microGrad = mix(stoneFbm.yzw * 0.012, groutGrain.yzw * 0.035, groutMask);
        N = perturbNormal(N, microGrad, 1.0);
    }
    s.normal = N;
    return s;
}

SurfaceSample evalSurface(vec3 worldPos, vec3 Ng, GpuMaterial mat, uint flags, bool imperfect) {
    SurfaceSample s;
    s.albedo = mat.albedo.rgb;
    s.normal = Ng;
    s.roughness = mat.roughness;
    s.coatWeight = 1.0;
    s.ior = (mat.ior > 1.0) ? mat.ior : 1.48;

    if (!imperfect) {
        if ((flags & PRIM_FLAG_FLOOR_CHECKER) != 0u) {
            s.albedo = evalCheckerboardAlbedo(worldPos);
        }
        return s;
    }

    // Floor: travertine/basalt tiles with recessed grout and modulated roughness
    if ((flags & PRIM_FLAG_FLOOR_CHECKER) != 0u) {
        return evalImperfectFloor(worldPos, Ng, mat);
    }

    // Metallic surfaces: brushed metal sphere vs. subtly imperfect wall mirrors
    if (mat.type == MAT_METAL) {
        if ((flags & PRIM_FLAG_ADJUSTABLE_ROUGHNESS) != 0u) {
            // Brushed aged brass: directional micro-grooves + wear/smudge roughness modulation
            vec4 brushed = fbm3DGrad(vec3(worldPos.x * 7.0, worldPos.y * 28.0, worldPos.z * 7.0));
            vec4 smudges = fbm3DGrad(worldPos * 2.4 + vec3(4.1, 1.9, 8.3));

            s.albedo = clamp(mat.albedo.rgb * (0.94 + 0.11 * smudges.x), vec3(0.04), vec3(0.92));
            s.roughness = clamp(mat.roughness + (smudges.x - 0.5) * 0.22 + (brushed.x - 0.5) * 0.09, 0.03, 0.88);
            s.normal = perturbNormal(Ng, brushed.yzw, 0.008);
        } else {
            // Silvered glass mirror: very subtle waviness and faint dust/smudge roughness
            vec4 wave   = valueNoise3DGrad(worldPos * 1.8);
            vec4 smudge = fbm3DGrad(worldPos * 3.1 + vec3(2.3, 6.1, 0.7));
            s.roughness = clamp(mat.roughness + (smudge.x - 0.5) * 0.024, 0.004, 0.045);
            s.normal = perturbNormal(Ng, wave.yzw, 0.005);
        }
        return s;
    }

    // Glass sphere: very subtle organic surface ripple
    if (mat.type == MAT_DIELECTRIC) {
        vec4 ripple = valueNoise3DGrad(worldPos * 3.5);
        s.normal = perturbNormal(Ng, ripple.yzw, 0.003);
        s.roughness = clamp(mat.roughness, 0.0, 0.03);
        return s;
    }

    // Matte dielectric surfaces (painted plaster walls, limestone sculpture, stone pedestal, wood frame)
    // Fine plaster/roller micro-grain at cm/mm scale, avoiding large blotchy waves on flat walls.
    vec4 subtlePatch = fbm3DGrad(worldPos * 6.5 + vec3(1.7, 4.3, 2.9));
    vec4 fineGrain   = fbm3DGrad(worldPos * 38.0 + vec3(5.2, 3.7, 9.1));
    vec4 microStipple = valueNoise3DGrad(worldPos * 95.0 + vec3(11.3, 2.1, 6.7));

    // Keep albedos in physically plausible linear range [0.03, 0.65] with very gentle micro-variation
    s.albedo = clamp(mat.albedo.rgb * (0.97 + 0.045 * subtlePatch.x + 0.03 * (fineGrain.x - 0.5)),
                     vec3(0.03), vec3(0.65));
    s.roughness = clamp(mat.roughness + (subtlePatch.x - 0.5) * 0.12 + (fineGrain.x - 0.5) * 0.08,
                        0.02, 0.98);

    // Fine-scale plaster stipple / stone grain normals only (no large-scale wall waves)
    vec3 combinedGrad = fineGrain.yzw * 0.0045 + microStipple.yzw * 0.003;
    s.normal = perturbNormal(Ng, combinedGrad, 1.0);
    return s;
}
