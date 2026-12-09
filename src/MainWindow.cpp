#include "MainWindow.h"

#include "ColorButton.h"
#include "PreviewWidget.h"

#ifdef ASCII_PRO
#include "Exporter.h"
#include <QProgressDialog>
#include <QThread>
#endif

#include <QAudioOutput>
#include <QCheckBox>
#include <QComboBox>
#include <QCoreApplication>
#include <QDesktopServices>
#include <QDir>
#include <QElapsedTimer>
#include <QFileDialog>
#include <QFileInfo>
#include <QFrame>
#include <QHBoxLayout>
#include <QImageReader>
#include <QLabel>
#include <QLineEdit>
#include <QMediaPlayer>
#include <QMessageBox>
#include <QPushButton>
#include <QScrollArea>
#include <QSlider>
#include <QSpinBox>
#include <QStandardPaths>
#include <QStyledItemDelegate>
#include <QVBoxLayout>
#include <QVideoFrame>
#include <QVideoSink>
#include <QtConcurrent/QtConcurrentRun>
#include <utility>

namespace {

#ifndef ASCII_PRO
constexpr const char *kBuyUrl = "https://luife.itch.io/ascii-exporter";
#endif

const QStringList kImageExt = {"jpg", "jpeg", "png", "bmp", "gif", "webp", "tif", "tiff"};
const QStringList kVideoExt = {"mp4", "mpg", "mpeg", "avi", "mkv", "webm", "mov", "wmv", "m4v"};

struct Preset {
    const char *name;
    QString chars;
};

const QList<Preset> &presets()
{
    static const QList<Preset> list = {
        {QT_TRANSLATE_NOOP("MainWindow", "Classic"), kDefaultDensity},
        {QT_TRANSLATE_NOOP("MainWindow", "Simple"),          QStringLiteral("@%#*+=-:. ")},
        {QT_TRANSLATE_NOOP("MainWindow", "Detailed"),       QStringLiteral("$@B%8&WM#*oahkbdpqwmZO0QLCJUYXzcvunxrjft/\\|()1{}[]?-_+~<>i!lI;:,\"^`'. ")},
        {QT_TRANSLATE_NOOP("MainWindow", "Blocks"),         QStringLiteral(u"█▓▒░ ")},
        {QT_TRANSLATE_NOOP("MainWindow", "Numbers"),         QStringLiteral("9876543210 ")},
        {QT_TRANSLATE_NOOP("MainWindow", "Binary"),         QStringLiteral("10 ")},
        {QT_TRANSLATE_NOOP("MainWindow", "Dots"),          QStringLiteral(u"●•·. ")},
    };
    return list;
}

QString formatTime(qint64 ms)
{
    const qint64 s = ms / 1000;
    return QStringLiteral("%1:%2").arg(s / 60).arg(s % 60, 2, 10, QLatin1Char('0'));
}

QLabel *sectionLabel(const QString &text)
{
    auto *l = new QLabel(text);
    l->setObjectName(QStringLiteral("fieldLabel"));
    return l;
}

// Fila con nombre a la izquierda, valor a la derecha y el slider debajo.
QWidget *sliderRow(const QString &name, QSlider *slider, const QString &suffix = QString())
{
    auto *w = new QWidget;
    auto *v = new QVBoxLayout(w);
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(4);
    auto *h = new QHBoxLayout;
    auto *value = new QLabel(QString::number(slider->value()) + suffix);
    value->setObjectName(QStringLiteral("valueLabel"));
    h->addWidget(sectionLabel(name));
    h->addStretch();
    h->addWidget(value);
    v->addLayout(h);
    v->addWidget(slider);
    QObject::connect(slider, &QSlider::valueChanged, value,
                     [value, suffix](int x) { value->setText(QString::number(x) + suffix); });
    return w;
}

} // namespace

