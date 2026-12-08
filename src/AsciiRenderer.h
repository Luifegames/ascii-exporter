#pragma once

#include <QColor>
#include <QFont>
#include <QImage>
#include <QString>
#include <array>
#include <memory>
#include <vector>

// Cadena de densidad por defecto (de mas densa a menos densa), igual que la version Java.
inline const QString kDefaultDensity = QStringLiteral(u"Ñ@#~9876543210?!abc;:+=-,._");

// Fuente monoespaciada disponible en cada sistema (Windows, macOS, Linux).
QFont monospaceFont(int pixelSize = 0, int pointSize = 0);

struct AsciiSettings {
    QString density = kDefaultDensity;
    int     fontSize = 10;             // tamano de celda en pixeles
    QColor  background = QColor(0, 0, 0);
    QColor  charColor = QColor(255, 255, 255);
    bool    originalColor = true;      // usar el color del pixel original
    bool    invert = false;            // invertir el mapeo brillo -> caracter
    int     brightness = 0;            // -100 .. 100
    int     contrast = 0;              // -100 .. 100
};

// Convierte imagenes en arte ASCII. Es inmutable una vez creado: para cambiar
// la configuracion se crea otro (ver AsciiRenderer::create). Asi puede usarse
// desde varios hilos sin bloqueos.
class AsciiRenderer {
public:
    static std::shared_ptr<const AsciiRenderer> create(const AsciiSettings &settings);

    const AsciiSettings &settings() const { return m_settings; }

    // Devuelve una imagen del mismo tamano que la original con el arte ASCII dibujado.
    QImage render(const QImage &source) const;

    // Version en texto plano (para exportar .txt). Las celdas son el doble de
    // altas que anchas para que se vea proporcionado en un editor de texto.
    QString renderText(const QImage &source) const;

private:
    explicit AsciiRenderer(const AsciiSettings &settings);

    int charIndexFor(int r, int g, int b) const;

    AsciiSettings        m_settings;
    QString              m_chars;     // densidad efectiva (nunca vacia)
    int                  m_cell = 10;
    std::vector<QImage>  m_glyphs;    // mascaras alfa (Grayscale8) de cada caracter
    std::array<int, 256> m_lut{};     // luminancia ajustada -> indice de caracter
};
