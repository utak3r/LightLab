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
#pragma once

#include <cstdint>

namespace lightlab {

enum class PrimitiveType : uint32_t {
    Sphere = 0,
    Box    = 1   // AABB defined by center and halfExtents
};

enum class MaterialType : uint32_t {
    Diffuse    = 0,
    Metal      = 1,
    Dielectric = 2,
    Emissive   = 3
};

constexpr uint32_t PRIM_FLAG_NONE                 = 0u;
constexpr uint32_t PRIM_FLAG_AREA_LIGHT           = 1u << 0;
constexpr uint32_t PRIM_FLAG_FLOOR_CHECKER        = 1u << 1;
constexpr uint32_t PRIM_FLAG_ADJUSTABLE_ROUGHNESS = 1u << 2;
constexpr uint32_t PRIM_FLAG_ADJUSTABLE_IOR       = 1u << 3;

struct alignas(16) GpuMaterial {
    float albedo[4];      // rgb = color, a = unused
    float emission[4];    // rgb = emission color, a = emission strength
    float roughness;      // [0.0, 1.0]
    float metallic;       // [0.0, 1.0]
    float ior;            // index of refraction (e.g., 1.5 for glass)
    uint32_t type;        // MaterialType
};

struct alignas(16) GpuPrimitive {
    float position[4];    // xyz = center, w = radius (for Sphere)
    float halfExtents[4]; // xyz = half-size (for Box), w = unused
    uint32_t type;        // PrimitiveType
    uint32_t materialId;  // index into materials array
    uint32_t flags;       // UI-modifiable / procedural flags
    uint32_t _pad;
};

static_assert(sizeof(GpuMaterial) == 48, "GpuMaterial must match std430 layout (48 bytes)");
static_assert(alignof(GpuMaterial) == 16, "GpuMaterial must be 16-byte aligned");
static_assert(sizeof(GpuPrimitive) == 48, "GpuPrimitive must match std430 layout (48 bytes)");
static_assert(alignof(GpuPrimitive) == 16, "GpuPrimitive must be 16-byte aligned");

struct MeshVertex {
    float position[3];
    float normal[3];
};

} // namespace lightlab
