#pragma once

#include <QColor>
#include <QPushButton>

// Boton que muestra una muestra de color y abre un selector al pulsarlo.
class ColorButton : public QPushButton {
    Q_OBJECT
public:
    explicit ColorButton(const QColor &color, QWidget *parent = nullptr);

    QColor color() const { return m_color; }
    void setColor(const QColor &color);

signals:
    void colorChanged(const QColor &color);

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    QColor m_color;
};
