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
#include "renderer/CompositePass.h"
#include "renderer/RasterPass.h"
#include "renderer/RayTracePass.h"
#include "renderer/ShaderManager.h"
#include "scene/Camera.h"
#include "scene/DemoScene.h"

#include <QElapsedTimer>
#include <QLabel>
#include <QOpenGLFunctions_4_5_Core>
#include <QOpenGLWidget>
#include <QPointF>
#include <QSet>
#include <QTimer>

namespace lightlab {

class GLViewport : public QOpenGLWidget, protected QOpenGLFunctions_4_5_Core {
    Q_OBJECT

public:
    explicit GLViewport(QWidget* parent = nullptr);
    ~GLViewport() override;

    const RenderParams& params() const { return m_params; }

public slots:
    void setParams(const RenderParams& params);
    void resetAccumulation();
    void resetCamera();
    void reloadShaders();

signals:
    void telemetryUpdated(const lightlab::TelemetryData& telemetry);
    void splitPosChanged(float splitPos);

protected:
    void initializeGL() override;
    void resizeGL(int w, int h) override;
    void paintGL() override;

    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void wheelEvent(QWheelEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    void keyReleaseEvent(QKeyEvent* event) override;
    void focusOutEvent(QFocusEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;

private slots:
    void onFrameTick();

private:
    bool isModeActive(RenderMode mode) const;
    GLuint textureForMode(RenderMode mode) const;
    bool isNearDivider(const QPointF& pos) const;
    void updateOverlayLabels();
    void positionOverlayLabels();
    bool processKeyboardMovement(float dtSec);

    RenderParams m_params;
    Camera m_camera;
    DemoScene m_scene;
    ShaderManager m_shaders;
    RasterPass m_rasterPass;
    RayTracePass m_rayTracePass;
    CompositePass m_compositePass;

    bool m_glInitialized = false;
    bool m_sceneDirty = true;
    int m_fbWidth = 1;
    int m_fbHeight = 1;

    // Input state
    bool m_draggingDivider = false;
    bool m_orbiting = false;
    bool m_panning = false;
    QPointF m_lastMousePos;
    QSet<int> m_pressedKeys;

    // Timing & telemetry
    QTimer m_frameTimer;
    QElapsedTimer m_tickTimer;
    QElapsedTimer m_frameElapsed;
    QElapsedTimer m_telemetryTimer;
    float m_smoothedMs = 16.6f;
    bool m_telemetryDirty = true;

    // Corner mode overlays
    QLabel* m_leftBadge = nullptr;
    QLabel* m_rightBadge = nullptr;
};

} // namespace lightlab