// ============================================================================

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
{
    setWindowTitle(QStringLiteral(APP_NAME));
    setWindowIcon(QIcon(QStringLiteral(":/icon.png")));
    resize(1280, 780);
    setMinimumSize(980, 620);

    m_renderPool.setMaxThreadCount(1);
    m_settingsDebounce.setSingleShot(true);
    m_settingsDebounce.setInterval(25);
    connect(&m_settingsDebounce, &QTimer::timeout, this, &MainWindow::onSettingsChanged);

    connect(&m_renderWatcher, &QFutureWatcher<QImage>::finished, this, [this] {
        const QImage result = m_renderWatcher.result();
        m_preview->setImage(result);
        m_renderBusy = false;
        if (m_renderPending) {
            m_renderPending = false;
            startRender();
        }
    });

    // --- Reproductor de video ------------------------------------------------
    m_player = new QMediaPlayer(this);
    m_audio = new QAudioOutput(this);
    m_audio->setVolume(0.8f);
    m_sink = new QVideoSink(this);
    m_player->setAudioOutput(m_audio);
    m_player->setVideoSink(m_sink);
    m_player->setLoops(QMediaPlayer::Infinite);
    connect(m_sink, &QVideoSink::videoFrameChanged, this, &MainWindow::onVideoFrame);

    // --- Layout principal ----------------------------------------------------
    auto *central = new QWidget;
    central->setObjectName(QStringLiteral("central"));
    auto *root = new QHBoxLayout(central);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);
    root->addWidget(buildSidebar());
    root->addWidget(buildPreviewArea(), 1);
    setCentralWidget(central);

    // --- Conexiones del reproductor -----------------------------------------
    connect(m_player, &QMediaPlayer::durationChanged, this, [this](qint64 d) {
        m_seek->setRange(0, int(d));
        updateTimeLabel(m_player->position(), d);
    });
    connect(m_player, &QMediaPlayer::positionChanged, this, [this](qint64 p) {
        if (!m_sliderDragging)
            m_seek->setValue(int(p));
        updateTimeLabel(p, m_player->duration());
    });
    connect(m_player, &QMediaPlayer::playbackStateChanged, this, [this](QMediaPlayer::PlaybackState s) {
        m_playBtn->setText(s == QMediaPlayer::PlayingState ? QStringLiteral(u"❚❚") : QStringLiteral(u"▶"));
    });
    connect(m_player, &QMediaPlayer::errorOccurred, this, [this](QMediaPlayer::Error, const QString &msg) {
        m_status->setText(tr("Video error: %1").arg(msg));
    });

    m_renderer = AsciiRenderer::create(currentSettings());
    m_status->setText(tr("Ready. Open or drop an image or a video."));
}

MainWindow::~MainWindow()
{
    m_player->stop();
    m_renderPool.waitForDone();
}

// ----------------------------------------------------------------------------

QWidget *MainWindow::makeCard(const QString &title, QWidget *content)
{
    auto *card = new QFrame;
    card->setObjectName(QStringLiteral("card"));
    auto *v = new QVBoxLayout(card);
    v->setContentsMargins(16, 14, 16, 16);
    v->setSpacing(10);
    auto *t = new QLabel(title.toUpper());
    t->setObjectName(QStringLiteral("cardTitle"));
    v->addWidget(t);
    v->addWidget(content);
    return card;
}

