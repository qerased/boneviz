#pragma once

#include <QWidget>

class AnalysisSettingsWidget final : public QWidget {
    Q_OBJECT

public:
    explicit AnalysisSettingsWidget(QWidget* parent = nullptr);

signals:
    void recalculateRequested();

private:
    void createUi();
    void loadFromConfig();
};
