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
#include "scene/DemoScene.h"

#include <QtMath>
#include <algorithm>
#include <cmath>

namespace lightlab {

float DemoScene::srgbToLinear(float c) {
    return std::pow(std::clamp(c, 0.0f, 1.0f), 2.2f);
}

uint32_t DemoScene::addMaterial(const GpuMaterial& mat) {
    const uint32_t id = static_cast<uint32_t>(m_materials.size());
    m_materials.push_back(mat);
    return id;
}

uint32_t DemoScene::addBox(const QVector3D& center, const QVector3D& halfExtents, uint32_t matId, uint32_t flags) {
    GpuPrimitive p{};
    p.position[0] = center.x();
    p.position[1] = center.y();
    p.position[2] = center.z();
    p.position[3] = 0.0f;
    p.halfExtents[0] = halfExtents.x();
    p.halfExtents[1] = halfExtents.y();
    p.halfExtents[2] = halfExtents.z();
    p.halfExtents[3] = 0.0f;
    p.type = static_cast<uint32_t>(PrimitiveType::Box);
    p.materialId = matId;
    p.flags = flags;
    p._pad = 0;
    const uint32_t id = static_cast<uint32_t>(m_primitives.size());
    m_primitives.push_back(p);
    return id;
}

uint32_t DemoScene::addSphere(const QVector3D& center, float radius, uint32_t matId, uint32_t flags) {
    GpuPrimitive p{};
    p.position[0] = center.x();
    p.position[1] = center.y();
    p.position[2] = center.z();
    p.position[3] = radius;
    p.halfExtents[0] = radius;
    p.halfExtents[1] = radius;
    p.halfExtents[2] = radius;
    p.halfExtents[3] = 0.0f;
    p.type = static_cast<uint32_t>(PrimitiveType::Sphere);
    p.materialId = matId;
    p.flags = flags;
    p._pad = 0;
    const uint32_t id = static_cast<uint32_t>(m_primitives.size());
    m_primitives.push_back(p);
    return id;
}

void DemoScene::buildLightGallery() {
    m_materials.clear();
    m_defaultMaterials.clear();
    m_imperfectMaterials.clear();
    m_primitives.clear();

    auto makeDiffuse = [](float r, float g, float b) {
        GpuMaterial m{};
        m.albedo[0] = srgbToLinear(r);
        m.albedo[1] = srgbToLinear(g);
        m.albedo[2] = srgbToLinear(b);
        m.albedo[3] = 1.0f;
        m.roughness = 1.0f;
        m.metallic = 0.0f;
        m.ior = 1.0f;
        m.type = static_cast<uint32_t>(MaterialType::Diffuse);
        return m;
    };

    // 1. Walls & Indirect Lighting materials
    // Left wall: warm terracotta (#C85A32)
    m_terracottaMatId = addMaterial(makeDiffuse(0xC8 / 255.0f, 0x5A / 255.0f, 0x32 / 255.0f));
    // Right wall: cool cyan (#2A8C96)
    m_cyanMatId = addMaterial(makeDiffuse(0x2A / 255.0f, 0x8C / 255.0f, 0x96 / 255.0f));
    // Back wall & ceiling: neutral off-white (#DCDCDC)
    m_whiteWallMatId = addMaterial(makeDiffuse(0xDC / 255.0f, 0xDC / 255.0f, 0xDC / 255.0f));

    // Floor: checkerboard with adjustable roughness and glossy coat
    {
        GpuMaterial m = makeDiffuse(0.82f, 0.82f, 0.82f);
        m.roughness = 0.15f;
        m.metallic = 0.35f; // Glossy reflection weight used by shaders on floor
        m_floorMatId = addMaterial(m);
    }

    // Primary ceiling area light (Emissive)
    {
        GpuMaterial m{};
        m.albedo[0] = 1.0f;
        m.albedo[1] = 0.98f;
        m.albedo[2] = 0.92f;
        m.albedo[3] = 1.0f;
        m.emission[0] = 1.0f;
        m.emission[1] = 0.95f;
        m.emission[2] = 0.86f;
        m.emission[3] = 9.0f;
        m.roughness = 1.0f;
        m.ior = 1.0f;
        m.type = static_cast<uint32_t>(MaterialType::Emissive);
        m_areaLightMatId = addMaterial(m);
    }

    // Emissive geometry accent: vertical neon pillar (warm magenta-coral)
    uint32_t matNeon = 0;
    {
        GpuMaterial m{};
        m.albedo[0] = 1.0f;
        m.albedo[1] = 0.35f;
        m.albedo[2] = 0.65f;
        m.albedo[3] = 1.0f;
        m.emission[0] = 1.0f;
        m.emission[1] = 0.22f;
        m.emission[2] = 0.55f;
        m.emission[3] = 7.5f;
        m.roughness = 1.0f;
        m.ior = 1.0f;
        m.type = static_cast<uint32_t>(MaterialType::Emissive);
        matNeon = addMaterial(m);
    }

    // Matte dark pedestal for glass sphere
    const uint32_t matPedestal = addMaterial(makeDiffuse(0.32f, 0.33f, 0.36f));

    // Matte white sculpture material (slightly brighter off-white to clearly show color bleeding)
    const uint32_t matSculpture = addMaterial(makeDiffuse(0.90f, 0.90f, 0.89f));

    // Glass sphere (Dielectric, IOR = 1.5)
    {
        GpuMaterial m{};
        m.albedo[0] = 0.98f;
        m.albedo[1] = 0.99f;
        m.albedo[2] = 1.0f;
        m.albedo[3] = 1.0f;
        m.roughness = 0.0f;
        m.metallic = 0.0f;
        m.ior = 1.5f;
        m.type = static_cast<uint32_t>(MaterialType::Dielectric);
        m_glassMatId = addMaterial(m);
    }

    // Metallic sphere (Metal, brushed champagne/silver)
    {
        GpuMaterial m{};
        m.albedo[0] = 0.95f;
        m.albedo[1] = 0.84f;
        m.albedo[2] = 0.66f;
        m.albedo[3] = 1.0f;
        m.roughness = 0.15f;
        m.metallic = 1.0f;
        m.ior = 1.0f;
        m.type = static_cast<uint32_t>(MaterialType::Metal);
        m_metalMatId = addMaterial(m);
    }

    // Wall mirrors: crisp neutral mirror surface + dark matte frame
    uint32_t matMirror = 0;
    {
        GpuMaterial m{};
        m.albedo[0] = 0.96f;
        m.albedo[1] = 0.97f;
        m.albedo[2] = 0.98f;
        m.albedo[3] = 1.0f;
        m.roughness = 0.0f;
        m.metallic = 1.0f;
        m.ior = 1.0f;
        m.type = static_cast<uint32_t>(MaterialType::Metal);
        matMirror = addMaterial(m);
    }
    const uint32_t matMirrorFrame = addMaterial(makeDiffuse(0.18f, 0.16f, 0.15f));

    // --- Geometry (6 x 4 x 6 room: X in [-3,3], Y in [0,4], Z in [-3,3]) ---

    // Floor (y = 0)
    addBox(QVector3D(0.0f, -0.1f, 0.0f), QVector3D(3.2f, 0.1f, 3.2f), m_floorMatId,
           PRIM_FLAG_FLOOR_CHECKER | PRIM_FLAG_ADJUSTABLE_ROUGHNESS);
    // Ceiling (y = 4)
    addBox(QVector3D(0.0f, 4.1f, 0.0f), QVector3D(3.2f, 0.1f, 3.2f), m_whiteWallMatId);
    // Back wall (z = -3)
    addBox(QVector3D(0.0f, 2.0f, -3.1f), QVector3D(3.2f, 2.0f, 0.1f), m_whiteWallMatId);
    // Left wall (x = -3): terracotta
    addBox(QVector3D(-3.1f, 2.0f, 0.0f), QVector3D(0.1f, 2.0f, 3.0f), m_terracottaMatId);
    // Right wall (x = +3): cyan
    addBox(QVector3D(3.1f, 2.0f, 0.0f), QVector3D(0.1f, 2.0f, 3.0f), m_cyanMatId);

    // Framed mirrors hung on left and right walls (1.8 wide x 1.5 tall)
    addBox(QVector3D(-2.97f, 2.05f, -0.15f), QVector3D(0.03f, 0.81f, 0.96f), matMirrorFrame);
    addBox(QVector3D(-2.93f, 2.05f, -0.15f), QVector3D(0.015f, 0.75f, 0.90f), matMirror);

    addBox(QVector3D(2.97f, 2.05f, -0.15f), QVector3D(0.03f, 0.81f, 0.96f), matMirrorFrame);
    addBox(QVector3D(2.93f, 2.05f, -0.15f), QVector3D(0.015f, 0.75f, 0.90f), matMirror);

    // Primary Ceiling Area Light
    m_areaLightPrimIdx = static_cast<int>(addBox(
        QVector3D(0.0f, 3.96f, 0.0f),
        QVector3D(0.7f, 0.04f, 0.7f),
        m_areaLightMatId,
        PRIM_FLAG_AREA_LIGHT
    ));

    // Emissive Geometry Accent: Vertical neon pillar in back-right corner
    addBox(QVector3D(2.35f, 1.35f, -2.35f), QVector3D(0.11f, 1.35f, 0.11f), matNeon);

    // Central Object 1: Glass sphere on matte pedestal (front-left)
    const QVector3D glassSphereCenter(-1.25f, 1.36f, 0.55f);
    addBox(QVector3D(-1.25f, 0.35f, 0.55f), QVector3D(0.48f, 0.35f, 0.48f), matPedestal);
    addSphere(glassSphereCenter, 0.66f, m_glassMatId, PRIM_FLAG_ADJUSTABLE_IOR);

    // Central Object 2: Metallic sphere resting on the floor (front-right)
    const QVector3D metalSphereCenter(1.25f, 0.75f, 0.45f);
    addSphere(metalSphereCenter, 0.75f, m_metalMatId, PRIM_FLAG_ADJUSTABLE_ROUGHNESS);

    // Focus plane target: exact center between the two spheres
    m_focusTarget = 0.5f * (glassSphereCenter + metalSphereCenter);

    // Central Object 3: Matte white sculpture / column (3 stacked boxes, back-center)
    addBox(QVector3D(-0.10f, 0.28f, -1.45f), QVector3D(0.68f, 0.28f, 0.52f), matSculpture);
    addBox(QVector3D(-0.10f, 1.24f, -1.50f), QVector3D(0.42f, 0.68f, 0.36f), matSculpture);
    addBox(QVector3D(0.08f, 2.12f, -1.46f), QVector3D(0.52f, 0.20f, 0.30f), matSculpture);

    // Snapshot default material set and build physically plausible imperfect material set
    m_defaultMaterials = m_materials;
    m_imperfectMaterials = m_materials;

    auto setLinearAlbedo = [](GpuMaterial& m, float r, float g, float b) {
        m.albedo[0] = r;
        m.albedo[1] = g;
        m.albedo[2] = b;
        m.albedo[3] = 1.0f;
    };

    // Physically plausible diffuse albedos (linear ~[0.03, 0.60], avoiding pure white/black)
    // and realistic dielectric coat IOR for matte Fresnel specular (wall roughness is driven by UI in applyParams).
    setLinearAlbedo(m_imperfectMaterials[m_terracottaMatId], 0.36f, 0.085f, 0.042f);
    m_imperfectMaterials[m_terracottaMatId].ior = 1.48f;

    setLinearAlbedo(m_imperfectMaterials[m_cyanMatId], 0.042f, 0.19f, 0.22f);
    m_imperfectMaterials[m_cyanMatId].ior = 1.48f;

    setLinearAlbedo(m_imperfectMaterials[m_whiteWallMatId], 0.57f, 0.54f, 0.49f);
    m_imperfectMaterials[m_whiteWallMatId].ior = 1.48f;

    // Floor base material (tile albedos + recessed grout evaluated procedurally in shader)
    setLinearAlbedo(m_imperfectMaterials[m_floorMatId], 0.52f, 0.49f, 0.44f);
    m_imperfectMaterials[m_floorMatId].ior = 1.52f;

    // Honed charcoal stone pedestal (not pure black)
    setLinearAlbedo(m_imperfectMaterials[matPedestal], 0.055f, 0.058f, 0.062f);
    m_imperfectMaterials[matPedestal].roughness = 0.38f;
    m_imperfectMaterials[matPedestal].ior = 1.52f;

    // Matte bisque / limestone sculpture (warm off-white, < 0.60 linear)
    setLinearAlbedo(m_imperfectMaterials[matSculpture], 0.56f, 0.53f, 0.48f);
    m_imperfectMaterials[matSculpture].roughness = 0.42f;
    m_imperfectMaterials[matSculpture].ior = 1.50f;

    // Glass: surface transmission is colorless; Beer-Lambert volume absorption tints interior paths
    setLinearAlbedo(m_imperfectMaterials[m_glassMatId], 1.0f, 1.0f, 1.0f);
    m_imperfectMaterials[m_glassMatId].roughness = 0.015f;

    // Brushed aged brass sphere
    setLinearAlbedo(m_imperfectMaterials[m_metalMatId], 0.84f, 0.67f, 0.41f);

    // Silvered glass mirror (~86-88% reflectance, slight green-silver tint & micro-imperfection)
    setLinearAlbedo(m_imperfectMaterials[matMirror], 0.86f, 0.88f, 0.86f);
    m_imperfectMaterials[matMirror].roughness = 0.015f;

    // Oiled dark walnut mirror frame (not pure black)
    setLinearAlbedo(m_imperfectMaterials[matMirrorFrame], 0.042f, 0.030f, 0.022f);
    m_imperfectMaterials[matMirrorFrame].roughness = 0.45f;
    m_imperfectMaterials[matMirrorFrame].ior = 1.48f;
}

void DemoScene::applyParams(const RenderParams& params) {
    m_materials = params.imperfectMaterials ? m_imperfectMaterials : m_defaultMaterials;

    if (m_areaLightPrimIdx >= 0 && m_areaLightPrimIdx < static_cast<int>(m_primitives.size())) {
        const float halfSize = std::clamp(params.areaLightSize, 0.1f, 2.5f) * 0.5f;
        auto& lightPrim = m_primitives[static_cast<size_t>(m_areaLightPrimIdx)];
        lightPrim.halfExtents[0] = halfSize;
        lightPrim.halfExtents[2] = halfSize;

        // Keep total emitted flux roughly balanced as the area light shrinks or grows
        const float area = std::max(0.04f, (halfSize * 2.0f) * (halfSize * 2.0f));
        const float targetPower = 18.0f;
        m_materials[m_areaLightMatId].emission[3] = std::clamp(targetPower / area, 2.5f, 65.0f);
    }

    const float floorRough = std::clamp(params.floorRoughness, 0.0f, 1.0f);
    const float metalRough = std::clamp(params.metalRoughness, 0.0f, 1.0f);
    const float wallRough  = std::clamp(params.wallRoughness, 0.0f, 1.0f);
    m_materials[m_floorMatId].roughness = floorRough;
    m_materials[m_metalMatId].roughness = metalRough;
    m_materials[m_terracottaMatId].roughness = wallRough;
    m_materials[m_cyanMatId].roughness = wallRough;
    m_materials[m_whiteWallMatId].roughness = wallRough;
    m_materials[m_glassMatId].ior = std::clamp(params.glassIor, 1.0f, 2.4f);
}

void DemoScene::initializeGpu(QOpenGLFunctions_4_5_Core* gl) {
    gl->glGenBuffers(1, &m_materialSsbo);
    gl->glGenBuffers(1, &m_primitiveSsbo);
    uploadToGpu(gl);
}

void DemoScene::uploadToGpu(QOpenGLFunctions_4_5_Core* gl) {
    if (m_materialSsbo == 0 || m_primitiveSsbo == 0) {
        return;
    }

    gl->glBindBuffer(GL_SHADER_STORAGE_BUFFER, m_materialSsbo);
    gl->glBufferData(
        GL_SHADER_STORAGE_BUFFER,
        static_cast<GLsizeiptr>(m_materials.size() * sizeof(GpuMaterial)),
        m_materials.data(),
        GL_DYNAMIC_DRAW
    );

    gl->glBindBuffer(GL_SHADER_STORAGE_BUFFER, m_primitiveSsbo);
    gl->glBufferData(
        GL_SHADER_STORAGE_BUFFER,
        static_cast<GLsizeiptr>(m_primitives.size() * sizeof(GpuPrimitive)),
        m_primitives.data(),
        GL_DYNAMIC_DRAW
    );

    gl->glBindBuffer(GL_SHADER_STORAGE_BUFFER, 0);
}

void DemoScene::cleanupGpu(QOpenGLFunctions_4_5_Core* gl) {
    if (m_materialSsbo != 0) {
        gl->glDeleteBuffers(1, &m_materialSsbo);
        m_materialSsbo = 0;
    }
    if (m_primitiveSsbo != 0) {
        gl->glDeleteBuffers(1, &m_primitiveSsbo);
        m_primitiveSsbo = 0;
    }
}

void DemoScene::bindSSBOs(QOpenGLFunctions_4_5_Core* gl) const {
    gl->glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 0, m_materialSsbo);
    gl->glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 1, m_primitiveSsbo);
}

