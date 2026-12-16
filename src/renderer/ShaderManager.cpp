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
#include "renderer/ShaderManager.h"

#include <QCoreApplication>
#include <QDebug>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QTextStream>
#include <vector>

namespace lightlab {

void ShaderManager::initialize(QOpenGLFunctions_4_5_Core* gl) {
    m_gl = gl;
    m_shadersDir = resolveShadersDir();
}

void ShaderManager::cleanup() {
    if (!m_gl) {
        return;
    }
    for (auto& entry : m_programs) {
        if (entry.programId != 0) {
            m_gl->glDeleteProgram(entry.programId);
            entry.programId = 0;
        }
    }
    m_programs.clear();
}

QString ShaderManager::resolveShadersDir() const {
#ifdef LIGHTLAB_SHADERS_DIR
    const QString sourceDir = QStringLiteral(LIGHTLAB_SHADERS_DIR);
    if (QDir(sourceDir).exists()) {
        return QDir(sourceDir).absolutePath();
    }
#endif
    const QString appDir = QCoreApplication::applicationDirPath() + QStringLiteral("/shaders");
    if (QDir(appDir).exists()) {
        return QDir(appDir).absolutePath();
    }
    return QDir(QStringLiteral("shaders")).absolutePath();
}

bool ShaderManager::preprocessFile(const QString& absPath, QString& outSource, QStringList& includeStack) const {
    const QString canonical = QFileInfo(absPath).absoluteFilePath();
    if (includeStack.contains(canonical)) {
        qWarning() << "[ShaderManager] Cyclic #include detected:" << canonical;
        return false;
    }

    QFile file(canonical);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        qWarning() << "[ShaderManager] Failed to open shader file:" << canonical;
        return false;
    }

    includeStack.append(canonical);
    QTextStream stream(&file);
    static const QRegularExpression includeRe(QStringLiteral("^\\s*#include\\s+\"([^\"]+)\"\\s*$"));
    const QString shadersRoot = QFileInfo(m_shadersDir).canonicalFilePath();
    int lineNumber = 0;

    while (!stream.atEnd()) {
        const QString line = stream.readLine();
        ++lineNumber;
        const auto match = includeRe.match(line);
        if (match.hasMatch()) {
            const QString incRel = match.captured(1);
            QString incAbs = QDir(m_shadersDir).filePath(incRel);
            if (!QFileInfo::exists(incAbs)) {
                incAbs = QFileInfo(canonical).dir().filePath(incRel);
            }
            const QString incCanonical = QFileInfo(incAbs).canonicalFilePath();
            const QString relToRoot = shadersRoot.isEmpty()
                                          ? QString()
                                          : QDir(shadersRoot).relativeFilePath(incCanonical);
            if (incCanonical.isEmpty() ||
                (!shadersRoot.isEmpty() && (relToRoot.startsWith(QStringLiteral("..")) || QDir::isAbsolutePath(relToRoot)))) {
                qWarning() << "[ShaderManager] Rejected #include outside shaders directory:" << incRel;
                includeStack.removeLast();
                return false;
            }
            QString incSource;
            if (!preprocessFile(incCanonical, incSource, includeStack)) {
                includeStack.removeLast();
                return false;
            }
            outSource += QStringLiteral("// --- BEGIN INCLUDE: %1 ---\n#line 1\n").arg(incRel);
            outSource += incSource;
            outSource += QStringLiteral("\n// --- END INCLUDE: %1 ---\n#line %2\n").arg(incRel).arg(lineNumber + 1);
        } else {
            outSource += line + QLatin1Char('\n');
        }
    }

    includeStack.removeLast();
    return true;
}

