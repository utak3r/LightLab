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
#include "scene/Camera.h"
#include "scene/DemoScene.h"
#include "renderer/ShaderManager.h"

#include <QOpenGLFunctions_4_5_Core>

namespace lightlab {

class RasterPass {
public:
    RasterPass() = default;
    ~RasterPass() = default;

    void initialize(QOpenGLFunctions_4_5_Core* gl, ShaderManager& shaders);
    void resize(QOpenGLFunctions_4_5_Core* gl, int width, int height);
    void cleanup(QOpenGLFunctions_4_5_Core* gl);

    void render(QOpenGLFunctions_4_5_Core* gl,
                const ShaderManager& shaders,
                const DemoScene& scene,
                const Camera& camera,
                const RenderParams& params);

    GLuint colorTexture() const { return m_colorTex; }

private:
    struct MeshGpu {
        GLuint vao = 0;
        GLuint vbo = 0;
        GLuint ebo = 0;
        GLsizei indexCount = 0;
    };

    void createMesh(QOpenGLFunctions_4_5_Core* gl, MeshGpu& mesh,
                    const std::vector<MeshVertex>& vertices,
                    const std::vector<uint32_t>& indices);
    void destroyMesh(QOpenGLFunctions_4_5_Core* gl, MeshGpu& mesh);
    void drawPrimitive(QOpenGLFunctions_4_5_Core* gl, const GpuPrimitive& prim) const;

    struct ShadowUniforms {
        GLuint programId = 0;
        GLint lightViewProj = -1;
        GLint model = -1;
    };

    struct RasterUniforms {
        GLuint programId = 0;
        GLint viewProj = -1;
        GLint lightViewProj = -1;
        GLint cameraPos = -1;
        GLint lightPos = -1;
        GLint lightColor = -1;
        GLint imperfectMaterials = -1;
        GLint shadowMap = -1;
        GLint model = -1;
        GLint normalMatrix = -1;
        GLint materialId = -1;
        GLint primFlags = -1;
    };

    void cacheShadowUniforms(QOpenGLFunctions_4_5_Core* gl, GLuint prog);
    void cacheRasterUniforms(QOpenGLFunctions_4_5_Core* gl, GLuint prog);

    MeshGpu m_cubeMesh;
    MeshGpu m_sphereMesh;

    GLuint m_shadowFbo = 0;
    GLuint m_shadowDepthTex = 0;
    int m_shadowSize = 1024;

    GLuint m_fbo = 0;
    GLuint m_colorTex = 0;
    GLuint m_depthRbo = 0;
    int m_width = 0;
    int m_height = 0;

    ShadowUniforms m_shadowU;
    RasterUniforms m_rasterU;
};

} // namespace lightlab
