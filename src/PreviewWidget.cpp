#include "PreviewWidget.h"

#include <QDragEnterEvent>
#include <QMimeData>
#include <QPainter>
#include <QPainterPath>

PreviewWidget::PreviewWidget(QWidget *parent)
    : QWidget(parent)
{
    setAcceptDrops(true);
    setMinimumSize(320, 240);
    setAttribute(Qt::WA_OpaquePaintEvent, false);
}

void PreviewWidget::setImage(const QImage &image)
{
    m_image = image;
    update();
}

void PreviewWidget::clear()
{
    m_image = QImage();
    update();
}

void PreviewWidget::setPlaceholder(const QString &text)
{
    m_placeholder = text;
    update();
}

void PreviewWidget::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const QRectF area = rect().adjusted(1, 1, -1, -1);

    QPainterPath frame;
    frame.addRoundedRect(area, 14, 14);
    p.fillPath(frame, QColor(0x0b, 0x0d, 0x12));

    if (!m_image.isNull()) {
        p.save();
        p.setClipPath(frame);
        QSizeF size = m_image.size();
        size.scale(area.size() - QSizeF(24, 24), Qt::KeepAspectRatio);
        const QRectF target(area.center().x() - size.width() / 2,
                            area.center().y() - size.height() / 2,
                            size.width(), size.height());
        p.setRenderHint(QPainter::SmoothPixmapTransform, true);
        p.drawImage(target, m_image);
        p.restore();
    } else {
        QPen pen(m_dragging ? QColor(0x8b, 0x7c, 0xff) : QColor(0x34, 0x3a, 0x48), 2, Qt::DashLine);
        p.setPen(pen);
        p.drawRoundedRect(area.adjusted(10, 10, -10, -10), 12, 12);

        p.setPen(QColor(0x8b, 0x93, 0xa7));
        QFont f = font();
        f.setPointSize(f.pointSize() + 3);
        p.setFont(f);
        p.drawText(area, Qt::AlignCenter, m_placeholder);
    }

    if (m_dragging && !m_image.isNull()) {
        p.setPen(QPen(QColor(0x8b, 0x7c, 0xff), 3));
        p.drawPath(frame);
    }
}

void PreviewWidget::dragEnterEvent(QDragEnterEvent *event)
{
    if (event->mimeData()->hasUrls()) {
        m_dragging = true;
        update();
        event->acceptProposedAction();
    }
}

void PreviewWidget::dragLeaveEvent(QDragLeaveEvent *)
{
    m_dragging = false;
    update();
}

void PreviewWidget::dropEvent(QDropEvent *event)
{
    m_dragging = false;
    update();
    const auto urls = event->mimeData()->urls();
    if (!urls.isEmpty() && urls.first().isLocalFile())
        emit fileDropped(urls.first().toLocalFile());
}
