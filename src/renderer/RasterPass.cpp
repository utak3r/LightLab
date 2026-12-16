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
#include "renderer/RasterPass.h"

#include <QDebug>
#include <QMatrix3x3>
#include <QMatrix4x4>

namespace lightlab {

void RasterPass::createMesh(QOpenGLFunctions_4_5_Core* gl, MeshGpu& mesh,
                            const std::vector<MeshVertex>& vertices,
                            const std::vector<uint32_t>& indices) {
    gl->glGenVertexArrays(1, &mesh.vao);
    gl->glGenBuffers(1, &mesh.vbo);
    gl->glGenBuffers(1, &mesh.ebo);

    gl->glBindVertexArray(mesh.vao);

    gl->glBindBuffer(GL_ARRAY_BUFFER, mesh.vbo);
    gl->glBufferData(GL_ARRAY_BUFFER,
                     static_cast<GLsizeiptr>(vertices.size() * sizeof(MeshVertex)),
                     vertices.data(), GL_STATIC_DRAW);

    gl->glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, mesh.ebo);
    gl->glBufferData(GL_ELEMENT_ARRAY_BUFFER,
                     static_cast<GLsizeiptr>(indices.size() * sizeof(uint32_t)),
                     indices.data(), GL_STATIC_DRAW);

    gl->glEnableVertexAttribArray(0);
    gl->glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(MeshVertex),
                              reinterpret_cast<const void*>(offsetof(MeshVertex, position)));

    gl->glEnableVertexAttribArray(1);
    gl->glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(MeshVertex),
                              reinterpret_cast<const void*>(offsetof(MeshVertex, normal)));

    gl->glBindVertexArray(0);
    mesh.indexCount = static_cast<GLsizei>(indices.size());
}

void RasterPass::destroyMesh(QOpenGLFunctions_4_5_Core* gl, MeshGpu& mesh) {
    if (mesh.ebo) { gl->glDeleteBuffers(1, &mesh.ebo); mesh.ebo = 0; }
    if (mesh.vbo) { gl->glDeleteBuffers(1, &mesh.vbo); mesh.vbo = 0; }
    if (mesh.vao) { gl->glDeleteVertexArrays(1, &mesh.vao); mesh.vao = 0; }
    mesh.indexCount = 0;
}

void RasterPass::initialize(QOpenGLFunctions_4_5_Core* gl, ShaderManager& shaders) {
    shaders.loadProgram(QStringLiteral("shadow"), QStringLiteral("shadow.vert"), QStringLiteral("shadow.frag"));
    shaders.loadProgram(QStringLiteral("raster"), QStringLiteral("raster.vert"), QStringLiteral("raster.frag"));

    std::vector<MeshVertex> verts;
    std::vector<uint32_t> inds;
    DemoScene::generateUnitCube(verts, inds);
    createMesh(gl, m_cubeMesh, verts, inds);

    DemoScene::generateUnitSphere(verts, inds, 32, 48);
    createMesh(gl, m_sphereMesh, verts, inds);

    // Create shadow map FBO (1024x1024 GL_DEPTH_COMPONENT24)
    gl->glGenFramebuffers(1, &m_shadowFbo);
    gl->glGenTextures(1, &m_shadowDepthTex);
    gl->glBindTexture(GL_TEXTURE_2D, m_shadowDepthTex);
    gl->glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT24, m_shadowSize, m_shadowSize,
                     0, GL_DEPTH_COMPONENT, GL_FLOAT, nullptr);
    gl->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    gl->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    gl->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_BORDER);
    gl->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_BORDER);
    const float borderColor[4] = {1.0f, 1.0f, 1.0f, 1.0f};
    gl->glTexParameterfv(GL_TEXTURE_2D, GL_TEXTURE_BORDER_COLOR, borderColor);

    gl->glBindFramebuffer(GL_FRAMEBUFFER, m_shadowFbo);
    gl->glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, m_shadowDepthTex, 0);
    gl->glDrawBuffer(GL_NONE);
    gl->glReadBuffer(GL_NONE);
    if (gl->glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
        qWarning() << "[RasterPass] Shadow framebuffer is incomplete.";
    }
    gl->glBindFramebuffer(GL_FRAMEBUFFER, 0);

    // Create main raster FBO (color attachment sized in resize())
    gl->glGenFramebuffers(1, &m_fbo);
    gl->glGenTextures(1, &m_colorTex);
    gl->glGenRenderbuffers(1, &m_depthRbo);
}

void RasterPass::resize(QOpenGLFunctions_4_5_Core* gl, int width, int height) {
    width = std::max(1, width);
    height = std::max(1, height);
    if (width == m_width && height == m_height) {
        return;
    }
    m_width = width;
    m_height = height;

    gl->glBindTexture(GL_TEXTURE_2D, m_colorTex);
    gl->glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, m_width, m_height, 0, GL_RGBA, GL_HALF_FLOAT, nullptr);
    gl->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    gl->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    gl->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    gl->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

    gl->glBindRenderbuffer(GL_RENDERBUFFER, m_depthRbo);
    gl->glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, m_width, m_height);

    gl->glBindFramebuffer(GL_FRAMEBUFFER, m_fbo);
    gl->glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, m_colorTex, 0);
    gl->glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, m_depthRbo);
    if (gl->glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
        qWarning() << "[RasterPass] Main raster framebuffer is incomplete.";
    }
    gl->glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