QWidget *MainWindow::buildSidebar()
{
    auto *panel = new QFrame;
    panel->setObjectName(QStringLiteral("sidebar"));
    panel->setFixedWidth(340);
    auto *outer = new QVBoxLayout(panel);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->setSpacing(0);

    // Marca
    auto *brand = new QWidget;
    brand->setObjectName(QStringLiteral("brand"));
    auto *bh = new QHBoxLayout(brand);
    bh->setContentsMargins(20, 18, 20, 14);
    auto *logo = new QLabel;
    logo->setPixmap(QPixmap(QStringLiteral(":/icon.png")).scaled(34, 34, Qt::KeepAspectRatio, Qt::SmoothTransformation));
    auto *nameBox = new QVBoxLayout;
    nameBox->setSpacing(0);
    auto *name = new QLabel(QStringLiteral(APP_NAME));
    name->setObjectName(QStringLiteral("appName"));
    auto *by = new QLabel(QStringLiteral("by Luife  ·  v" APP_VERSION));
    by->setObjectName(QStringLiteral("appBy"));
    nameBox->addWidget(name);
    nameBox->addWidget(by);
    bh->addWidget(logo);
    bh->addSpacing(6);
    bh->addLayout(nameBox);
    bh->addStretch();
    outer->addWidget(brand);

    // Contenido desplazable
    auto *scroll = new QScrollArea;
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    auto *content = new QWidget;
    content->setObjectName(QStringLiteral("sidebarContent"));
    auto *v = new QVBoxLayout(content);
    v->setContentsMargins(14, 4, 14, 14);
    v->setSpacing(12);

    // ---- Archivo ----
    {
        auto *w = new QWidget;
        auto *l = new QVBoxLayout(w);
        l->setContentsMargins(0, 0, 0, 0);
        l->setSpacing(8);
        auto *btn = new QPushButton(tr("Open image or video..."));
        btn->setObjectName(QStringLiteral("secondaryButton"));
        btn->setCursor(Qt::PointingHandCursor);
        connect(btn, &QPushButton::clicked, this, &MainWindow::browseFile);
        m_fileLabel = new QLabel(tr("No file"));
        m_fileLabel->setObjectName(QStringLiteral("fileName"));
        m_fileLabel->setWordWrap(true);
        m_fileInfo = new QLabel(tr("Photos: jpg, png, bmp, webp  ·  Videos: mp4, mpg, avi, mkv, webm, mov"));
        m_fileInfo->setObjectName(QStringLiteral("hint"));
        m_fileInfo->setWordWrap(true);
        l->addWidget(btn);
        l->addWidget(m_fileLabel);
        l->addWidget(m_fileInfo);
        v->addWidget(makeCard(tr("File"), w));
    }

    // ---- Caracteres ----
    {
        auto *w = new QWidget;
        auto *l = new QVBoxLayout(w);
        l->setContentsMargins(0, 0, 0, 0);
        l->setSpacing(8);

        m_presets = new QComboBox;
        m_presets->setItemDelegate(new QStyledItemDelegate(m_presets));
        for (const auto &p : presets())
            m_presets->addItem(tr(p.name), p.chars);
        m_presets->addItem(tr("Custom"));

        m_density = new QLineEdit(kDefaultDensity);
        m_density->setObjectName(QStringLiteral("densityEdit"));
        m_density->setFont(monospaceFont(0, 11));
        m_density->setPlaceholderText(tr("Densest to lightest"));

        auto *row = new QHBoxLayout;
        auto *reset = new QPushButton(tr("Default"));
        reset->setObjectName(QStringLiteral("ghostButton"));
        reset->setCursor(Qt::PointingHandCursor);
        row->addWidget(m_presets, 1);
        row->addWidget(reset);

        l->addWidget(sectionLabel(tr("Density (densest to lightest)")));
        l->addLayout(row);
        l->addWidget(m_density);

        connect(m_presets, &QComboBox::activated, this, [this](int i) {
            const QVariant data = m_presets->itemData(i);
            if (data.isValid())
                m_density->setText(data.toString());
        });
        connect(reset, &QPushButton::clicked, this, [this] { m_density->setText(kDefaultDensity); });
        connect(m_density, &QLineEdit::textChanged, this, [this](const QString &t) {
            int match = m_presets->count() - 1;
            for (int i = 0; i < m_presets->count() - 1; ++i)
                if (m_presets->itemData(i).toString() == t)
                    match = i;
            m_presets->setCurrentIndex(match);
            m_settingsDebounce.start();
        });

        m_fontSlider = new QSlider(Qt::Horizontal);
        m_fontSlider->setRange(4, 48);
        m_fontSlider->setValue(10);
        l->addSpacing(4);
        l->addWidget(sliderRow(tr("Font size"), m_fontSlider, QStringLiteral(" px")));
        connect(m_fontSlider, &QSlider::valueChanged, this, [this] { m_settingsDebounce.start(); });

        v->addWidget(makeCard(tr("Characters"), w));
    }

    // ---- Colores ----
    {
        auto *w = new QWidget;
        auto *l = new QVBoxLayout(w);
        l->setContentsMargins(0, 0, 0, 0);
        l->setSpacing(8);

        m_bgColor = new ColorButton(QColor(0, 0, 0));
        m_charColor = new ColorButton(QColor(0x3d, 0xdc, 0x84));
        m_originalColor = new QCheckBox(tr("Use the pixel's original color"));
        m_originalColor->setChecked(true);
        m_charColor->setEnabled(false);

        // Colores rapidos (los mismos que ofrecia la version Java)
        auto *swatches = new QHBoxLayout;
        swatches->setSpacing(5);
        const QList<QColor> quick = {Qt::black, QColor(0x1e, 0x3a, 0x8a), QColor(0x06, 0xb6, 0xd4),
                                     Qt::darkGray, Qt::gray, QColor(0x22, 0xc5, 0x5e), QColor(0xfa, 0xcc, 0x15),
                                     Qt::lightGray, Qt::magenta, QColor(0xf9, 0x73, 0x16),
                                     QColor(0xf4, 0x72, 0xb6), QColor(0xef, 0x44, 0x44), Qt::white};
        for (const QColor &c : quick) {
            auto *b = new QPushButton;
            b->setObjectName(QStringLiteral("swatch"));
            b->setFixedSize(18, 18);
            b->setCursor(Qt::PointingHandCursor);
            b->setToolTip(tr("Click: background  ·  Right click: characters"));
            b->setStyleSheet(QStringLiteral("background:%1;").arg(c.name()));
            b->setContextMenuPolicy(Qt::CustomContextMenu);
            connect(b, &QPushButton::clicked, this, [this, c] { m_bgColor->setColor(c); });
            connect(b, &QPushButton::customContextMenuRequested, this, [this, c] {
                m_originalColor->setChecked(false);
                m_charColor->setColor(c);
            });
            swatches->addWidget(b);
        }
        swatches->addStretch();

        l->addWidget(sectionLabel(tr("Background")));
        l->addWidget(m_bgColor);
        l->addSpacing(4);
        l->addWidget(sectionLabel(tr("Characters")));
        l->addWidget(m_originalColor);
        l->addWidget(m_charColor);
        l->addSpacing(2);
        l->addLayout(swatches);
        auto *hint = new QLabel(tr("Click a color: background  ·  Right click: characters"));
        hint->setObjectName(QStringLiteral("hint"));
        l->addWidget(hint);

        connect(m_bgColor, &ColorButton::colorChanged, this, [this] { m_settingsDebounce.start(); });
        connect(m_charColor, &ColorButton::colorChanged, this, [this] { m_settingsDebounce.start(); });
        connect(m_originalColor, &QCheckBox::toggled, this, [this](bool on) {
            m_charColor->setEnabled(!on);
            m_settingsDebounce.start();
        });

        v->addWidget(makeCard(tr("Colors"), w));
    }

    // ---- Ajustes ----
    {
        auto *w = new QWidget;
        auto *l = new QVBoxLayout(w);
        l->setContentsMargins(0, 0, 0, 0);
        l->setSpacing(8);
        m_brightness = new QSlider(Qt::Horizontal);
        m_brightness->setRange(-100, 100);
        m_contrast = new QSlider(Qt::Horizontal);
        m_contrast->setRange(-100, 100);
        m_invert = new QCheckBox(tr("Invert (for light backgrounds)"));
        l->addWidget(sliderRow(tr("Brightness"), m_brightness));
        l->addWidget(sliderRow(tr("Contrast"), m_contrast));
        l->addWidget(m_invert);
        connect(m_brightness, &QSlider::valueChanged, this, [this] { m_settingsDebounce.start(); });
        connect(m_contrast, &QSlider::valueChanged, this, [this] { m_settingsDebounce.start(); });
        connect(m_invert, &QCheckBox::toggled, this, [this] { m_settingsDebounce.start(); });
        v->addWidget(makeCard(tr("Adjustments"), w));
    }

    v->addStretch();
    scroll->setWidget(content);
    outer->addWidget(scroll, 1);

    // ---- Exportar (fijo abajo) ----
    auto *footer = new QWidget;
    footer->setObjectName(QStringLiteral("footer"));
    auto *fl = new QVBoxLayout(footer);
    fl->setContentsMargins(14, 12, 14, 16);
#ifdef ASCII_PRO
    m_exportBtn = new QPushButton(tr("Export"));
    m_exportBtn->setObjectName(QStringLiteral("primaryButton"));
#else
    m_exportBtn = new QPushButton(QStringLiteral(u"🛒  ") + tr("Buy ASCII Exporter"));
    m_exportBtn->setObjectName(QStringLiteral("buyButton"));
    m_exportBtn->setToolTip(tr("Export your creations to PNG, JPG, TXT and MP4 video with audio.\n%1")
                                .arg(QString::fromLatin1(kBuyUrl)));
#endif
    m_exportBtn->setCursor(Qt::PointingHandCursor);
    m_exportBtn->setMinimumHeight(44);
    connect(m_exportBtn, &QPushButton::clicked, this, &MainWindow::onExportClicked);
    fl->addWidget(m_exportBtn);
    outer->addWidget(footer);

    return panel;
}

