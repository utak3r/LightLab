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
#include "scene/Camera.h"

#include <QtMath>
#include <algorithm>

namespace lightlab {

Camera::Camera() {
    reset();
}

void Camera::reset() {
    m_target = QVector3D(0.0f, 1.75f, -0.35f);
    m_yawDeg = 0.0f;
    m_pitchDeg = -4.0f;
    m_distance = 5.85f;
}

void Camera::setAspectRatio(float aspect) {
    m_aspectRatio = std::max(0.01f, aspect);
}

void Camera::orbit(float deltaYawDeg, float deltaPitchDeg) {
    m_yawDeg += deltaYawDeg;
    m_pitchDeg = std::clamp(m_pitchDeg + deltaPitchDeg, -85.0f, 85.0f);
}

void Camera::pan(float deltaRight, float deltaUp) {
    const float scale = m_distance * 0.0015f;
    m_target -= right() * (deltaRight * scale);
    m_target += up() * (deltaUp * scale);
}

void Camera::zoom(float deltaDistance) {
    m_distance = std::clamp(m_distance - deltaDistance, 1.0f, 25.0f);
}

void Camera::moveLocal(float forwardAmt, float rightAmt, float upAmt) {
    const QVector3D delta = forward() * forwardAmt + right() * rightAmt + QVector3D(0.0f, 1.0f, 0.0f) * upAmt;
    m_target += delta;
}

QVector3D Camera::position() const {
    const float yawRad = qDegreesToRadians(m_yawDeg);
    const float pitchRad = qDegreesToRadians(m_pitchDeg);
    const float cosPitch = std::cos(pitchRad);

    // At yaw=0, pitch=0, camera sits on +Z looking toward -Z
    QVector3D offset(
        std::sin(yawRad) * cosPitch,
        -std::sin(pitchRad),
        std::cos(yawRad) * cosPitch
    );
    return m_target + offset * m_distance;
}

QVector3D Camera::forward() const {
    return (m_target - position()).normalized();
}

QVector3D Camera::right() const {
    return QVector3D::crossProduct(forward(), QVector3D(0.0f, 1.0f, 0.0f)).normalized();
}

QVector3D Camera::up() const {
    return QVector3D::crossProduct(right(), forward()).normalized();
}

QMatrix4x4 Camera::viewMatrix() const {
    QMatrix4x4 v;
    v.lookAt(position(), m_target, QVector3D(0.0f, 1.0f, 0.0f));
    return v;
}

QMatrix4x4 Camera::projectionMatrix() const {
    QMatrix4x4 p;
    p.perspective(m_fovYDeg, m_aspectRatio, m_nearPlane, m_farPlane);
    return p;
}

QMatrix4x4 Camera::invViewProjectionMatrix() const {
    return (projectionMatrix() * viewMatrix()).inverted();
}

} // namespace lightlab
