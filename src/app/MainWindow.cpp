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
#include "app/MainWindow.h"
#include "renderer/GLViewport.h"

#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QScrollArea>
#include <QShortcut>
#include <QVBoxLayout>
#include <cmath>

namespace lightlab {

MainWindow::MainWindow(QWidget* parent)
    : QMainWindow(parent) {
    setWindowTitle(QStringLiteral("LightLab — Rasterization vs. Whitted RT vs. Path Tracing"));
    resize(1280, 760);

    auto* central = new QWidget(this);
    auto* mainLayout = new QHBoxLayout(central);
    mainLayout->setContentsMargins(0, 0, 0, 0);
    mainLayout->setSpacing(0);

    m_viewport = new GLViewport(central);
    m_viewport->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);

    QWidget* sidePanel = createSidePanel();
    auto* sideScroll = new QScrollArea(central);
    sideScroll->setWidget(sidePanel);
    sideScroll->setWidgetResizable(true);
    sideScroll->setFrameShape(QFrame::NoFrame);
    sideScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    sideScroll->setFixedWidth(310);

    mainLayout->addWidget(m_viewport, 1);
    mainLayout->addWidget(sideScroll, 0);
    setCentralWidget(central);

    connect(m_viewport, &GLViewport::telemetryUpdated, this, &MainWindow::onTelemetryUpdated);
    connect(m_viewport, &GLViewport::splitPosChanged, this, &MainWindow::onSplitPosChanged);

    // Global F5 shortcut for live shader hot-reload
    auto* reloadShortcut = new QShortcut(QKeySequence(Qt::Key_F5), this);
    connect(reloadShortcut, &QShortcut::activated, m_viewport, &GLViewport::reloadShaders);

    syncParamsToViewport();
}