GLuint ShaderManager::compileShader(GLenum type, const QString& relPath, const QString& source) const {
    const GLuint shader = m_gl->glCreateShader(type);
    const QByteArray utf8 = source.toUtf8();
    const char* srcPtr = utf8.constData();
    const GLint len = static_cast<GLint>(utf8.size());
    m_gl->glShaderSource(shader, 1, &srcPtr, &len);
    m_gl->glCompileShader(shader);

    GLint ok = GL_FALSE;
    m_gl->glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
    if (ok == GL_FALSE) {
        GLint logLen = 0;
        m_gl->glGetShaderiv(shader, GL_INFO_LOG_LENGTH, &logLen);
        std::vector<char> log(static_cast<size_t>(std::max(1, logLen)), '\0');
        m_gl->glGetShaderInfoLog(shader, logLen, nullptr, log.data());
        qWarning().noquote() << QStringLiteral("[ShaderManager] Compile error in %1:\n%2")
                                    .arg(relPath, QString::fromUtf8(log.data()));
        m_gl->glDeleteShader(shader);
        return 0;
    }
    return shader;
}

GLuint ShaderManager::buildProgram(const QString& name, const QString& vertRelPath, const QString& fragRelPath) const {
    if (!m_gl) {
        return 0;
    }

    QString vertSrc;
    QStringList vertStack;
    if (!preprocessFile(QDir(m_shadersDir).filePath(vertRelPath), vertSrc, vertStack)) {
        return 0;
    }

    QString fragSrc;
    QStringList fragStack;
    if (!preprocessFile(QDir(m_shadersDir).filePath(fragRelPath), fragSrc, fragStack)) {
        return 0;
    }

    const GLuint vs = compileShader(GL_VERTEX_SHADER, vertRelPath, vertSrc);
    if (vs == 0) {
        return 0;
    }
    const GLuint fs = compileShader(GL_FRAGMENT_SHADER, fragRelPath, fragSrc);
    if (fs == 0) {
        m_gl->glDeleteShader(vs);
        return 0;
    }

    const GLuint prog = m_gl->glCreateProgram();
    m_gl->glAttachShader(prog, vs);
    m_gl->glAttachShader(prog, fs);
    m_gl->glLinkProgram(prog);

    m_gl->glDetachShader(prog, vs);
    m_gl->glDetachShader(prog, fs);
    m_gl->glDeleteShader(vs);
    m_gl->glDeleteShader(fs);

    GLint ok = GL_FALSE;
    m_gl->glGetProgramiv(prog, GL_LINK_STATUS, &ok);
    if (ok == GL_FALSE) {
        GLint logLen = 0;
        m_gl->glGetProgramiv(prog, GL_INFO_LOG_LENGTH, &logLen);
        std::vector<char> log(static_cast<size_t>(std::max(1, logLen)), '\0');
        m_gl->glGetProgramInfoLog(prog, logLen, nullptr, log.data());
        qWarning().noquote() << QStringLiteral("[ShaderManager] Link error in program '%1':\n%2")
                                    .arg(name, QString::fromUtf8(log.data()));
        m_gl->glDeleteProgram(prog);
        return 0;
    }

    return prog;
}

bool ShaderManager::loadProgram(const QString& name, const QString& vertRelPath, const QString& fragRelPath) {
    ProgramEntry entry;
    entry.vertRelPath = vertRelPath;
    entry.fragRelPath = fragRelPath;
    entry.programId = buildProgram(name, vertRelPath, fragRelPath);

    auto it = m_programs.find(name);
    if (it != m_programs.end()) {
        if (entry.programId != 0) {
            if (it->programId != 0) {
                m_gl->glDeleteProgram(it->programId);
            }
            it.value() = entry;
            return true;
        }
        return false;
    }

    m_programs.insert(name, entry);
    return entry.programId != 0;
}

bool ShaderManager::reloadAll() {
    bool allOk = true;
    for (auto it = m_programs.begin(); it != m_programs.end(); ++it) {
        const GLuint newProg = buildProgram(it.key(), it->vertRelPath, it->fragRelPath);
        if (newProg != 0) {
            if (it->programId != 0) {
                m_gl->glDeleteProgram(it->programId);
            }
            it->programId = newProg;
        } else {
            allOk = false;
        }
    }
    return allOk;
}

GLuint ShaderManager::program(const QString& name) const {
    auto it = m_programs.constFind(name);
    return (it != m_programs.constEnd()) ? it->programId : 0;
}

} // namespace lightlab