QWidget *MainWindow::buildPreviewArea()
{
    auto *area = new QWidget;
    area->setObjectName(QStringLiteral("previewArea"));
    auto *v = new QVBoxLayout(area);
    v->setContentsMargins(20, 18, 20, 14);
    v->setSpacing(12);

    m_preview = new PreviewWidget;
    m_preview->setPlaceholder(tr("Drop an image or a video here\n\nor use \"Open image or video...\""));
    connect(m_preview, &PreviewWidget::fileDropped, this, &MainWindow::openFile);
    v->addWidget(m_preview, 1);

    // Barra de video
    m_videoBar = new QFrame;
    m_videoBar->setObjectName(QStringLiteral("videoBar"));
    auto *h = new QHBoxLayout(m_videoBar);
    h->setContentsMargins(12, 8, 12, 8);
    h->setSpacing(12);
    m_playBtn = new QPushButton(QStringLiteral(u"▶"));
    m_playBtn->setObjectName(QStringLiteral("roundButton"));
    m_playBtn->setFixedSize(38, 38);
    m_playBtn->setCursor(Qt::PointingHandCursor);
    m_seek = new QSlider(Qt::Horizontal);
    m_seek->setObjectName(QStringLiteral("seek"));
    m_timeLabel = new QLabel(QStringLiteral("0:00 / 0:00"));
    m_timeLabel->setObjectName(QStringLiteral("timeLabel"));
    m_muteBtn = new QPushButton(QStringLiteral(u"🔊"));
    m_muteBtn->setObjectName(QStringLiteral("iconButton"));
    m_muteBtn->setFixedSize(34, 34);
    m_muteBtn->setCursor(Qt::PointingHandCursor);
    h->addWidget(m_playBtn);
    h->addWidget(m_seek, 1);
    h->addWidget(m_timeLabel);
    h->addWidget(m_muteBtn);
    m_videoBar->setVisible(false);
    v->addWidget(m_videoBar);

    connect(m_playBtn, &QPushButton::clicked, this, [this] {
        if (m_player->playbackState() == QMediaPlayer::PlayingState)
            m_player->pause();
        else
            m_player->play();
    });
    connect(m_seek, &QSlider::sliderPressed, this, [this] { m_sliderDragging = true; });
    connect(m_seek, &QSlider::sliderReleased, this, [this] {
        m_sliderDragging = false;
        m_player->setPosition(m_seek->value());
    });
    connect(m_seek, &QSlider::sliderMoved, this, [this](int value) {
        m_player->setPosition(value);
        updateTimeLabel(value, m_player->duration());
    });
    connect(m_muteBtn, &QPushButton::clicked, this, [this] {
        m_audio->setMuted(!m_audio->isMuted());
        m_muteBtn->setText(m_audio->isMuted() ? QStringLiteral(u"🔇") : QStringLiteral(u"🔊"));
    });

    m_status = new QLabel;
    m_status->setObjectName(QStringLiteral("status"));
    v->addWidget(m_status);
    return area;
}