QWidget* MainWindow::createSidePanel() {
    auto* panel = new QWidget(this);
    auto* layout = new QVBoxLayout(panel);
    layout->setContentsMargins(12, 10, 12, 10);
    layout->setSpacing(8);

    auto populateModes = [](QComboBox* combo) {
        combo->addItem(QStringLiteral("Rasterization"), static_cast<int>(RenderMode::Rasterization));
        combo->addItem(QStringLiteral("Whitted RT"), static_cast<int>(RenderMode::WhittedRT));
        combo->addItem(QStringLiteral("Path Tracing"), static_cast<int>(RenderMode::PathTracing));
    };

    // --- Comparison Mode ---
    auto* compGroup = new QGroupBox(QStringLiteral("Comparison Mode"), panel);
    auto* compForm = new QFormLayout(compGroup);
    compForm->setSpacing(8);

    m_splitCheck = new QCheckBox(QStringLiteral("Split-Screen (A | B)"), compGroup);
    m_splitCheck->setChecked(m_params.splitScreen);
    compForm->addRow(m_splitCheck);

    m_leftModeCombo = new QComboBox(compGroup);
    populateModes(m_leftModeCombo);
    m_leftModeCombo->setCurrentIndex(static_cast<int>(m_params.leftMode));
    compForm->addRow(QStringLiteral("Left Side (A):"), m_leftModeCombo);

    m_rightModeCombo = new QComboBox(compGroup);
    populateModes(m_rightModeCombo);
    m_rightModeCombo->setCurrentIndex(static_cast<int>(m_params.rightMode));
    compForm->addRow(QStringLiteral("Right Side (B):"), m_rightModeCombo);

    layout->addWidget(compGroup);

    // --- Rendering Parameters ---
    auto* paramGroup = new QGroupBox(QStringLiteral("Rendering Parameters"), panel);
    auto* paramLayout = new QVBoxLayout(paramGroup);
    paramLayout->setSpacing(6);

    auto addSliderRow = [&](const QString& title, int minV, int maxV, int initV,
                            QSlider*& sliderOut, QLabel*& valOut, const QString& initText) {
        auto* header = new QHBoxLayout();
        header->addWidget(new QLabel(title, paramGroup));
        valOut = new QLabel(initText, paramGroup);
        valOut->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        header->addWidget(valOut);
        paramLayout->addLayout(header);

        sliderOut = new QSlider(Qt::Horizontal, paramGroup);
        sliderOut->setRange(minV, maxV);
        sliderOut->setValue(initV);
        paramLayout->addWidget(sliderOut);
    };

    addSliderRow(QStringLiteral("Max Bounces"), 1, 8, m_params.maxBounces,
                 m_bouncesSlider, m_bouncesValue, QString::number(m_params.maxBounces));

    addSliderRow(QStringLiteral("Area Light Size"), 10, 250, static_cast<int>(std::lround(m_params.areaLightSize * 100.0f)),
                 m_lightSizeSlider, m_lightSizeValue, QString::number(m_params.areaLightSize, 'f', 2));

    addSliderRow(QStringLiteral("Floor Roughness"), 0, 100, static_cast<int>(std::lround(m_params.floorRoughness * 100.0f)),
                 m_floorRoughnessSlider, m_floorRoughnessValue, QString::number(m_params.floorRoughness, 'f', 2));

    addSliderRow(QStringLiteral("Metal Sphere Roughness"), 0, 100, static_cast<int>(std::lround(m_params.metalRoughness * 100.0f)),
                 m_metalRoughnessSlider, m_metalRoughnessValue, QString::number(m_params.metalRoughness, 'f', 2));

    addSliderRow(QStringLiteral("Wall Roughness"), 0, 100, static_cast<int>(std::lround(m_params.wallRoughness * 100.0f)),
                 m_wallRoughnessSlider, m_wallRoughnessValue, QString::number(m_params.wallRoughness, 'f', 2));

    addSliderRow(QStringLiteral("Glass IOR"), 100, 240, static_cast<int>(std::lround(m_params.glassIor * 100.0f)),
                 m_iorSlider, m_iorValue, QString::number(m_params.glassIor, 'f', 2));

    m_imperfectMaterialsCheck = new QCheckBox(QStringLiteral("Imperfect materials"), paramGroup);
    m_imperfectMaterialsCheck->setChecked(m_params.imperfectMaterials);
    paramLayout->addWidget(m_imperfectMaterialsCheck);

    m_bloomCheck = new QCheckBox(QStringLiteral("Bloom"), paramGroup);
    m_bloomCheck->setChecked(m_params.bloom);
    paramLayout->addWidget(m_bloomCheck);

    addSliderRow(QStringLiteral("Bloom Intensity"), 0, 200, static_cast<int>(std::lround(m_params.bloomIntensity * 100.0f)),
                 m_bloomIntensitySlider, m_bloomIntensityValue, QString::number(m_params.bloomIntensity, 'f', 2));

    m_dofCheck = new QCheckBox(QStringLiteral("DOF"), paramGroup);
    m_dofCheck->setChecked(m_params.dofEnabled);
    paramLayout->addWidget(m_dofCheck);

    addSliderRow(QStringLiteral("DOF Intensity"), 0, 100, static_cast<int>(std::lround(m_params.dofIntensity * 100.0f)),
                 m_dofIntensitySlider, m_dofIntensityValue, QString::number(m_params.dofIntensity, 'f', 2));

    auto* tmRow = new QHBoxLayout();
    tmRow->addWidget(new QLabel(QStringLiteral("Tone Mapping:"), paramGroup));
    m_toneMapCombo = new QComboBox(paramGroup);
    m_toneMapCombo->addItem(QStringLiteral("ACES Filmic"), static_cast<int>(ToneMapMode::AcesFilmic));
    m_toneMapCombo->addItem(QStringLiteral("Linear"), static_cast<int>(ToneMapMode::Linear));
    m_toneMapCombo->setCurrentIndex(static_cast<int>(m_params.toneMap));
    tmRow->addWidget(m_toneMapCombo, 1);
    paramLayout->addLayout(tmRow);

    m_pauseBtn = new QPushButton(QStringLiteral("Pause Accumulation"), paramGroup);
    m_resetAccumBtn = new QPushButton(QStringLiteral("Reset Accumulation"), paramGroup);
    m_resetCamBtn = new QPushButton(QStringLiteral("Reset Camera"), paramGroup);
    m_reloadShadersBtn = new QPushButton(QStringLiteral("Reload Shaders (F5)"), paramGroup);

    paramLayout->addWidget(m_pauseBtn);
    paramLayout->addWidget(m_resetAccumBtn);
    paramLayout->addWidget(m_resetCamBtn);
    paramLayout->addWidget(m_reloadShadersBtn);

    layout->addWidget(paramGroup);

    // --- Telemetry ---
    auto* telemGroup = new QGroupBox(QStringLiteral("Telemetry"), panel);
    auto* telemForm = new QFormLayout(telemGroup);
    telemForm->setSpacing(6);

    m_fpsLabel = new QLabel(QStringLiteral("-- FPS (-- ms)"), telemGroup);
    m_sppLabel = new QLabel(QStringLiteral("0 SPP"), telemGroup);
    m_resLabel = new QLabel(QStringLiteral("-- x --"), telemGroup);

    telemForm->addRow(QStringLiteral("Frame Rate:"), m_fpsLabel);
    telemForm->addRow(QStringLiteral("Path Tracer:"), m_sppLabel);
    telemForm->addRow(QStringLiteral("Resolution:"), m_resLabel);

    layout->addWidget(telemGroup);

    // Controls hint
    auto* hintLabel = new QLabel(
        QStringLiteral("Controls:\n"
                       "• Drag divider: Split A | B\n"
                       "• LMB drag: Orbit camera\n"
                       "• RMB / MMB drag: Pan\n"
                       "• Wheel: Zoom\n"
                       "• W/A/S/D/Q/E: Move camera"),
        panel
    );
    hintLabel->setStyleSheet(QStringLiteral("color: #8A94A6; font-size: 11px;"));
    layout->addWidget(hintLabel);

    layout->addStretch(1);

    // Wire signals
    connect(m_splitCheck, &QCheckBox::toggled, this, &MainWindow::syncParamsToViewport);
    connect(m_leftModeCombo, qOverload<int>(&QComboBox::currentIndexChanged), this, &MainWindow::syncParamsToViewport);
    connect(m_rightModeCombo, qOverload<int>(&QComboBox::currentIndexChanged), this, &MainWindow::syncParamsToViewport);
    connect(m_bouncesSlider, &QSlider::valueChanged, this, &MainWindow::syncParamsToViewport);
    connect(m_lightSizeSlider, &QSlider::valueChanged, this, &MainWindow::syncParamsToViewport);
    connect(m_floorRoughnessSlider, &QSlider::valueChanged, this, &MainWindow::syncParamsToViewport);
    connect(m_metalRoughnessSlider, &QSlider::valueChanged, this, &MainWindow::syncParamsToViewport);
    connect(m_wallRoughnessSlider, &QSlider::valueChanged, this, &MainWindow::syncParamsToViewport);
    connect(m_iorSlider, &QSlider::valueChanged, this, &MainWindow::syncParamsToViewport);
    connect(m_imperfectMaterialsCheck, &QCheckBox::toggled, this, &MainWindow::syncParamsToViewport);
    connect(m_bloomCheck, &QCheckBox::toggled, this, &MainWindow::syncParamsToViewport);
    connect(m_bloomIntensitySlider, &QSlider::valueChanged, this, &MainWindow::syncParamsToViewport);
    connect(m_dofCheck, &QCheckBox::toggled, this, &MainWindow::syncParamsToViewport);
    connect(m_dofIntensitySlider, &QSlider::valueChanged, this, &MainWindow::syncParamsToViewport);
    connect(m_toneMapCombo, qOverload<int>(&QComboBox::currentIndexChanged), this, &MainWindow::syncParamsToViewport);

    connect(m_pauseBtn, &QPushButton::clicked, this, &MainWindow::onPauseToggled);
    connect(m_resetAccumBtn, &QPushButton::clicked, m_viewport, &GLViewport::resetAccumulation);
    connect(m_resetCamBtn, &QPushButton::clicked, m_viewport, &GLViewport::resetCamera);
    connect(m_reloadShadersBtn, &QPushButton::clicked, m_viewport, &GLViewport::reloadShaders);

    return panel;
}