void RasterPass::cacheShadowUniforms(QOpenGLFunctions_4_5_Core* gl, GLuint prog) {
    if (m_shadowU.programId == prog) {
        return;
    }
    m_shadowU.programId = prog;
    m_shadowU.lightViewProj = gl->glGetUniformLocation(prog, "uLightViewProj");
    m_shadowU.model = gl->glGetUniformLocation(prog, "uModel");
}

void RasterPass::cacheRasterUniforms(QOpenGLFunctions_4_5_Core* gl, GLuint prog) {
    if (m_rasterU.programId == prog) {
        return;
    }
    m_rasterU.programId = prog;
    m_rasterU.viewProj = gl->glGetUniformLocation(prog, "uViewProj");
    m_rasterU.lightViewProj = gl->glGetUniformLocation(prog, "uLightViewProj");
    m_rasterU.cameraPos = gl->glGetUniformLocation(prog, "uCameraPos");
    m_rasterU.lightPos = gl->glGetUniformLocation(prog, "uLightPos");
    m_rasterU.lightColor = gl->glGetUniformLocation(prog, "uLightColor");
    m_rasterU.imperfectMaterials = gl->glGetUniformLocation(prog, "uImperfectMaterials");
    m_rasterU.shadowMap = gl->glGetUniformLocation(prog, "uShadowMap");
    m_rasterU.model = gl->glGetUniformLocation(prog, "uModel");
    m_rasterU.normalMatrix = gl->glGetUniformLocation(prog, "uNormalMatrix");
    m_rasterU.materialId = gl->glGetUniformLocation(prog, "uMaterialId");
    m_rasterU.primFlags = gl->glGetUniformLocation(prog, "uPrimFlags");
}

void RasterPass::cleanup(QOpenGLFunctions_4_5_Core* gl) {
    destroyMesh(gl, m_cubeMesh);
    destroyMesh(gl, m_sphereMesh);
    if (m_shadowDepthTex) { gl->glDeleteTextures(1, &m_shadowDepthTex); m_shadowDepthTex = 0; }
    if (m_shadowFbo) { gl->glDeleteFramebuffers(1, &m_shadowFbo); m_shadowFbo = 0; }
    if (m_colorTex) { gl->glDeleteTextures(1, &m_colorTex); m_colorTex = 0; }
    if (m_depthRbo) { gl->glDeleteRenderbuffers(1, &m_depthRbo); m_depthRbo = 0; }
    if (m_fbo) { gl->glDeleteFramebuffers(1, &m_fbo); m_fbo = 0; }
}

void RasterPass::drawPrimitive(QOpenGLFunctions_4_5_Core* gl, const GpuPrimitive& prim) const {
    if (prim.type == static_cast<uint32_t>(PrimitiveType::Sphere)) {
        gl->glBindVertexArray(m_sphereMesh.vao);
        gl->glDrawElements(GL_TRIANGLES, m_sphereMesh.indexCount, GL_UNSIGNED_INT, nullptr);
    } else {
        gl->glBindVertexArray(m_cubeMesh.vao);
        gl->glDrawElements(GL_TRIANGLES, m_cubeMesh.indexCount, GL_UNSIGNED_INT, nullptr);
    }
}

