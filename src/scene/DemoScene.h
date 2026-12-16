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

#include "app/RenderParams.h"
#include "scene/SceneData.h"

#include <QOpenGLFunctions_4_5_Core>
#include <QVector3D>
#include <vector>

namespace lightlab {

class DemoScene {
public:
    DemoScene() = default;
    ~DemoScene() = default;

    void buildLightGallery();
    void applyParams(const RenderParams& params);

    void initializeGpu(QOpenGLFunctions_4_5_Core* gl);
    void uploadToGpu(QOpenGLFunctions_4_5_Core* gl);
    void cleanupGpu(QOpenGLFunctions_4_5_Core* gl);

    void bindSSBOs(QOpenGLFunctions_4_5_Core* gl) const;

    const std::vector<GpuMaterial>& materials() const { return m_materials; }
    const std::vector<GpuPrimitive>& primitives() const { return m_primitives; }

    QVector3D areaLightCenter() const;
    QVector3D areaLightHalfExtents() const;
    QVector3D areaLightColor() const;
    float areaLightStrength() const;
    int areaLightPrimitiveIndex() const { return m_areaLightPrimIdx; }
    QVector3D focusTarget() const { return m_focusTarget; }

    static void generateUnitCube(std::vector<MeshVertex>& vertices, std::vector<uint32_t>& indices);
    static void generateUnitSphere(std::vector<MeshVertex>& vertices, std::vector<uint32_t>& indices,
                                   int stacks = 32, int slices = 48);

private:
    static float srgbToLinear(float c);
    uint32_t addMaterial(const GpuMaterial& mat);
    uint32_t addBox(const QVector3D& center, const QVector3D& halfExtents, uint32_t matId, uint32_t flags = PRIM_FLAG_NONE);
    uint32_t addSphere(const QVector3D& center, float radius, uint32_t matId, uint32_t flags = PRIM_FLAG_NONE);

    std::vector<GpuMaterial> m_materials;
    std::vector<GpuMaterial> m_defaultMaterials;
    std::vector<GpuMaterial> m_imperfectMaterials;
    std::vector<GpuPrimitive> m_primitives;

    int m_areaLightPrimIdx = -1;
    uint32_t m_areaLightMatId = 0;
    uint32_t m_terracottaMatId = 0;
    uint32_t m_cyanMatId = 0;
    uint32_t m_whiteWallMatId = 0;
    uint32_t m_floorMatId = 0;
    uint32_t m_metalMatId = 0;
    uint32_t m_glassMatId = 0;
    QVector3D m_focusTarget = QVector3D(0.0f, 1.055f, 0.50f);

    GLuint m_materialSsbo = 0;
    GLuint m_primitiveSsbo = 0;
};

} // namespace lightlab
