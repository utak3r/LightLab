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
#include "renderer/RayTracePass.h"

#include <QDebug>
#include <algorithm>

namespace lightlab {

void RayTracePass::initialize(QOpenGLFunctions_4_5_Core* gl, ShaderManager& shaders) {
    shaders.loadProgram(QStringLiteral("whitted"), QStringLiteral("fullscreen.vert"), QStringLiteral("whitted.frag"));
    shaders.loadProgram(QStringLiteral("pathtrace"), QStringLiteral("fullscreen.vert"), QStringLiteral("pathtrace.frag"));

    gl->glGenVertexArrays(1, &m_emptyVao);

    gl->glGenFramebuffers(1, &m_whittedFbo);
    gl->glGenTextures(1, &m_whittedTex);

    gl->glGenFramebuffers(2, m_accumFbo);
    gl->glGenTextures(2, m_accumTex);
}

void RayTracePass::resize(QOpenGLFunctions_4_5_Core* gl, int width, int height) {
    width = std::max(1, width);
    height = std::max(1, height);
    if (width == m_width && height == m_height) {
        return;
    }
    m_width = width;
    m_height = height;

    // Whitted RT output (RGBA16F)
    gl->glBindTexture(GL_TEXTURE_2D, m_whittedTex);
    gl->glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, m_width, m_height, 0, GL_RGBA, GL_HALF_FLOAT, nullptr);
    gl->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    gl->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    gl->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    gl->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

    gl->glBindFramebuffer(GL_FRAMEBUFFER, m_whittedFbo);
    gl->glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, m_whittedTex, 0);
    if (gl->glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
        qWarning() << "[RayTracePass] Whitted framebuffer is incomplete.";
    }

    // Path Tracing ping-pong accumulation FBOs (RGBA32F, GL_LINEAR for bloom downsample; pathtrace uses texelFetch)
    for (int i = 0; i < 2; ++i) {
        gl->glBindTexture(GL_TEXTURE_2D, m_accumTex[i]);
        gl->glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA32F, m_width, m_height, 0, GL_RGBA, GL_FLOAT, nullptr);
        gl->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        gl->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        gl->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        gl->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

        gl->glBindFramebuffer(GL_FRAMEBUFFER, m_accumFbo[i]);
        gl->glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, m_accumTex[i], 0);
        if (gl->glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
            qWarning() << "[RayTracePass] Accumulation framebuffer" << i << "is incomplete.";
        }
    }

    gl->glBindFramebuffer(GL_FRAMEBUFFER, 0);
    resetAccumulation();
}

void RayTracePass::cacheWhittedUniforms(QOpenGLFunctions_4_5_Core* gl, GLuint prog) {
    if (m_whittedU.programId == prog) {
        return;
    }
    m_whittedU.programId = prog;
    m_whittedU.cameraPos = gl->glGetUniformLocation(prog, "uCameraPos");
    m_whittedU.invViewProj = gl->glGetUniformLocation(prog, "uInvViewProj");
    m_whittedU.primCount = gl->glGetUniformLocation(prog, "uPrimCount");
    m_whittedU.maxBounces = gl->glGetUniformLocation(prog, "uMaxBounces");
    m_whittedU.lightPos = gl->glGetUniformLocation(prog, "uLightPos");
    m_whittedU.lightColor = gl->glGetUniformLocation(prog, "uLightColor");
    m_whittedU.imperfectMaterials = gl->glGetUniformLocation(prog, "uImperfectMaterials");
}