void MainWindow::syncParamsToViewport() {
    m_params.splitScreen = m_splitCheck->isChecked();
    m_rightModeCombo->setEnabled(m_params.splitScreen);

    m_params.leftMode = static_cast<RenderMode>(m_leftModeCombo->currentData().toInt());
    m_params.rightMode = static_cast<RenderMode>(m_rightModeCombo->currentData().toInt());

    m_params.maxBounces = m_bouncesSlider->value();
    m_bouncesValue->setText(QString::number(m_params.maxBounces));

    m_params.areaLightSize = static_cast<float>(m_lightSizeSlider->value()) / 100.0f;
    m_lightSizeValue->setText(QString::number(m_params.areaLightSize, 'f', 2));

    m_params.floorRoughness = static_cast<float>(m_floorRoughnessSlider->value()) / 100.0f;
    m_floorRoughnessValue->setText(QString::number(m_params.floorRoughness, 'f', 2));

    m_params.metalRoughness = static_cast<float>(m_metalRoughnessSlider->value()) / 100.0f;
    m_metalRoughnessValue->setText(QString::number(m_params.metalRoughness, 'f', 2));

    m_params.wallRoughness = static_cast<float>(m_wallRoughnessSlider->value()) / 100.0f;
    m_wallRoughnessValue->setText(QString::number(m_params.wallRoughness, 'f', 2));

    m_params.glassIor = static_cast<float>(m_iorSlider->value()) / 100.0f;
    m_iorValue->setText(QString::number(m_params.glassIor, 'f', 2));

    m_params.imperfectMaterials = m_imperfectMaterialsCheck->isChecked();
    m_params.bloom = m_bloomCheck->isChecked();
    m_params.bloomIntensity = static_cast<float>(m_bloomIntensitySlider->value()) / 100.0f;
    m_bloomIntensityValue->setText(QString::number(m_params.bloomIntensity, 'f', 2));
    m_bloomIntensitySlider->setEnabled(m_params.bloom);

    m_params.dofEnabled = m_dofCheck->isChecked();
    m_params.dofIntensity = static_cast<float>(m_dofIntensitySlider->value()) / 100.0f;
    m_dofIntensityValue->setText(QString::number(m_params.dofIntensity, 'f', 2));
    m_dofIntensitySlider->setEnabled(m_params.dofEnabled);

    m_params.toneMap = static_cast<ToneMapMode>(m_toneMapCombo->currentData().toInt());

    m_viewport->setParams(m_params);
}

void MainWindow::onPauseToggled() {
    m_params.accumulationPaused = !m_params.accumulationPaused;
    m_pauseBtn->setText(m_params.accumulationPaused
                            ? QStringLiteral("Resume Accumulation")
                            : QStringLiteral("Pause Accumulation"));
    m_viewport->setParams(m_params);
}

void MainWindow::onTelemetryUpdated(const TelemetryData& t) {
    m_fpsLabel->setText(QStringLiteral("%1 FPS (%2 ms)")
                            .arg(t.fps, 0, 'f', 1)
                            .arg(t.frameTimeMs, 0, 'f', 1));
    m_sppLabel->setText(QStringLiteral("%1 SPP").arg(t.spp));
    m_resLabel->setText(QStringLiteral("%1 x %2").arg(t.viewportWidth).arg(t.viewportHeight));
}

void MainWindow::onSplitPosChanged(float splitPos) {
    m_params.splitPos = splitPos;
}

} // namespace lightlab
