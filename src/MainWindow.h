#pragma once

#include <QMainWindow>
#include <QSize>
#include <QStringList>
#include <atomic>
#include <QPointF>
#include <QKeySequence>
#include <QTimer>
#include <QDateTime>
#include <QFont>
#include <array>

class QLabel;
class QListWidget;
class QListWidgetItem;
class QPushButton;
class QToolButton;
class QSlider;
class QWidget;
class QCloseEvent;
class QResizeEvent;
class QCheckBox;
class QDragEnterEvent;
class QDropEvent;
class QEvent;
class QDockWidget;
class QDialog;
class QKeyEvent;
class QShortcut;
class QProcess;
class QProgressBar;
class AudioExporter;
class RuntimeLogger;
class PlaybackPositionManager;
class PlaylistController;
class VideoTransformer;
class TrackController;
class PlaybackInhibitor;
class DiagnosticReporter;
class DisplayController;
class ScreenshotController;
class ControlSettings;
class GamepadController;
#ifdef Q_OS_LINUX
class MprisController;
#endif

struct mpv_handle;

class MainWindow final : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(const QString& mediaPath = {}, QWidget* parent = nullptr);
    ~MainWindow() override;

protected:
    void closeEvent(QCloseEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    void dragEnterEvent(QDragEnterEvent* event) override;
    void dropEvent(QDropEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    void keyReleaseEvent(QKeyEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;
#ifdef Q_OS_WIN
    bool nativeEvent(const QByteArray& eventType, void* message, qintptr* result) override;
#endif

private slots:
    void pumpMpvEvents();
    void openFile();
    void addFiles();
    void addFolder();
    void savePlaylist();
    void openPlaylist();
    void clearPlaylist();
    void playlistActivated();
    void togglePause();
    void stopPlayback();
    void seekBackward();
    void seekForward();
    void seekTo(int value);
    void setVolume(int value);
    void volumeUp();
    void volumeDown();
    void toggleMute();
    void updatePlaybackUi();
    void toggleControls();
    void togglePlaylist();
    void toggleHardwareDecoding();
    void showControlsDialog();
    void showGamepadDialog();
    void playPrevious();
    void playNext();
    void showTracksMenu();
    void saveSelectedAudioTrack();
    void showSpeedMenu();
    void showEqualizerDialog();
    void applyEqualizer();
    void applyControlFocusPolicy();
    void increasePlaybackSpeed();
    void decreasePlaybackSpeed();
    void cutAbSelection();
    void rotateVideo90();
    void toggleFlipHorizontal();
    void toggleFlipVertical();
    void increaseSubtitleSize();
    void decreaseSubtitleSize();
    void cycleSubtitles();
    void cycleAudioTrack();
    void increaseSubtitlePosition();
    void decreaseSubtitlePosition();

signals:
    void mpvWakeup();

private:
    bool initializeMpv();
    static void mpvWakeupCallback(void* context);
    void buildUi();
    void loadFile(const QString& path);
    bool loadPlaylistFile(const QString& path, bool reportErrors = false);
    void updateMissingPlaylistItems();
    void addToPlaylist(const QString& path);
    void removePlaylistItem(int index);
    void playPlaylistIndex(int index, bool promptResume = true);
    void syncPlaylistSelection();
    void updatePlaylistCurrentRowStyle();
    void command(const char** args);
    double getPropertyDouble(const char* name) const;
    QString getPropertyString(const char* name) const;
    void setPropertyDouble(const char* name, double value);
    void updateHardwareButton();
    void updatePlayButton(bool paused);
    void updateVolumeMuteButton(bool muted);
    void updateSeekButtonLabels();
    void adjustVideoZoom(double amount);
    void resetVideoTransform();
    void setAbLoopStart();
    void setAbLoopEnd();
    void clearAbLoop();
    void updateAbLoopLabel();
    void stepFrame(bool forward);
    void showError(const QString& message);
    void showToast(const QString& message);
    void showPlaybackOsd(const QString& message);
    void showSeekPlaybackOsd(int seconds);
    QString formatTime(double seconds) const;
    void setControlsVisible(bool visible);
    void toggleFullscreen();
    void toggleAudioMode();
    void setAudioMode(bool enabled);
    void updateAudioModeInfo();
    void resizeWindowForVideoAspect();
    void showDisplayDialog();
    void showCropDialog();
    void applyVideoCrop();
    void clearVideoCrop();
    void captureScreenshot();
    void saveLogReport();
    void loadControlSettings();
    void applyMainPanelButtonMode();
    void applyControlSettingsToRuntime();
    void applyInterfaceFont(const QString& fontPath, const QString& fontFamily, int pointSize);
    void updatePlaybackInhibit(bool active);
    bool keyMatches(QKeyEvent* event, const QKeySequence& sequence) const;
    void saveCurrentPlaybackPosition();
    void restoreHoldSpeed();
    QString mpvEventName(int eventId) const;
    QString diagnosticControlState() const;

    mpv_handle* m_mpv = nullptr;
    QTimer m_uiTimer;
    QWidget* m_rootWidget = nullptr;
    QWidget* m_videoWidget = nullptr;
    QWidget* m_audioModeWidget = nullptr;
    QLabel* m_audioTitleLabel = nullptr;
    QLabel* m_audioDetailsLabel = nullptr;
    QLabel* m_audioTimeLabel = nullptr;
    QPushButton* m_audioModeButton = nullptr;
    QWidget* m_controls = nullptr;
    QWidget* m_fullscreenTitleBar = nullptr;
    QLabel* m_fullscreenTitleLabel = nullptr;
    QToolButton* m_fullscreenMinimizeButton = nullptr;
    QToolButton* m_fullscreenRestoreButton = nullptr;
    QToolButton* m_fullscreenCloseButton = nullptr;
    QDockWidget* m_playlistDock = nullptr;
    QListWidget* m_playlist = nullptr;
    QSlider* m_seekSlider = nullptr;
    QSlider* m_volumeSlider = nullptr;
    QPushButton* m_volumeMuteButton = nullptr;
    QPushButton* m_audioModeVolumeMuteButton = nullptr;
    QSlider* m_audioModeVolumeSlider = nullptr;
    QLabel* m_timeLabel = nullptr;
    QLabel* m_currentTimeLabel = nullptr;
    QLabel* m_progressTimeLabel = nullptr;
    QLabel* m_abLoopLabel = nullptr;
    QLabel* m_toastLabel = nullptr;
    QLabel* m_playbackOsdLabel = nullptr;
    QPushButton* m_playButton = nullptr;
    QPushButton* m_hwButton = nullptr;
    QPushButton* m_previousButton = nullptr;
    QPushButton* m_nextButton = nullptr;
    QPushButton* m_seekBackButton = nullptr;
    QPushButton* m_seekForwardButton = nullptr;
    QPushButton* m_cutAbButton = nullptr;
    QProgressBar* m_cutProgressBar = nullptr;
    QPushButton* m_saveAudioButton = nullptr;
    QPushButton* m_speedButton = nullptr;
    QPushButton* m_rotateButton = nullptr;
    QPushButton* m_cropButton = nullptr;
    QCheckBox* m_autoplayCheck = nullptr;
    QPushButton* m_loopPlaylistButton = nullptr;
    QProcess* m_cutProcess = nullptr;
    AudioExporter* m_audioExporter = nullptr;
    RuntimeLogger* m_runtimeLogger = nullptr;
    PlaybackPositionManager* m_playbackPositions = nullptr;
    PlaylistController* m_playlistController = nullptr;
    VideoTransformer* m_videoTransformer = nullptr;
    TrackController* m_trackController = nullptr;
    PlaybackInhibitor* m_playbackInhibitor = nullptr;
    DiagnosticReporter* m_diagnosticReporter = nullptr;
    DisplayController* m_displayController = nullptr;
    ScreenshotController* m_screenshotController = nullptr;
    ControlSettings* m_controlSettings = nullptr;
    GamepadController* m_gamepadController = nullptr;
    QDialog* m_controlsDialog = nullptr;
    QDialog* m_videoInfoDialog = nullptr;
#ifdef Q_OS_LINUX
    MprisController* m_mprisController = nullptr;
#endif
    QFont m_defaultApplicationFont;
    std::atomic_bool m_mpvWakeQueued{false};
    QString m_cutOutputPath;
    QString m_cutFfmpegPath;
    QStringList m_cutSoftwareFallbackArgs;
    QString m_cutEncoderName;
    bool m_cutUsingHardwareEncoder = false;
    QString m_cutOriginalHwdec;
    bool m_cutHwdecChanged = false;
    bool m_cutWasPaused = false;
    bool m_cutPlaybackPaused = false;
    qint64 m_cutStartedAtMs = 0;
    qint64 m_cutFrameCount = 0;
    qint64 m_cutExpectedDurationUs = 0;
    qint64 m_cutProgressUs = 0;
    QString m_cutProgressBuffer;
    QTimer m_cutWatchdogTimer;
    qint64 m_cutLastProgressAtMs = 0;
    qint64 m_cutLastLoggedProgressFrame = -1;
    qint64 m_cutLastProgressLogAtMs = 0;
    bool m_cutWatchdogConnected = false;
    void restoreCutPlaybackState();
    bool m_seeking = false;
    bool m_panningVideo = false;
    QPointF m_panStart;
    double m_videoPanX = 0.0;
    double m_videoPanY = 0.0;
    double m_abLoopStart = -1.0;
    double m_abLoopEnd = -1.0;
    bool m_showRemainingTime = false;
    bool m_audioModeActive = false;
    QSize m_preAudioModeSize;
    bool m_audioModeSavedWindowSize = false;
    bool m_hasVideoTrack = false;
    bool m_showFullscreenTitleBar = true;
    qint64 m_lastPlaylistMissingCheckMs = 0;
    bool m_timerBesideProgress = false;
    bool m_mainPanelIcons = true;
    int m_mainPanelIconSize = 20;
    bool m_returnFocusToVideoAfterMouseAction = true;
    bool m_verboseLogging = false;
    bool m_cutWithZoom = false;
    bool m_equalizerEnabled = false;
    std::array<int, 5> m_equalizerGains{{0, 0, 0, 0, 0}};
    bool m_powerBarEnabled = false;
    double m_powerBarPercent = 100.0;
    bool m_promptResumeNextLoad = false;
    QString m_pendingResumePath;
    qint64 m_lastPositionSaveMs = 0;
    qint64 m_lastHardwareCheckMs = 0;
    qint64 m_lastEscapePressMs = 0;

    QString m_seekWheelMode = QStringLiteral("wheel");
    QString m_zoomWheelMode = QStringLiteral("alt-wheel");
    QString m_volumeWheelMode = QStringLiteral("ctrl-wheel");
    Qt::MouseButton m_panButton = Qt::MiddleButton;
    Qt::MouseButton m_doubleClickButton = Qt::LeftButton;
    bool m_doubleClickZones = true;
    int m_seekDurationSeconds = 60;
    QKeySequence m_volumeUpKey = QKeySequence(Qt::SHIFT | Qt::Key_V);
    QKeySequence m_volumeDownKey = QKeySequence(Qt::Key_V);
    QKeySequence m_muteKey = QKeySequence(Qt::Key_M);
    QKeySequence m_seekBackwardKey = QKeySequence(Qt::Key_Left);
    QKeySequence m_seekForwardKey = QKeySequence(Qt::Key_Right);
    QKeySequence m_loopAKey = QKeySequence(Qt::Key_A);
    QKeySequence m_loopBKey = QKeySequence(Qt::Key_B);
    QKeySequence m_loopClearKey = QKeySequence(Qt::Key_L);
    QKeySequence m_zoomInKey = QKeySequence(Qt::SHIFT | Qt::Key_Equal);
    QKeySequence m_zoomOutKey = QKeySequence(Qt::Key_Minus);
    QKeySequence m_zoomResetKey = QKeySequence(Qt::Key_Z);
    QKeySequence m_frameBackKey = QKeySequence(Qt::Key_Comma);
    QKeySequence m_frameForwardKey = QKeySequence(Qt::Key_Period);
    QKeySequence m_switchSubtitlesKey = QKeySequence(Qt::Key_S);
    QKeySequence m_switchAudioTrackKey = QKeySequence(Qt::Key_D);
    QKeySequence m_playNextKey = QKeySequence(Qt::ControlModifier | Qt::Key_Up);
    QKeySequence m_playPreviousKey = QKeySequence(Qt::ControlModifier | Qt::Key_Down);
    QKeySequence m_subtitlePosUpKey = QKeySequence(Qt::SHIFT | Qt::Key_Up);
    QKeySequence m_subtitlePosDownKey = QKeySequence(Qt::SHIFT | Qt::Key_Down);
    QKeySequence m_subtitleSizeUpKey = QKeySequence(Qt::SHIFT | Qt::Key_I);
    QKeySequence m_subtitleSizeDownKey = QKeySequence(Qt::Key_I);
    QKeySequence m_captureScreenshotKey = QKeySequence(Qt::Key_C);
    QKeySequence m_rotateVideoKey = QKeySequence(Qt::Key_R);
    QKeySequence m_speedUpKey = QKeySequence(Qt::AltModifier | Qt::Key_Up);
    QKeySequence m_speedDownKey = QKeySequence(Qt::AltModifier | Qt::Key_Down);
    QShortcut* m_speedUpShortcut = nullptr;
    QShortcut* m_resetSpeedShortcut = nullptr;
    QShortcut* m_speedDownShortcut = nullptr;
    double m_speedJump = 0.10;
    QKeySequence m_holdSpeedKey = QKeySequence(Qt::Key_2);
    bool m_holdSpeedActive = false;
    double m_holdSpeedPrevious = 1.0;
    int m_holdSpeedKeyCode = Qt::Key_unknown;
    int m_saturation = 0;
    int m_brightness = 0;
    int m_contrast = 0;
    int m_cropWidth = 1280;
    int m_cropHeight = 720;
    int m_cropXPercent = 500;
    int m_cropYPercent = 500;
    bool m_cropEnabled = false;
    QTimer m_fullscreenHideTimer;
    QTimer m_fullscreenTitleBarHideTimer;
    bool m_wasMaximizedBeforeFullscreen = false;
    QTimer m_cursorHideTimer;
    QTimer m_toastTimer;
    QTimer m_playbackOsdTimer;
    bool m_showVolumeOsd = true;
    bool m_showSeekOsd = true;
    bool m_seekOsdActive = false;
    int m_seekOsdTotalSeconds = 0;
    bool m_playlistWasVisibleBeforeFullscreen = false;
    int m_lastPlaylistHighlightIndex = -2;
    int m_lastPausedState = -1;
    int m_lastMutedState = -1;
    QString m_lastHardwareDecoder;
};