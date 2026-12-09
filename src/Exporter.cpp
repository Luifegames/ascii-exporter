#include "Exporter.h"

#include <QCoreApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QStandardPaths>
#include <QStringConverter>
#include <QTextStream>
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <utility>

namespace {

struct VideoInfo {
    int width = 0;
    int height = 0;
    QString fps = QStringLiteral("30");
    double fpsValue = 30.0;
    double duration = 0.0;
};

double parseRate(const QString &rate)
{
    const auto parts = rate.split(QLatin1Char('/'));
    if (parts.size() == 2) {
        const double num = parts[0].toDouble(), den = parts[1].toDouble();
        return den > 0 ? num / den : 0.0;
    }
    return rate.toDouble();
}

bool probeVideo(const QString &ffprobe, const QString &input, VideoInfo *info, QString *error)
{
    QProcess p;
    p.start(ffprobe, {QStringLiteral("-v"), QStringLiteral("error"),
                      QStringLiteral("-select_streams"), QStringLiteral("v:0"),
                      QStringLiteral("-show_entries"),
                      QStringLiteral("stream=width,height,avg_frame_rate,r_frame_rate:"
                                     "stream_side_data=rotation:stream_tags=rotate:format=duration"),
                      QStringLiteral("-of"), QStringLiteral("json"), input});
    if (!p.waitForFinished(30000) || p.exitCode() != 0) {
        *error = QObject::tr("ffprobe could not read the video:\n%1")
                     .arg(QString::fromUtf8(p.readAllStandardError()).trimmed());
        return false;
    }
    const QJsonObject root = QJsonDocument::fromJson(p.readAllStandardOutput()).object();
    const QJsonArray streams = root.value(QStringLiteral("streams")).toArray();
    if (streams.isEmpty()) {
        *error = QObject::tr("The file has no video track.");
        return false;
    }
    const QJsonObject s = streams.first().toObject();
    info->width = s.value(QStringLiteral("width")).toInt();
    info->height = s.value(QStringLiteral("height")).toInt();

    // Videos grabados en vertical: ffmpeg los rota al decodificar, asi que intercambiamos medidas.
    int rotation = s.value(QStringLiteral("tags")).toObject().value(QStringLiteral("rotate")).toString().toInt();
    for (const auto &sd : s.value(QStringLiteral("side_data_list")).toArray())
        if (sd.toObject().contains(QStringLiteral("rotation")))
            rotation = sd.toObject().value(QStringLiteral("rotation")).toInt();
    if (std::abs(rotation) % 180 == 90)
        std::swap(info->width, info->height);

    for (const char *key : {"avg_frame_rate", "r_frame_rate"}) {
        const QString rate = s.value(QLatin1String(key)).toString();
        const double v = parseRate(rate);
        if (v > 0.5 && v < 1000) {
            info->fps = rate;
            info->fpsValue = v;
            break;
        }
    }
    info->duration = root.value(QStringLiteral("format")).toObject()
                         .value(QStringLiteral("duration")).toString().toDouble();

    if (info->width <= 0 || info->height <= 0) {
        *error = QObject::tr("Could not determine the video resolution.");
        return false;
    }
    return true;
}

// Elige el mejor codificador H.264 disponible en el ffmpeg instalado.
QStringList videoCodecArgs(const QString &ffmpeg)
{
    QProcess p;
    p.start(ffmpeg, {QStringLiteral("-hide_banner"), QStringLiteral("-encoders")});
    p.waitForFinished(15000);
    const QString encoders = QString::fromUtf8(p.readAllStandardOutput());
    if (encoders.contains(QStringLiteral(" libx264 ")))
        return {QStringLiteral("-c:v"), QStringLiteral("libx264"), QStringLiteral("-preset"),
                QStringLiteral("medium"), QStringLiteral("-crf"), QStringLiteral("18")};
    if (encoders.contains(QStringLiteral(" h264_mf ")))
        return {QStringLiteral("-c:v"), QStringLiteral("h264_mf"), QStringLiteral("-b:v"), QStringLiteral("12M")};
    return {QStringLiteral("-c:v"), QStringLiteral("mpeg4"), QStringLiteral("-q:v"), QStringLiteral("2")};
}

} // namespace

