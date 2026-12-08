#pragma once
// Solo se compila en la version Pro (ASCII_PRO).

#include "AsciiRenderer.h"

#include <QObject>
#include <QString>
#include <atomic>
#include <memory>

namespace Exporter {

// Busca ffmpeg/ffprobe junto al ejecutable o en el PATH. Devuelve "" si no existe.
QString findTool(const QString &name);

// Exporta una imagen como PNG/JPG (arte ASCII) o TXT (texto plano).
bool exportImage(const AsciiRenderer &renderer, const QImage &source,
                 const QString &outPath, QString *error);

} // namespace Exporter

// Convierte un video completo cuadro a cuadro y lo codifica en MP4 (con el audio original).
// Se mueve a un QThread y se lanza con run().
class VideoExportJob : public QObject {
    Q_OBJECT
public:
    VideoExportJob(std::shared_ptr<const AsciiRenderer> renderer,
                   QString inputPath, QString outputPath, bool keepAudio);

    void cancel() { m_cancel = true; }
    bool wasCancelled() const { return m_cancel; }

public slots:
    void run();

signals:
    void progress(int percent, const QString &status);
    void finished(bool ok, const QString &message);

private:
    std::shared_ptr<const AsciiRenderer> m_renderer;
    QString m_input;
    QString m_output;
    bool    m_keepAudio;
    std::atomic_bool m_cancel{false};
};
