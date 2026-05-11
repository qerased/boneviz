#include "AnalysisSettingsWidget.h"

#include "SkeletonAnalysisConfig.h"

#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QPushButton>
#include <QScrollArea>
#include <QSpinBox>
#include <QVBoxLayout>

namespace {
QDoubleSpinBox* makeFloatBox(float value, float minimum, float maximum, float step)
{
    auto* box = new QDoubleSpinBox;
    box->setRange(minimum, maximum);
    box->setSingleStep(step);
    box->setDecimals(3);
    box->setValue(value);
    return box;
}

QSpinBox* makeIntBox(int value, int minimum, int maximum, int step)
{
    auto* box = new QSpinBox;
    box->setRange(minimum, maximum);
    box->setSingleStep(step);
    box->setValue(value);
    return box;
}
}

AnalysisSettingsWidget::AnalysisSettingsWidget(QWidget* parent)
    : QWidget(parent)
{
    setWindowTitle(QStringLiteral("Analysis Settings"));
    resize(460, 620);
    createUi();
}

void AnalysisSettingsWidget::createUi()
{
    auto* rootLayout = new QVBoxLayout(this);
    auto* scrollArea = new QScrollArea(this);
    scrollArea->setWidgetResizable(true);

    auto* content = new QWidget(scrollArea);
    auto* form = new QFormLayout(content);
    form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);

    auto* sampleCount = makeIntBox(SkeletonAnalysisConfig::defaultMotionSampleCount, 2, 240, 1);
    connect(sampleCount, &QSpinBox::valueChanged, this, [](int value) {
        SkeletonAnalysisConfig::defaultMotionSampleCount = value;
    });
    form->addRow(QStringLiteral("Motion samples"), sampleCount);

    auto* centerlineMinScore = makeFloatBox(SkeletonAnalysisConfig::centerlineMinScore, 0.0f, 1.0f, 0.01f);
    connect(centerlineMinScore, &QDoubleSpinBox::valueChanged, this, [](double value) {
        SkeletonAnalysisConfig::centerlineMinScore = static_cast<float>(value);
    });
    form->addRow(QStringLiteral("Centerline min score"), centerlineMinScore);

    auto* centerlineCandidateRatio = makeFloatBox(SkeletonAnalysisConfig::centerlineCandidateRatio, 0.0f, 1.0f, 0.01f);
    connect(centerlineCandidateRatio, &QDoubleSpinBox::valueChanged, this, [](double value) {
        SkeletonAnalysisConfig::centerlineCandidateRatio = static_cast<float>(value);
    });
    form->addRow(QStringLiteral("Centerline candidate ratio"), centerlineCandidateRatio);

    auto* centerlineTerminalPenalty = makeFloatBox(SkeletonAnalysisConfig::centerlineTerminalPenalty, 0.0f, 1.0f, 0.01f);
    connect(centerlineTerminalPenalty, &QDoubleSpinBox::valueChanged, this, [](double value) {
        SkeletonAnalysisConfig::centerlineTerminalPenalty = static_cast<float>(value);
    });
    form->addRow(QStringLiteral("Centerline terminal penalty"), centerlineTerminalPenalty);

    auto* symmetryConfidence = makeFloatBox(SkeletonAnalysisConfig::reliableSymmetryConfidence, 0.0f, 1.0f, 0.01f);
    connect(symmetryConfidence, &QDoubleSpinBox::valueChanged, this, [](double value) {
        SkeletonAnalysisConfig::reliableSymmetryConfidence = static_cast<float>(value);
    });
    form->addRow(QStringLiteral("Reliable symmetry confidence"), symmetryConfidence);

    auto* symmetryCenterEpsilon = makeFloatBox(SkeletonAnalysisConfig::symmetryCenterEpsilonDiagonalFactor, 0.0f, 0.50f, 0.005f);
    connect(symmetryCenterEpsilon, &QDoubleSpinBox::valueChanged, this, [](double value) {
        SkeletonAnalysisConfig::symmetryCenterEpsilonDiagonalFactor = static_cast<float>(value);
    });
    form->addRow(QStringLiteral("Symmetry center epsilon"), symmetryCenterEpsilon);

    auto* pairConfidence = makeFloatBox(SkeletonAnalysisConfig::pairMinConfidence, 0.0f, 1.0f, 0.01f);
    connect(pairConfidence, &QDoubleSpinBox::valueChanged, this, [](double value) {
        SkeletonAnalysisConfig::pairMinConfidence = static_cast<float>(value);
    });
    form->addRow(QStringLiteral("Pair min confidence"), pairConfidence);

    auto* groundPercentile = makeFloatBox(SkeletonAnalysisConfig::groundHeightPercentile, 0.0f, 0.50f, 0.01f);
    connect(groundPercentile, &QDoubleSpinBox::valueChanged, this, [](double value) {
        SkeletonAnalysisConfig::groundHeightPercentile = static_cast<float>(value);
    });
    form->addRow(QStringLiteral("Ground height percentile"), groundPercentile);

    auto* contactHeight = makeFloatBox(SkeletonAnalysisConfig::contactHeightChainLengthFactor, 0.0f, 1.0f, 0.01f);
    connect(contactHeight, &QDoubleSpinBox::valueChanged, this, [](double value) {
        SkeletonAnalysisConfig::contactHeightChainLengthFactor = static_cast<float>(value);
    });
    form->addRow(QStringLiteral("Contact height factor"), contactHeight);

    auto* contactVelocity = makeFloatBox(SkeletonAnalysisConfig::contactVelocityChainLengthFactor, 0.0f, 10.0f, 0.10f);
    connect(contactVelocity, &QDoubleSpinBox::valueChanged, this, [](double value) {
        SkeletonAnalysisConfig::contactVelocityChainLengthFactor = static_cast<float>(value);
    });
    form->addRow(QStringLiteral("Contact velocity factor"), contactVelocity);

    auto* projectionConflict = makeFloatBox(SkeletonAnalysisConfig::projectionConflictThreshold, 0.0f, 1.0f, 0.01f);
    connect(projectionConflict, &QDoubleSpinBox::valueChanged, this, [](double value) {
        SkeletonAnalysisConfig::projectionConflictThreshold = static_cast<float>(value);
    });
    form->addRow(QStringLiteral("Projection conflict threshold"), projectionConflict);

    auto* projectionConflictConfidence = makeFloatBox(SkeletonAnalysisConfig::projectionConflictConfidenceThreshold, 0.0f, 1.0f, 0.01f);
    connect(projectionConflictConfidence, &QDoubleSpinBox::valueChanged, this, [](double value) {
        SkeletonAnalysisConfig::projectionConflictConfidenceThreshold = static_cast<float>(value);
    });
    form->addRow(QStringLiteral("Projection conflict confidence"), projectionConflictConfidence);

    auto* projectionMinConfidence = makeFloatBox(SkeletonAnalysisConfig::projectionMinConfidence, 0.0f, 1.0f, 0.01f);
    connect(projectionMinConfidence, &QDoubleSpinBox::valueChanged, this, [](double value) {
        SkeletonAnalysisConfig::projectionMinConfidence = static_cast<float>(value);
    });
    form->addRow(QStringLiteral("Projection min confidence"), projectionMinConfidence);

    auto* projectionTopGap = makeFloatBox(SkeletonAnalysisConfig::projectionMinTopGap, 0.0f, 1.0f, 0.01f);
    connect(projectionTopGap, &QDoubleSpinBox::valueChanged, this, [](double value) {
        SkeletonAnalysisConfig::projectionMinTopGap = static_cast<float>(value);
    });
    form->addRow(QStringLiteral("Projection min top gap"), projectionTopGap);

    auto* staticProjection = makeFloatBox(SkeletonAnalysisConfig::staticProjectionMinConfidence, 0.0f, 1.0f, 0.01f);
    connect(staticProjection, &QDoubleSpinBox::valueChanged, this, [](double value) {
        SkeletonAnalysisConfig::staticProjectionMinConfidence = static_cast<float>(value);
    });
    form->addRow(QStringLiteral("Static projection min confidence"), staticProjection);

    scrollArea->setWidget(content);
    rootLayout->addWidget(scrollArea);

    auto* resetButton = new QPushButton(QStringLiteral("Reset"), this);
    auto* recalculateButton = new QPushButton(QStringLiteral("Recalculate"), this);
    auto* buttonLayout = new QHBoxLayout;
    buttonLayout->addWidget(resetButton);
    buttonLayout->addWidget(recalculateButton);
    rootLayout->addLayout(buttonLayout);

    connect(resetButton, &QPushButton::clicked, this, [this] {
        SkeletonAnalysisConfig::resetToDefaults();
        loadFromConfig();
    });
    connect(recalculateButton, &QPushButton::clicked, this, &AnalysisSettingsWidget::recalculateRequested);
}