void RayTracePass::cachePathTraceUniforms(QOpenGLFunctions_4_5_Core* gl, GLuint prog) {
    if (m_pathU.programId == prog) {
        return;
    }
    m_pathU.programId = prog;
    m_pathU.prevAccum = gl->glGetUniformLocation(prog, "uPrevAccum");
    m_pathU.cameraPos = gl->glGetUniformLocation(prog, "uCameraPos");
    m_pathU.cameraForward = gl->glGetUniformLocation(prog, "uCameraForward");
    m_pathU.cameraRight = gl->glGetUniformLocation(prog, "uCameraRight");
    m_pathU.cameraUp = gl->glGetUniformLocation(prog, "uCameraUp");
    m_pathU.focusDist = gl->glGetUniformLocation(prog, "uFocusDist");
    m_pathU.apertureRadius = gl->glGetUniformLocation(prog, "uApertureRadius");
    m_pathU.invViewProj = gl->glGetUniformLocation(prog, "uInvViewProj");
    m_pathU.resolution = gl->glGetUniformLocation(prog, "uResolution");
    m_pathU.primCount = gl->glGetUniformLocation(prog, "uPrimCount");
    m_pathU.maxBounces = gl->glGetUniformLocation(prog, "uMaxBounces");
    m_pathU.frameIndex = gl->glGetUniformLocation(prog, "uFrameIndex");
    m_pathU.sampleCount = gl->glGetUniformLocation(prog, "uSampleCount");
    m_pathU.areaLightCenter = gl->glGetUniformLocation(prog, "uAreaLightCenter");
    m_pathU.areaLightHalfExtents = gl->glGetUniformLocation(prog, "uAreaLightHalfExtents");
    m_pathU.areaLightEmission = gl->glGetUniformLocation(prog, "uAreaLightEmission");
    m_pathU.imperfectMaterials = gl->glGetUniformLocation(prog, "uImperfectMaterials");
}

void RayTracePass::cleanup(QOpenGLFunctions_4_5_Core* gl) {
    if (m_emptyVao) { gl->glDeleteVertexArrays(1, &m_emptyVao); m_emptyVao = 0; }
    if (m_whittedTex) { gl->glDeleteTextures(1, &m_whittedTex); m_whittedTex = 0; }
    if (m_whittedFbo) { gl->glDeleteFramebuffers(1, &m_whittedFbo); m_whittedFbo = 0; }
    if (m_accumTex[0]) { gl->glDeleteTextures(2, m_accumTex); m_accumTex[0] = m_accumTex[1] = 0; }
    if (m_accumFbo[0]) { gl->glDeleteFramebuffers(2, m_accumFbo); m_accumFbo[0] = m_accumFbo[1] = 0; }
}

void RayTracePass::resetAccumulation() {
    m_sampleCount = 0;
}

void RayTracePass::renderWhitted(QOpenGLFunctions_4_5_Core* gl,
                                 const ShaderManager& shaders,
                                 const DemoScene& scene,
                                 const Camera& camera,
                                 const RenderParams& params) {
    const GLuint prog = shaders.program(QStringLiteral("whitted"));
    if (prog == 0 || m_width <= 0 || m_height <= 0) {
        return;
    }

    gl->glBindFramebuffer(GL_FRAMEBUFFER, m_whittedFbo);
    gl->glViewport(0, 0, m_width, m_height);
    gl->glDisable(GL_DEPTH_TEST);
    gl->glDisable(GL_BLEND);

    gl->glUseProgram(prog);
    cacheWhittedUniforms(gl, prog);
    scene.bindSSBOs(gl);

    const QVector3D camPos = camera.position();
    const QMatrix4x4 invViewProj = camera.invViewProjectionMatrix();
    const QVector3D lightPos = scene.areaLightCenter() - QVector3D(0.0f, 0.08f, 0.0f);
    const QVector3D lightColor = scene.areaLightColor();

    gl->glUniform3f(m_whittedU.cameraPos, camPos.x(), camPos.y(), camPos.z());
    gl->glUniformMatrix4fv(m_whittedU.invViewProj, 1, GL_FALSE, invViewProj.constData());
    gl->glUniform1i(m_whittedU.primCount, static_cast<int>(scene.primitives().size()));
    gl->glUniform1i(m_whittedU.maxBounces, params.maxBounces);
    gl->glUniform3f(m_whittedU.lightPos, lightPos.x(), lightPos.y(), lightPos.z());
    gl->glUniform3f(m_whittedU.lightColor, lightColor.x(), lightColor.y(), lightColor.z());
    gl->glUniform1i(m_whittedU.imperfectMaterials, params.imperfectMaterials ? 1 : 0);

    gl->glBindVertexArray(m_emptyVao);
    gl->glDrawArrays(GL_TRIANGLES, 0, 3);
    gl->glBindVertexArray(0);
}