// ----------------------------------------------------------------------------

AsciiSettings MainWindow::currentSettings() const
{
    AsciiSettings s;
    s.density = m_density->text();
    s.fontSize = m_fontSlider->value();
    s.background = m_bgColor->color();
    s.charColor = m_charColor->color();
    s.originalColor = m_originalColor->isChecked();
    s.invert = m_invert->isChecked();
    s.brightness = m_brightness->value();
    s.contrast = m_contrast->value();
    return s;
}

void MainWindow::onSettingsChanged()
{
    m_renderer = AsciiRenderer::create(currentSettings());
    scheduleRender();
}

void MainWindow::scheduleRender()
{
    if (m_sourceFrame.isNull())
        return;
    if (m_renderBusy) {
        m_renderPending = true; // se renderiza el cuadro mas reciente al terminar
        return;
    }
    startRender();
}

void MainWindow::startRender()
{
    if (m_sourceFrame.isNull())
        return;
    m_renderBusy = true;
    auto renderer = m_renderer;
    const QImage frame = m_sourceFrame;
    const QSize size = frame.size();
    const int cell = renderer->settings().fontSize;
    QLabel *status = m_status;

    m_renderWatcher.setFuture(QtConcurrent::run(&m_renderPool, [renderer, frame] {
        return renderer->render(frame);
    }));

    // Informacion de estado (resolucion y cuadricula)
    status->setText(tr("%1 x %2 px  ·  %3 x %4 characters  ·  %5")
                        .arg(size.width()).arg(size.height())
                        .arg((size.width() + cell - 1) / cell)
                        .arg((size.height() + cell - 1) / cell)
                        .arg(m_mediaType == Media::Video ? tr("Video") : tr("Image")));
}

