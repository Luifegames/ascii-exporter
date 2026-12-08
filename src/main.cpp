#include "MainWindow.h"

#include <QApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFont>
#include <QLibraryInfo>
#include <QLocale>
#include <QPalette>
#include <QTranslator>

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral(APP_NAME));
    QApplication::setOrganizationName(QStringLiteral("Luife"));
    QApplication::setApplicationVersion(QStringLiteral(APP_VERSION));
    QApplication::setStyle(QStringLiteral("Fusion"));

    // Idioma: el del sistema si hay traduccion (es, pt, fr, de, it); si no, ingles (texto base).
    QTranslator appTranslator, qtTranslator;
    if (appTranslator.load(QLocale::system(), QStringLiteral("ascii"), QStringLiteral("_"), QStringLiteral(":/i18n"))) {
        QApplication::installTranslator(&appTranslator);
        // Botones y dialogos estandar de Qt (Aceptar, Cancelar, selector de archivos...)
        if (qtTranslator.load(QLocale::system(), QStringLiteral("qt"), QStringLiteral("_"),
                              QLibraryInfo::path(QLibraryInfo::TranslationsPath)))
            QApplication::installTranslator(&qtTranslator);
    }

    QPalette pal;
    pal.setColor(QPalette::Window, QColor(0x15, 0x18, 0x21));
    pal.setColor(QPalette::WindowText, QColor(0xe6, 0xe8, 0xee));
    pal.setColor(QPalette::Base, QColor(0x0d, 0x10, 0x16));
    pal.setColor(QPalette::AlternateBase, QColor(0x1b, 0x1f, 0x29));
    pal.setColor(QPalette::Text, Qt::white);
    pal.setColor(QPalette::Button, QColor(0x23, 0x28, 0x35));
    pal.setColor(QPalette::ButtonText, QColor(0xe6, 0xe8, 0xee));
    pal.setColor(QPalette::Highlight, QColor(0x3b, 0x2f, 0x7a));
    pal.setColor(QPalette::HighlightedText, Qt::white);
    pal.setColor(QPalette::ToolTipBase, QColor(0x23, 0x28, 0x35));
    pal.setColor(QPalette::ToolTipText, QColor(0xe6, 0xe8, 0xee));
    pal.setColor(QPalette::PlaceholderText, QColor(0x6b, 0x73, 0x86));
    pal.setColor(QPalette::Disabled, QPalette::Text, QColor(0x59, 0x60, 0x73));
    pal.setColor(QPalette::Disabled, QPalette::ButtonText, QColor(0x59, 0x60, 0x73));
    QApplication::setPalette(pal);

#ifdef Q_OS_WIN
    QFont font(QStringLiteral("Segoe UI"));
    font.setPointSize(10);
    QApplication::setFont(font);
#endif

    QFile qss(QStringLiteral(":/style.qss"));
    if (qss.open(QIODevice::ReadOnly))
        app.setStyleSheet(QString::fromUtf8(qss.readAll()));

    MainWindow w;
    w.show();
    const QStringList args = QApplication::arguments();
    if (args.size() > 1) {
        w.openFile(args.at(1)); // permite "Abrir con..." / arrastrar sobre el programa
    } else {
        // Video de demostracion que se muestra al abrir
        const QString intro = QDir(QCoreApplication::applicationDirPath()).filePath(QStringLiteral("intro.mp4"));
        if (QFileInfo::exists(intro))
            w.openFile(intro);
    }
    return app.exec();
}