void RayTracePass::renderPathTrace(QOpenGLFunctions_4_5_Core* gl,
                                   const ShaderManager& shaders,
                                   const DemoScene& scene,
                                   const Camera& camera,
                                   const RenderParams& params) {
    const GLuint prog = shaders.program(QStringLiteral("pathtrace"));
    if (prog == 0 || m_width <= 0 || m_height <= 0) {
        return;
    }

    const int writeIdx = 1 - m_currentReadIdx;
    ++m_sampleCount;
    ++m_frameIndex;

    gl->glBindFramebuffer(GL_FRAMEBUFFER, m_accumFbo[writeIdx]);
    gl->glViewport(0, 0, m_width, m_height);
    gl->glDisable(GL_DEPTH_TEST);
    gl->glDisable(GL_BLEND);

    gl->glUseProgram(prog);
    cachePathTraceUniforms(gl, prog);
    scene.bindSSBOs(gl);

    gl->glActiveTexture(GL_TEXTURE0);
    gl->glBindTexture(GL_TEXTURE_2D, m_accumTex[m_currentReadIdx]);
    gl->glUniform1i(m_pathU.prevAccum, 0);

    const QVector3D camPos = camera.position();
    const QVector3D camForward = camera.forward();
    const QVector3D camRight = camera.right();
    const QVector3D camUp = camera.up();
    const float focusDist = std::max(0.25f, QVector3D::dotProduct(scene.focusTarget() - camPos, camForward));
    const float apertureRadius = params.dofEnabled ? (std::clamp(params.dofIntensity, 0.0f, 1.0f) * 0.16f) : 0.0f;

    const QMatrix4x4 invViewProj = camera.invViewProjectionMatrix();
    const QVector3D lightCenter = scene.areaLightCenter();
    const QVector3D lightHalf = scene.areaLightHalfExtents();
    const QVector3D lightEm = scene.areaLightColor() * scene.areaLightStrength();

    gl->glUniform3f(m_pathU.cameraPos, camPos.x(), camPos.y(), camPos.z());
    gl->glUniform3f(m_pathU.cameraForward, camForward.x(), camForward.y(), camForward.z());
    gl->glUniform3f(m_pathU.cameraRight, camRight.x(), camRight.y(), camRight.z());
    gl->glUniform3f(m_pathU.cameraUp, camUp.x(), camUp.y(), camUp.z());
    gl->glUniform1f(m_pathU.focusDist, focusDist);
    gl->glUniform1f(m_pathU.apertureRadius, apertureRadius);
    gl->glUniformMatrix4fv(m_pathU.invViewProj, 1, GL_FALSE, invViewProj.constData());
    gl->glUniform2f(m_pathU.resolution,
                    static_cast<float>(m_width), static_cast<float>(m_height));
    gl->glUniform1i(m_pathU.primCount, static_cast<int>(scene.primitives().size()));
    gl->glUniform1i(m_pathU.maxBounces, params.maxBounces);
    gl->glUniform1ui(m_pathU.frameIndex, m_frameIndex);
    gl->glUniform1ui(m_pathU.sampleCount, m_sampleCount);

    gl->glUniform3f(m_pathU.areaLightCenter,
                    lightCenter.x(), lightCenter.y(), lightCenter.z());
    gl->glUniform3f(m_pathU.areaLightHalfExtents,
                    lightHalf.x(), lightHalf.y(), lightHalf.z());
    gl->glUniform3f(m_pathU.areaLightEmission,
                    lightEm.x(), lightEm.y(), lightEm.z());
    gl->glUniform1i(m_pathU.imperfectMaterials, params.imperfectMaterials ? 1 : 0);

    gl->glBindVertexArray(m_emptyVao);
    gl->glDrawArrays(GL_TRIANGLES, 0, 3);
    gl->glBindVertexArray(0);

    m_currentReadIdx = writeIdx;
}

} // namespace lightlab
