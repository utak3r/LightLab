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
#include "renderer/CompositePass.h"

#include <QDebug>
#include <algorithm>

namespace lightlab {

void CompositePass::initialize(QOpenGLFunctions_4_5_Core* gl, ShaderManager& shaders) {
    shaders.loadProgram(QStringLiteral("composite"), QStringLiteral("fullscreen.vert"), QStringLiteral("composite.frag"));
    shaders.loadProgram(QStringLiteral("bloom_downsample"), QStringLiteral("fullscreen.vert"), QStringLiteral("bloom_downsample.frag"));
    shaders.loadProgram(QStringLiteral("bloom_upsample"), QStringLiteral("fullscreen.vert"), QStringLiteral("bloom_upsample.frag"));
    gl->glGenVertexArrays(1, &m_emptyVao);
}

void CompositePass::cleanup(QOpenGLFunctions_4_5_Core* gl) {
    if (m_bloomTex[0] != 0) {
        gl->glDeleteTextures(kBloomLevels, m_bloomTex.data());
        m_bloomTex.fill(0);
    }
    if (m_bloomFbo != 0) {
        gl->glDeleteFramebuffers(1, &m_bloomFbo);
        m_bloomFbo = 0;
    }
    m_bloomSrcWidth = 0;
    m_bloomSrcHeight = 0;

    if (m_emptyVao != 0) {
        gl->glDeleteVertexArrays(1, &m_emptyVao);
        m_emptyVao = 0;
    }
}

void CompositePass::ensureBloomResources(QOpenGLFunctions_4_5_Core* gl, int width, int height) {
    if (m_bloomFbo != 0 && m_bloomSrcWidth == width && m_bloomSrcHeight == height) {
        return;
    }

    if (m_bloomFbo == 0) {
        gl->glGenFramebuffers(1, &m_bloomFbo);
        gl->glGenTextures(kBloomLevels, m_bloomTex.data());
    }

    m_bloomSrcWidth = width;
    m_bloomSrcHeight = height;

    int w = width;
    int h = height;
    for (int i = 0; i < kBloomLevels; ++i) {
        w = std::max(1, w / 2);
        h = std::max(1, h / 2);
        m_bloomW[static_cast<size_t>(i)] = w;
        m_bloomH[static_cast<size_t>(i)] = h;

        gl->glBindTexture(GL_TEXTURE_2D, m_bloomTex[static_cast<size_t>(i)]);
        gl->glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, w, h, 0, GL_RGBA, GL_HALF_FLOAT, nullptr);
        gl->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        gl->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        gl->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        gl->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    }
    gl->glBindTexture(GL_TEXTURE_2D, 0);
    gl->glBindFramebuffer(GL_FRAMEBUFFER, m_bloomFbo);
    gl->glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, m_bloomTex[0], 0);
    if (gl->glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
        qWarning() << "[CompositePass] Bloom framebuffer is incomplete.";
    }
    gl->glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

void CompositePass::cacheDownsampleUniforms(QOpenGLFunctions_4_5_Core* gl, GLuint prog) {
    if (m_downU.programId == prog) {
        return;
    }
    m_downU.programId = prog;
    m_downU.texLeft = gl->glGetUniformLocation(prog, "uTexLeft");
    m_downU.texRight = gl->glGetUniformLocation(prog, "uTexRight");
    m_downU.splitScreen = gl->glGetUniformLocation(prog, "uSplitScreen");
    m_downU.splitPos = gl->glGetUniformLocation(prog, "uSplitPos");
    m_downU.passIndex = gl->glGetUniformLocation(prog, "uPassIndex");
    m_downU.texelSize = gl->glGetUniformLocation(prog, "uTexelSize");
}

void CompositePass::cacheUpsampleUniforms(QOpenGLFunctions_4_5_Core* gl, GLuint prog) {
    if (m_upU.programId == prog) {
        return;
    }
    m_upU.programId = prog;
    m_upU.srcTex = gl->glGetUniformLocation(prog, "uSrcTex");
    m_upU.texelSize = gl->glGetUniformLocation(prog, "uTexelSize");
    m_upU.filterRadius = gl->glGetUniformLocation(prog, "uFilterRadius");
}

void CompositePass::cacheCompositeUniforms(QOpenGLFunctions_4_5_Core* gl, GLuint prog) {
    if (m_compU.programId == prog) {
        return;
    }
    m_compU.programId = prog;
    m_compU.texLeft = gl->glGetUniformLocation(prog, "uTexLeft");
    m_compU.texRight = gl->glGetUniformLocation(prog, "uTexRight");
    m_compU.bloomTex = gl->glGetUniformLocation(prog, "uBloomTex");
    m_compU.splitScreen = gl->glGetUniformLocation(prog, "uSplitScreen");
    m_compU.splitPos = gl->glGetUniformLocation(prog, "uSplitPos");
    m_compU.toneMap = gl->glGetUniformLocation(prog, "uToneMap");
    m_compU.bloom = gl->glGetUniformLocation(prog, "uBloom");
    m_compU.bloomIntensity = gl->glGetUniformLocation(prog, "uBloomIntensity");
    m_compU.resolution = gl->glGetUniformLocation(prog, "uResolution");
}

