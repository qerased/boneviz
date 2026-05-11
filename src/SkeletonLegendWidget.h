#pragma once

#include "labeling/SkeletonLabeling.h"

#include <QWidget>

class SkeletonLegendWidget : public QWidget {
    Q_OBJECT

public:
    explicit SkeletonLegendWidget(QWidget* parent = nullptr);

    void setHighlightLeaves(bool enabled);
    void setLabelingEnabled(bool enabled);

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    bool m_highlightLeaves = false;
    bool m_labelingEnabled = false;
};