QVector3D DemoScene::areaLightCenter() const {
    if (m_areaLightPrimIdx < 0) {
        return QVector3D(0.0f, 3.9f, 0.0f);
    }
    const auto& p = m_primitives[static_cast<size_t>(m_areaLightPrimIdx)];
    return QVector3D(p.position[0], p.position[1], p.position[2]);
}

QVector3D DemoScene::areaLightHalfExtents() const {
    if (m_areaLightPrimIdx < 0) {
        return QVector3D(0.7f, 0.04f, 0.7f);
    }
    const auto& p = m_primitives[static_cast<size_t>(m_areaLightPrimIdx)];
    return QVector3D(p.halfExtents[0], p.halfExtents[1], p.halfExtents[2]);
}

QVector3D DemoScene::areaLightColor() const {
    if (m_areaLightMatId >= m_materials.size()) {
        return QVector3D(1.0f, 0.95f, 0.86f);
    }
    const auto& m = m_materials[m_areaLightMatId];
    return QVector3D(m.emission[0], m.emission[1], m.emission[2]);
}

float DemoScene::areaLightStrength() const {
    if (m_areaLightMatId >= m_materials.size()) {
        return 9.0f;
    }
    return m_materials[m_areaLightMatId].emission[3];
}

void DemoScene::generateUnitCube(std::vector<MeshVertex>& vertices, std::vector<uint32_t>& indices) {
    vertices.clear();
    indices.clear();

    struct Face {
        float n[3];
        float p[4][3];
    };

    const Face faces[6] = {
        {{ 0,  0,  1}, {{-1, -1,  1}, { 1, -1,  1}, { 1,  1,  1}, {-1,  1,  1}}}, // +Z
        {{ 0,  0, -1}, {{ 1, -1, -1}, {-1, -1, -1}, {-1,  1, -1}, { 1,  1, -1}}}, // -Z
        {{ 1,  0,  0}, {{ 1, -1,  1}, { 1, -1, -1}, { 1,  1, -1}, { 1,  1,  1}}}, // +X
        {{-1,  0,  0}, {{-1, -1, -1}, {-1, -1,  1}, {-1,  1,  1}, {-1,  1, -1}}}, // -X
        {{ 0,  1,  0}, {{-1,  1,  1}, { 1,  1,  1}, { 1,  1, -1}, {-1,  1, -1}}}, // +Y
        {{ 0, -1,  0}, {{-1, -1, -1}, { 1, -1, -1}, { 1, -1,  1}, {-1, -1,  1}}}, // -Y
    };

    for (int f = 0; f < 6; ++f) {
        const uint32_t base = static_cast<uint32_t>(vertices.size());
        for (int v = 0; v < 4; ++v) {
            MeshVertex mv{};
            mv.position[0] = faces[f].p[v][0];
            mv.position[1] = faces[f].p[v][1];
            mv.position[2] = faces[f].p[v][2];
            mv.normal[0] = faces[f].n[0];
            mv.normal[1] = faces[f].n[1];
            mv.normal[2] = faces[f].n[2];
            vertices.push_back(mv);
        }
        indices.push_back(base + 0);
        indices.push_back(base + 1);
        indices.push_back(base + 2);
        indices.push_back(base + 0);
        indices.push_back(base + 2);
        indices.push_back(base + 3);
    }
}

