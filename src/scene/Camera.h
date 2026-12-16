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

#include <QMatrix4x4>
#include <QVector3D>

namespace lightlab {

class Camera {
public:
    Camera();

    void reset();

    void setAspectRatio(float aspect);
    void orbit(float deltaYawDeg, float deltaPitchDeg);
    void pan(float deltaRight, float deltaUp);
    void zoom(float deltaDistance);
    void moveLocal(float forward, float right, float up);

    QVector3D position() const;
    QVector3D target() const { return m_target; }
    QVector3D forward() const;
    QVector3D right() const;
    QVector3D up() const;

    float fovYDeg() const { return m_fovYDeg; }
    float aspectRatio() const { return m_aspectRatio; }
    float nearPlane() const { return m_nearPlane; }
    float farPlane() const { return m_farPlane; }

    QMatrix4x4 viewMatrix() const;
    QMatrix4x4 projectionMatrix() const;
    QMatrix4x4 invViewProjectionMatrix() const;

private:
    QVector3D m_target;
    float m_yawDeg = 0.0f;
    float m_pitchDeg = 0.0f;
    float m_distance = 5.5f;

    float m_fovYDeg = 45.0f;
    float m_aspectRatio = 16.0f / 9.0f;
    float m_nearPlane = 0.05f;
    float m_farPlane = 100.0f;
};

} // namespace lightlab