bool CompositePass::renderBloom(QOpenGLFunctions_4_5_Core* gl,
                                const ShaderManager& shaders,
                                int width,
                                int height,
                                GLuint leftTex,
                                GLuint rightTex,
                                const RenderParams& params) {
    const GLuint downProg = shaders.program(QStringLiteral("bloom_downsample"));
    const GLuint upProg = shaders.program(QStringLiteral("bloom_upsample"));
    if (downProg == 0 || upProg == 0) {
        return false;
    }

    ensureBloomResources(gl, width, height);

    gl->glBindFramebuffer(GL_FRAMEBUFFER, m_bloomFbo);
    gl->glDisable(GL_DEPTH_TEST);
    gl->glDisable(GL_BLEND);
    gl->glBindVertexArray(m_emptyVao);

    // --- Downsample chain (mip 0 = prefiltered bright pass, mips 1..4 = 13-tap Jimenez downsample) ---
    gl->glUseProgram(downProg);
    cacheDownsampleUniforms(gl, downProg);

    gl->glUniform1i(m_downU.texLeft, 0);
    gl->glUniform1i(m_downU.texRight, 1);
    gl->glUniform1i(m_downU.splitScreen, params.splitScreen ? 1 : 0);
    gl->glUniform1f(m_downU.splitPos, params.splitPos);

    int srcW = width;
    int srcH = height;
    for (int i = 0; i < kBloomLevels; ++i) {
        const size_t idx = static_cast<size_t>(i);
        gl->glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, m_bloomTex[idx], 0);
        gl->glViewport(0, 0, m_bloomW[idx], m_bloomH[idx]);

        gl->glActiveTexture(GL_TEXTURE0);
        gl->glBindTexture(GL_TEXTURE_2D, (i == 0) ? leftTex : m_bloomTex[idx - 1]);
        gl->glActiveTexture(GL_TEXTURE1);
        gl->glBindTexture(GL_TEXTURE_2D, (i == 0) ? rightTex : m_bloomTex[idx - 1]);

        gl->glUniform1i(m_downU.passIndex, i);
        gl->glUniform2f(m_downU.texelSize, 1.0f / static_cast<float>(srcW), 1.0f / static_cast<float>(srcH));
        gl->glDrawArrays(GL_TRIANGLES, 0, 3);

        srcW = m_bloomW[idx];
        srcH = m_bloomH[idx];
    }

    // --- Upsample chain (9-tap tent filter with additive accumulation) ---
    gl->glEnable(GL_BLEND);
    gl->glBlendFunc(GL_ONE, GL_ONE);
    gl->glBlendEquation(GL_FUNC_ADD);

    gl->glUseProgram(upProg);
    cacheUpsampleUniforms(gl, upProg);

    gl->glUniform1i(m_upU.srcTex, 0);
    gl->glUniform1f(m_upU.filterRadius, 1.15f);

    for (int i = kBloomLevels - 1; i > 0; --i) {
        const size_t srcIdx = static_cast<size_t>(i);
        const size_t dstIdx = static_cast<size_t>(i - 1);

        gl->glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, m_bloomTex[dstIdx], 0);
        gl->glViewport(0, 0, m_bloomW[dstIdx], m_bloomH[dstIdx]);

        gl->glActiveTexture(GL_TEXTURE0);
        gl->glBindTexture(GL_TEXTURE_2D, m_bloomTex[srcIdx]);
        gl->glUniform2f(m_upU.texelSize,
                        1.0f / static_cast<float>(m_bloomW[srcIdx]),
                        1.0f / static_cast<float>(m_bloomH[srcIdx]));
        gl->glDrawArrays(GL_TRIANGLES, 0, 3);
    }

    gl->glDisable(GL_BLEND);
    gl->glBindVertexArray(0);
    return true;
}

void CompositePass::render(QOpenGLFunctions_4_5_Core* gl,
                           const ShaderManager& shaders,
                           GLuint targetFbo,
                           int width,
                           int height,
                           GLuint leftTex,
                           GLuint rightTex,
                           const RenderParams& params) {
    const GLuint prog = shaders.program(QStringLiteral("composite"));
    if (prog == 0 || width <= 0 || height <= 0) {
        return;
    }

    bool bloomReady = false;
    if (params.bloom) {
        bloomReady = renderBloom(gl, shaders, width, height, leftTex, rightTex, params);
    }

    gl->glBindFramebuffer(GL_FRAMEBUFFER, targetFbo);
    gl->glViewport(0, 0, width, height);
    gl->glDisable(GL_DEPTH_TEST);
    gl->glDisable(GL_BLEND);

    gl->glUseProgram(prog);
    cacheCompositeUniforms(gl, prog);

    gl->glActiveTexture(GL_TEXTURE0);
    gl->glBindTexture(GL_TEXTURE_2D, leftTex);
    gl->glUniform1i(m_compU.texLeft, 0);

    gl->glActiveTexture(GL_TEXTURE1);
    gl->glBindTexture(GL_TEXTURE_2D, rightTex);
    gl->glUniform1i(m_compU.texRight, 1);

    gl->glActiveTexture(GL_TEXTURE2);
    gl->glBindTexture(GL_TEXTURE_2D, bloomReady ? m_bloomTex[0] : 0);
    gl->glUniform1i(m_compU.bloomTex, 2);

    gl->glUniform1i(m_compU.splitScreen, params.splitScreen ? 1 : 0);
    gl->glUniform1f(m_compU.splitPos, params.splitPos);
    gl->glUniform1i(m_compU.toneMap, static_cast<int>(params.toneMap));
    gl->glUniform1i(m_compU.bloom, bloomReady ? 1 : 0);
    gl->glUniform1f(m_compU.bloomIntensity, params.bloomIntensity);
    gl->glUniform2f(m_compU.resolution,
                    static_cast<float>(width), static_cast<float>(height));

    gl->glBindVertexArray(m_emptyVao);
    gl->glDrawArrays(GL_TRIANGLES, 0, 3);
    gl->glBindVertexArray(0);
}

} // namespace lightlab
