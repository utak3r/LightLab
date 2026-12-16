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

enum class RenderMode : int {
    Rasterization = 0,
    WhittedRT     = 1,
    PathTracing   = 2
};

enum class ToneMapMode : int {
    AcesFilmic = 0,
    Linear     = 1
};

struct RenderParams {
    bool splitScreen = true;
    RenderMode leftMode  = RenderMode::Rasterization;
    RenderMode rightMode = RenderMode::PathTracing;
    float splitPos = 0.5f;

    int maxBounces = 4;
    float areaLightSize = 1.4f;
    float floorRoughness = 0.25f;
    float metalRoughness = 0.15f;
    float wallRoughness = 0.99f;
    float glassIor = 1.5f;
    bool imperfectMaterials = false;
    bool bloom = false;
    float bloomIntensity = 0.50f;
    bool dofEnabled = false;
    float dofIntensity = 0.35f;
    ToneMapMode toneMap = ToneMapMode::AcesFilmic;

    bool accumulationPaused = false;
    uint32_t maxSpp = 4096;
};

struct TelemetryData {
    float fps = 0.0f;
    float frameTimeMs = 0.0f;
    uint32_t spp = 0;
    int viewportWidth = 0;
    int viewportHeight = 0;
};

inline const char* renderModeName(RenderMode mode) {
    switch (mode) {
        case RenderMode::Rasterization: return "Rasterization";
        case RenderMode::WhittedRT:     return "Whitted RT";
        case RenderMode::PathTracing:   return "Path Tracing";
    }
    return "Unknown";
}

} // namespace lightlab
