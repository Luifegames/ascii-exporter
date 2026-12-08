#include "AsciiRenderer.h"

#include <QFont>
#include <QPainter>
#include <QtConcurrent/QtConcurrentMap>
#include <algorithm>
#include <cmath>
#include <numeric>

QFont monospaceFont(int pixelSize, int pointSize)
{
    QFont font;
    font.setFamilies({QStringLiteral("Consolas"), QStringLiteral("Menlo"), QStringLiteral("SF Mono"),
                      QStringLiteral("DejaVu Sans Mono"), QStringLiteral("Liberation Mono"),
                      QStringLiteral("Noto Sans Mono"), QStringLiteral("Courier New")});
    font.setStyleHint(QFont::Monospace);
    font.setFixedPitch(true);
    if (pixelSize > 0)
        font.setPixelSize(pixelSize);
    else if (pointSize > 0)
        font.setPointSize(pointSize);
    return font;
}

std::shared_ptr<const AsciiRenderer> AsciiRenderer::create(const AsciiSettings &settings)
{
    return std::shared_ptr<const AsciiRenderer>(new AsciiRenderer(settings));
}

AsciiRenderer::AsciiRenderer(const AsciiSettings &settings)
    : m_settings(settings)
{
    m_chars = settings.density.isEmpty() ? kDefaultDensity : settings.density;
    m_cell = std::clamp(settings.fontSize, 2, 256);

    // --- Pre-dibuja cada caracter una sola vez como mascara alfa -------------
    QFont font = monospaceFont(m_cell);
    font.setBold(true);

    m_glyphs.reserve(m_chars.size());
    for (QChar ch : m_chars) {
        QImage img(m_cell, m_cell, QImage::Format_ARGB32_Premultiplied);
        img.fill(Qt::transparent);
        {
            QPainter p(&img);
            p.setRenderHint(QPainter::TextAntialiasing, true);
            p.setFont(font);
            p.setPen(Qt::white);
            p.drawText(QRect(0, 0, m_cell, m_cell), Qt::AlignCenter, QString(ch));
        }
        m_glyphs.push_back(img.convertToFormat(QImage::Format_Alpha8));
    }

    // --- Tabla luminancia -> indice de caracter (incluye brillo y contraste) --
    const double c = settings.contrast / 100.0;
    const double contrastFactor = c >= 0 ? 1.0 + c * 3.0 : 1.0 + c;
    const double brightnessOffset = settings.brightness * 1.28;
    const int last = int(m_chars.size()) - 1;

    for (int l = 0; l < 256; ++l) {
        double v = (l - 128.0) * contrastFactor + 128.0 + brightnessOffset;
        v = std::clamp(v, 0.0, 255.0) / 255.0;
        // Por defecto (como en la version Java) lo mas claro usa el caracter mas denso,
        // ideal para fondos oscuros. "Invertir" lo da vuelta para fondos claros.
        const double t = settings.invert ? v : 1.0 - v;
        m_lut[l] = std::clamp(int(std::lround(t * last)), 0, last);
    }
}

int AsciiRenderer::charIndexFor(int r, int g, int b) const
{
    const int lum = (r * 299 + g * 587 + b * 114) / 1000;
    return m_lut[std::clamp(lum, 0, 255)];
}

QImage AsciiRenderer::render(const QImage &source) const
{
    if (source.isNull())
        return {};

    const QImage src = (source.format() == QImage::Format_RGB32 || source.format() == QImage::Format_ARGB32)
                           ? source
                           : source.convertToFormat(QImage::Format_RGB32);

    const int W = src.width();
    const int H = src.height();
    const int cell = m_cell;

    QImage out(W, H, QImage::Format_RGB32);
    const QRgb bg = m_settings.background.rgb();
    out.fill(bg);

    // Punteros crudos obtenidos antes de paralelizar (evita "detach" en los hilos).
    uchar *outBits = out.bits();
    const qsizetype outBpl = out.bytesPerLine();
    const uchar *srcBits = src.constBits();
    const qsizetype srcBpl = src.bytesPerLine();

    const int bgR = qRed(bg), bgG = qGreen(bg), bgB = qBlue(bg);
    const QRgb solid = m_settings.charColor.rgb();
    const bool useOriginal = m_settings.originalColor;
    const int sampleStep = std::max(1, cell / 6);

    const int rows = (H + cell - 1) / cell;
    const int cols = (W + cell - 1) / cell;
    std::vector<int> rowIdx(rows);
    std::iota(rowIdx.begin(), rowIdx.end(), 0);

    auto renderRow = [&](int ry) {
        const int y0 = ry * cell;
        const int y1 = std::min(H, y0 + cell);
        for (int cx = 0; cx < cols; ++cx) {
            const int x0 = cx * cell;
            const int x1 = std::min(W, x0 + cell);

            // Color medio de la celda (muestreado)
            long sr = 0, sg = 0, sb = 0, n = 0;
            for (int y = y0; y < y1; y += sampleStep) {
                const QRgb *line = reinterpret_cast<const QRgb *>(srcBits + y * srcBpl);
                for (int x = x0; x < x1; x += sampleStep) {
                    const QRgb px = line[x];
                    sr += qRed(px); sg += qGreen(px); sb += qBlue(px); ++n;
                }
            }
            if (n == 0) continue;
            const int r = int(sr / n), g = int(sg / n), b = int(sb / n);

            const int idx = charIndexFor(r, g, b);
            const QImage &glyph = m_glyphs[size_t(idx)];
            const QRgb color = useOriginal ? qRgb(r, g, b) : solid;
            const int cR = qRed(color), cG = qGreen(color), cB = qBlue(color);

            const uchar *gBits = glyph.constBits();
            const qsizetype gBpl = glyph.bytesPerLine();
            for (int y = y0; y < y1; ++y) {
                const uchar *mask = gBits + (y - y0) * gBpl;
                QRgb *dst = reinterpret_cast<QRgb *>(outBits + y * outBpl);
                for (int x = x0; x < x1; ++x) {
                    const int a = mask[x - x0];
                    if (a == 0) continue;
                    dst[x] = qRgb(bgR + (cR - bgR) * a / 255,
                                  bgG + (cG - bgG) * a / 255,
                                  bgB + (cB - bgB) * a / 255);
                }
            }
        }
    };

    QtConcurrent::blockingMap(rowIdx, renderRow);
    return out;
}

QString AsciiRenderer::renderText(const QImage &source) const
{
    if (source.isNull())
        return {};
    const QImage src = source.convertToFormat(QImage::Format_RGB32);
    const int W = src.width(), H = src.height();
    const int cellH = m_cell;
    const int cellW = std::max(1, m_cell / 2);

    QString text;
    text.reserve((W / cellW + 2) * (H / cellH + 1));
    for (int y0 = 0; y0 < H; y0 += cellH) {
        const int y1 = std::min(H, y0 + cellH);
        for (int x0 = 0; x0 < W; x0 += cellW) {
            const int x1 = std::min(W, x0 + cellW);
            long sr = 0, sg = 0, sb = 0, n = 0;
            for (int y = y0; y < y1; ++y) {
                const QRgb *line = reinterpret_cast<const QRgb *>(src.constScanLine(y));
                for (int x = x0; x < x1; ++x) {
                    sr += qRed(line[x]); sg += qGreen(line[x]); sb += qBlue(line[x]); ++n;
                }
            }
            text += m_chars.at(charIndexFor(int(sr / n), int(sg / n), int(sb / n)));
        }
        text += QLatin1Char('\n');
    }
    return text;
}