QString Exporter::findTool(const QString &name)
{
#ifdef Q_OS_WIN
    const QString exe = name + QStringLiteral(".exe");
#else
    const QString exe = name;
#endif
    // 1) junto al ejecutable (Windows: carpeta del .exe; macOS: Contents/MacOS; Linux: usr/bin del AppImage)
    const QDir appDir(QCoreApplication::applicationDirPath());
    for (const QString &candidate : {appDir.filePath(exe), appDir.filePath(QStringLiteral("ffmpeg/") + exe),
                                     appDir.filePath(QStringLiteral("../Resources/") + exe)}) {
        if (QFileInfo(candidate).isExecutable())
            return QFileInfo(candidate).absoluteFilePath();
    }
    // 2) en el PATH
    const QString inPath = QStandardPaths::findExecutable(name);
    if (!inPath.isEmpty())
        return inPath;
    // 3) rutas tipicas de Homebrew / Linux (las apps de macOS no heredan el PATH de la terminal)
    return QStandardPaths::findExecutable(name, {QStringLiteral("/opt/homebrew/bin"), QStringLiteral("/usr/local/bin"),
                                                 QStringLiteral("/usr/bin")});
}

bool Exporter::exportImage(const AsciiRenderer &renderer, const QImage &source,
                           const QString &outPath, QString *error)
{
    const QString suffix = QFileInfo(outPath).suffix().toLower();
    if (suffix == QLatin1String("txt")) {
        QFile f(outPath);
        if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text)) {
            *error = f.errorString();
            return false;
        }
        QTextStream ts(&f);
        ts.setEncoding(QStringConverter::Utf8);
        ts << renderer.renderText(source);
        return true;
    }
    const QImage out = renderer.render(source);
    const char *format = (suffix == QLatin1String("jpg") || suffix == QLatin1String("jpeg")) ? "JPG" : "PNG";
    if (!out.save(outPath, format, format[0] == 'J' ? 95 : -1)) {
        *error = QObject::tr("Could not save the image to:\n%1").arg(outPath);
        return false;
    }
    return true;
}

// ---------------------------------------------------------------------------

VideoExportJob::VideoExportJob(std::shared_ptr<const AsciiRenderer> renderer,
                               QString inputPath, QString outputPath, bool keepAudio)
    : m_renderer(std::move(renderer)), m_input(std::move(inputPath)),
      m_output(std::move(outputPath)), m_keepAudio(keepAudio)
{
}