void DemoScene::generateUnitSphere(std::vector<MeshVertex>& vertices, std::vector<uint32_t>& indices,
                                   int stacks, int slices) {
    vertices.clear();
    indices.clear();

    constexpr float pi = 3.14159265358979323846f;
    for (int i = 0; i <= stacks; ++i) {
        const float v = static_cast<float>(i) / static_cast<float>(stacks);
        const float phi = v * pi;
        const float sinPhi = std::sin(phi);
        const float cosPhi = std::cos(phi);

        for (int j = 0; j <= slices; ++j) {
            const float u = static_cast<float>(j) / static_cast<float>(slices);
            const float theta = u * 2.0f * pi;
            const float x = sinPhi * std::cos(theta);
            const float y = cosPhi;
            const float z = sinPhi * std::sin(theta);

            MeshVertex mv{};
            mv.position[0] = x;
            mv.position[1] = y;
            mv.position[2] = z;
            mv.normal[0] = x;
            mv.normal[1] = y;
            mv.normal[2] = z;
            vertices.push_back(mv);
        }
    }

    const int ring = slices + 1;
    for (int i = 0; i < stacks; ++i) {
        for (int j = 0; j < slices; ++j) {
            const uint32_t a = static_cast<uint32_t>(i * ring + j);
            const uint32_t b = static_cast<uint32_t>((i + 1) * ring + j);
            const uint32_t c = static_cast<uint32_t>((i + 1) * ring + (j + 1));
            const uint32_t d = static_cast<uint32_t>(i * ring + (j + 1));

            indices.push_back(a);
            indices.push_back(d);
            indices.push_back(b);

            indices.push_back(d);
            indices.push_back(c);
            indices.push_back(b);
        }
    }
}

} // namespace lightlab