void AnalysisSettingsWidget::loadFromConfig()
{
    const auto boxes = findChildren<QDoubleSpinBox*>();
    const auto intBoxes = findChildren<QSpinBox*>();

    if (intBoxes.size() >= 1) {
        intBoxes[0]->setValue(SkeletonAnalysisConfig::defaultMotionSampleCount);
    }
    if (boxes.size() < 14) {
        return;
    }

    boxes[0]->setValue(SkeletonAnalysisConfig::centerlineMinScore);
    boxes[1]->setValue(SkeletonAnalysisConfig::centerlineCandidateRatio);
    boxes[2]->setValue(SkeletonAnalysisConfig::centerlineTerminalPenalty);
    boxes[3]->setValue(SkeletonAnalysisConfig::reliableSymmetryConfidence);
    boxes[4]->setValue(SkeletonAnalysisConfig::symmetryCenterEpsilonDiagonalFactor);
    boxes[5]->setValue(SkeletonAnalysisConfig::pairMinConfidence);
    boxes[6]->setValue(SkeletonAnalysisConfig::groundHeightPercentile);
    boxes[7]->setValue(SkeletonAnalysisConfig::contactHeightChainLengthFactor);
    boxes[8]->setValue(SkeletonAnalysisConfig::contactVelocityChainLengthFactor);
    boxes[9]->setValue(SkeletonAnalysisConfig::projectionConflictThreshold);
    boxes[10]->setValue(SkeletonAnalysisConfig::projectionConflictConfidenceThreshold);
    boxes[11]->setValue(SkeletonAnalysisConfig::projectionMinConfidence);
    boxes[12]->setValue(SkeletonAnalysisConfig::projectionMinTopGap);
    boxes[13]->setValue(SkeletonAnalysisConfig::staticProjectionMinConfidence);
}
