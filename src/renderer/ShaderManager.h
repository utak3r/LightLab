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

#include <QOpenGLFunctions_4_5_Core>
#include <QString>
#include <QStringList>
#include <QHash>

namespace lightlab {

class ShaderManager {
public:
    ShaderManager() = default;
    ~ShaderManager() = default;

    void initialize(QOpenGLFunctions_4_5_Core* gl);
    void cleanup();

    // Register and compile a vertex + fragment shader program (paths relative to shaders/)
    bool loadProgram(const QString& name, const QString& vertRelPath, const QString& fragRelPath);

    // Hot-reload all registered programs from disk. Keeps previous program if reload fails.
    bool reloadAll();

    GLuint program(const QString& name) const;
    QString shadersDir() const { return m_shadersDir; }

private:
    struct ProgramEntry {
        QString vertRelPath;
        QString fragRelPath;
        GLuint programId = 0;
    };

    QString resolveShadersDir() const;
    bool preprocessFile(const QString& absPath, QString& outSource, QStringList& includeStack) const;
    GLuint compileShader(GLenum type, const QString& relPath, const QString& source) const;
    GLuint buildProgram(const QString& name, const QString& vertRelPath, const QString& fragRelPath) const;

    QOpenGLFunctions_4_5_Core* m_gl = nullptr;
    QString m_shadersDir;
    QHash<QString, ProgramEntry> m_programs;
};

} // namespace lightlab
