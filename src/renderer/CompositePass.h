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
#include "renderer/ShaderManager.h"

#include <QOpenGLFunctions_4_5_Core>
#include <array>

namespace lightlab {

class CompositePass {
public:
    CompositePass() = default;
    ~CompositePass() = default;

    void initialize(QOpenGLFunctions_4_5_Core* gl, ShaderManager& shaders);
    void cleanup(QOpenGLFunctions_4_5_Core* gl);

    void render(QOpenGLFunctions_4_5_Core* gl,
                const ShaderManager& shaders,
                GLuint targetFbo,
                int width,
                int height,
                GLuint leftTex,
                GLuint rightTex,
                const RenderParams& params);

private:
    static constexpr int kBloomLevels = 5;

    struct DownsampleUniforms {
        GLuint programId = 0;
        GLint texLeft = -1;
        GLint texRight = -1;
        GLint splitScreen = -1;
        GLint splitPos = -1;
        GLint passIndex = -1;
        GLint texelSize = -1;
    };

    struct UpsampleUniforms {
        GLuint programId = 0;
        GLint srcTex = -1;
        GLint texelSize = -1;
        GLint filterRadius = -1;
    };

    struct CompositeUniforms {
        GLuint programId = 0;
        GLint texLeft = -1;
        GLint texRight = -1;
        GLint bloomTex = -1;
        GLint splitScreen = -1;
        GLint splitPos = -1;
        GLint toneMap = -1;
        GLint bloom = -1;
        GLint bloomIntensity = -1;
        GLint resolution = -1;
    };

    void cacheDownsampleUniforms(QOpenGLFunctions_4_5_Core* gl, GLuint prog);
    void cacheUpsampleUniforms(QOpenGLFunctions_4_5_Core* gl, GLuint prog);
    void cacheCompositeUniforms(QOpenGLFunctions_4_5_Core* gl, GLuint prog);

    void ensureBloomResources(QOpenGLFunctions_4_5_Core* gl, int width, int height);
    bool renderBloom(QOpenGLFunctions_4_5_Core* gl,
                     const ShaderManager& shaders,
                     int width,
                     int height,
                     GLuint leftTex,
                     GLuint rightTex,
                     const RenderParams& params);

    GLuint m_emptyVao = 0;
    GLuint m_bloomFbo = 0;
    std::array<GLuint, kBloomLevels> m_bloomTex{};
    std::array<int, kBloomLevels> m_bloomW{};
    std::array<int, kBloomLevels> m_bloomH{};
    int m_bloomSrcWidth = 0;
    int m_bloomSrcHeight = 0;

    DownsampleUniforms m_downU;
    UpsampleUniforms m_upU;
    CompositeUniforms m_compU;
};

} // namespace lightlab
