#include "ColorButton.h"

#include <QColorDialog>
#include <QPainter>

ColorButton::ColorButton(const QColor &color, QWidget *parent)
    : QPushButton(parent), m_color(color)
{
    setObjectName(QStringLiteral("colorButton"));
    setCursor(Qt::PointingHandCursor);
    setMinimumHeight(34);
    connect(this, &QPushButton::clicked, this, [this] {
        const QColor c = QColorDialog::getColor(m_color, window(), tr("Choose color"));
        if (c.isValid())
            setColor(c);
    });
}

void ColorButton::setColor(const QColor &color)
{
    if (color == m_color)
        return;
    m_color = color;
    update();
    emit colorChanged(color);
}

void ColorButton::paintEvent(QPaintEvent *event)
{
    QPushButton::paintEvent(event);
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);

    const QRect swatch(8, (height() - 20) / 2, 20, 20);
    p.setPen(QPen(QColor(255, 255, 255, 60), 1));
    p.setBrush(m_color);
    p.drawRoundedRect(swatch, 5, 5);

    p.setPen(palette().color(isEnabled() ? QPalette::Active : QPalette::Disabled, QPalette::ButtonText));
    p.drawText(rect().adjusted(36, 0, -8, 0), Qt::AlignVCenter | Qt::AlignLeft,
               m_color.name(QColor::HexRgb).toUpper());
}
