#pragma once

#include "AsciiRenderer.h"

#include <QFutureWatcher>
#include <QImage>
#include <QMainWindow>
#include <QThreadPool>
#include <QTimer>
#include <memory>

class ColorButton;
class PreviewWidget;
class QAudioOutput;
class QCheckBox;
class QComboBox;
class QLabel;
class QLineEdit;
class QMediaPlayer;
class QPushButton;
class QSlider;
class QSpinBox;
class QVideoFrame;
class QVideoSink;
class QWidget;

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

    void openFile(const QString &path);

private slots:
    void browseFile();
    void onSettingsChanged();
    void onVideoFrame(const QVideoFrame &frame);
    void onExportClicked();

private:
    QWidget *buildSidebar();
    QWidget *buildPreviewArea();
    QWidget *makeCard(const QString &title, QWidget *content);

    AsciiSettings currentSettings() const;
    void scheduleRender();
    void startRender();
    void stopVideo();
    void updateTimeLabel(qint64 pos, qint64 dur);

    // --- estado ---
    enum class Media { None, Image, Video } m_mediaType = Media::None;
    QString m_filePath;
    QImage  m_sourceFrame;                        // imagen o ultimo cuadro del video
    std::shared_ptr<const AsciiRenderer> m_renderer;

    QThreadPool            m_renderPool;          // un hilo coordinador para el render
    QFutureWatcher<QImage> m_renderWatcher;
    bool                   m_renderBusy = false;
    bool                   m_renderPending = false;
    QTimer                 m_settingsDebounce;

    // --- multimedia ---
    QMediaPlayer *m_player = nullptr;
    QAudioOutput *m_audio = nullptr;
    QVideoSink   *m_sink = nullptr;
    bool          m_sliderDragging = false;

    // --- controles ---
    QLabel        *m_fileLabel = nullptr;
    QLabel        *m_fileInfo = nullptr;
    QLineEdit     *m_density = nullptr;
    QComboBox     *m_presets = nullptr;
    QSlider       *m_fontSlider = nullptr;
    QSpinBox      *m_fontSpin = nullptr;
    ColorButton   *m_bgColor = nullptr;
    ColorButton   *m_charColor = nullptr;
    QCheckBox     *m_originalColor = nullptr;
    QCheckBox     *m_invert = nullptr;
    QSlider       *m_brightness = nullptr;
    QSlider       *m_contrast = nullptr;
    QPushButton   *m_exportBtn = nullptr;

    PreviewWidget *m_preview = nullptr;
    QWidget       *m_videoBar = nullptr;
    QPushButton   *m_playBtn = nullptr;
    QSlider       *m_seek = nullptr;
    QLabel        *m_timeLabel = nullptr;
    QPushButton   *m_muteBtn = nullptr;
    QLabel        *m_status = nullptr;
};