void RasterPass::render(QOpenGLFunctions_4_5_Core* gl,
                        const ShaderManager& shaders,
                        const DemoScene& scene,
                        const Camera& camera,
                        const RenderParams& params) {
    const GLuint shadowProg = shaders.program(QStringLiteral("shadow"));
    const GLuint rasterProg = shaders.program(QStringLiteral("raster"));
    if (shadowProg == 0 || rasterProg == 0 || m_width <= 0 || m_height <= 0) {
        return;
    }

    const QVector3D lightPos = scene.areaLightCenter() - QVector3D(0.0f, 0.08f, 0.0f);
    QMatrix4x4 lightView;
    lightView.lookAt(lightPos, QVector3D(0.0f, 0.0f, 0.0f), QVector3D(0.0f, 0.0f, -1.0f));
    QMatrix4x4 lightProj;
    lightProj.perspective(135.0f, 1.0f, 0.1f, 12.0f);
    const QMatrix4x4 lightViewProj = lightProj * lightView;

    const auto& primitives = scene.primitives();
    const auto& materials = scene.materials();

    auto buildModelMatrix = [](const GpuPrimitive& prim) {
        QMatrix4x4 model;
        model.translate(prim.position[0], prim.position[1], prim.position[2]);
        if (prim.type == static_cast<uint32_t>(PrimitiveType::Sphere)) {
            const float r = prim.position[3];
            model.scale(r, r, r);
        } else {
            model.scale(prim.halfExtents[0], prim.halfExtents[1], prim.halfExtents[2]);
        }
        return model;
    };

    // --- Pass 1: Shadow Map ---
    gl->glBindFramebuffer(GL_FRAMEBUFFER, m_shadowFbo);
    gl->glViewport(0, 0, m_shadowSize, m_shadowSize);
    gl->glEnable(GL_DEPTH_TEST);
    gl->glDepthMask(GL_TRUE);
    gl->glDisable(GL_BLEND);
    gl->glClear(GL_DEPTH_BUFFER_BIT);

    gl->glUseProgram(shadowProg);
    cacheShadowUniforms(gl, shadowProg);
    gl->glUniformMatrix4fv(m_shadowU.lightViewProj, 1, GL_FALSE, lightViewProj.constData());

    for (const auto& prim : primitives) {
        const auto& mat = materials[prim.materialId];
        // Skip area light and ceiling (y > 4.0) from casting shadows onto the room
        if ((prim.flags & PRIM_FLAG_AREA_LIGHT) != 0u || prim.position[1] > 4.0f) {
            continue;
        }
        if (mat.type == static_cast<uint32_t>(MaterialType::Dielectric)) {
            continue;
        }
        const QMatrix4x4 model = buildModelMatrix(prim);
        gl->glUniformMatrix4fv(m_shadowU.model, 1, GL_FALSE, model.constData());
        drawPrimitive(gl, prim);
    }

    // --- Pass 2: Main Forward Pass ---
    gl->glBindFramebuffer(GL_FRAMEBUFFER, m_fbo);
    gl->glViewport(0, 0, m_width, m_height);
    gl->glClearColor(0.03f, 0.035f, 0.045f, 1.0f);
    gl->glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    gl->glUseProgram(rasterProg);
    cacheRasterUniforms(gl, rasterProg);
    scene.bindSSBOs(gl);

    const QMatrix4x4 viewProj = camera.projectionMatrix() * camera.viewMatrix();
    const QVector3D camPos = camera.position();
    const QVector3D lightColor = scene.areaLightColor();

    gl->glUniformMatrix4fv(m_rasterU.viewProj, 1, GL_FALSE, viewProj.constData());
    gl->glUniformMatrix4fv(m_rasterU.lightViewProj, 1, GL_FALSE, lightViewProj.constData());
    gl->glUniform3f(m_rasterU.cameraPos, camPos.x(), camPos.y(), camPos.z());
    gl->glUniform3f(m_rasterU.lightPos, lightPos.x(), lightPos.y(), lightPos.z());
    gl->glUniform3f(m_rasterU.lightColor, lightColor.x(), lightColor.y(), lightColor.z());
    gl->glUniform1i(m_rasterU.imperfectMaterials, params.imperfectMaterials ? 1 : 0);

    gl->glActiveTexture(GL_TEXTURE0);
    gl->glBindTexture(GL_TEXTURE_2D, m_shadowDepthTex);
    gl->glUniform1i(m_rasterU.shadowMap, 0);

    // 2a. Opaque objects
    gl->glEnable(GL_DEPTH_TEST);
    gl->glEnable(GL_CULL_FACE);
    gl->glCullFace(GL_BACK);
    gl->glDepthMask(GL_TRUE);
    gl->glDisable(GL_BLEND);

    for (const auto& prim : primitives) {
        if (materials[prim.materialId].type == static_cast<uint32_t>(MaterialType::Dielectric)) {
            continue;
        }
        const QMatrix4x4 model = buildModelMatrix(prim);
        const QMatrix3x3 normalMat = model.normalMatrix();
        gl->glUniformMatrix4fv(m_rasterU.model, 1, GL_FALSE, model.constData());
        gl->glUniformMatrix3fv(m_rasterU.normalMatrix, 1, GL_FALSE, normalMat.constData());
        gl->glUniform1ui(m_rasterU.materialId, prim.materialId);
        gl->glUniform1ui(m_rasterU.primFlags, prim.flags);
        drawPrimitive(gl, prim);
    }

    // 2b. Dielectric (glass) objects with alpha blending
    gl->glEnable(GL_BLEND);
    gl->glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    gl->glDepthMask(GL_FALSE);

    for (const auto& prim : primitives) {
        if (materials[prim.materialId].type != static_cast<uint32_t>(MaterialType::Dielectric)) {
            continue;
        }
        const QMatrix4x4 model = buildModelMatrix(prim);
        const QMatrix3x3 normalMat = model.normalMatrix();
        gl->glUniformMatrix4fv(m_rasterU.model, 1, GL_FALSE, model.constData());
        gl->glUniformMatrix3fv(m_rasterU.normalMatrix, 1, GL_FALSE, normalMat.constData());
        gl->glUniform1ui(m_rasterU.materialId, prim.materialId);
        gl->glUniform1ui(m_rasterU.primFlags, prim.flags);
        drawPrimitive(gl, prim);
    }

    gl->glDepthMask(GL_TRUE);
    gl->glDisable(GL_BLEND);
    gl->glDisable(GL_CULL_FACE);
    gl->glBindVertexArray(0);
}

} // namespace lightlab