void MainWindow::onVideoFrame(const QVideoFrame &frame)
{
    if (!frame.isValid())
        return;
    QImage img = frame.toImage();
    if (img.isNull())
        return;
    m_sourceFrame = std::move(img);
    scheduleRender();
}

void MainWindow::updateTimeLabel(qint64 pos, qint64 dur)
{
    m_timeLabel->setText(formatTime(pos) + QStringLiteral(" / ") + formatTime(dur));
}

void MainWindow::stopVideo()
{
    m_player->stop();
    m_player->setSource(QUrl());
    m_videoBar->setVisible(false);
}

void MainWindow::browseFile()
{
    const QString start = m_filePath.isEmpty()
                              ? QStandardPaths::writableLocation(QStandardPaths::PicturesLocation)
                              : QFileInfo(m_filePath).absolutePath();
    QStringList patterns;
    for (const auto &e : kImageExt + kVideoExt)
        patterns << QStringLiteral("*.") + e;
    QStringList img, vid;
    for (const auto &e : kImageExt) img << QStringLiteral("*.") + e;
    for (const auto &e : kVideoExt) vid << QStringLiteral("*.") + e;

    const QString path = QFileDialog::getOpenFileName(
        this, tr("Open image or video"), start,
        tr("Images and videos (%1);;Images (%2);;Videos (%3)")
            .arg(patterns.join(' '), img.join(' '), vid.join(' ')));
    if (!path.isEmpty())
        openFile(path);
}

void MainWindow::openFile(const QString &path)
{
    const QFileInfo fi(path);
    const QString ext = fi.suffix().toLower();

    if (kImageExt.contains(ext)) {
        stopVideo();
        QImageReader reader(path);
        reader.setAutoTransform(true);
        const QImage img = reader.read();
        if (img.isNull()) {
            QMessageBox::warning(this, tr("Could not open"),
                                 tr("Could not read the image:\n%1").arg(reader.errorString()));
            return;
        }
        m_mediaType = Media::Image;
        m_filePath = path;
        m_sourceFrame = img.convertToFormat(QImage::Format_RGB32);
        m_fileInfo->setText(tr("Image  ·  %1 x %2 px").arg(img.width()).arg(img.height()));
    } else if (kVideoExt.contains(ext)) {
        stopVideo();
        m_mediaType = Media::Video;
        m_filePath = path;
        m_sourceFrame = QImage();
        m_preview->clear();
        m_player->setSource(QUrl::fromLocalFile(path));
        m_videoBar->setVisible(true);
        m_fileInfo->setText(tr("Video  ·  plays in a loop"));
        // El video de demostracion usa un modelo CC BY 4.0: se acredita al autor.
        if (fi.absoluteFilePath() == QDir(QCoreApplication::applicationDirPath()).filePath(QStringLiteral("intro.mp4")))
            m_fileInfo->setText(tr("3D mask model: \"V for Vendetta - Anonymous Mask\" by pixelAlp (CC BY 4.0)"));
        m_player->play();
    } else {
        QMessageBox::information(this, tr("Unsupported format"),
                                 tr("Supported formats:\nPhotos: %1\nVideos: %2")
                                     .arg(kImageExt.join(", "), kVideoExt.join(", ")));
        return;
    }
    m_fileLabel->setText(fi.fileName());
    m_fileLabel->setToolTip(QDir::toNativeSeparators(path));
    scheduleRender();
}

