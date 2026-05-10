#include "SkeletonLegendWidget.h"

#include "SkeletonColors.h"

#include <QPainter>

#include <array>

namespace {
struct LegendItem {
    QString label;
    QColor color;
};

constexpr int rowHeight = 24;
constexpr int swatchSize = 14;
constexpr int leftPadding = 16;
constexpr int topPadding = 16;

void drawItem(QPainter& painter, int y, const LegendItem& item)
{
    const QRect swatch(leftPadding, y + 5, swatchSize, swatchSize);
    painter.setPen(QPen(QColor(32, 36, 40), 1));
    painter.setBrush(item.color);
    painter.drawRoundedRect(swatch, 3, 3);

    painter.setPen(QColor(224, 230, 236));
    painter.drawText(leftPadding + swatchSize + 10,
                     y,
                     220,
                     rowHeight,
                     Qt::AlignVCenter | Qt::AlignLeft,
                     item.label);
}
}

SkeletonLegendWidget::SkeletonLegendWidget(QWidget* parent)
    : QWidget(parent)
{
    setMinimumSize(260, 360);
    setWindowTitle(QStringLiteral("Color Legend"));
}

void SkeletonLegendWidget::setHighlightLeaves(bool enabled)
{
    m_highlightLeaves = enabled;
    update();
}

void SkeletonLegendWidget::setLabelingEnabled(bool enabled)
{
    m_labelingEnabled = enabled;
    update();
}

void SkeletonLegendWidget::paintEvent(QPaintEvent*)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.fillRect(rect(), SkeletonColors::backgroundColor());

    painter.setPen(QColor(244, 247, 250));
    QFont titleFont = painter.font();
    titleFont.setBold(true);
    painter.setFont(titleFont);
    painter.drawText(leftPadding, topPadding, width() - leftPadding * 2, rowHeight, Qt::AlignLeft | Qt::AlignVCenter, QStringLiteral("Color Legend"));

    QFont bodyFont = painter.font();
    bodyFont.setBold(false);
    painter.setFont(bodyFont);

    int y = topPadding + rowHeight + 10;
    drawItem(painter, y, { QStringLiteral("Selected joint"), QColor::fromRgbF(1.0f, 0.82f, 0.18f) });
    y += rowHeight;

    if (m_highlightLeaves) {
        drawItem(painter, y, { QStringLiteral("Leaf joint / edge"), QColor::fromRgbF(1.0f, 0.22f, 0.30f) });
        y += rowHeight;
    }

    if (!m_labelingEnabled) {
        drawItem(painter, y, { QStringLiteral("Root joint"), SkeletonColors::categoryColor(BoneCategory::Root) });
        y += rowHeight;
        drawItem(painter, y, { QStringLiteral("Default joint"), QColor::fromRgbF(0.90f, 0.93f, 0.95f) });
        y += rowHeight;
        drawItem(painter, y, { QStringLiteral("Default edge"), QColor::fromRgbF(0.62f, 0.68f, 0.72f) });
        return;
    }

    y += 8;
    painter.setPen(QColor(150, 158, 166));
    painter.drawText(leftPadding, y, width() - leftPadding * 2, rowHeight, Qt::AlignLeft | Qt::AlignVCenter, QStringLiteral("Categories"));
    y += rowHeight;

    const std::array categories = {
        BoneCategory::Root,
        BoneCategory::Spine,
        BoneCategory::Head,
        BoneCategory::Arm,
        BoneCategory::Hand,
        BoneCategory::Leg,
        BoneCategory::Foot,
        BoneCategory::Wing,
        BoneCategory::Hair,
        BoneCategory::Tail,
        BoneCategory::Unknown,
    };

    for (const BoneCategory category : categories) {
        drawItem(painter, y, { boneCategoryName(category), SkeletonColors::categoryColor(category) });
        y += rowHeight;
    }
}
