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
#include "scene/Camera.h"
#include "scene/DemoScene.h"

#include <QOpenGLFunctions_4_5_Core>
#include <cstdint>

namespace lightlab {

class RayTracePass {
public:
    RayTracePass() = default;
    ~RayTracePass() = default;

    void initialize(QOpenGLFunctions_4_5_Core* gl, ShaderManager& shaders);
    void resize(QOpenGLFunctions_4_5_Core* gl, int width, int height);
    void cleanup(QOpenGLFunctions_4_5_Core* gl);

    void renderWhitted(QOpenGLFunctions_4_5_Core* gl,
                       const ShaderManager& shaders,
                       const DemoScene& scene,
                       const Camera& camera,
                       const RenderParams& params);

    void renderPathTrace(QOpenGLFunctions_4_5_Core* gl,
                         const ShaderManager& shaders,
                         const DemoScene& scene,
                         const Camera& camera,
                         const RenderParams& params);

    void resetAccumulation();

    GLuint whittedTexture() const { return m_whittedTex; }
    GLuint pathTraceTexture() const { return m_accumTex[m_currentReadIdx]; }
    uint32_t sampleCount() const { return m_sampleCount; }

private:
    struct WhittedUniforms {
        GLuint programId = 0;
        GLint cameraPos = -1;
        GLint invViewProj = -1;
        GLint primCount = -1;
        GLint maxBounces = -1;
        GLint lightPos = -1;
        GLint lightColor = -1;
        GLint imperfectMaterials = -1;
    };

    struct PathTraceUniforms {
        GLuint programId = 0;
        GLint prevAccum = -1;
        GLint cameraPos = -1;
        GLint cameraForward = -1;
        GLint cameraRight = -1;
        GLint cameraUp = -1;
        GLint focusDist = -1;
        GLint apertureRadius = -1;
        GLint invViewProj = -1;
        GLint resolution = -1;
        GLint primCount = -1;
        GLint maxBounces = -1;
        GLint frameIndex = -1;
        GLint sampleCount = -1;
        GLint areaLightCenter = -1;
        GLint areaLightHalfExtents = -1;
        GLint areaLightEmission = -1;
        GLint imperfectMaterials = -1;
    };

    void cacheWhittedUniforms(QOpenGLFunctions_4_5_Core* gl, GLuint prog);
    void cachePathTraceUniforms(QOpenGLFunctions_4_5_Core* gl, GLuint prog);

    GLuint m_emptyVao = 0;

    GLuint m_whittedFbo = 0;
    GLuint m_whittedTex = 0;

    GLuint m_accumFbo[2] = {0, 0};
    GLuint m_accumTex[2] = {0, 0};
    int m_currentReadIdx = 0;

    uint32_t m_sampleCount = 0;
    uint32_t m_frameIndex = 0;

    int m_width = 0;
    int m_height = 0;

    WhittedUniforms m_whittedU;
    PathTraceUniforms m_pathU;
};

} // namespace lightlab