void VideoExportJob::run()
{
    const QString ffmpeg = Exporter::findTool(QStringLiteral("ffmpeg"));
    const QString ffprobe = Exporter::findTool(QStringLiteral("ffprobe"));
    if (ffmpeg.isEmpty() || ffprobe.isEmpty()) {
        emit finished(false, tr("ffmpeg / ffprobe not found.\nPlace them next to ASCII Exporter or add them to the PATH."));
        return;
    }

    emit progress(0, tr("Analyzing video..."));
    VideoInfo info;
    QString error;
    if (!probeVideo(ffprobe, m_input, &info, &error)) {
        emit finished(false, error);
        return;
    }

    const int W = info.width, H = info.height;
    const qsizetype frameBytes = qsizetype(W) * H * 4;
    const int totalFrames = info.duration > 0 ? int(std::ceil(info.duration * info.fpsValue)) : 0;

    // Decodificador: entrega cuadros BGRA crudos (== QImage::Format_RGB32 en x86).
    QProcess dec;
    dec.start(ffmpeg, {QStringLiteral("-v"), QStringLiteral("error"), QStringLiteral("-i"), m_input,
                       QStringLiteral("-an"), QStringLiteral("-r"), info.fps,
                       QStringLiteral("-f"), QStringLiteral("rawvideo"),
                       QStringLiteral("-pix_fmt"), QStringLiteral("bgra"), QStringLiteral("pipe:1")});

    // Codificador: recibe los cuadros ASCII y opcionalmente toma el audio del original.
    QStringList encArgs = {QStringLiteral("-y"), QStringLiteral("-v"), QStringLiteral("error"),
                           QStringLiteral("-f"), QStringLiteral("rawvideo"),
                           QStringLiteral("-pix_fmt"), QStringLiteral("bgra"),
                           QStringLiteral("-s"), QStringLiteral("%1x%2").arg(W).arg(H),
                           QStringLiteral("-framerate"), info.fps,
                           QStringLiteral("-i"), QStringLiteral("pipe:0")};
    if (m_keepAudio)
        encArgs << QStringLiteral("-i") << m_input
                << QStringLiteral("-map") << QStringLiteral("0:v:0")
                << QStringLiteral("-map") << QStringLiteral("1:a:0?")
                << QStringLiteral("-c:a") << QStringLiteral("aac")
                << QStringLiteral("-b:a") << QStringLiteral("192k");
    encArgs << QStringLiteral("-vf") << QStringLiteral("pad=ceil(iw/2)*2:ceil(ih/2)*2")
            << videoCodecArgs(ffmpeg)
            << QStringLiteral("-pix_fmt") << QStringLiteral("yuv420p")
            << QStringLiteral("-movflags") << QStringLiteral("+faststart")
            << m_output;
    QProcess enc;
    enc.start(ffmpeg, encArgs);

    if (!dec.waitForStarted(10000) || !enc.waitForStarted(10000)) {
        dec.kill(); enc.kill();
        emit finished(false, tr("Could not start ffmpeg."));
        return;
    }

    QByteArray buffer;
    buffer.reserve(frameBytes);
    int frames = 0;
    QElapsedTimer timer;
    timer.start();

    while (!m_cancel) {
        // Leer exactamente un cuadro.
        while (buffer.size() < frameBytes && !m_cancel) {
            const QByteArray chunk = dec.read(frameBytes - buffer.size());
            if (!chunk.isEmpty()) {
                buffer.append(chunk);
                continue;
            }
            if (!dec.waitForReadyRead(5000) && dec.state() == QProcess::NotRunning) {
                buffer.append(dec.read(frameBytes - buffer.size()));
                break;
            }
        }
        if (buffer.size() < frameBytes)
            break; // fin del video

        const QImage frame(reinterpret_cast<const uchar *>(buffer.constData()), W, H, W * 4,
                           QImage::Format_RGB32);
        const QImage ascii = m_renderer->render(frame);
        enc.write(reinterpret_cast<const char *>(ascii.constBits()), frameBytes);
        while (enc.bytesToWrite() > 4 * frameBytes && enc.state() == QProcess::Running)
            enc.waitForBytesWritten(1000);
        if (enc.state() != QProcess::Running)
            break;

        buffer.clear();
        ++frames;

        const double secs = timer.elapsed() / 1000.0;
        const double speed = secs > 0 ? frames / secs : 0;
        QString status;
        int percent = 0;
        if (totalFrames > 0) {
            percent = std::min(99, frames * 100 / totalFrames);
            const int remaining = speed > 0 ? int((totalFrames - frames) / speed) : 0;
            status = tr("Frame %1 of %2  -  %3 fps  -  ~%4 s left")
                         .arg(frames).arg(totalFrames).arg(speed, 0, 'f', 1).arg(std::max(0, remaining));
        } else {
            status = tr("Frame %1  -  %2 fps").arg(frames).arg(speed, 0, 'f', 1);
        }
        emit progress(percent, status);
    }

    if (m_cancel) {
        dec.kill(); enc.kill();
        dec.waitForFinished(3000); enc.waitForFinished(3000);
        QFile::remove(m_output);
        emit finished(false, tr("Export cancelled."));
        return;
    }

    emit progress(99, tr("Finishing file..."));
    enc.closeWriteChannel();
    enc.waitForFinished(-1);
    dec.waitForFinished(5000);
    if (dec.state() != QProcess::NotRunning)
        dec.kill();

    if (enc.exitStatus() != QProcess::NormalExit || enc.exitCode() != 0 || frames == 0) {
        QString err = QString::fromUtf8(enc.readAllStandardError()).trimmed();
        if (err.isEmpty())
            err = QString::fromUtf8(dec.readAllStandardError()).trimmed();
        emit finished(false, tr("Error encoding the video:\n%1").arg(err));
        return;
    }
    emit progress(100, tr("Done"));
    emit finished(true, tr("Video exported (%1 frames):\n%2")
                            .arg(frames).arg(QDir::toNativeSeparators(m_output)));
}
