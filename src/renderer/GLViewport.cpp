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
#include "renderer/GLViewport.h"

#include <QDebug>
#include <QFocusEvent>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QResizeEvent>
#include <QWheelEvent>
#include <algorithm>
#include <cmath>

namespace lightlab {

GLViewport::GLViewport(QWidget* parent)
    : QOpenGLWidget(parent) {
    setFocusPolicy(Qt::StrongFocus);
    setMouseTracking(true);

    m_scene.buildLightGallery();
    m_scene.applyParams(m_params);

    const QString badgeStyle = QStringLiteral(
        "QLabel {"
        "  background-color: rgba(15, 18, 24, 185);"
        "  color: #F0F4F8;"
        "  border: 1px solid rgba(255, 255, 255, 55);"
        "  border-radius: 4px;"
        "  padding: 4px 10px;"
        "  font-weight: 600;"
        "  font-size: 12px;"
        "}"
    );

    m_leftBadge = new QLabel(this);
    m_leftBadge->setStyleSheet(badgeStyle);
    m_leftBadge->setAttribute(Qt::WA_TransparentForMouseEvents);

    m_rightBadge = new QLabel(this);
    m_rightBadge->setStyleSheet(badgeStyle);
    m_rightBadge->setAttribute(Qt::WA_TransparentForMouseEvents);

    updateOverlayLabels();

    m_frameTimer.setInterval(16);
    connect(&m_frameTimer, &QTimer::timeout, this, &GLViewport::onFrameTick);
    m_tickTimer.start();
    m_frameElapsed.start();
    m_telemetryTimer.start();
    m_frameTimer.start();
}

GLViewport::~GLViewport() {
    if (m_glInitialized) {
        makeCurrent();
        m_compositePass.cleanup(this);
        m_rayTracePass.cleanup(this);
        m_rasterPass.cleanup(this);
        m_scene.cleanupGpu(this);
        m_shaders.cleanup();
        doneCurrent();
    }
}

void GLViewport::initializeGL() {
    if (!initializeOpenGLFunctions()) {
        qWarning() << "[GLViewport] Failed to initialize OpenGL 4.5 Core functions.";
        return;
    }

    m_shaders.initialize(this);
    m_scene.initializeGpu(this);
    m_rasterPass.initialize(this, m_shaders);
    m_rayTracePass.initialize(this, m_shaders);
    m_compositePass.initialize(this, m_shaders);

    m_glInitialized = true;
    m_sceneDirty = true;

    const qreal dpr = devicePixelRatioF();
    m_fbWidth = std::max(1, static_cast<int>(std::lround(width() * dpr)));
    m_fbHeight = std::max(1, static_cast<int>(std::lround(height() * dpr)));
    m_camera.setAspectRatio(static_cast<float>(m_fbWidth) / static_cast<float>(m_fbHeight));
    m_rasterPass.resize(this, m_fbWidth, m_fbHeight);
    m_rayTracePass.resize(this, m_fbWidth, m_fbHeight);
}

void GLViewport::resizeGL(int w, int h) {
    if (!m_glInitialized) {
        return;
    }
    const qreal dpr = devicePixelRatioF();
    m_fbWidth = std::max(1, static_cast<int>(std::lround(w * dpr)));
    m_fbHeight = std::max(1, static_cast<int>(std::lround(h * dpr)));
    m_camera.setAspectRatio(static_cast<float>(m_fbWidth) / static_cast<float>(m_fbHeight));

    m_rasterPass.resize(this, m_fbWidth, m_fbHeight);
    m_rayTracePass.resize(this, m_fbWidth, m_fbHeight);
    m_rayTracePass.resetAccumulation();
    m_telemetryDirty = true;
}

void GLViewport::paintGL() {
    if (!m_glInitialized) {
        return;
    }

    const qint64 frameNs = m_frameElapsed.nsecsElapsed();
    m_frameElapsed.restart();
    const float frameMs = static_cast<float>(frameNs) * 1e-6f;
    // Ignore long idle gaps between on-demand repaints so FPS doesn't dip after inactivity
    if (frameMs >= 0.1f && frameMs < 250.0f) {
        m_smoothedMs = m_smoothedMs * 0.85f + frameMs * 0.15f;
    }

    if (m_sceneDirty) {
        m_scene.applyParams(m_params);
        m_scene.uploadToGpu(this);
        m_sceneDirty = false;
    }

    // Dual-pass optimization: only run passes that are currently visible
    const bool needRaster = isModeActive(RenderMode::Rasterization);
    const bool needWhitted = isModeActive(RenderMode::WhittedRT);
    const bool needPath = isModeActive(RenderMode::PathTracing);

    if (needRaster) {
        m_rasterPass.render(this, m_shaders, m_scene, m_camera, m_params);
    }

    if (needWhitted) {
        m_rayTracePass.renderWhitted(this, m_shaders, m_scene, m_camera, m_params);
    }

    if (needPath) {
        const bool canAccumulate = !m_params.accumulationPaused &&
                                   (m_rayTracePass.sampleCount() < m_params.maxSpp);
        if (canAccumulate || m_rayTracePass.sampleCount() == 0) {
            m_rayTracePass.renderPathTrace(this, m_shaders, m_scene, m_camera, m_params);
        }
    }

    const GLuint leftTex = textureForMode(m_params.leftMode);
    const GLuint rightTex = m_params.splitScreen ? textureForMode(m_params.rightMode) : leftTex;

    // Always render final composite to QOpenGLWidget's defaultFramebufferObject()
    m_compositePass.render(this, m_shaders, defaultFramebufferObject(),
                           m_fbWidth, m_fbHeight, leftTex, rightTex, m_params);

    if (m_telemetryDirty || m_telemetryTimer.elapsed() >= 150) {
        m_telemetryDirty = false;
        m_telemetryTimer.restart();
        TelemetryData t{};
        t.frameTimeMs = m_smoothedMs;
        t.fps = (m_smoothedMs > 0.01f) ? (1000.0f / m_smoothedMs) : 0.0f;
        t.spp = m_rayTracePass.sampleCount();
        t.viewportWidth = m_fbWidth;
        t.viewportHeight = m_fbHeight;
        emit telemetryUpdated(t);
    }
}

void GLViewport::setParams(const RenderParams& params) {
    const bool accumulationAffected =
        (params.maxBounces != m_params.maxBounces) ||
        (params.imperfectMaterials != m_params.imperfectMaterials) ||
        (params.dofEnabled != m_params.dofEnabled) ||
        (params.dofEnabled && std::abs(params.dofIntensity - m_params.dofIntensity) > 1e-5f) ||
        (std::abs(params.areaLightSize - m_params.areaLightSize) > 1e-5f) ||
        (std::abs(params.floorRoughness - m_params.floorRoughness) > 1e-5f) ||
        (std::abs(params.metalRoughness - m_params.metalRoughness) > 1e-5f) ||
        (std::abs(params.wallRoughness - m_params.wallRoughness) > 1e-5f) ||
        (std::abs(params.glassIor - m_params.glassIor) > 1e-5f);

    const bool sceneChanged =
        (params.imperfectMaterials != m_params.imperfectMaterials) ||
        (std::abs(params.areaLightSize - m_params.areaLightSize) > 1e-5f) ||
        (std::abs(params.floorRoughness - m_params.floorRoughness) > 1e-5f) ||
        (std::abs(params.metalRoughness - m_params.metalRoughness) > 1e-5f) ||
        (std::abs(params.wallRoughness - m_params.wallRoughness) > 1e-5f) ||
        (std::abs(params.glassIor - m_params.glassIor) > 1e-5f);

    m_params = params;
    if (sceneChanged) {
        m_sceneDirty = true;
    }
    if (accumulationAffected) {
        m_rayTracePass.resetAccumulation();
    }

    updateOverlayLabels();
    update();
}

void GLViewport::resetAccumulation() {
    m_rayTracePass.resetAccumulation();
    m_telemetryDirty = true;
    update();
}

void GLViewport::resetCamera() {
    m_camera.reset();
    m_rayTracePass.resetAccumulation();
    update();
}

void GLViewport::reloadShaders() {
    if (!m_glInitialized) {
        return;
    }
    makeCurrent();
    const bool ok = m_shaders.reloadAll();
    doneCurrent();
    if (ok) {
        qInfo() << "[ShaderManager] Shaders reloaded successfully.";
    } else {
        qWarning() << "[ShaderManager] One or more shaders failed to reload; keeping previous valid programs.";
    }
    m_rayTracePass.resetAccumulation();
    update();
}

bool GLViewport::isModeActive(RenderMode mode) const {
    if (m_params.leftMode == mode) {
        return true;
    }
    return m_params.splitScreen && (m_params.rightMode == mode);
}

GLuint GLViewport::textureForMode(RenderMode mode) const {
    switch (mode) {
        case RenderMode::Rasterization: return m_rasterPass.colorTexture();
        case RenderMode::WhittedRT:     return m_rayTracePass.whittedTexture();
        case RenderMode::PathTracing:   return m_rayTracePass.pathTraceTexture();
    }
    return m_rasterPass.colorTexture();
}

bool GLViewport::isNearDivider(const QPointF& pos) const {
    if (!m_params.splitScreen || width() <= 0) {
        return false;
    }
    const double dividerX = static_cast<double>(m_params.splitPos) * static_cast<double>(width());
    return std::abs(pos.x() - dividerX) <= 8.0;
}

void GLViewport::updateOverlayLabels() {
    if (m_params.splitScreen) {
        m_leftBadge->setText(QStringLiteral("A: %1").arg(QString::fromLatin1(renderModeName(m_params.leftMode))));
        m_rightBadge->setText(QStringLiteral("B: %1").arg(QString::fromLatin1(renderModeName(m_params.rightMode))));
        m_leftBadge->show();
        m_rightBadge->show();
    } else {
        m_leftBadge->setText(QString::fromLatin1(renderModeName(m_params.leftMode)));
        m_leftBadge->show();
        m_rightBadge->hide();
    }
    m_leftBadge->adjustSize();
    m_rightBadge->adjustSize();
    positionOverlayLabels();
}

void GLViewport::positionOverlayLabels() {
    const int margin = 12;
    if (m_leftBadge) {
        m_leftBadge->move(margin, margin);
    }
    if (m_rightBadge) {
        m_rightBadge->move(std::max(margin, width() - m_rightBadge->width() - margin), margin);
    }
}

void GLViewport::resizeEvent(QResizeEvent* event) {
    QOpenGLWidget::resizeEvent(event);
    positionOverlayLabels();
}

void GLViewport::mousePressEvent(QMouseEvent* event) {
    setFocus();
    m_lastMousePos = event->position();

    if (event->button() == Qt::LeftButton) {
        if (isNearDivider(event->position())) {
            m_draggingDivider = true;
            setCursor(Qt::SplitHCursor);
        } else {
            m_orbiting = true;
        }
    } else if (event->button() == Qt::RightButton || event->button() == Qt::MiddleButton) {
        m_panning = true;
    }
}

void GLViewport::mouseMoveEvent(QMouseEvent* event) {
    const QPointF pos = event->position();
    const QPointF delta = pos - m_lastMousePos;
    m_lastMousePos = pos;

    if (m_draggingDivider) {
        if (width() > 0) {
            m_params.splitPos = std::clamp(static_cast<float>(pos.x() / static_cast<double>(width())), 0.02f, 0.98f);
            emit splitPosChanged(m_params.splitPos);
            update();
        }
        return;
    }

    if (m_orbiting) {
        m_camera.orbit(static_cast<float>(-delta.x()) * 0.35f, static_cast<float>(-delta.y()) * 0.35f);
        m_rayTracePass.resetAccumulation();
        update();
        return;
    }

    if (m_panning) {
        m_camera.pan(static_cast<float>(delta.x()), static_cast<float>(delta.y()));
        m_rayTracePass.resetAccumulation();
        update();
        return;
    }

    if (isNearDivider(pos)) {
        setCursor(Qt::SplitHCursor);
    } else {
        unsetCursor();
    }
}

void GLViewport::mouseReleaseEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton) {
        m_draggingDivider = false;
        m_orbiting = false;
    } else if (event->button() == Qt::RightButton || event->button() == Qt::MiddleButton) {
        m_panning = false;
    }
    if (!isNearDivider(event->position())) {
        unsetCursor();
    }
}

