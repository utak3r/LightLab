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

#include <QCheckBox>
#include <QComboBox>
#include <QLabel>
#include <QMainWindow>
#include <QPushButton>
#include <QSlider>

namespace lightlab {

class GLViewport;

class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    explicit MainWindow(QWidget* parent = nullptr);
    ~MainWindow() override = default;

private slots:
    void syncParamsToViewport();
    void onPauseToggled();
    void onTelemetryUpdated(const lightlab::TelemetryData& telemetry);
    void onSplitPosChanged(float splitPos);

private:
    QWidget* createSidePanel();

    GLViewport* m_viewport = nullptr;
    RenderParams m_params;

    // Comparison Mode
    QCheckBox* m_splitCheck = nullptr;
    QComboBox* m_leftModeCombo = nullptr;
    QComboBox* m_rightModeCombo = nullptr;

    // Rendering Parameters
    QSlider* m_bouncesSlider = nullptr;
    QLabel* m_bouncesValue = nullptr;

    QSlider* m_lightSizeSlider = nullptr;
    QLabel* m_lightSizeValue = nullptr;

    QSlider* m_floorRoughnessSlider = nullptr;
    QLabel* m_floorRoughnessValue = nullptr;

    QSlider* m_metalRoughnessSlider = nullptr;
    QLabel* m_metalRoughnessValue = nullptr;

    QSlider* m_wallRoughnessSlider = nullptr;
    QLabel* m_wallRoughnessValue = nullptr;

    QSlider* m_iorSlider = nullptr;
    QLabel* m_iorValue = nullptr;

    QCheckBox* m_imperfectMaterialsCheck = nullptr;
    QCheckBox* m_bloomCheck = nullptr;
    QSlider* m_bloomIntensitySlider = nullptr;
    QLabel* m_bloomIntensityValue = nullptr;

    QCheckBox* m_dofCheck = nullptr;
    QSlider* m_dofIntensitySlider = nullptr;
    QLabel* m_dofIntensityValue = nullptr;

    QComboBox* m_toneMapCombo = nullptr;

    QPushButton* m_pauseBtn = nullptr;
    QPushButton* m_resetAccumBtn = nullptr;
    QPushButton* m_resetCamBtn = nullptr;
    QPushButton* m_reloadShadersBtn = nullptr;

    // Telemetry
    QLabel* m_fpsLabel = nullptr;
    QLabel* m_sppLabel = nullptr;
    QLabel* m_resLabel = nullptr;
};

} // namespace lightlab
