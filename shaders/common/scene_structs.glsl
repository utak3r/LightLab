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
// Shared std430 scene structs matching src/scene/SceneData.h

const uint PRIM_SPHERE = 0u;
const uint PRIM_BOX    = 1u;

const uint MAT_DIFFUSE    = 0u;
const uint MAT_METAL      = 1u;
const uint MAT_DIELECTRIC = 2u;
const uint MAT_EMISSIVE   = 3u;

const uint PRIM_FLAG_AREA_LIGHT           = 1u << 0u;
const uint PRIM_FLAG_FLOOR_CHECKER        = 1u << 1u;
const uint PRIM_FLAG_ADJUSTABLE_ROUGHNESS = 1u << 2u;
const uint PRIM_FLAG_ADJUSTABLE_IOR       = 1u << 3u;

struct GpuMaterial {
    vec4 albedo;        // rgb = linear albedo
    vec4 emission;      // rgb = linear emission color, a = strength
    float roughness;    // [0, 1]
    float metallic;     // [0, 1]
    float ior;          // index of refraction
    uint type;          // MaterialType
};

struct GpuPrimitive {
    vec4 position;      // xyz = center, w = radius (for Sphere)
    vec4 halfExtents;   // xyz = half-size (for Box)
    uint type;          // PrimitiveType
    uint materialId;    // index into materials[]
    uint flags;         // PRIM_FLAG_*
    uint _pad;
};

layout(std430, binding = 0) readonly buffer MaterialBuffer {
    GpuMaterial uMaterials[];
};

layout(std430, binding = 1) readonly buffer PrimitiveBuffer {
    GpuPrimitive uPrimitives[];
};

vec3 evalCheckerboardAlbedo(vec3 worldPos) {
    float tileSize = 0.75;
    vec2 cell = floor(worldPos.xz / tileSize);
    float parity = mod(cell.x + cell.y, 2.0);
    vec3 lightTile = vec3(0.68, 0.67, 0.65);
    vec3 darkTile  = vec3(0.10, 0.11, 0.12);
    return mix(darkTile, lightTile, parity);
}