void GLViewport::wheelEvent(QWheelEvent* event) {
    const float steps = static_cast<float>(event->angleDelta().y()) / 120.0f;
    if (std::abs(steps) > 0.0f) {
        m_camera.zoom(steps * 0.45f);
        m_rayTracePass.resetAccumulation();
        update();
    }
}

void GLViewport::keyPressEvent(QKeyEvent* event) {
    if (!event->isAutoRepeat()) {
        m_pressedKeys.insert(event->key());
    }
    QOpenGLWidget::keyPressEvent(event);
}

void GLViewport::keyReleaseEvent(QKeyEvent* event) {
    if (!event->isAutoRepeat()) {
        m_pressedKeys.remove(event->key());
    }
    QOpenGLWidget::keyReleaseEvent(event);
}

void GLViewport::focusOutEvent(QFocusEvent* event) {
    m_pressedKeys.clear();
    m_draggingDivider = false;
    m_orbiting = false;
    m_panning = false;
    unsetCursor();
    QOpenGLWidget::focusOutEvent(event);
}

bool GLViewport::processKeyboardMovement(float dtSec) {
    if (m_pressedKeys.isEmpty()) {
        return false;
    }

    float fwd = 0.0f;
    float rgt = 0.0f;
    float up = 0.0f;

    if (m_pressedKeys.contains(Qt::Key_W)) fwd += 1.0f;
    if (m_pressedKeys.contains(Qt::Key_S)) fwd -= 1.0f;
    if (m_pressedKeys.contains(Qt::Key_D)) rgt += 1.0f;
    if (m_pressedKeys.contains(Qt::Key_A)) rgt -= 1.0f;
    if (m_pressedKeys.contains(Qt::Key_E)) up  += 1.0f;
    if (m_pressedKeys.contains(Qt::Key_Q)) up  -= 1.0f;

    if (fwd == 0.0f && rgt == 0.0f && up == 0.0f) {
        return false;
    }

    const float speed = 3.2f * dtSec;
    m_camera.moveLocal(fwd * speed, rgt * speed, up * speed);
    return true;
}

void GLViewport::onFrameTick() {
    const float dtSec = std::clamp(static_cast<float>(m_tickTimer.restart()) * 0.001f, 0.001f, 0.1f);
    const bool moved = processKeyboardMovement(dtSec);
    if (moved) {
        m_rayTracePass.resetAccumulation();
        update();
        return;
    }

    // Continuous render loop while Path Tracing is active and unpaused (up to maxSpp cap)
    const bool pathTracingActive = isModeActive(RenderMode::PathTracing);
    if (pathTracingActive && !m_params.accumulationPaused && m_rayTracePass.sampleCount() < m_params.maxSpp) {
        update();
    }
}

} // namespace lightlab
