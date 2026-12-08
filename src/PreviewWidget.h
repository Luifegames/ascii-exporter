#pragma once

#include <QImage>
#include <QWidget>

// Lienzo que muestra el resultado ASCII escalado para caber, y acepta archivos arrastrados.
class PreviewWidget : public QWidget {
    Q_OBJECT
public:
    explicit PreviewWidget(QWidget *parent = nullptr);

    void setImage(const QImage &image);
    void clear();
    void setPlaceholder(const QString &text);

signals:
    void fileDropped(const QString &path);

protected:
    void paintEvent(QPaintEvent *event) override;
    void dragEnterEvent(QDragEnterEvent *event) override;
    void dragLeaveEvent(QDragLeaveEvent *event) override;
    void dropEvent(QDropEvent *event) override;

private:
    QImage  m_image;
    QString m_placeholder;
    bool    m_dragging = false;
};