// ----------------------------------------------------------------------------

void MainWindow::onExportClicked()
{
#ifndef ASCII_PRO
    QDesktopServices::openUrl(QUrl(QString::fromLatin1(kBuyUrl)));
#else
    if (m_mediaType == Media::None || m_filePath.isEmpty()) {
        QMessageBox::information(this, tr("Export"), tr("First open an image or a video."));
        return;
    }
    const QFileInfo fi(m_filePath);
    QString outDir = fi.absolutePath();
    if (!QFileInfo(outDir).isWritable() || outDir == QCoreApplication::applicationDirPath())
        outDir = QStandardPaths::writableLocation(QStandardPaths::MoviesLocation);
    const QString base = outDir + QLatin1Char('/') + fi.completeBaseName() + QStringLiteral("_ascii");
    auto renderer = m_renderer;

    if (m_mediaType == Media::Image) {
        QString selected;
        const QString out = QFileDialog::getSaveFileName(
            this, tr("Export image"), base + QStringLiteral(".png"),
            tr("PNG image (*.png);;JPG image (*.jpg);;ASCII text (*.txt)"), &selected);
        if (out.isEmpty())
            return;
        QString err;
        if (Exporter::exportImage(*renderer, m_sourceFrame, out, &err))
            m_status->setText(tr("Exported: %1").arg(QDir::toNativeSeparators(out)));
        else
            QMessageBox::warning(this, tr("Export error"), err);
        return;
    }

    // ---- Video ----
    const bool wasPlaying = m_player->playbackState() == QMediaPlayer::PlayingState;
    m_player->pause();
    const QString out = QFileDialog::getSaveFileName(
        this, tr("Export video"), base + QStringLiteral(".mp4"),
        tr("MP4 video (*.mp4);;Current frame PNG (*.png);;Current frame JPG (*.jpg);;Current frame as text (*.txt)"));
    if (out.isEmpty()) {
        if (wasPlaying) m_player->play();
        return;
    }
    if (QFileInfo(out).suffix().toLower() != QLatin1String("mp4")) {
        QString err;
        if (Exporter::exportImage(*renderer, m_sourceFrame, out, &err))
            m_status->setText(tr("Frame exported: %1").arg(QDir::toNativeSeparators(out)));
        else
            QMessageBox::warning(this, tr("Export error"), err);
        return;
    }
    if (QFileInfo(out).absoluteFilePath() == fi.absoluteFilePath()) {
        QMessageBox::warning(this, tr("Export"), tr("Choose a name different from the original video."));
        return;
    }

    auto *thread = new QThread;
    auto *job = new VideoExportJob(renderer, m_filePath, out, /*keepAudio=*/true);
    job->moveToThread(thread);

    auto *dlg = new QProgressDialog(tr("Preparing export..."), tr("Cancel"), 0, 100, this);
    dlg->setWindowTitle(tr("Exporting video"));
    dlg->setWindowModality(Qt::WindowModal);
    dlg->setMinimumWidth(460);
    dlg->setMinimumDuration(0);
    dlg->setAutoClose(false);
    dlg->setAutoReset(false);
    dlg->setValue(0);

    connect(thread, &QThread::started, job, &VideoExportJob::run);
    connect(job, &VideoExportJob::progress, dlg, [dlg](int p, const QString &s) {
        dlg->setValue(p);
        dlg->setLabelText(s);
    });
    connect(dlg, &QProgressDialog::canceled, dlg, [job, dlg] {
        dlg->setLabelText(tr("Cancelling..."));
        job->cancel();
    });
    connect(job, &VideoExportJob::finished, this, [this, dlg, thread, job](bool ok, const QString &msg) {
        thread->quit();
        thread->wait();
        job->deleteLater();
        thread->deleteLater();
        dlg->close();
        dlg->deleteLater();
        m_status->setText(msg.section(QLatin1Char('\n'), 0, 0));
        if (ok)
            QMessageBox::information(this, tr("Export complete"), msg);
        else if (!job->wasCancelled())
            QMessageBox::warning(this, tr("Export error"), msg);
    });
    thread->start();
    dlg->show();
#endif
}
