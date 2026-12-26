#include "MainWindow.h"

#include <QAbstractItemView>
#include <QAction>
#include <QCloseEvent>
#include <QCheckBox>
#include <QCoreApplication>
#include <QDesktopServices>
#include <QApplication>
#include <QCursor>
#include <QComboBox>
#include <QDir>
#include <QDateTime>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDockWidget>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QFileDialog>
#include <QFileInfo>
#include <QFontDatabase>
#include <QFormLayout>
#include <QFrame>
#include <QGuiApplication>
#include <QIcon>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QKeySequenceEdit>
#include <QLabel>
#include <QListWidget>
#include <QListWidgetItem>
#include <QMenu>
#include <QMessageBox>
#include <QMimeData>
#include <QMouseEvent>
#include <QNativeGestureEvent>
#include <QPushButton>
#include <QProgressBar>
#include <QPainter>
#include <QGradient>
#include <QPainterPath>
#include <QPaintEvent>
#include <QPixmap>
#include <QRegularExpression>
#include <QFile>
#include <QProcess>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QStandardPaths>
#include <QSysInfo>
#include <QStyle>
#include <QTextStream>
#include <QToolButton>
#include <QStyleOptionSlider>
#include <QUrl>
#include <QVersionNumber>
#include <QSettings>
#include <QScreen>
#include <QScrollArea>
#include <QSignalBlocker>
#include <QSizePolicy>
#include <QShortcut>
#include <QSlider>
#include <QSpinBox>
#include <QVBoxLayout>
#include <QWheelEvent>
#include <QWidgetAction>
#include <QWidget>

#include "MpvNodeUtils.h"
#include "AudioExporter.h"
#include "RuntimeLogger.h"
#include "PlaybackPositionManager.h"
#include "PlaylistController.h"
#include "VideoTransformer.h"
#include "TrackController.h"
#include "PlaybackInhibitor.h"
#include "DiagnosticReporter.h"
#include "DisplayController.h"
#include "ScreenshotController.h"
#include "ControlSettings.h"
#include "GamepadController.h"
#ifdef Q_OS_LINUX
#include "MprisController.h"
#endif

#include <algorithm>
#include <cmath>
#include <clocale>
#include <cstdint>

#include <mpv/client.h>

#ifdef Q_OS_WIN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif


namespace {
constexpr uint64_t kEqualizerRemoveCommandId = 0x5245584551000001ULL;
constexpr uint64_t kEqualizerAddCommandId = 0x5245584551000002ULL;
constexpr uint64_t kBrightnessBoostCommandId = 0x5245584551000003ULL;

const QStringList kMediaExtensions = {
    QStringLiteral("mp4"), QStringLiteral("mkv"), QStringLiteral("webm"),
    QStringLiteral("avi"), QStringLiteral("mov"), QStringLiteral("m4v"),
    QStringLiteral("ts"), QStringLiteral("m2ts"), QStringLiteral("flv"),
    QStringLiteral("wmv"), QStringLiteral("mpg"), QStringLiteral("mpeg"),
    QStringLiteral("3gp"), QStringLiteral("ogv"), QStringLiteral("mp3"),
    QStringLiteral("flac"), QStringLiteral("m4a"), QStringLiteral("aac"),
    QStringLiteral("opus"), QStringLiteral("wav")
};

// Prefer FFmpeg shipped beside REX Player, then fall back to the system PATH.
QString findFfmpegExecutable() {
    const QDir appDir(QCoreApplication::applicationDirPath());
    const QStringList bundledNames = {
        QStringLiteral("ffmpeg.exe"),
        QStringLiteral("ffmpeg")
    };
    for (const QString& name : bundledNames) {
        const QFileInfo candidate(appDir.filePath(name));
        if (candidate.isFile())
            return candidate.absoluteFilePath();
    }

    QString executable = QStandardPaths::findExecutable(QStringLiteral("ffmpeg.exe"));
    if (executable.isEmpty())
        executable = QStandardPaths::findExecutable(QStringLiteral("ffmpeg"));
    return executable;
}

bool isMediaFile(const QFileInfo& info) {
    return info.isFile() && kMediaExtensions.contains(info.suffix().toLower());
}

// A lightweight, scalable vintage acoustic-guitar illustration for Audio Mode.
// It is painted directly with Qt so no external image plugin or runtime asset is needed.
class VintageGuitarArtwork final : public QWidget {
public:
    explicit VintageGuitarArtwork(QWidget* parent = nullptr) : QWidget(parent) {
        setMinimumSize(190, 190);
        setMaximumSize(250, 250);
        setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Preferred);
        setAttribute(Qt::WA_TransparentForMouseEvents);
    }

    QSize sizeHint() const override { return QSize(230, 230); }

protected:
    void paintEvent(QPaintEvent*) override {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing, true);
        const qreal scale = std::min(width() / 230.0, height() / 230.0);
        painter.translate((width() - 230.0 * scale) / 2.0,
                          (height() - 230.0 * scale) / 2.0);
        painter.scale(scale, scale);

        // Soft shadow gives the instrument a little depth against the dark panel.
        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor(0, 0, 0, 95));
        painter.drawEllipse(QRectF(48, 197, 136, 17));

        QPainterPath body;
        body.moveTo(115, 105);
        body.cubicTo(91, 87, 61, 93, 53, 121);
        body.cubicTo(42, 158, 62, 199, 91, 211);
        body.cubicTo(106, 217, 115, 207, 120, 199);
        body.cubicTo(125, 207, 134, 217, 149, 211);
        body.cubicTo(178, 199, 198, 158, 187, 121);
        body.cubicTo(179, 93, 149, 87, 125, 105);
        body.closeSubpath();

        QLinearGradient wood(52, 96, 188, 212);
        wood.setColorAt(0.0, QColor("#f2c27b"));
        wood.setColorAt(0.38, QColor("#b96e32"));
        wood.setColorAt(0.72, QColor("#8a451f"));
        wood.setColorAt(1.0, QColor("#e4a65b"));
        painter.setBrush(wood);
        painter.setPen(QPen(QColor("#4b2819"), 3));
        painter.drawPath(body);

        QPainterPath innerRim;
        innerRim.moveTo(115, 111);
        innerRim.cubicTo(94, 96, 68, 101, 61, 126);
        innerRim.cubicTo(52, 158, 69, 191, 94, 202);
        innerRim.cubicTo(108, 208, 115, 196, 120, 189);
        innerRim.cubicTo(125, 196, 132, 208, 146, 202);
        innerRim.cubicTo(171, 191, 188, 158, 179, 126);
        innerRim.cubicTo(172, 101, 146, 96, 125, 111);
        painter.setBrush(Qt::NoBrush);
        painter.setPen(QPen(QColor("#f6d49a"), 2.2));
        painter.drawPath(innerRim);

        // Neck and headstock.
        QPainterPath neck;
        neck.moveTo(108, 24);
        neck.lineTo(132, 24);
        neck.lineTo(133, 151);
        neck.lineTo(107, 151);
        neck.closeSubpath();
        QLinearGradient neckWood(106, 20, 134, 150);
        neckWood.setColorAt(0.0, QColor("#6c3c26"));
        neckWood.setColorAt(0.5, QColor("#3b241b"));
        neckWood.setColorAt(1.0, QColor("#8a5734"));
        painter.setBrush(neckWood);
        painter.setPen(QPen(QColor("#291a14"), 2));
        painter.drawPath(neck);

        QPainterPath head;
        head.moveTo(108, 29);
        head.lineTo(104, 13);
        head.quadTo(103, 6, 111, 5);
        head.lineTo(129, 5);
        head.quadTo(137, 6, 136, 13);
        head.lineTo(132, 29);
        head.closeSubpath();
        painter.setBrush(QColor("#5b3020"));
        painter.setPen(QPen(QColor("#291a14"), 2));
        painter.drawPath(head);

        // Sound hole and decorative rosette.
        painter.setBrush(QColor("#2b1711"));
        painter.setPen(QPen(QColor("#f1c27c"), 3));
        painter.drawEllipse(QPointF(120, 151), 18, 18);
        painter.setPen(QPen(QColor("#d99b55"), 1.2));
        painter.drawEllipse(QPointF(120, 151), 22, 22);
        painter.setPen(QPen(QColor("#130e0b"), 1));
        painter.drawEllipse(QPointF(120, 151), 13, 13);

        // Bridge.
        painter.setPen(QPen(QColor("#3c2116"), 2));
        painter.setBrush(QColor("#4b2a1c"));
        painter.drawRoundedRect(QRectF(105, 177, 30, 7), 2, 2);
        painter.setPen(QPen(QColor("#e9c98e"), 1));

        // Frets, strings, and tuning pegs.
        painter.setPen(QPen(QColor("#c9a16b"), 1.1));
        for (int y = 38; y <= 137; y += 11)
            painter.drawLine(108, y, 132, y);
        painter.setPen(QPen(QColor("#ead9b7"), 0.75));
        for (int x = 114; x <= 126; x += 2)
            painter.drawLine(x, 18, x, 181);
        painter.setPen(QPen(QColor("#d6c4a2"), 1.4));
        for (int y : {9, 15, 22}) {
            painter.drawLine(105, y, 99, y - 2);
            painter.drawLine(135, y, 141, y - 2);
        }
        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor("#d8c6a6"));
        for (int y : {7, 14, 21}) {
            painter.drawEllipse(QPointF(98, y - 2), 3, 3);
            painter.drawEllipse(QPointF(142, y - 2), 3, 3);
        }

        // Small amber highlight on the upper bout.
        QRadialGradient glint(83, 122, 40);
        glint.setColorAt(0.0, QColor(255, 226, 171, 95));
        glint.setColorAt(1.0, QColor(255, 226, 171, 0));
        painter.setBrush(glint);
        painter.drawEllipse(QRectF(55, 98, 70, 65));
    }
};

bool wheelModeMatches(const QString& mode, Qt::KeyboardModifiers modifiers) {
    if (mode == QStringLiteral("wheel")) return modifiers == Qt::NoModifier;
    if (mode == QStringLiteral("shift-wheel")) return modifiers == Qt::ShiftModifier;
    if (mode == QStringLiteral("alt-wheel")) return modifiers == Qt::AltModifier;
    if (mode == QStringLiteral("ctrl-wheel")) return modifiers == Qt::ControlModifier;
    return false;
}

void addWheelModes(QComboBox* combo) {
    combo->addItem(QStringLiteral("Mouse wheel"), QStringLiteral("wheel"));
    combo->addItem(QStringLiteral("Shift + wheel"), QStringLiteral("shift-wheel"));
    combo->addItem(QStringLiteral("Alt + wheel"), QStringLiteral("alt-wheel"));
    combo->addItem(QStringLiteral("Ctrl + wheel"), QStringLiteral("ctrl-wheel"));
    combo->addItem(QStringLiteral("Disabled"), QStringLiteral("off"));
}

void selectData(QComboBox* combo, const QVariant& value) {
    const int index = combo->findData(value);
    if (index >= 0) combo->setCurrentIndex(index);
}

enum class MainPanelIcon {
    Fullscreen, Headphones, VideoMode, Open, Hardware, Cut, SaveAudio, Speed, Equalizer, Previous, SeekBack,
    Play, Pause, SeekForward, Next, Tracks, Playlist, Menu, Controls, Loop, Shuffle, Display,
    Capture, Rotate, Crop, FlipH, FlipV, About, More, Speaker, MutedSpeaker
};

QIcon makeMainPanelIcon(MainPanelIcon icon, const QColor& iconColor = QColor("#ffffff")) {
    QPixmap pixmap(24, 24);
    pixmap.fill(Qt::transparent);
    QPainter p(&pixmap);
    p.setRenderHint(QPainter::Antialiasing, true);
    const QPen pen(QColor("#ffffff"), 2.0, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
    p.setPen(pen);
    p.setBrush(QColor("#ffffff"));

    switch (icon) {
    case MainPanelIcon::Fullscreen:
        p.drawLine(4, 9, 4, 4); p.drawLine(4, 4, 9, 4);
        p.drawLine(15, 4, 20, 4); p.drawLine(20, 4, 20, 9);
        p.drawLine(4, 15, 4, 20); p.drawLine(4, 20, 9, 20);
        p.drawLine(15, 20, 20, 20); p.drawLine(20, 20, 20, 15);
        break;
    case MainPanelIcon::Headphones:
        p.setBrush(Qt::NoBrush); p.drawArc(QRectF(3, 3, 18, 18), 0, 180 * 16);
        p.drawRoundedRect(2, 11, 5, 8, 2, 2); p.drawRoundedRect(17, 11, 5, 8, 2, 2);
        p.drawLine(19, 19, 16, 21); break;
    case MainPanelIcon::VideoMode:
        p.setBrush(Qt::NoBrush); p.drawRoundedRect(2, 5, 20, 14, 2, 2);
        p.drawPolygon(QPolygonF{QPointF(9,8),QPointF(16,12),QPointF(9,16)}); break;
    case MainPanelIcon::Open:
        p.setPen(Qt::NoPen); p.drawRoundedRect(3, 6, 18, 14, 2, 2);
        p.setBrush(QColor("#222222")); p.drawRect(5, 10, 14, 8);
        p.setBrush(QColor("#ffffff")); p.drawRect(4, 5, 7, 3); p.drawRect(9, 7, 9, 3);
        break;
    case MainPanelIcon::Hardware:
        p.setBrush(Qt::NoBrush); p.drawRoundedRect(6, 6, 12, 12, 2, 2);
        for (int x : {9, 12, 15}) { p.drawLine(x, 2, x, 6); p.drawLine(x, 18, x, 22); }
        for (int y : {9, 12, 15}) { p.drawLine(2, y, 6, y); p.drawLine(18, y, 22, y); }
        break;
    case MainPanelIcon::Cut:
        p.drawEllipse(QPointF(6, 6), 2.3, 2.3); p.drawEllipse(QPointF(6, 18), 2.3, 2.3);
        p.drawLine(8, 7.5, 20, 3); p.drawLine(8, 16.5, 20, 21);
        p.drawLine(12, 10, 20, 21); p.drawLine(12, 14, 20, 3);
        break;
    case MainPanelIcon::SaveAudio:
        p.setPen(Qt::NoPen); p.drawPolygon(QPolygonF{QPointF(3,9),QPointF(7,9),QPointF(12,5),QPointF(12,19),QPointF(7,15),QPointF(3,15)});
        p.setPen(pen); p.setBrush(Qt::NoBrush); p.drawLine(16, 9, 16, 15); p.drawLine(13.5, 12.5, 16, 15); p.drawLine(18.5, 12.5, 16, 15);
        break;
    case MainPanelIcon::Speed:
        p.drawArc(4, 4, 16, 16, 0, 180 * 16); p.drawLine(12, 12, 17, 8); p.setPen(Qt::NoPen); p.drawEllipse(QPointF(12, 16), 1.5, 1.5);
        break;
    case MainPanelIcon::Equalizer:
        p.setPen(pen); p.drawLine(5, 5, 5, 19); p.drawLine(10, 5, 10, 19); p.drawLine(15, 5, 15, 19); p.drawLine(20, 5, 20, 19);
        p.setPen(Qt::NoPen); p.setBrush(QColor("#ffffff"));
        p.drawRect(3, 8, 4, 3); p.drawRect(8, 13, 4, 3); p.drawRect(13, 7, 4, 3); p.drawRect(18, 15, 4, 3);
        break;
    case MainPanelIcon::Previous:
        p.setPen(Qt::NoPen); p.drawRect(4, 5, 2, 14); p.drawPolygon(QPolygonF{QPointF(19,6),QPointF(9,12),QPointF(19,18)});
        break;
    case MainPanelIcon::SeekBack:
        p.setPen(pen);
        p.setBrush(Qt::NoBrush);
        p.drawEllipse(QRectF(2.5, 2.5, 19, 19));
        p.setFont(QFont(QStringLiteral("Sans"), 7, QFont::Bold));
        p.drawText(QRect(2, 2, 20, 20), Qt::AlignCenter, QStringLiteral("-10"));
        break;
    case MainPanelIcon::Play:
        p.setPen(Qt::NoPen); p.drawPolygon(QPolygonF{QPointF(7,4),QPointF(19,12),QPointF(7,20)}); break;
    case MainPanelIcon::Pause:
        p.setPen(Qt::NoPen); p.drawRect(6,4,4,16); p.drawRect(14,4,4,16); break;
    case MainPanelIcon::SeekForward:
        p.setPen(pen);
        p.setBrush(Qt::NoBrush);
        p.drawEllipse(QRectF(2.5, 2.5, 19, 19));
        p.setFont(QFont(QStringLiteral("Sans"), 7, QFont::Bold));
        p.drawText(QRect(2, 2, 20, 20), Qt::AlignCenter, QStringLiteral("+10"));
        break;
    case MainPanelIcon::Next:
        p.setPen(Qt::NoPen); p.drawRect(18,5,2,14); p.drawPolygon(QPolygonF{QPointF(5,6),QPointF(15,12),QPointF(5,18)}); break;
    case MainPanelIcon::Tracks:
        // 1. Setup drawing style matching the context
        p.setPen(pen);
        p.setBrush(Qt::NoBrush);

// 2. Draw the '1' / upward arrow figure on the left
        p.drawLine(1, 13, 5, 5);   // Diagonal line pointing up-right
        p.drawLine(5, 5, 5, 21);   // Vertical baseline

// 3. Draw the card / document outline on the right
        p.drawLine(8, 8, 22, 5);   // Top edge (slight downward perspective)
        p.drawLine(22, 5, 24, 18); // Right vertical edge
        p.drawLine(24, 18, 9, 21); // Bottom edge
        p.drawLine(9, 21, 8, 8);   // Left vertical edge

// 4. Draw the horizontal text/detail lines inside the document
        p.drawLine(11, 11, 19, 9);  // Upper line
        p.drawLine(12, 15, 20, 13); // Lower line

// 5. Draw the solid circle badge at the bottom-left corner
        p.setBrush(pen.color());           // Fill brush matching line color
        p.drawEllipse(6, 17, 6, 6);        // Solid circular node (X, Y, Width, Height)
        break;
    case MainPanelIcon::Playlist:
        p.setPen(pen); p.drawLine(4,6,14,6); p.drawLine(4,12,14,12); p.drawLine(4,18,10,18); p.setPen(Qt::NoPen); p.drawPolygon(QPolygonF{QPointF(16,15),QPointF(22,18),QPointF(16,21)}); break;
    case MainPanelIcon::Menu:
        p.setPen(Qt::NoPen); p.drawRect(4,5,16,2); p.drawRect(4,11,16,2); p.drawRect(4,17,16,2); break;
    case MainPanelIcon::Controls:
        // Compact gear, drawn with the same white vector strokes as the other controls.
        p.save();
        p.translate(12, 12);
        p.setPen(Qt::NoPen);
        p.setBrush(iconColor);
        for (int tooth = 0; tooth < 8; ++tooth) {
            p.save();
            p.rotate(tooth * 45.0);
            p.drawRoundedRect(QRectF(-1.6, -10.5, 3.2, 5.0), 0.8, 0.8);
            p.restore();
        }
        p.setPen(QPen(iconColor, 1.8));
        p.setBrush(Qt::NoBrush);
        p.drawEllipse(QPointF(0, 0), 7.2, 7.2);
        p.drawEllipse(QPointF(0, 0), 3.0, 3.0);
        p.restore();
        break;
    case MainPanelIcon::Loop:
        p.setPen(pen); p.setBrush(Qt::NoBrush);
        p.drawArc(QRectF(3, 4, 18, 16), 35 * 16, 285 * 16);
        p.drawPolygon(QPolygonF{QPointF(17, 3), QPointF(22, 5), QPointF(18, 9)});
        break;
    case MainPanelIcon::Shuffle:
        p.setPen(pen); p.setBrush(Qt::NoBrush);
        p.drawLine(4, 6, 8, 6); p.drawLine(8, 6, 16, 18); p.drawLine(16, 18, 21, 18);
        p.drawLine(4, 18, 8, 18); p.drawLine(8, 18, 16, 6); p.drawLine(16, 6, 21, 6);
        p.drawLine(17, 3, 21, 6); p.drawLine(17, 9, 21, 6);
        p.drawLine(17, 15, 21, 18); p.drawLine(17, 21, 21, 18);
        break;
    case MainPanelIcon::Display:
        p.setBrush(Qt::NoBrush); p.drawRoundedRect(3,4,18,14,2,2); p.drawLine(8,21,16,21); p.drawLine(12,18,12,21); break;
    case MainPanelIcon::Capture:
        p.setBrush(Qt::NoBrush); p.drawRect(4,7,16,12); p.drawRect(9,5,6,2); p.drawEllipse(QPointF(12,13),3.5,3.5); break;
    case MainPanelIcon::Rotate:
        p.setBrush(Qt::NoBrush); p.drawArc(4,5,16,16,45*16,260*16); p.setBrush(QColor("#ffffff")); p.setPen(Qt::NoPen); p.drawPolygon(QPolygonF{QPointF(5,4),QPointF(5,10),QPointF(10,7)}); break;
    case MainPanelIcon::Crop:
        // Classic crop corners: overlapping right-angle guides, matching the reference icon.
        p.setPen(pen);
        p.setBrush(Qt::NoBrush);
        p.drawLine(4, 3, 4, 18);
        p.drawLine(4, 18, 19, 18);
        p.drawLine(0, 7, 15, 7);
        p.drawLine(15, 7, 15, 22);
        p.drawLine(4, 7, 15, 18);
        break;
    case MainPanelIcon::FlipH:
        p.setPen(pen); p.setBrush(Qt::NoBrush); p.drawRect(4,5,16,14); p.drawLine(12,3,12,21); p.setPen(Qt::NoPen); p.drawPolygon(QPolygonF{QPointF(9,9),QPointF(4,12),QPointF(9,15)}); p.drawPolygon(QPolygonF{QPointF(15,9),QPointF(20,12),QPointF(15,15)}); break;
    case MainPanelIcon::FlipV:
        p.setPen(pen); p.setBrush(Qt::NoBrush); p.drawRect(5,4,14,16); p.drawLine(3,12,21,12); p.setPen(Qt::NoPen); p.drawPolygon(QPolygonF{QPointF(9,9),QPointF(12,4),QPointF(15,9)}); p.drawPolygon(QPolygonF{QPointF(9,15),QPointF(12,20),QPointF(15,15)}); break;
    case MainPanelIcon::About:
        p.setPen(pen); p.setBrush(Qt::NoBrush); p.drawEllipse(QPointF(12,12),9,9); p.setPen(Qt::NoPen); p.setBrush(QColor("#ffffff")); p.drawRect(11,10,2,7); p.drawRect(11,7,2,2); break;
    case MainPanelIcon::More:
        p.setPen(Qt::NoPen); p.setBrush(QColor("#ffffff"));
        p.drawEllipse(QPointF(12,5),2.1,2.1);
        p.drawEllipse(QPointF(12,12),2.1,2.1);
        p.drawEllipse(QPointF(12,19),2.1,2.1);
        break;
    case MainPanelIcon::Speaker:
        p.setPen(Qt::NoPen); p.setBrush(QColor("#ffffff"));
        p.drawPolygon(QPolygonF{QPointF(3,9),QPointF(7,9),QPointF(13,4),QPointF(13,20),QPointF(7,15),QPointF(3,15)});
        p.setPen(pen); p.setBrush(Qt::NoBrush);
        p.drawArc(10,6,10,12,-55*16,110*16);
        p.drawArc(10,2,14,20,-55*16,110*16);
        break;
    case MainPanelIcon::MutedSpeaker:
        p.setPen(Qt::NoPen); p.setBrush(QColor("#ffffff"));
        p.drawPolygon(QPolygonF{QPointF(3,9),QPointF(7,9),QPointF(13,4),QPointF(13,20),QPointF(7,15),QPointF(3,15)});
        p.setPen(pen); p.setBrush(Qt::NoBrush);
        p.drawLine(16,8,22,16); p.drawLine(22,8,16,16);
        break;
    }
    return QIcon(pixmap);
}

QString mainPanelTextForIcon(MainPanelIcon icon) {
    switch (icon) {
    case MainPanelIcon::Fullscreen: return QStringLiteral("⛶");
    case MainPanelIcon::Headphones: return QStringLiteral("Audio");
    case MainPanelIcon::VideoMode: return QStringLiteral("Video");
    case MainPanelIcon::Open: return QStringLiteral("Open");
    case MainPanelIcon::Hardware: return QStringLiteral("SW");
    case MainPanelIcon::Cut: return QStringLiteral("AB Cut");
    case MainPanelIcon::SaveAudio: return QStringLiteral("Save Audio");
    case MainPanelIcon::Speed: return QStringLiteral("Speed");
    case MainPanelIcon::Equalizer: return QStringLiteral("Equalizer");
    case MainPanelIcon::Previous: return QStringLiteral("|«");
    case MainPanelIcon::SeekBack: return QStringLiteral("−10s");
    case MainPanelIcon::Play: return QStringLiteral("▶");
    case MainPanelIcon::Pause: return QStringLiteral("Ⅱ");
    case MainPanelIcon::SeekForward: return QStringLiteral("+10s");
    case MainPanelIcon::Next: return QStringLiteral("»|");
    case MainPanelIcon::Tracks: return QStringLiteral("Tracks");
    case MainPanelIcon::Playlist: return QStringLiteral("Playlist");
    case MainPanelIcon::Menu: return QStringLiteral("☰");
    case MainPanelIcon::Controls: return QStringLiteral("Controls");
    case MainPanelIcon::Loop: return QStringLiteral("Loop");
    case MainPanelIcon::Shuffle: return QStringLiteral("Shuffle");
    case MainPanelIcon::Display: return QStringLiteral("Display");
    case MainPanelIcon::Capture: return QStringLiteral("Capture");
    case MainPanelIcon::Rotate: return QStringLiteral("Rotate");
    case MainPanelIcon::Crop: return QStringLiteral("Crop");
    case MainPanelIcon::FlipH: return QStringLiteral("Flip H");
    case MainPanelIcon::FlipV: return QStringLiteral("Flip V");
    case MainPanelIcon::About: return QStringLiteral("About");
    case MainPanelIcon::More: return QStringLiteral("Info");
    case MainPanelIcon::Speaker: return QStringLiteral("Volume");
    case MainPanelIcon::MutedSpeaker: return QStringLiteral("Muted");
    }
    return QString();
}

void setMainPanelButtonIcon(QPushButton* button, MainPanelIcon icon, const QString& tooltip) {
    if (!button) return;
    button->setProperty("main-panel-button", true);
    button->setProperty("main-panel-icon", static_cast<int>(icon));
    button->setProperty("main-panel-text", mainPanelTextForIcon(icon));
    button->setText(QString());
    button->setIcon(makeMainPanelIcon(icon, icon == MainPanelIcon::Controls ? QColor("#22c55e") : QColor("#ffffff")));
    button->setIconSize(QSize(20, 20));
    button->setFixedSize(34, 30);
    button->setToolTip(tooltip);
    button->setAccessibleName(tooltip);
}
}

MainWindow::MainWindow(const QString& mediaPath, QWidget* parent)
    : QMainWindow(parent) {
    m_defaultApplicationFont = QApplication::font();
    setWindowTitle(QStringLiteral("REX Player"));
    resize(1200, 760);
    setAcceptDrops(true);
    setFocusPolicy(Qt::StrongFocus);
    m_controlSettings = new ControlSettings;
    loadControlSettings();
    m_playlistController = new PlaylistController();
    buildUi();
    m_gamepadController = new GamepadController(this);
    connect(m_gamepadController, &GamepadController::actionTriggered, this, [this](const QString& action) {
        if (m_runtimeLogger)
            m_runtimeLogger->append(QStringLiteral("GAMEPAD: action triggered=%1").arg(action));
        if (action == "play_pause") togglePause();
        else if (action == "stop") stopPlayback();
        else if (action == "previous") playPrevious();
        else if (action == "next") playNext();
        else if (action == "seek_back") seekBackward();
        else if (action == "seek_forward") seekForward();
        else if (action == "volume_up") volumeUp();
        else if (action == "volume_down") volumeDown();
        else if (action == "mute") toggleMute();
        else if (action == "fullscreen") toggleFullscreen();
        else if (action == "playlist") togglePlaylist();
        else if (action == "screenshot") captureScreenshot();
        else if (action == "frame_back") stepFrame(false);
        else if (action == "frame_forward") stepFrame(true);
        else if (action == "speed_up") increasePlaybackSpeed();
        else if (action == "speed_down") decreasePlaybackSpeed();
        else if (action == "reset_speed") { setPropertyDouble("speed", 1.0); showPlaybackOsd(QStringLiteral("Speed 1.00x")); if (m_runtimeLogger) m_runtimeLogger->append(QStringLiteral("PLAYBACK SPEED: reset to 1.00x (gamepad)")); }
        else if (action == "subtitles") cycleSubtitles();
        else if (action == "audio_track") cycleAudioTrack();
        else if (action == "loop_start") setAbLoopStart();
        else if (action == "loop_end") setAbLoopEnd();
        else if (action == "loop_clear") clearAbLoop();
        else if (action == "zoom_in") adjustVideoZoom(0.1);
        else if (action == "zoom_out") adjustVideoZoom(-0.1);
        else if (action == "zoom_reset") resetVideoTransform();
        else if (action == "rotate") rotateVideo90();
        else if (action == "subtitle_up") increaseSubtitlePosition();
        else if (action == "subtitle_down") decreaseSubtitlePosition();
        else if (action == "subtitle_size_up") increaseSubtitleSize();
        else if (action == "subtitle_size_down") decreaseSubtitleSize();
        else if (action == "equalizer") showEqualizerDialog();
        else if (action == "controls") showControlsDialog();
        else if (action == "flip_horizontal") toggleFlipHorizontal();
        else if (action == "flip_vertical") toggleFlipVertical();
        else if (action == "display") showDisplayDialog();
        else if (action == "crop") showCropDialog();
        else if (action == "video_info") toggleControls();
        else if (action == "exit") close();
    }, Qt::QueuedConnection);
    connect(m_gamepadController, &GamepadController::deviceChanged, this, [this](const QString& name) {
        if (m_runtimeLogger) m_runtimeLogger->append(QStringLiteral("GAMEPAD: %1").arg(name));
    });

    m_speedUpShortcut = new QShortcut(m_speedUpKey, this);
    m_speedUpShortcut->setContext(Qt::WindowShortcut);
    connect(m_speedUpShortcut, &QShortcut::activated, this, &MainWindow::increasePlaybackSpeed);

    m_speedDownShortcut = new QShortcut(m_speedDownKey, this);
    m_speedDownShortcut->setContext(Qt::WindowShortcut);
    connect(m_speedDownShortcut, &QShortcut::activated, this, &MainWindow::decreasePlaybackSpeed);

    m_resetSpeedShortcut = new QShortcut(QKeySequence(Qt::Key_1), this);
    m_resetSpeedShortcut->setContext(Qt::WindowShortcut);
    m_resetSpeedShortcut->setAutoRepeat(false);
    connect(m_resetSpeedShortcut, &QShortcut::activated, this, [this] {
        setPropertyDouble("speed", 1.0);
        showPlaybackOsd(QStringLiteral("Speed 1.00x"));
        if (m_runtimeLogger) m_runtimeLogger->append(QStringLiteral("PLAYBACK SPEED: reset to 1.00x (shortcut 1)"));
    });

    qApp->installEventFilter(this);

    m_toastTimer.setSingleShot(true);
    connect(&m_toastTimer, &QTimer::timeout, this, [this] {
        if (m_toastLabel) m_toastLabel->hide();
    });
    m_playbackOsdTimer.setSingleShot(true);
    connect(&m_playbackOsdTimer, &QTimer::timeout, this, [this] {
        if (m_playbackOsdLabel) m_playbackOsdLabel->hide();
        m_seekOsdActive = false;
        m_seekOsdTotalSeconds = 0;
    });

    m_runtimeLogger = new RuntimeLogger(this);
    m_playbackPositions = new PlaybackPositionManager(this);
    m_audioExporter = new AudioExporter(this);
    connect(m_audioExporter, &AudioExporter::logMessage,
            m_runtimeLogger, &RuntimeLogger::append);
    connect(m_audioExporter, &AudioExporter::finished, this,
            [this](bool success, const QString& output, const QString& errorMessage,
                   const QString& stderrText, const QString&, int, QProcess::ExitStatus) {
        if (success) {
            showToast(QStringLiteral("Audio Saved"));
            showError(QStringLiteral("REX Player — Audio saved: %1")
                          .arg(QFileInfo(output).fileName()));
            QMessageBox::information(
                this, QStringLiteral("Save Audio"),
                QStringLiteral("Audio track saved successfully:\n%1").arg(output));
        } else {
            showError(QStringLiteral("REX Player — Audio save failed"));
            const QString details = !stderrText.isEmpty() ? stderrText : errorMessage;
            QMessageBox::warning(
                this, QStringLiteral("Save Audio"),
                QStringLiteral("Could not save the selected audio track.\n\n%1")
                    .arg(details.isEmpty()
                             ? QStringLiteral("FFmpeg returned an error.")
                             : details));
            if (!output.isEmpty()) QFile::remove(output);
        }
        if (m_saveAudioButton) m_saveAudioButton->setEnabled(true);

    });

    auto* enterFullscreenShortcut = new QShortcut(QKeySequence(Qt::Key_Return), this);
    enterFullscreenShortcut->setContext(Qt::WindowShortcut);
    connect(enterFullscreenShortcut, &QShortcut::activated, this, &MainWindow::toggleFullscreen);
    auto* keypadEnterFullscreenShortcut = new QShortcut(QKeySequence(Qt::Key_Enter), this);
    keypadEnterFullscreenShortcut->setContext(Qt::WindowShortcut);
    connect(keypadEnterFullscreenShortcut, &QShortcut::activated, this, &MainWindow::toggleFullscreen);

    m_fullscreenHideTimer.setSingleShot(true);
    m_fullscreenTitleBarHideTimer.setSingleShot(true);
    m_fullscreenTitleBarHideTimer.setInterval(900);
    connect(&m_fullscreenTitleBarHideTimer, &QTimer::timeout, this, [this] {
        if (!isFullScreen() || !m_fullscreenTitleBar || !m_rootWidget) {
            if (m_fullscreenTitleBar) m_fullscreenTitleBar->hide();
            return;
        }
        const QPoint cursorPos = m_rootWidget->mapFromGlobal(QCursor::pos());
        const QRect titleArea(0, 0, m_rootWidget->width(), m_fullscreenTitleBar->height());
        if (titleArea.contains(cursorPos)) m_fullscreenTitleBarHideTimer.start(500);
        else m_fullscreenTitleBar->hide();
    });
    m_fullscreenHideTimer.setInterval(2500);
    connect(&m_fullscreenHideTimer, &QTimer::timeout, this, [this] {
        if (!isFullScreen() || !m_videoWidget) return;

        // Keep the fullscreen control panel visible while the mouse pointer
        // is still visible. It may hide only after the cursor is hidden.
        if (m_videoWidget->cursor().shape() == Qt::BlankCursor) {
            setControlsVisible(false);
        } else {
            m_fullscreenHideTimer.start(500);
        }
    });

    m_cursorHideTimer.setSingleShot(true);
    m_cursorHideTimer.setInterval(5000);
    connect(&m_cursorHideTimer, &QTimer::timeout, this, [this] {
        if (!m_videoWidget) return;
        const QPoint cursorPos = QCursor::pos();
        const QRect videoRect(m_videoWidget->mapToGlobal(QPoint(0, 0)), m_videoWidget->size());
        if (videoRect.contains(cursorPos)) m_videoWidget->setCursor(Qt::BlankCursor);
    });

    connect(this, &MainWindow::mpvWakeup, this, &MainWindow::pumpMpvEvents, Qt::QueuedConnection);

    if (!initializeMpv()) return;

#ifdef Q_OS_LINUX
    // Publish the standard MPRIS interface so GNOME/KDE media-key services
    // can forward wired/Bluetooth earphone Play/Pause buttons even while
    // another application has focus.
    m_mprisController = new MprisController(
        [this] { togglePause(); },
        [this] { playNext(); },
        [this] { playPrevious(); },
        [this] { stopPlayback(); },
        [this] {
            if (!m_mpv) return QStringLiteral("Stopped");
            int idle = 0;
            if (mpv_get_property(m_mpv, "idle-active", MPV_FORMAT_FLAG, &idle) >= 0 && idle)
                return QStringLiteral("Stopped");
            int paused = 0;
            if (mpv_get_property(m_mpv, "pause", MPV_FORMAT_FLAG, &paused) >= 0 && paused)
                return QStringLiteral("Paused");
            return QStringLiteral("Playing");
        },
        this);
    if (m_runtimeLogger)
        m_runtimeLogger->append(QStringLiteral("MEDIA KEYS: Linux MPRIS integration initialized"));
#endif

    // m_mpv must exist before VideoTransformer captures the handle.
    m_videoTransformer = new VideoTransformer(m_mpv, m_runtimeLogger, this);

    m_trackController = new TrackController(m_mpv, m_runtimeLogger, this);

    m_playbackInhibitor = new PlaybackInhibitor(m_runtimeLogger, this);

    m_diagnosticReporter = new DiagnosticReporter(m_mpv, m_runtimeLogger, m_playlistController, this);
    m_diagnosticReporter->setControlStateProvider([this] { return diagnosticControlState(); });

    // Coalesce rapid slider movements so the video filter is rebuilt only
    // after the user pauses briefly, rather than once for every mouse event.
    m_brightnessBoostTimer.setSingleShot(true);
    m_brightnessBoostTimer.setInterval(120);
    connect(&m_brightnessBoostTimer, &QTimer::timeout,
            this, &MainWindow::applyBrightnessBoost);

    m_displayController = new DisplayController(
        this, &m_saturation, &m_brightness, &m_contrast, &m_brightnessBoost,
        [this](const char* property, double value) {
            // The original Brightness control remains the native mpv VO property.
            // Boost Brightness is a separate FFmpeg video-filter stage.
            setPropertyDouble(property, value);
        },
        [this](int value) {
            m_brightnessBoost = std::clamp(value, 100, 500);
            m_brightnessBoostTimer.start();
        }, this);
    connect(m_displayController, &DisplayController::logMessage,
            m_runtimeLogger, &RuntimeLogger::append);
    m_screenshotController = new ScreenshotController(m_mpv, this);
    connect(m_screenshotController, &ScreenshotController::errorMessage,
            this, &MainWindow::showError);
    connect(m_screenshotController, &ScreenshotController::successMessage,
            this, [this](const QString& message, const QString&) { showToast(message); });
    connect(m_screenshotController, &ScreenshotController::logMessage,
            m_runtimeLogger, &RuntimeLogger::append);

    // Keep the UI responsive without polling libmpv too aggressively.
    // Position/time display at 2 Hz is sufficient and avoids unnecessary
    // synchronous libmpv property queries during playback.
    m_uiTimer.setInterval(500);
    connect(&m_uiTimer, &QTimer::timeout, this, &MainWindow::updatePlaybackUi);
    m_uiTimer.start();
    applyControlFocusPolicy();

    if (!mediaPath.isEmpty()) loadFile(mediaPath);
}

MainWindow::~MainWindow() {
    m_uiTimer.stop();
    updatePlaybackInhibit(false);
    m_videoTransformer = nullptr;
    m_playbackInhibitor = nullptr;
    delete m_playlistController;
    m_playlistController = nullptr;
    delete m_controlSettings;
    m_controlSettings = nullptr;
    if (m_mpv) {
        // The wakeup callback may originate from an mpv worker thread. Unregister
        // it before destroying the client handle so no callback can target this
        // QObject after its lifetime ends.
        mpv_set_wakeup_callback(m_mpv, nullptr, nullptr);
        mpv_terminate_destroy(m_mpv);
        m_mpv = nullptr;
    }
}

void MainWindow::buildUi() {
    auto* root = new QWidget(this);
    m_rootWidget = root;
    root->setObjectName(QStringLiteral("root"));
    root->setStyleSheet(QStringLiteral("QWidget#root{background:#000;}"));

    m_toastLabel = new QLabel(root);
    m_toastLabel->setObjectName(QStringLiteral("toastLabel"));
    m_toastLabel->setAlignment(Qt::AlignCenter);
    m_toastLabel->setStyleSheet(QStringLiteral(
        "QLabel#toastLabel{background:#222;color:#fff;border:1px solid #555;"
        "border-radius:6px;padding:7px 14px;font-weight:600;}"));
    m_toastLabel->setAttribute(Qt::WA_TransparentForMouseEvents);
    m_toastLabel->hide();

    m_playbackOsdLabel = new QLabel(root);
    m_playbackOsdLabel->setObjectName(QStringLiteral("playbackOsdLabel"));
    m_playbackOsdLabel->setAlignment(Qt::AlignCenter);
    m_playbackOsdLabel->setFont(QApplication::font());
    m_playbackOsdLabel->setStyleSheet(QStringLiteral(
        "QLabel#playbackOsdLabel{background:rgba(48,48,48,225);color:#00ff66;"
        "border:0;border-radius:22px;padding:7px 18px;}"));
    m_playbackOsdLabel->setAttribute(Qt::WA_TransparentForMouseEvents);
    m_playbackOsdLabel->hide();
    auto* layout = new QVBoxLayout(root);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);

    m_videoWidget = new QWidget(root);
    m_videoWidget->setAttribute(Qt::WA_NativeWindow);
    m_videoWidget->setFocusPolicy(Qt::StrongFocus);
    m_videoWidget->setMouseTracking(true);
    m_videoWidget->setAttribute(Qt::WA_AcceptTouchEvents);
    m_videoWidget->setStyleSheet(QStringLiteral("background:#000;"));
    m_videoWidget->setMinimumSize(320, 180);
    m_videoWidget->installEventFilter(this);
    layout->addWidget(m_videoWidget, 1);

    m_audioModeWidget = new QFrame(root);
    m_audioModeWidget->setObjectName(QStringLiteral("audioModeWidget"));
    m_audioModeWidget->setMinimumSize(320, 180);
    m_audioModeWidget->setStyleSheet(QStringLiteral(
        "QFrame#audioModeWidget{background:qlineargradient(x1:0,y1:0,x2:1,y2:1,stop:0 #25212a,stop:0.55 #171a24,stop:1 #101820);}"
        "QLabel{color:#f4f0e8;border:0;}"));
    auto* audioLayout = new QVBoxLayout(m_audioModeWidget);
    audioLayout->setContentsMargins(28, 22, 28, 22);
    audioLayout->setSpacing(9);
    audioLayout->addStretch(1);

    auto* guitarArtwork = new VintageGuitarArtwork(m_audioModeWidget);
    guitarArtwork->setObjectName(QStringLiteral("audioModeGuitarArtwork"));
    audioLayout->addWidget(guitarArtwork, 0, Qt::AlignHCenter);

    m_audioTitleLabel = new QLabel(QStringLiteral("REX Player"), m_audioModeWidget);
    m_audioTitleLabel->setAlignment(Qt::AlignCenter);
    m_audioTitleLabel->setWordWrap(true);
    m_audioTitleLabel->setStyleSheet(QStringLiteral("font-size:24px;font-weight:700;color:#f5e8d2;"));
    audioLayout->addWidget(m_audioTitleLabel);

    m_audioClockLabel = new QLabel(QStringLiteral("00:00 / 00:00"), m_audioModeWidget);
    m_audioClockLabel->setObjectName(QStringLiteral("audioModeClockLabel"));
    m_audioClockLabel->setAlignment(Qt::AlignCenter);
    m_audioClockLabel->setStyleSheet(QStringLiteral(
        "font-size:30px;font-weight:800;color:#ffd43b;letter-spacing:1px;"));
    audioLayout->addWidget(m_audioClockLabel);

    m_audioDetailsLabel = new QLabel(QStringLiteral("Audio playback"), m_audioModeWidget);
    m_audioDetailsLabel->setAlignment(Qt::AlignCenter);
    m_audioDetailsLabel->setWordWrap(true);
    m_audioDetailsLabel->setStyleSheet(QStringLiteral("color:#c7b9a6;font-size:13px;"));
    audioLayout->addWidget(m_audioDetailsLabel);
    audioLayout->addStretch(1);
    layout->addWidget(m_audioModeWidget, 1);
    m_audioModeWidget->hide();

    // Fullscreen title-bar overlay: it sits above the video without taking
    // space from the playback viewport.
    m_fullscreenTitleBar = new QWidget(root);
    m_fullscreenTitleBar->setObjectName(QStringLiteral("fullscreenTitleBar"));
    m_fullscreenTitleBar->setMouseTracking(true);
    m_fullscreenTitleBar->setFixedHeight(42);
    m_fullscreenTitleBar->setStyleSheet(QStringLiteral(
        "QWidget#fullscreenTitleBar{background:rgba(20,20,20,225);}"
        "QLabel{color:#f2f2f2;font-weight:600;padding-left:12px;}"
        "QToolButton{color:#f2f2f2;background:transparent;border:0;"
        "font-size:17px;min-width:42px;min-height:32px;}"
        "QToolButton:hover{background:#444;border-radius:4px;}"
        "QToolButton#fullscreenCloseButton{font-size:28px;padding:0;}"
        "QToolButton#fullscreenCloseButton:hover{background:#c42b1c;}"));
    auto* titleBarLayout = new QHBoxLayout(m_fullscreenTitleBar);
    titleBarLayout->setContentsMargins(8, 4, 8, 4);
    titleBarLayout->setSpacing(4);

    m_fullscreenTitleLabel = new QLabel(windowTitle(), m_fullscreenTitleBar);
    m_fullscreenTitleBar->installEventFilter(this);
    m_fullscreenTitleLabel->setMouseTracking(true);
    m_fullscreenTitleLabel->installEventFilter(this);
    connect(this, &QWidget::windowTitleChanged,
            m_fullscreenTitleLabel, &QLabel::setText);
    titleBarLayout->addWidget(m_fullscreenTitleLabel, 1);

    m_fullscreenMinimizeButton = new QToolButton(m_fullscreenTitleBar);
    m_fullscreenMinimizeButton->setText(QStringLiteral("—"));
    m_fullscreenMinimizeButton->setToolTip(QStringLiteral("Minimize"));
    m_fullscreenMinimizeButton->setAutoRaise(true);
    m_fullscreenMinimizeButton->setMouseTracking(true);
    m_fullscreenMinimizeButton->installEventFilter(this);
    connect(m_fullscreenMinimizeButton, &QToolButton::clicked,
            this, &QWidget::showMinimized);
    titleBarLayout->addWidget(m_fullscreenMinimizeButton);

    m_fullscreenRestoreButton = new QToolButton(m_fullscreenTitleBar);
    m_fullscreenRestoreButton->setText(QStringLiteral("□"));
    m_fullscreenRestoreButton->setToolTip(QStringLiteral("Restore window"));
    m_fullscreenRestoreButton->setAutoRaise(true);
    m_fullscreenRestoreButton->setMouseTracking(true);
    m_fullscreenRestoreButton->installEventFilter(this);
    connect(m_fullscreenRestoreButton, &QToolButton::clicked,
            this, &MainWindow::toggleFullscreen);
    titleBarLayout->addWidget(m_fullscreenRestoreButton);

    m_fullscreenCloseButton = new QToolButton(m_fullscreenTitleBar);
    m_fullscreenCloseButton->setObjectName(QStringLiteral("fullscreenCloseButton"));
    m_fullscreenCloseButton->setText(QStringLiteral("×"));
    // Keep the existing 42x32 hit target; enlarge only the close glyph.
    m_fullscreenCloseButton->setFixedSize(42, 32);
    m_fullscreenCloseButton->setToolTip(QStringLiteral("Close"));
    m_fullscreenCloseButton->setAutoRaise(true);
    m_fullscreenCloseButton->setMouseTracking(true);
    m_fullscreenCloseButton->installEventFilter(this);
    connect(m_fullscreenCloseButton, &QToolButton::clicked,
            this, &QWidget::close);
    titleBarLayout->addWidget(m_fullscreenCloseButton);

    m_fullscreenTitleBar->setGeometry(0, 0, root->width(), 42);
    m_fullscreenTitleBar->hide();

    m_controls = new QWidget(root);
    m_controls->setObjectName(QStringLiteral("controls"));
    m_controls->setStyleSheet(QStringLiteral(
        "QWidget#controls{background:#171717;color:#eee;}"
        "QPushButton{background:transparent;color:#eee;border:0;padding:4px 6px;}"
        "QPushButton:hover{background:#303030;border-radius:5px;}"
        "QSlider::groove:horizontal{height:4px;background:#555;border-radius:2px;}"
        "QSlider::handle:horizontal{width:12px;margin:-4px 0;border-radius:6px;background:#ddd;}"
        "QLabel{color:#ddd;}"));
    m_controls->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    auto* controlsLayout = new QVBoxLayout(m_controls);
    controlsLayout->setContentsMargins(8, 5, 8, 6);
    controlsLayout->setSpacing(3);

    auto* progressRow = new QHBoxLayout();
    progressRow->setContentsMargins(0, 0, 0, 0);
    progressRow->setSpacing(6);

    m_currentTimeLabel = new QLabel(QStringLiteral("00:00"), m_controls);
    m_currentTimeLabel->setFixedWidth(64);
    m_currentTimeLabel->setProperty("audio-mode-visible", false);
    m_currentTimeLabel->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Preferred);
    m_currentTimeLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    progressRow->addWidget(m_currentTimeLabel);

    m_seekSlider = new QSlider(Qt::Horizontal, m_controls);
    m_seekSlider->setRange(0, 1000);
    m_seekSlider->setProperty("audio-mode-visible", true);
    m_seekSlider->setTracking(false);
    m_seekSlider->installEventFilter(this);
    connect(m_seekSlider, &QSlider::sliderPressed, this, [this] { m_seeking = true; });
    connect(m_seekSlider, &QSlider::sliderReleased, this, [this] {
        m_seeking = false;
        seekTo(m_seekSlider->value());
    });
    progressRow->addWidget(m_seekSlider, 1);

    m_progressTimeLabel = new QLabel(QStringLiteral("00:00"), m_controls);
    m_progressTimeLabel->setFixedWidth(64);
    m_progressTimeLabel->setProperty("audio-mode-visible", false);
    m_progressTimeLabel->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Preferred);
    m_progressTimeLabel->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    m_progressTimeLabel->setToolTip(QStringLiteral("Click to switch between total and remaining time"));
    m_progressTimeLabel->setCursor(Qt::PointingHandCursor);
    m_progressTimeLabel->installEventFilter(this);
    progressRow->addWidget(m_progressTimeLabel);
    progressRow->setAlignment(Qt::AlignVCenter);
    controlsLayout->addLayout(progressRow);

    // Main-panel controls normally take keyboard focus when clicked. Install the event filter on\n    // focusable descendants so we can optionally return keyboard focus to the video shortly\n    // after the mouse action has completed.\n    // Two control rows matching the reference layout exactly.
    // Row 1: fullscreen/open/decoder/A-B, playback cluster, volume/tracks/playlist/menu.
    // Row 2: settings/capture/transforms on the left and About on the right.
    auto* row1 = new QHBoxLayout();
    row1->setContentsMargins(0, 0, 0, 0);
    row1->setSpacing(10);

    auto* fullscreenButton = new QPushButton(m_controls);
    setMainPanelButtonIcon(fullscreenButton, MainPanelIcon::Fullscreen, QStringLiteral("Fullscreen"));
    fullscreenButton->setToolTip(QStringLiteral("Toggle fullscreen"));
    fullscreenButton->setFixedWidth(32);
    connect(fullscreenButton, &QPushButton::clicked, this, &MainWindow::toggleFullscreen);
    row1->addWidget(fullscreenButton);

    auto* open = new QPushButton(m_controls);
    setMainPanelButtonIcon(open, MainPanelIcon::Open, QStringLiteral("Open media"));
    connect(open, &QPushButton::clicked, this, &MainWindow::openFile);
    row1->addWidget(open);

    m_hwButton = new QPushButton(m_controls);
    setMainPanelButtonIcon(m_hwButton, MainPanelIcon::Hardware, QStringLiteral("Toggle hardware/software decoding"));
    m_hwButton->setToolTip(QStringLiteral("Software decoding. Click to enable hardware decoding when supported."));
    connect(m_hwButton, &QPushButton::clicked, this, &MainWindow::toggleHardwareDecoding);
    row1->addWidget(m_hwButton);

    m_abLoopLabel = new QLabel(QStringLiteral("AB Off"), m_controls);
    m_abLoopLabel->setToolTip(QStringLiteral("A: set loop start, B: set loop end, L: clear loop"));
    row1->addWidget(m_abLoopLabel);

    m_cutAbButton = new QPushButton(m_controls);
    setMainPanelButtonIcon(m_cutAbButton, MainPanelIcon::Cut, QStringLiteral("Cut A-B selection"));
    m_cutAbButton->setProperty("audio-mode-visible", true);
    m_cutAbButton->setToolTip(QStringLiteral("Cut the current A-B selection with FFmpeg without re-encoding"));
    connect(m_cutAbButton, &QPushButton::clicked, this, &MainWindow::cutAbSelection);
    row1->addWidget(m_cutAbButton);

    m_saveAudioButton = new QPushButton(m_controls);
    setMainPanelButtonIcon(m_saveAudioButton, MainPanelIcon::SaveAudio, QStringLiteral("Save selected audio track"));
    m_saveAudioButton->setProperty("audio-mode-visible", true);
    m_saveAudioButton->setToolTip(QStringLiteral("Save the selected audio track"));
    connect(m_saveAudioButton, &QPushButton::clicked, this, &MainWindow::saveSelectedAudioTrack);
    row1->addWidget(m_saveAudioButton);
    
    m_speedButton = new QPushButton(m_controls);
    setMainPanelButtonIcon(m_speedButton, MainPanelIcon::Speed, QStringLiteral("Change playback speed"));
    m_speedButton->setToolTip(QStringLiteral("Change playback speed"));
    connect(m_speedButton, &QPushButton::clicked, this, &MainWindow::showSpeedMenu);
    row1->addWidget(m_speedButton);

    m_timeLabel = new QLabel(QStringLiteral("00:00 / 00:00"), m_controls);
    m_timeLabel->setToolTip(QStringLiteral("Click to switch between elapsed / total and elapsed / remaining time"));
    m_timeLabel->setCursor(Qt::PointingHandCursor);
    m_timeLabel->installEventFilter(this);
    row1->addWidget(m_timeLabel);

    row1->addStretch(1);

    m_previousButton = new QPushButton(m_controls);
    setMainPanelButtonIcon(m_previousButton, MainPanelIcon::Previous, QStringLiteral("Previous"));
    m_previousButton->setProperty("audio-mode-visible", true);
    m_previousButton->setToolTip(QStringLiteral("Previous item"));
    m_previousButton->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
    connect(m_previousButton, &QPushButton::clicked, this, &MainWindow::playPrevious);
    row1->addWidget(m_previousButton);

    m_seekBackButton = new QPushButton(m_controls);
    setMainPanelButtonIcon(m_seekBackButton, MainPanelIcon::SeekBack, QStringLiteral("Seek backward"));
    m_seekBackButton->setProperty("audio-mode-visible", true);
    m_seekBackButton->setToolTip(QStringLiteral("Seek backward 10 seconds"));
    connect(m_seekBackButton, &QPushButton::clicked, this, [this] {
        const char* args[] = {"seek", "-10", "relative", "exact", nullptr};
        command(args);
        if (m_showSeekOsd) showSeekPlaybackOsd(-10);
    });
    row1->addWidget(m_seekBackButton);

    m_playButton = new QPushButton(m_controls);
    setMainPanelButtonIcon(m_playButton, MainPanelIcon::Play, QStringLiteral("Play / Pause"));
    m_playButton->setProperty("audio-mode-visible", true);
    m_playButton->setToolTip(QStringLiteral("Play / pause"));
    connect(m_playButton, &QPushButton::clicked, this, &MainWindow::togglePause);
    row1->addWidget(m_playButton);

    m_seekForwardButton = new QPushButton(m_controls);
    setMainPanelButtonIcon(m_seekForwardButton, MainPanelIcon::SeekForward, QStringLiteral("Seek forward"));
    m_seekForwardButton->setProperty("audio-mode-visible", true);
    m_seekForwardButton->setToolTip(QStringLiteral("Seek forward 10 seconds"));
    connect(m_seekForwardButton, &QPushButton::clicked, this, [this] {
        const char* args[] = {"seek", "10", "relative", "exact", nullptr};
        command(args);
        if (m_showSeekOsd) showSeekPlaybackOsd(10);
    });
    row1->addWidget(m_seekForwardButton);

    m_nextButton = new QPushButton(m_controls);
    setMainPanelButtonIcon(m_nextButton, MainPanelIcon::Next, QStringLiteral("Next"));
    m_nextButton->setProperty("audio-mode-visible", true);
    m_nextButton->setToolTip(QStringLiteral("Next item"));
    m_nextButton->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
    connect(m_nextButton, &QPushButton::clicked, this, &MainWindow::playNext);
    row1->addWidget(m_nextButton);

    row1->addStretch(1);

    m_volumeMuteButton = new QPushButton(QStringLiteral("Volume"), m_controls);
    m_volumeMuteButton->setToolTip(QStringLiteral("Mute playback"));
    m_volumeMuteButton->setFlat(true);
    m_volumeMuteButton->setCursor(Qt::PointingHandCursor);
    connect(m_volumeMuteButton, &QPushButton::clicked, this, &MainWindow::toggleMute);
    row1->addWidget(m_volumeMuteButton);
    m_volumeSlider = new QSlider(Qt::Horizontal, m_controls);
    m_volumeSlider->setRange(0, 100);
    m_volumeSlider->setValue(60);
    m_volumeSlider->setFixedWidth(100);
    connect(m_volumeSlider, &QSlider::valueChanged, this, &MainWindow::setVolume);
    row1->addWidget(m_volumeSlider);

    auto* tracks = new QPushButton(m_controls);
    setMainPanelButtonIcon(tracks, MainPanelIcon::Tracks, QStringLiteral("Audio, subtitle and video tracks"));
    tracks->setToolTip(QStringLiteral("Select audio and subtitle tracks"));
    connect(tracks, &QPushButton::clicked, this, &MainWindow::showTracksMenu);
    row1->addWidget(tracks);

    m_cropButton = new QPushButton(m_controls);
    setMainPanelButtonIcon(m_cropButton, MainPanelIcon::Crop, QStringLiteral("Crop"));
    m_cropButton->setCheckable(true);
    m_cropButton->setToolTip(QStringLiteral("Crop video: click to enable/disable; right-click to adjust"));
    connect(m_cropButton, &QPushButton::clicked, this, [this](bool enabled) {
        m_cropEnabled = enabled;
        if (enabled) showCropDialog(); else clearVideoCrop();
    });
    m_cropButton->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(m_cropButton, &QPushButton::customContextMenuRequested, this, [this](const QPoint&) { showCropDialog(); });
    auto* playlistButton = new QPushButton(m_controls);
    setMainPanelButtonIcon(playlistButton, MainPanelIcon::Playlist, QStringLiteral("Playlist"));
    playlistButton->setToolTip(QStringLiteral("Show playlist"));
    playlistButton->setProperty("audio-mode-visible", true);
    connect(playlistButton, &QPushButton::clicked, this, [this, playlistButton] {
        if (!m_audioModeActive) {
            togglePlaylist();
            return;
        }
        QMenu menu(this);
        auto* playlistList = new QListWidget(&menu);
        playlistList->setSelectionMode(QAbstractItemView::SingleSelection);
        playlistList->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        playlistList->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
        playlistList->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
        playlistList->setFixedSize(280, 240);
        playlistList->setUniformItemSizes(true);
        if (!m_playlist || m_playlist->count() == 0) {
            auto* emptyItem = new QListWidgetItem(QStringLiteral("Playlist is empty"), playlistList);
            emptyItem->setFlags(Qt::NoItemFlags);
        } else {
            const int current = m_playlistController ? m_playlistController->currentIndex() : -1;
            for (int i = 0; i < m_playlist->count(); ++i) {
                QListWidgetItem* item = m_playlist->item(i);
                const QString path = item ? item->data(Qt::UserRole).toString() : QString();
                QString label = QFileInfo(path).fileName();
                if (label.isEmpty()) label = QStringLiteral("Item %1").arg(i + 1);
                auto* entry = new QListWidgetItem(label, playlistList);
                entry->setData(Qt::UserRole, i);
                entry->setToolTip(path);
                entry->setFlags(entry->flags() | Qt::ItemIsUserCheckable);
                entry->setCheckState(i == current ? Qt::Checked : Qt::Unchecked);
                if (i == current) playlistList->setCurrentItem(entry);
            }
            connect(playlistList, &QListWidget::itemClicked, this, [this, &menu](QListWidgetItem* entry) {
                if (!entry || !m_playlist) return;
                const int index = entry->data(Qt::UserRole).toInt();
                m_playlist->setCurrentRow(index);
                playlistActivated();
                menu.close();
            });
        }
        auto* listAction = new QWidgetAction(&menu);
        listAction->setDefaultWidget(playlistList);
        menu.addAction(listAction);
        menu.exec(playlistButton->mapToGlobal(QPoint(0, playlistButton->height())));
    });
    row1->addWidget(playlistButton);

    auto* menu = new QPushButton(m_controls);
    setMainPanelButtonIcon(menu, MainPanelIcon::More, QStringLiteral("Info"));
    menu->setToolTip(QStringLiteral("Show media information"));
    menu->setProperty("audio-mode-visible", true);
    connect(menu, &QPushButton::clicked, this, &MainWindow::toggleControls);
    row1->addWidget(menu);

    auto* row2 = new QHBoxLayout();
    row2->setObjectName(QStringLiteral("mainPanelRow2"));
    row2->setContentsMargins(0, 0, 0, 0);
    row2->setSpacing(8);

    m_audioModeButton = new QPushButton(m_controls);
    setMainPanelButtonIcon(m_audioModeButton, MainPanelIcon::Headphones, QStringLiteral("Audio mode"));
    m_audioModeButton->setProperty("audio-mode-visible", true);
    m_audioModeButton->setProperty("main-panel-text", QStringLiteral("Music Mode"));
    if (!m_mainPanelIcons) m_audioModeButton->setText(QStringLiteral("Music Mode"));
    m_audioModeButton->setToolTip(QStringLiteral("Switch to Music Mode"));
    m_audioModeButton->setFixedSize(34, 26);
    connect(m_audioModeButton, &QPushButton::clicked, this, &MainWindow::toggleAudioMode);
    row2->addWidget(m_audioModeButton);

    // Keep the Audio Mode volume controls immediately beside the mode switch.
    m_audioModeVolumeMuteButton = new QPushButton(QStringLiteral("Volume"), m_controls);
    m_audioModeVolumeMuteButton->setObjectName(QStringLiteral("audioModeMuteButton"));
    m_audioModeVolumeMuteButton->setProperty("audio-mode-visible", true);
    m_audioModeVolumeMuteButton->setToolTip(QStringLiteral("Mute playback"));
    m_audioModeVolumeMuteButton->setFlat(true);
    m_audioModeVolumeMuteButton->setCursor(Qt::PointingHandCursor);
    m_audioModeVolumeMuteButton->setVisible(false);
    connect(m_audioModeVolumeMuteButton, &QPushButton::clicked, this, &MainWindow::toggleMute);
    row2->addWidget(m_audioModeVolumeMuteButton);

    m_audioModeVolumeSlider = new QSlider(Qt::Horizontal, m_controls);
    m_audioModeVolumeSlider->setObjectName(QStringLiteral("audioModeVolumeSlider"));
    m_audioModeVolumeSlider->setProperty("audio-mode-visible", true);
    m_audioModeVolumeSlider->setRange(0, 100);
    m_audioModeVolumeSlider->setValue(60);
    m_audioModeVolumeSlider->setFixedWidth(140);
    m_audioModeVolumeSlider->setVisible(false);
    connect(m_audioModeVolumeSlider, &QSlider::valueChanged, this, &MainWindow::setVolume);
    row2->addWidget(m_audioModeVolumeSlider);

    auto* controlsButton = new QPushButton(m_controls);
    setMainPanelButtonIcon(controlsButton, MainPanelIcon::Controls, QStringLiteral("Controls settings"));
    controlsButton->setToolTip(QStringLiteral("Customize mouse and keyboard controls"));
    controlsButton->setProperty("audio-mode-visible", true);
    controlsButton->setStyleSheet(QStringLiteral("QPushButton{color:#22c55e;}"));
    connect(controlsButton, &QPushButton::clicked, this, &MainWindow::showControlsDialog);

    auto* displayButton = new QPushButton(m_controls);
    setMainPanelButtonIcon(displayButton, MainPanelIcon::Display, QStringLiteral("Display settings"));
    displayButton->setToolTip(QStringLiteral("Adjust brightness, contrast and saturation"));
    connect(displayButton, &QPushButton::clicked, this, &MainWindow::showDisplayDialog);
    row2->addWidget(displayButton);

    auto* captureButton = new QPushButton(m_controls);
    setMainPanelButtonIcon(captureButton, MainPanelIcon::Capture, QStringLiteral("Capture screenshot"));
    captureButton->setToolTip(QStringLiteral("Save the current video frame as a screenshot"));
    connect(captureButton, &QPushButton::clicked, this, &MainWindow::captureScreenshot);
    row2->addWidget(captureButton);

    auto* rotateButton = new QPushButton(m_controls);
    setMainPanelButtonIcon(rotateButton, MainPanelIcon::Rotate, QStringLiteral("Rotate video 90° clockwise"));
    rotateButton->setToolTip(QStringLiteral("Rotate video 90° clockwise"));
    connect(rotateButton, &QPushButton::clicked, this, &MainWindow::rotateVideo90);
    row2->addWidget(rotateButton);

    row2->addWidget(m_cropButton);

    m_cutProgressBar = new QProgressBar(m_controls);
    m_cutProgressBar->setObjectName(QStringLiteral("abCutProgressBar"));
    m_cutProgressBar->setRange(0, 100);
    m_cutProgressBar->setValue(0);
    m_cutProgressBar->setTextVisible(false);
    m_cutProgressBar->setFixedSize(90, 8);
    m_cutProgressBar->setVisible(false);
    m_cutProgressBar->setToolTip(QStringLiteral("A-B cut progress and estimated time remaining"));
    row2->addWidget(m_cutProgressBar);

    auto* flipHorizontalButton = new QPushButton(m_controls);
    setMainPanelButtonIcon(flipHorizontalButton, MainPanelIcon::FlipH, QStringLiteral("Flip horizontally"));
    flipHorizontalButton->setToolTip(QStringLiteral("Flip the video horizontally"));
    connect(flipHorizontalButton, &QPushButton::clicked, this, &MainWindow::toggleFlipHorizontal);
    row2->addWidget(flipHorizontalButton);

    auto* flipVerticalButton = new QPushButton(m_controls);
    setMainPanelButtonIcon(flipVerticalButton, MainPanelIcon::FlipV, QStringLiteral("Flip vertically"));
    flipVerticalButton->setToolTip(QStringLiteral("Flip the video vertically"));
    connect(flipVerticalButton, &QPushButton::clicked, this, &MainWindow::toggleFlipVertical);
    row2->addWidget(flipVerticalButton);



    // This expanding spacer pins the action group to the right in Video Mode.
    // It is hidden in Audio Mode so no stretch separates the mode/volume controls.
    auto* row2Spacer = new QWidget(m_controls);
    row2Spacer->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    // Keep the action group anchored at the right edge in both modes.
    // Audio Mode therefore has the switch/volume group on the left and
    // Loop/Shuffle/Equalizer/Controls on the right.
    row2Spacer->setProperty("audio-mode-visible", true);
    row2Spacer->setVisible(true);
    row2->addWidget(row2Spacer);

    auto* rightActionsLayout = new QHBoxLayout();
    rightActionsLayout->setContentsMargins(0, 0, 0, 0);
    rightActionsLayout->setSpacing(8);

    m_loopButton = new QPushButton(m_controls);
    setMainPanelButtonIcon(m_loopButton, MainPanelIcon::Loop, QStringLiteral("Loop current media"));
    m_loopButton->setProperty("audio-mode-visible", true);
    m_loopButton->setCheckable(true);
    m_loopButton->setToolTip(QStringLiteral("Loop the current video or audio only"));
    m_loopButton->setStyleSheet(QStringLiteral("QPushButton:checked{background-color:#14532d;border:1px solid #166534;border-radius:4px;}"));
    connect(m_loopButton, &QPushButton::toggled, this, [this](bool enabled) {
        m_loopEnabled = enabled;
        const char* argsOn[] = {"set", "loop-file", "inf", nullptr};
        const char* argsOff[] = {"set", "loop-file", "no", nullptr};
        command(enabled ? argsOn : argsOff);
    });
    rightActionsLayout->addWidget(m_loopButton);

    m_shuffleButton = new QPushButton(m_controls);
    setMainPanelButtonIcon(m_shuffleButton, MainPanelIcon::Shuffle, QStringLiteral("Shuffle playlist"));
    m_shuffleButton->setProperty("audio-mode-visible", true);
    m_shuffleButton->setCheckable(true);
    m_shuffleButton->setToolTip(QStringLiteral("Shuffle playlist"));
    m_shuffleButton->setStyleSheet(QStringLiteral("QPushButton:checked{background-color:#14532d;border:1px solid #166534;border-radius:4px;}"));
    connect(m_shuffleButton, &QPushButton::toggled, this, [this](bool enabled) {
        m_shuffleEnabled = enabled;
        if (m_playlistController) m_playlistController->setShuffle(enabled);
        m_runtimeLogger->append(QStringLiteral("PLAYLIST SHUFFLE: %1")
            .arg(enabled ? QStringLiteral("enabled") : QStringLiteral("disabled")));
    });
    rightActionsLayout->addWidget(m_shuffleButton);

    auto* equalizerButton = new QPushButton(m_controls);
    setMainPanelButtonIcon(equalizerButton, MainPanelIcon::Equalizer, QStringLiteral("5-band sound equalizer"));
    equalizerButton->setProperty("audio-mode-visible", true);
    equalizerButton->setToolTip(QStringLiteral("Open 5-band sound equalizer"));
    connect(equalizerButton, &QPushButton::clicked, this, &MainWindow::showEqualizerDialog);
    rightActionsLayout->addWidget(equalizerButton);

    auto* aboutButton = new QPushButton(m_controls);
    setMainPanelButtonIcon(aboutButton, MainPanelIcon::About, QStringLiteral("About REX Player"));
    aboutButton->setToolTip(QStringLiteral("About REX Player"));
    aboutButton->setProperty("audio-mode-visible", false);


    connect(aboutButton, &QPushButton::clicked, this, [this] {
        QDialog dialog(this);
        dialog.setWindowTitle(QStringLiteral("About REX Player"));
        dialog.setModal(true);
        dialog.resize(460, 230);

        auto* layout = new QVBoxLayout(&dialog);
        layout->setContentsMargins(20, 20, 20, 20);
        layout->setSpacing(12);

        auto* title = new QLabel(QStringLiteral("<b>REX Player v.%1</b>").arg(QCoreApplication::applicationVersion()), &dialog);
        title->setAlignment(Qt::AlignCenter);
        layout->addWidget(title);

        auto* description = new QLabel(QStringLiteral("A libmpv-based video player."), &dialog);
        description->setAlignment(Qt::AlignCenter);
        layout->addWidget(description);

        auto* checkButton = new QPushButton(QStringLiteral("Check for Updates"), &dialog);
        layout->addWidget(checkButton);

        auto* changelogButton = new QPushButton(QStringLiteral("View Changelog"), &dialog);
        layout->addWidget(changelogButton);

        connect(changelogButton, &QPushButton::clicked, &dialog, [this, &dialog] {
            QDialog changelogDialog(&dialog);
            changelogDialog.setWindowTitle(QStringLiteral("REX Player — Changelog"));
            changelogDialog.setModal(true);
            changelogDialog.resize(680, 600);

            auto* changelogLayout = new QVBoxLayout(&changelogDialog);
            changelogLayout->setContentsMargins(18, 18, 18, 18);
            changelogLayout->setSpacing(10);

            auto* heading = new QLabel(
                QStringLiteral("<b>REX Player Changelog</b><br>"
                               "<span style='color:#888;'>Current version: v.%1</span>")
                    .arg(QCoreApplication::applicationVersion()),
                &changelogDialog);
            heading->setTextFormat(Qt::RichText);
            heading->setWordWrap(true);
            changelogLayout->addWidget(heading);

            auto* scrollArea = new QScrollArea(&changelogDialog);
            scrollArea->setWidgetResizable(true);

            auto* content = new QLabel(&changelogDialog);
            content->setTextFormat(Qt::RichText);
            content->setWordWrap(true);
            content->setAlignment(Qt::AlignTop | Qt::AlignLeft);
            content->setText(QStringLiteral(
                "<h2>REX Player v.%1 — Current</h2>"
                "<p><b>New in v.9.0.2:</b></p>"
                "<ul>"
                "<li>🎮 <b>Configurable gamepad controls</b> with button, D-pad and stick mapping for playback, seeking, volume, subtitles, video transforms and display tools.</li>"
                "<li>🚪 <b>Gamepad Exit action</b> can be mapped to a controller button and closes REX Player cleanly.</li>"
                "<li>🔇 <b>Clickable volume mute control</b> beside the volume slider, with text and icon states that follow MPV's actual mute status.</li>"
                "<li>ℹ️ <b>Gamepad video-information action</b> for showing or hiding video information from a controller.</li>"
                "<li>🔊 <b>Optional on-video volume percentage</b> and <b>seek-duration overlays</b>, independently configurable in Control settings.</li>"
                "<li>⏩ <b>Cumulative seek overlay</b> adds repeated forward/backward seeks during the display interval.</li>"
                "<li>🎨 <b>Refined playback overlay</b> uses the application font, green text and a dark rounded background.</li>"
                "</ul>"
                "<h2>REX Player v7.0.1 — Previous release</h2>"
                "<p><b>Major features introduced or improved in v7.0.1:</b></p>"
                "<ul>"
                "<li>🎚️ <b>5-band Sound Equalizer</b> with independent frequency-band control.</li>"
                "<li>🔊 <b>Power Bar</b> volume boost up to 300%, with a warning before enabling boost above normal volume.</li>"
                "<li>⚡ <b>Playback speed controls</b> with a dedicated speed menu and configurable keyboard speed jumps.</li>"
                "<li>⌨️ <b>Speed shortcuts</b> can be customized, including the temporary <b>2× hold</b> control and <b>1</b> to reset speed to 1×.</li>"
                "<li>📋 <b>Playlist improvements</b> including double-click playback, item removal controls, and clearer current-item highlighting.</li>"
                "<li>▶️ <b>Playback resume improvements</b> with a remembered resume choice.</li>"
                "<li>💬 <b>Save confirmation toasts</b> for important save operations.</li>"
                "<li>🚀 <b>Playback performance improvements</b>: lighter UI polling, less synchronous disk work, reduced mpv logging overhead, and more efficient playlist/power-inhibitor updates.</li>"
                "<li>🪟 <b>Windows responsiveness improvements</b> for keyboard focus and temporary speed handling.</li>"
                "</ul>"

                "<h2>REX Player 3.5.0</h2>"
                "<p><b>Major features available in v3.5.0:</b></p>"
                "<ul>"
                "<li>⏩ Playback speed control and a scrollable speed menu.</li>"
                "<li>⌨️ Customizable speed shortcuts and configurable speed-jump amount.</li>"
                "<li>2️⃣ Temporary 2× playback-speed hold.</li>"
                "<li>📋 Playlist controls including save/open, autoplay, loop, current-item selection, and playlist management.</li>"
                "<li>🔤 Customizable subtitle shortcuts, subtitle size and subtitle position controls.</li>"
                "<li>🖱️ Cursor auto-hide and cursor-aware fullscreen controls.</li>"
                "<li>⏱️ Configurable playback timer position and elapsed/remaining-time display.</li>"
                "<li>📝 Runtime logging, diagnostic information, and Save Log reporting.</li>"
                "<li>💾 Playback-position persistence and resume support.</li>"
                "</ul>"

                "<h2>REX Player 3.1.2</h2>"
                "<p><b>v3 introduced the modern REX Player feature set, including:</b></p>"
                "<ul>"
                "<li>🔄 90° video rotation.</li>"
                "<li>↔️ Horizontal and vertical video flipping.</li>"
                "<li>🔍 Zoom and pan controls, including transform-aware A/B cutting.</li>"
                "<li>✂️ A/B cutting with FFmpeg stream copy.</li>"
                "<li>🎵 Save Audio for the selected audio track.</li>"
                "<li>⛶ Improved fullscreen controls and window sizing.</li>"
                "<li>🖥️ Hardware/software decoding control.</li>"
                "<li>🎨 Brightness, contrast and saturation controls.</li>"
                "<li>🎬 Screenshot capture and video/media information.</li>"
                "</ul>"

                "<h2>REX Player 2.1.0</h2>"
                "<p><b>Earlier major release features:</b></p>"
                "<ul>"
                "<li>🎬 Core libmpv-based video playback.</li>"
                "<li>📂 File, folder and drag-and-drop media loading.</li>"
                "<li>📋 Playlist playback with previous/next navigation.</li>"
                "<li>⏪/⏩ Seek controls and configurable seeking.</li>"
                "<li>🔊 Volume and mute controls.</li>"
                "<li>🔤 Subtitle track handling and subtitle controls.</li>"
                "<li>🖥️ Fullscreen playback and basic playback/display customization.</li>"
                "</ul>"

                "<h2>Earlier releases</h2>"
                "<p>REX Player's earlier versions established the core desktop player, "
                "libmpv integration, playlist playback, media controls, subtitles, "
                "fullscreen playback, and the foundation for the later REX Player feature set.</p>"

                "<p style='color:#888;'>"
                "The changelog is kept inside the application so users can review the "
                "current release and the feature history without opening a browser.</p>"));

            scrollArea->setWidget(content);
            changelogLayout->addWidget(scrollArea, 1);

            auto* closeChangelogButton = new QPushButton(QStringLiteral("Close"), &changelogDialog);
            closeChangelogButton->setDefault(true);
            changelogLayout->addWidget(closeChangelogButton);
            connect(closeChangelogButton, &QPushButton::clicked,
                    &changelogDialog, &QDialog::accept);

            changelogDialog.exec();
        });

        auto* closeButton = new QPushButton(QStringLiteral("Close"), &dialog);
        closeButton->setDefault(true);
        layout->addWidget(closeButton);
        connect(closeButton, &QPushButton::clicked, &dialog, &QDialog::accept);

        connect(checkButton, &QPushButton::clicked, &dialog, [this, &dialog, checkButton] {
            checkButton->setEnabled(false);
            checkButton->setText(QStringLiteral("Checking..."));

            auto* manager = new QNetworkAccessManager(&dialog);
            auto showVersionResult = [this](const QString& latestVersion, const QString& releaseUrl) {
                const QString currentVersion = QCoreApplication::applicationVersion().trimmed();
                const QVersionNumber current = QVersionNumber::fromString(currentVersion);
                const QVersionNumber latest = QVersionNumber::fromString(latestVersion);
                if (latest.isNull() || current.isNull()) {
                    QMessageBox::warning(this, QStringLiteral("Check for Updates"),
                                         QStringLiteral("Could not compare versions. Installed: %1; latest: %2.")
                                             .arg(currentVersion, latestVersion));
                    return;
                }
                if (latest > current) {
                    const QString link = releaseUrl.isEmpty()
                        ? QStringLiteral("https://github.com/ipSuman/MPV-LINUX/releases/latest")
                        : releaseUrl;
                    const QString message = QStringLiteral(
                        "<b>A newer version of REX Player is available.</b><br><br>"
                        "Installed version: %1<br>"
                        "Latest version: %2<br><br>"
                        "<a href=\"%3\">Open the current release</a>")
                        .arg(currentVersion, latestVersion, link);
                    QMessageBox box(QMessageBox::Information, QStringLiteral("Update Available"), message,
                                    QMessageBox::NoButton, this);
                    auto* openButton = box.addButton(QStringLiteral("Open Release"), QMessageBox::AcceptRole);
                    box.addButton(QMessageBox::Close);
                    box.setTextFormat(Qt::RichText);
                    box.exec();
                    if (box.clickedButton() == openButton)
                        QDesktopServices::openUrl(QUrl(link));
                } else {
                    QMessageBox::information(this, QStringLiteral("Check for Updates"),
                                             QStringLiteral("REX Player is up to date.\nInstalled version: %1")
                                                 .arg(currentVersion));
                }
            };

            auto checkLatestReleasePage = [this, manager, checkButton, showVersionResult] {
                QNetworkRequest pageRequest(QUrl(QStringLiteral(
                    "https://github.com/ipSuman/MPV-LINUX/releases/latest")));
                pageRequest.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("REX-Player"));
                pageRequest.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
                                         QNetworkRequest::NoLessSafeRedirectPolicy);
                auto* pageReply = manager->get(pageRequest);
                connect(pageReply, &QNetworkReply::finished, this,
                        [this, pageReply, checkButton, showVersionResult] {
                    checkButton->setEnabled(true);
                    checkButton->setText(QStringLiteral("Check for Updates"));
                    const QByteArray html = pageReply->readAll();
                    const QString finalUrl = pageReply->url().toString();
                    const QString networkError = pageReply->errorString();
                    pageReply->deleteLater();

                    QString tag = QRegularExpression(
                        QStringLiteral(R"(/releases/tag/(v\.?\d+(?:\.\d+)+))"),
                        QRegularExpression::CaseInsensitiveOption)
                        .match(finalUrl).captured(1);
                    if (tag.isEmpty()) {
                        const QString page = QString::fromUtf8(html);
                        auto match = QRegularExpression(
                            QStringLiteral(R"((?:Release|REX Player)[^<]{0,80}?(v\.?\d+(?:\.\d+)+))"),
                            QRegularExpression::CaseInsensitiveOption).match(page);
                        if (match.hasMatch())
                            tag = match.captured(1);
                    }
                    if (tag.isEmpty()) {
                        QMessageBox::warning(this, QStringLiteral("Check for Updates"),
                            QStringLiteral("Could not find the latest release information.\n"
                                           "Check your internet connection or visit the releases page:\n"
                                           "https://github.com/ipSuman/MPV-LINUX/releases\n\n%1")
                                .arg(networkError));
                        return;
                    }
                    if (tag.startsWith(QStringLiteral("v."), Qt::CaseInsensitive))
                        tag.remove(0, 2);
                    else if (tag.startsWith(QLatin1Char('v'), Qt::CaseInsensitive))
                        tag.remove(0, 1);
                    showVersionResult(tag, QStringLiteral("https://github.com/ipSuman/MPV-LINUX/releases/latest"));
                });
            };

            QNetworkRequest request(QUrl(QStringLiteral(
                "https://api.github.com/repos/ipSuman/MPV-LINUX/releases/latest")));
            request.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("REX-Player"));
            request.setRawHeader("Accept", "application/vnd.github+json");
            request.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
                                 QNetworkRequest::NoLessSafeRedirectPolicy);
            auto* reply = manager->get(request);

            connect(reply, &QNetworkReply::finished, &dialog,
                    [this, reply, checkButton, checkLatestReleasePage, showVersionResult] {
                if (reply->error() != QNetworkReply::NoError) {
                    reply->deleteLater();
                    // Some networks cannot resolve api.github.com even when github.com works.
                    checkLatestReleasePage();
                    return;
                }

                const QJsonDocument document = QJsonDocument::fromJson(reply->readAll());
                reply->deleteLater();
                if (!document.isObject()) {
                    checkLatestReleasePage();
                    return;
                }

                const QJsonObject release = document.object();
                QString latestVersion = release.value(QStringLiteral("tag_name")).toString().trimmed();
                if (latestVersion.startsWith(QStringLiteral("v."), Qt::CaseInsensitive))
                    latestVersion.remove(0, 2);
                else if (latestVersion.startsWith(QLatin1Char('v'), Qt::CaseInsensitive))
                    latestVersion.remove(0, 1);
                const QString releaseUrl = release.value(QStringLiteral("html_url")).toString().trimmed();
                if (latestVersion.isEmpty()) {
                    checkLatestReleasePage();
                    return;
                }
                checkButton->setEnabled(true);
                checkButton->setText(QStringLiteral("Check for Updates"));
                showVersionResult(latestVersion, releaseUrl);
            });
        });

        dialog.exec();
    });
    auto* aboutControlsLayout = new QHBoxLayout();
    aboutControlsLayout->setContentsMargins(0, 0, 0, 0);
    aboutControlsLayout->setSpacing(2);
    aboutControlsLayout->addWidget(aboutButton);
    aboutControlsLayout->addWidget(controlsButton);
    rightActionsLayout->addLayout(aboutControlsLayout);
    row2->addLayout(rightActionsLayout);

    row2->setContentsMargins(0, 0, 0, 0);
    controlsLayout->setContentsMargins(8, 5, 8, 6);

    controlsLayout->addLayout(row1);
    controlsLayout->addLayout(row2);

    applyMainPanelButtonMode();

    if (m_controls) {
        const auto controlWidgets = m_controls->findChildren<QWidget*>();
        for (QWidget* widget : controlWidgets) {
            if (widget && widget->focusPolicy() != Qt::NoFocus)
                widget->installEventFilter(this);
        }
    }

    // Keep the control bar in the root vertical layout so it stays at the
    // bottom of the window in normal mode.
    layout->addWidget(m_controls);

    setCentralWidget(root);

    // Playlist panel. Keep it as a real QDockWidget so the Playlist button
    // always has a concrete widget to show/hide.
    m_playlistDock = new QDockWidget(QStringLiteral("Playlist"), this);
    m_playlistDock->setObjectName(QStringLiteral("playlistDock"));
    m_playlistDock->setAllowedAreas(Qt::LeftDockWidgetArea | Qt::RightDockWidgetArea);
    m_playlistDock->setFeatures(QDockWidget::DockWidgetClosable |
                                QDockWidget::DockWidgetMovable);

    auto* playlistPanel = new QWidget(m_playlistDock);
    playlistPanel->setStyleSheet(QStringLiteral(
        "QWidget{background:#171717;color:#eee;}"
        "QListWidget{background:#111;color:#eee;border:0;}"
        "QPushButton{background:#252525;color:#eee;border:0;padding:6px 9px;}"
        "QPushButton:hover{background:#353535;border-radius:4px;}"));
    auto* playlistLayout = new QVBoxLayout(playlistPanel);
    playlistLayout->setContentsMargins(6, 6, 6, 6);
    playlistLayout->setSpacing(6);

    m_playlist = new QListWidget(playlistPanel);
    m_playlist->setSelectionMode(QAbstractItemView::SingleSelection);
    m_playlist->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    m_playlist->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    connect(m_playlist, &QListWidget::itemDoubleClicked,
            this, [this](QListWidgetItem*) { playlistActivated(); });
    playlistLayout->addWidget(m_playlist, 1);

    auto* playlistButtons = new QHBoxLayout();
    playlistButtons->setContentsMargins(0, 0, 0, 0);
    playlistButtons->setSpacing(4);

    auto* openFolderButton = new QPushButton(QStringLiteral("Open Folder"), playlistPanel);
    openFolderButton->setToolTip(QStringLiteral("Add all supported media files from a folder to the playlist"));
    connect(openFolderButton, &QPushButton::clicked, this, &MainWindow::addFolder);
    playlistButtons->addWidget(openFolderButton);

    m_autoplayCheck = new QCheckBox(QStringLiteral("Autoplay"), playlistPanel);
    m_autoplayCheck->setChecked(m_playlistController && m_playlistController->autoplay());
    m_autoplayCheck->setToolTip(
        QStringLiteral("Automatically play the next playlist item when the current item reaches the end."));
    connect(m_autoplayCheck, &QCheckBox::toggled, this, [this](bool enabled) {
        if (m_playlistController) m_playlistController->setAutoplay(enabled);
    });
    playlistButtons->addWidget(m_autoplayCheck);

    auto* savePlaylistButton = new QPushButton(QStringLiteral("Save Playlist"), playlistPanel);
    connect(savePlaylistButton, &QPushButton::clicked, this, &MainWindow::savePlaylist);
    playlistButtons->addWidget(savePlaylistButton);

    auto* openPlaylistButton = new QPushButton(QStringLiteral("Open Playlist"), playlistPanel);
    connect(openPlaylistButton, &QPushButton::clicked, this, &MainWindow::openPlaylist);
    playlistButtons->addWidget(openPlaylistButton);

    auto* clearPlaylistButton = new QPushButton(QStringLiteral("Clear"), playlistPanel);
    connect(clearPlaylistButton, &QPushButton::clicked, this, &MainWindow::clearPlaylist);
    playlistButtons->addWidget(clearPlaylistButton);

    playlistLayout->addLayout(playlistButtons);

    m_playlistDock->setWidget(playlistPanel);
    addDockWidget(Qt::RightDockWidgetArea, m_playlistDock);
    m_playlistDock->hide();
    connect(m_playlistDock, &QDockWidget::visibilityChanged, this, [this](bool visible) {
        if (!visible) return;
        updateMissingPlaylistItems();
        m_lastPlaylistMissingCheckMs = QDateTime::currentMSecsSinceEpoch();
    });

    updateSeekButtonLabels();
}

void MainWindow::applyMainPanelButtonMode() {
    if (!m_controls) return;

    // Row 2 needs a slightly different left margin in icon mode because
    // fixed-width icon buttons and preferred-width text buttons have different
    // content geometry. Keep both modes aligned with Row 1.
    const auto row2Layouts = m_controls->findChildren<QHBoxLayout*>(QStringLiteral("mainPanelRow2"));
    for (QHBoxLayout* row2 : row2Layouts) {
        if (row2) row2->setContentsMargins(0, 0, 0, 0);
    }

    const auto buttons = m_controls->findChildren<QPushButton*>();
    for (QPushButton* button : buttons) {
        if (!button || !button->property("main-panel-button").toBool()) continue;

        const auto iconValue = button->property("main-panel-icon");
        if (!iconValue.isValid()) continue;
        const auto icon = static_cast<MainPanelIcon>(iconValue.toInt());

        if (m_mainPanelIcons) {
            button->setText(QString());
            button->setIcon(makeMainPanelIcon(icon, icon == MainPanelIcon::Controls ? QColor("#22c55e") : QColor("#ffffff")));
            button->setIconSize(QSize(m_mainPanelIconSize, m_mainPanelIconSize));
            const QSize iconButtonSize(m_mainPanelIconSize + 14,
                                       std::max(30, m_mainPanelIconSize + 10));
            button->setMinimumSize(iconButtonSize);
            button->setMaximumSize(iconButtonSize);
            button->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
        } else {
            button->setIcon(QIcon());
            button->setText(button->property("main-panel-text").toString());
            button->setMinimumSize(0, 30);
            button->setMaximumSize(QWIDGETSIZE_MAX, 30);
            button->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
        }
        button->updateGeometry();
    }

    // These two buttons have state-dependent labels in text mode.
    m_lastPausedState = -1;
    m_lastHardwareDecoder.clear();
    updatePlayButton(getPropertyDouble("pause") != 0.0);
    m_lastMutedState = -1;
    int muted = 0;
    if (m_mpv) mpv_get_property(m_mpv, "mute", MPV_FORMAT_FLAG, &muted);
    updateVolumeMuteButton(muted != 0);
    updateHardwareButton();

    // Recalculate the row after changing button text, icons and size policies.
    // This keeps both icon and text modes on the same stable geometry path.
    for (QHBoxLayout* row2 : row2Layouts) {
        if (!row2) continue;
        row2->invalidate();
        row2->activate();
    }
    if (QLayout* controlsLayout = m_controls->layout()) {
        controlsLayout->invalidate();
        controlsLayout->activate();
    }
    m_controls->updateGeometry();
    m_controls->update();
}
 
void MainWindow::applyControlFocusPolicy() {
    if (!m_controls) return;
    const auto buttons = m_controls->findChildren<QPushButton*>();
    for (QPushButton* button : buttons) {
        if (!button || !button->property("main-panel-button").toBool()) continue;
        button->setFocusPolicy(m_returnFocusToVideoAfterMouseAction ? Qt::NoFocus : Qt::StrongFocus);
    }
    // Keep the volume slider wheel-capable; the existing mouse-release filter
    // returns focus to the video after a slider interaction.
    if (m_volumeSlider) m_volumeSlider->setFocusPolicy(Qt::WheelFocus);
    if (m_returnFocusToVideoAfterMouseAction && m_videoWidget)
        m_videoWidget->setFocus(Qt::OtherFocusReason);
}

void MainWindow::applyControlSettingsToRuntime() {
    if (!m_controlSettings) return;
    m_seekWheelMode = m_controlSettings->seekWheelMode;
    m_zoomWheelMode = m_controlSettings->zoomWheelMode;
    m_volumeWheelMode = m_controlSettings->volumeWheelMode;
    m_timerBesideProgress = m_controlSettings->timerBesideProgress;
    m_mainPanelIcons = m_controlSettings->mainPanelIcons;
    m_mainPanelIconSize = std::clamp(m_controlSettings->mainPanelIconSize, 12, 36);
    m_showVolumeOsd = m_controlSettings->showVolumeOsd;
    m_showSeekOsd = m_controlSettings->showSeekOsd;
    m_showFullscreenTitleBar = m_controlSettings->showFullscreenTitleBar;
    if (m_fullscreenTitleBar && !m_showFullscreenTitleBar) {
        m_fullscreenTitleBarHideTimer.stop();
        m_fullscreenTitleBar->hide();
    }
    m_returnFocusToVideoAfterMouseAction = m_controlSettings->returnFocusToVideoAfterMouseAction;
    m_verboseLogging = m_controlSettings->verboseLogging;
    if (m_mpv) {
        const int logResult = mpv_request_log_messages(m_mpv, m_verboseLogging ? "info" : "no");
        if (m_runtimeLogger) {
            m_runtimeLogger->append(QStringLiteral("VERBOSE LOGGING: %1 (mpv log level result=%2)")
                .arg(m_verboseLogging ? QStringLiteral("enabled") : QStringLiteral("disabled"))
                .arg(logResult));
        }
    }
    m_panButton = m_controlSettings->panButton;
    m_doubleClickButton = m_controlSettings->doubleClickButton;
    m_seekDurationSeconds = m_controlSettings->seekDurationSeconds;
    m_volumeUpKey = m_controlSettings->volumeUpKey;
    m_volumeDownKey = m_controlSettings->volumeDownKey;
    m_muteKey = m_controlSettings->muteKey;
    m_seekBackwardKey = m_controlSettings->seekBackwardKey;
    m_seekForwardKey = m_controlSettings->seekForwardKey;
    m_loopAKey = m_controlSettings->loopAKey;
    m_loopBKey = m_controlSettings->loopBKey;
    m_loopClearKey = m_controlSettings->loopClearKey;
    m_zoomInKey = m_controlSettings->zoomInKey;
    m_zoomOutKey = m_controlSettings->zoomOutKey;
    m_zoomResetKey = m_controlSettings->zoomResetKey;
    m_frameBackKey = m_controlSettings->frameBackKey;
    m_frameForwardKey = m_controlSettings->frameForwardKey;
    m_switchSubtitlesKey = m_controlSettings->switchSubtitlesKey;
    m_switchAudioTrackKey = m_controlSettings->switchAudioTrackKey;
    m_playNextKey = m_controlSettings->playNextKey;
    m_playPreviousKey = m_controlSettings->playPreviousKey;
    m_subtitlePosUpKey = m_controlSettings->subtitlePosUpKey;
    m_subtitlePosDownKey = m_controlSettings->subtitlePosDownKey;
    m_subtitleSizeUpKey = m_controlSettings->subtitleSizeUpKey;
    m_subtitleSizeDownKey = m_controlSettings->subtitleSizeDownKey;
    m_captureScreenshotKey = m_controlSettings->captureScreenshotKey;
    m_rotateVideoKey = m_controlSettings->rotateVideoKey;
    m_speedUpKey = m_controlSettings->speedUpKey;
    m_speedDownKey = m_controlSettings->speedDownKey;
    m_speedJump = std::clamp(m_controlSettings->speedJump, 0.10, 1.00);
    m_holdSpeedKey = m_controlSettings->holdSpeedKey;
    m_cutWithZoom = m_controlSettings->cutWithZoom;
    if (m_speedUpShortcut) m_speedUpShortcut->setKey(m_speedUpKey);
    if (m_speedDownShortcut) m_speedDownShortcut->setKey(m_speedDownKey);
    applyInterfaceFont(m_controlSettings->fontPath, m_controlSettings->fontFamily, m_controlSettings->fontSize);
    applyMainPanelButtonMode();
    applyControlFocusPolicy();
}

void MainWindow::loadControlSettings() {
    if (!m_controlSettings) return;
    m_controlSettings->load();

    applyControlSettingsToRuntime();

    QSettings settings(QStringLiteral("REX Player"), QStringLiteral("REX Player"));
    m_saturation = std::clamp(settings.value(QStringLiteral("display/saturation"), m_saturation).toInt(), -100, 100);
    m_brightness = std::clamp(settings.value(QStringLiteral("display/brightness"), m_brightness).toInt(), -100, 100);
    m_contrast = std::clamp(settings.value(QStringLiteral("display/contrast"), m_contrast).toInt(), -100, 100);
    m_brightnessBoost = std::clamp(settings.value(QStringLiteral("display/brightnessBoost"), m_brightnessBoost).toInt(), 100, 500);
}

void MainWindow::applyInterfaceFont(const QString& fontPath, const QString& fontFamily, int pointSize) {
    QFont font = m_defaultApplicationFont;

    QString family = fontFamily.trimmed();
    if (!fontPath.trimmed().isEmpty() && QFileInfo::exists(fontPath)) {
        const int fontId = QFontDatabase::addApplicationFont(fontPath);
        if (fontId >= 0) {
            const QStringList families = QFontDatabase::applicationFontFamilies(fontId);
            if (!families.isEmpty()) family = families.first();
            if (m_runtimeLogger) m_runtimeLogger->append(
                QStringLiteral("FONT: loaded custom font file=%1 family=%2")
                    .arg(fontPath, family));
        } else {
            if (m_runtimeLogger) m_runtimeLogger->append(
                QStringLiteral("FONT: failed to load custom font file=%1")
                    .arg(fontPath));
        }
    }

    if (!family.isEmpty()) font.setFamily(family);
    if (pointSize > 0) font.setPointSize(pointSize);

    QApplication::setFont(font);

    // QApplication::setFont() updates the application default, but existing
    // widgets may retain an explicit/style-derived font. Reapply the selected
    // font to all current widgets so buttons, labels and dialogs update too.
    const auto widgets = QApplication::allWidgets();
    for (QWidget* widget : widgets) {
        if (widget) widget->setFont(font);
    }

    if (m_runtimeLogger) m_runtimeLogger->append(
        QStringLiteral("FONT: applied family=%1 size=%2")
            .arg(font.family())
            .arg(font.pointSizeF()));
}


void MainWindow::showGamepadDialog() {
    if (!m_gamepadController) return;
    // Use an independent application-modal window so it can be moved
    // separately from the player, and constrain it to the player's screen.
    QDialog dialog(nullptr);
    dialog.setWindowFlag(Qt::Dialog, true);
    dialog.setWindowTitle(QStringLiteral("Gamepad"));
    dialog.setWindowModality(Qt::ApplicationModal);
    QScreen* gamepadScreen = screen();
    const QRect availableGeometry = gamepadScreen
        ? gamepadScreen->availableGeometry() : QRect(0, 0, 1024, 768);
    const int fontPointSize = std::max(10, QApplication::font().pointSize());
    const int preferredWidth = 760 + (fontPointSize - 10) * 5;
    const int gamepadWidth = std::min(std::max(520, availableGeometry.width() - 40),
                                      preferredWidth);
    const int gamepadHeight = std::min(700, std::max(480, availableGeometry.height() - 40));
    dialog.resize(gamepadWidth, gamepadHeight);
    dialog.setMinimumSize(std::min(520, gamepadWidth), std::min(420, gamepadHeight));
    dialog.setSizeGripEnabled(true);
    auto* layout = new QVBoxLayout(&dialog);
    auto* status = new QLabel(&dialog);
    auto updateStatus = [this, status] {
        const QString device = m_gamepadController->deviceName().isEmpty()
            ? QStringLiteral("No controller detected") : m_gamepadController->deviceName();
        status->setText(QStringLiteral("%1 — %2").arg(device,
            m_gamepadController->isAvailable() ? QStringLiteral("SDL2 ready")
                                                : QStringLiteral("SDL2 unavailable")));
    };
    updateStatus();
    layout->addWidget(status);
    auto* help = new QLabel(QStringLiteral("Choose Map and then press a gamepad button, D-pad direction or move a stick. Generic USB and Bluetooth controllers are supported; raw button, hat and axis inputs are shown when no standard mapping is available."), &dialog);
    help->setWordWrap(true);
    layout->addWidget(help);

    auto* scroll = new QScrollArea(&dialog);
    scroll->setWidgetResizable(true);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    auto* rows = new QWidget(scroll);
    auto* rowsLayout = new QVBoxLayout(rows);
    const QMap<QString, QString> names = {
        {"play_pause", "Play / Pause"}, {"stop", "Stop"}, {"previous", "Previous item"},
        {"next", "Next item"}, {"seek_back", "Seek backward"}, {"seek_forward", "Seek forward"},
        {"volume_up", "Volume up"}, {"volume_down", "Volume down"}, {"mute", "Mute"},
        {"fullscreen", "Fullscreen"}, {"playlist", "Show / hide playlist"},
        {"screenshot", "Screenshot"}, {"frame_back", "Previous frame"},
        {"frame_forward", "Next frame"}, {"speed_up", "Increase speed"},
        {"speed_down", "Decrease speed"}, {"reset_speed", "Reset playback speed"}, {"subtitles", "Switch subtitles"},
        {"loop_start", "Set loop A"}, {"loop_end", "Set loop B"}, {"loop_clear", "Clear loop"},
        {"zoom_in", "Zoom in"}, {"zoom_out", "Zoom out"}, {"zoom_reset", "Reset zoom / pan"},
        {"rotate", "Rotate video"}, {"subtitle_up", "Move subtitles up"},
        {"subtitle_down", "Move subtitles down"}, {"subtitle_size_up", "Increase subtitle size"},
        {"subtitle_size_down", "Decrease subtitle size"}, {"audio_track", "Switch audio track"},
        {"equalizer", "Open equalizer"}, {"controls", "Show / hide controls"},
        {"flip_horizontal", "Flip video horizontally"}, {"flip_vertical", "Flip video vertically"},
        {"display", "Display adjustments"}, {"crop", "Crop video"},
        {"video_info", "Show / hide video information"}, {"exit", "Exit REX Player"}
    };
    const QStringList actions = m_gamepadController->actions();
    QMap<QString, QLabel*> mappedValueLabels;
    for (const QString& action : actions) {
        auto* row = new QWidget(rows);
        auto* rowLayout = new QHBoxLayout(row);
        rowLayout->setContentsMargins(0, 2, 0, 2);
        auto* label = new QLabel(names.value(action, action), row);
        auto* current = new QLabel(m_gamepadController->binding(action).isEmpty()
            ? QStringLiteral("Not mapped") : m_gamepadController->inputLabel(m_gamepadController->binding(action)), row);
        mappedValueLabels.insert(action, current);
        current->setMinimumWidth(90);
        auto* map = new QPushButton(QStringLiteral("Map"), row);
        auto* clear = new QPushButton(QStringLiteral("Clear"), row);
        rowLayout->addWidget(label, 1);
        rowLayout->addWidget(current);
        rowLayout->addWidget(map);
        rowLayout->addWidget(clear);
        rowsLayout->addWidget(row);
        connect(map, &QPushButton::clicked, &dialog, [this, action, current, status] {
            m_gamepadController->beginCapture(action);
            current->setText(QStringLiteral("Press input…"));
            status->setText(QStringLiteral("Waiting for controller input…"));
        });
        connect(clear, &QPushButton::clicked, &dialog, [this, action, current] {
            m_gamepadController->clearBinding(action);
            current->setText(QStringLiteral("Not mapped"));
        });
    }
    rowsLayout->addStretch();
    scroll->setWidget(rows);
    layout->addWidget(scroll, 1);
    connect(m_gamepadController, &GamepadController::captureFinished, &dialog,
            [this, mappedValueLabels, status](const QString& action, const QString& input) {
        if (QLabel* label = mappedValueLabels.value(action, nullptr)) label->setText(m_gamepadController->inputLabel(input));
        status->setText(QStringLiteral("Mapped %1 to %2").arg(action, input));
        if (m_runtimeLogger)
            m_runtimeLogger->append(QStringLiteral("GAMEPAD: mapped %1 to %2").arg(action, input));
    });
    connect(m_gamepadController, &GamepadController::deviceChanged, &dialog,
            [updateStatus](const QString&) { updateStatus(); });
    connect(m_gamepadController, &GamepadController::statusMessage, status, &QLabel::setText);
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close, &dialog);
    auto* reset = buttons->addButton(QStringLiteral("Reset mappings"), QDialogButtonBox::ResetRole);
    connect(reset, &QPushButton::clicked, &dialog, [this, mappedValueLabels, actions] {
        m_gamepadController->resetBindings();
        for (const QString& action : actions) {
            QLabel* label = mappedValueLabels.value(action, nullptr);
            if (!label) continue;
            const QString value = m_gamepadController->binding(action);
            label->setText(value.isEmpty() ? QStringLiteral("Not mapped") : m_gamepadController->inputLabel(value));
        }
    });
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::accept);
    layout->addWidget(buttons);
    dialog.adjustSize();
    dialog.resize(gamepadWidth, gamepadHeight);
    QRect gamepadGeometry(QPoint(0, 0), dialog.size());
    gamepadGeometry.moveCenter(frameGeometry().center());
    const int maxX = std::max(availableGeometry.left(),
                              availableGeometry.right() - gamepadGeometry.width() + 1);
    const int maxY = std::max(availableGeometry.top(),
                              availableGeometry.bottom() - gamepadGeometry.height() + 1);
    gamepadGeometry.moveTopLeft(QPoint(
        std::clamp(gamepadGeometry.left(), availableGeometry.left(), maxX),
        std::clamp(gamepadGeometry.top(), availableGeometry.top(), maxY)));
    dialog.move(gamepadGeometry.topLeft());
    dialog.exec();
    m_gamepadController->cancelCapture();
}

void MainWindow::showControlsDialog() {
    // Make the gamepad mapping behave as a real show/hide toggle.
    if (m_controlsDialog) {
        m_controlsDialog->close();
        return;
    }

    // Keep this settings window independent from the player window. A
    // parentless application-modal dialog can be moved without dragging the
    // video/player window with it (notably on Wayland desktops).
    QDialog dialog(nullptr);
    m_controlsDialog = &dialog;
    dialog.setWindowFlag(Qt::Dialog, true);
    dialog.setWindowTitle(QStringLiteral("Controls"));
    dialog.setWindowModality(Qt::ApplicationModal);

    // Leave enough horizontal room for the shortcut editor and its clear (×)
    // button, scaling the initial width with the active interface font.
    QScreen* controlsScreen = screen();
    const int availableWidth = controlsScreen
        ? controlsScreen->availableGeometry().width() : 800;
    const int fontPointSize = std::max(10, QApplication::font().pointSize());
    const int preferredWidth = 680 + (fontPointSize - 10) * 6;
    const int controlsWidth = std::min(std::max(460, availableWidth - 40),
                                       preferredWidth);
    dialog.resize(controlsWidth, 560);
    dialog.setMinimumSize(std::min(560, controlsWidth), 420);
    dialog.setSizeGripEnabled(true);

    auto* mainLayout = new QVBoxLayout(&dialog);
    auto* scrollArea = new QScrollArea(&dialog);
    scrollArea->setWidgetResizable(true);
    scrollArea->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    auto* content = new QWidget(scrollArea);
    auto* contentLayout = new QVBoxLayout(content);
    contentLayout->setContentsMargins(8, 8, 8, 8);
    auto* form = new QFormLayout();
    form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);

    QString selectedFontPath = m_controlSettings ? m_controlSettings->fontPath : QString();
    QString selectedFontFamily = m_controlSettings ? m_controlSettings->fontFamily : QString();
    if (selectedFontFamily.isEmpty()) selectedFontFamily = QApplication::font().family();

    auto* chooseFontButton = new QPushButton(
        selectedFontFamily.isEmpty() ? QStringLiteral("System default") : selectedFontFamily, &dialog);
    chooseFontButton->setToolTip(QStringLiteral("Load a downloaded TrueType, OpenType or TrueType Collection font file."));
    connect(chooseFontButton, &QPushButton::clicked, &dialog, [&, chooseFontButton] {
        const QString path = QFileDialog::getOpenFileName(
            &dialog, QStringLiteral("Choose font file"), QDir::homePath(),
            QStringLiteral("Font files (*.ttf *.otf *.ttc);;All files (*)"));
        if (path.isEmpty()) return;

        const int fontId = QFontDatabase::addApplicationFont(path);
        if (fontId < 0) {
            QMessageBox::warning(
                &dialog, QStringLiteral("Choose font"),
                QStringLiteral("Could not load this font file."));
            return;
        }

        const QStringList families = QFontDatabase::applicationFontFamilies(fontId);
        if (families.isEmpty()) {
            QMessageBox::warning(
                &dialog, QStringLiteral("Choose font"),
                QStringLiteral("The font file did not expose a usable font family."));
            return;
        }

        selectedFontPath = path;
        selectedFontFamily = families.first();
        chooseFontButton->setText(selectedFontFamily);
        if (m_runtimeLogger) m_runtimeLogger->append(
            QStringLiteral("FONT: selected custom font file=%1 family=%2")
                .arg(selectedFontPath, selectedFontFamily));
    });
    form->addRow(QStringLiteral("Choose font"), chooseFontButton);

    auto* fontSize = new QSpinBox(&dialog);
    fontSize->setRange(8, 32);
    const int currentFontSize = QApplication::font().pointSize() > 0
        ? QApplication::font().pointSize()
        : 10;
    fontSize->setValue(m_controlSettings && m_controlSettings->fontSize > 0
        ? m_controlSettings->fontSize
        : currentFontSize);
    fontSize->setSuffix(QStringLiteral(" pt"));
    form->addRow(QStringLiteral("Font size"), fontSize);

    auto* seekDuration = new QComboBox(&dialog);
    for (int seconds : {5, 10, 30})
        seekDuration->addItem(QStringLiteral("%1 seconds").arg(seconds), seconds);
    for (int minutes = 1; minutes <= 120; ++minutes)
        seekDuration->addItem(QStringLiteral("%1 min").arg(minutes), minutes * 60);
    selectData(seekDuration, m_seekDurationSeconds);
    form->addRow(QStringLiteral("Seek duration"), seekDuration);

    auto* seekWheel = new QComboBox(&dialog);
    addWheelModes(seekWheel);
    selectData(seekWheel, m_seekWheelMode);
    form->addRow(QStringLiteral("Touchpad / wheel → Seek"), seekWheel);

    auto* zoomWheel = new QComboBox(&dialog);
    addWheelModes(zoomWheel);
    selectData(zoomWheel, m_zoomWheelMode);
    form->addRow(QStringLiteral("Wheel → Zoom"), zoomWheel);

    auto* volumeWheel = new QComboBox(&dialog);
    addWheelModes(volumeWheel);
    selectData(volumeWheel, m_volumeWheelMode);
    form->addRow(QStringLiteral("Wheel → Volume"), volumeWheel);

    auto* panButton = new QComboBox(&dialog);
    panButton->addItem(QStringLiteral("Left button"), static_cast<int>(Qt::LeftButton));
    panButton->addItem(QStringLiteral("Middle button"), static_cast<int>(Qt::MiddleButton));
    panButton->addItem(QStringLiteral("Right button"), static_cast<int>(Qt::RightButton));
    panButton->addItem(QStringLiteral("Disabled"), static_cast<int>(Qt::NoButton));
    selectData(panButton, static_cast<int>(m_panButton));
    form->addRow(QStringLiteral("Alt + Ctrl + drag → Pan"), panButton);

    auto* timerPositionButton = new QPushButton(
        m_timerBesideProgress ? QStringLiteral("Timer: Progress bar") : QStringLiteral("Timer: Controls"),
        &dialog);
    timerPositionButton->setCheckable(true);
    timerPositionButton->setChecked(m_timerBesideProgress);
    timerPositionButton->setToolTip(QStringLiteral("Switch the timer between the playback controls and the progress bar."));
    connect(timerPositionButton, &QPushButton::toggled, &dialog, [timerPositionButton](bool checked) {
        timerPositionButton->setText(checked ? QStringLiteral("Timer: Progress bar") : QStringLiteral("Timer: Controls"));
    });
    form->addRow(QStringLiteral("Timer position"), timerPositionButton);

    auto* showVolumeOsd = new QCheckBox(QStringLiteral("Show volume percentage on video"), &dialog);
    showVolumeOsd->setChecked(m_showVolumeOsd);
    showVolumeOsd->setToolTip(QStringLiteral("Display the current volume percentage near the top of the video when volume changes."));
    form->addRow(QStringLiteral("Volume feedback"), showVolumeOsd);
    auto* showSeekOsd = new QCheckBox(QStringLiteral("Show seek duration on video"), &dialog);
    showSeekOsd->setChecked(m_showSeekOsd);
    showSeekOsd->setToolTip(QStringLiteral("Display the number of seconds skipped near the top of the video when seeking backward or forward."));
    form->addRow(QStringLiteral("Seek feedback"), showSeekOsd);
    auto* showFullscreenTitleBar = new QCheckBox(QStringLiteral("Show title bar on fullscreen hover"), &dialog);
    showFullscreenTitleBar->setChecked(m_showFullscreenTitleBar);
    showFullscreenTitleBar->setToolTip(QStringLiteral("Show or hide the Minimize, Restore and Close bar when moving the pointer to the top edge in fullscreen mode."));
    form->addRow(QStringLiteral("Fullscreen title bar"), showFullscreenTitleBar);

    auto* mainPanelStyle = new QComboBox(&dialog);
    mainPanelStyle->addItem(QStringLiteral("Icons"), true);
    mainPanelStyle->addItem(QStringLiteral("Text"), false);
    selectData(mainPanelStyle, m_mainPanelIcons);
    mainPanelStyle->setToolTip(QStringLiteral("Choose whether the main playback control buttons use monochrome icons or text labels."));
    form->addRow(QStringLiteral("Main panel buttons"), mainPanelStyle);

    auto* mainPanelIconSize = new QSpinBox(&dialog);
    mainPanelIconSize->setRange(12, 36);
    mainPanelIconSize->setSingleStep(2);
    mainPanelIconSize->setSuffix(QStringLiteral(" px"));
    mainPanelIconSize->setValue(m_mainPanelIconSize);
    mainPanelIconSize->setEnabled(m_mainPanelIcons);
    mainPanelIconSize->setToolTip(QStringLiteral("Set the size of the main playback panel icons. This option is available when Icons mode is selected."));
    form->addRow(QStringLiteral("Icon size"), mainPanelIconSize);
    connect(mainPanelStyle, qOverload<int>(&QComboBox::currentIndexChanged),
            mainPanelIconSize, [mainPanelStyle, mainPanelIconSize](int) {
        mainPanelIconSize->setEnabled(mainPanelStyle->currentData().toBool());
    });
    auto* mouseFocusMode = new QComboBox(&dialog);
    mouseFocusMode->addItem(QStringLiteral("Return focus to video"), true);
    mouseFocusMode->addItem(QStringLiteral("Keep focus on control"), false);
    selectData(mouseFocusMode, m_returnFocusToVideoAfterMouseAction);
    mouseFocusMode->setToolTip(QStringLiteral("Choose whether mouse actions on playback controls return keyboard focus to the video after 20 ms."));
    form->addRow(QStringLiteral("Mouse action focus"), mouseFocusMode);

    auto* verboseLoggingButton = new QPushButton(
        m_verboseLogging ? QStringLiteral("Verbose logging: On") : QStringLiteral("Verbose logging: Off"),
        &dialog);
    verboseLoggingButton->setCheckable(true);
    verboseLoggingButton->setChecked(m_verboseLogging);
    verboseLoggingButton->setToolTip(QStringLiteral("When enabled, log every mpv event and subscribe to mpv informational logs. Keep this off during normal playback to minimize diagnostic I/O."));
    connect(verboseLoggingButton, &QPushButton::toggled, &dialog, [verboseLoggingButton](bool checked) {
        verboseLoggingButton->setText(checked ? QStringLiteral("Verbose logging: On") : QStringLiteral("Verbose logging: Off"));
    });
    form->addRow(QStringLiteral("Diagnostic logging"), verboseLoggingButton);
    auto* saveSettingsButton = new QPushButton(QStringLiteral("Save Settings"), &dialog);
    saveSettingsButton->setToolTip(QStringLiteral("Save the current REX Player control settings to a profile file."));
    auto* loadSettingsButton = new QPushButton(QStringLiteral("Load Settings"), &dialog);
    loadSettingsButton->setToolTip(QStringLiteral("Load a previously saved REX Player control settings profile."));
    auto* profileButtons = new QWidget(&dialog);
    auto* profileLayout = new QHBoxLayout(profileButtons);
    profileLayout->setContentsMargins(0, 0, 0, 0);
    profileLayout->setSpacing(6);
    profileLayout->addWidget(saveSettingsButton);
    profileLayout->addWidget(loadSettingsButton);
    form->addRow(QStringLiteral("Control profiles"), profileButtons);

    connect(saveSettingsButton, &QPushButton::clicked, &dialog, [this, &dialog] {
        if (!m_controlSettings) return;
        const QString version = QCoreApplication::applicationVersion().isEmpty()
            ? QStringLiteral("9.0.2") : QCoreApplication::applicationVersion();
        const QString defaultName = QStringLiteral("RexPlayer_%1_%2.ini")
            .arg(version, QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd_HH-mm-ss")));
        const QString path = QFileDialog::getSaveFileName(
            &dialog, QStringLiteral("Save Control Settings"),
            QDir::homePath() + QDir::separator() + defaultName,
            QStringLiteral("REX Player settings (*.ini);;All files (*)"));
        if (path.isEmpty()) return;
        if (!m_controlSettings->saveToFile(path)) {
            QMessageBox::warning(&dialog, QStringLiteral("Save Settings"),
                                 QStringLiteral("Could not save the control settings."));
            return;
        }
        if (m_runtimeLogger) m_runtimeLogger->append(QStringLiteral("CONTROLS PROFILE: saved %1").arg(path));
        QMessageBox::information(&dialog, QStringLiteral("Save Settings"),
                                  QStringLiteral("Control settings saved successfully."));
    });

    connect(loadSettingsButton, &QPushButton::clicked, &dialog, [this, &dialog] {
        if (!m_controlSettings) return;
        const QString path = QFileDialog::getOpenFileName(
            &dialog, QStringLiteral("Load Control Settings"), QDir::homePath(),
            QStringLiteral("REX Player settings (*.ini);;All files (*)"));
        if (path.isEmpty()) return;
        ControlSettings loaded = *m_controlSettings;
        if (!loaded.loadFromFile(path)) {
            QMessageBox::warning(&dialog, QStringLiteral("Load Settings"),
                                 QStringLiteral("This file is not a valid REX Player control settings profile."));
            return;
        }
        *m_controlSettings = loaded;
        applyControlSettingsToRuntime();
        m_controlSettings->save();
        if (m_runtimeLogger) m_runtimeLogger->append(QStringLiteral("CONTROLS PROFILE: loaded %1").arg(path));
        QMessageBox::information(&dialog, QStringLiteral("Load Settings"),
                                  QStringLiteral("Control settings loaded successfully."));
    });



    auto* cutWithZoomButton = new QPushButton(
        m_cutWithZoom ? QStringLiteral("Cut with zoom: On") : QStringLiteral("Cut with zoom: Off"),
        &dialog);
    cutWithZoomButton->setCheckable(true);
    cutWithZoomButton->setChecked(m_cutWithZoom);
    cutWithZoomButton->setToolTip(QStringLiteral("When enabled, Cut AB bakes the current video zoom and pan into the exported video. This requires video re-encoding; audio and subtitles are copied when possible."));
    connect(cutWithZoomButton, &QPushButton::toggled, &dialog, [cutWithZoomButton](bool checked) {
        cutWithZoomButton->setText(checked ? QStringLiteral("Cut with zoom: On") : QStringLiteral("Cut with zoom: Off"));
    });
        form->addRow(QStringLiteral("A-B cutting"), cutWithZoomButton);

    auto* pauseDuringCutButton = new QPushButton(
        (m_controlSettings ? m_controlSettings->pauseDuringAbCut : true)
            ? QStringLiteral("Pause playback during cut: On")
            : QStringLiteral("Pause playback during cut: Off"),
        &dialog);
    pauseDuringCutButton->setCheckable(true);
    pauseDuringCutButton->setChecked(m_controlSettings ? m_controlSettings->pauseDuringAbCut : true);
    pauseDuringCutButton->setToolTip(QStringLiteral("Temporarily pause playback while an A-B cut is being created. The previous play/pause state is restored when the cut finishes."));
    connect(pauseDuringCutButton, &QPushButton::toggled, &dialog, [pauseDuringCutButton](bool checked) {
        pauseDuringCutButton->setText(checked ? QStringLiteral("Pause playback during cut: On")
                                              : QStringLiteral("Pause playback during cut: Off"));
    });
    form->addRow(QStringLiteral("A-B cut playback"), pauseDuringCutButton);

    auto* resetResumeChoiceButton = new QPushButton(&dialog);
    QSettings resumeSettings(
        QStringLiteral("REX Player"), QStringLiteral("REX Player"));
    const int rememberedResumeChoice =
        resumeSettings.value(QStringLiteral("playback/resume-choice"), -1).toInt();
    if (rememberedResumeChoice == 1) {
        resetResumeChoiceButton->setText(QStringLiteral("Remembered choice: Resume"));
    } else if (rememberedResumeChoice == 0) {
        resetResumeChoiceButton->setText(QStringLiteral("Remembered choice: Start from beginning"));
    } else {
        resetResumeChoiceButton->setText(QStringLiteral("No remembered resume choice"));
    }
    resetResumeChoiceButton->setToolTip(
        QStringLiteral("Clear the saved Resume playback choice so the prompt appears again."));
    connect(resetResumeChoiceButton, &QPushButton::clicked, &dialog,
            [resetResumeChoiceButton, this] {
                QSettings settings(
                    QStringLiteral("REX Player"), QStringLiteral("REX Player"));
                settings.remove(QStringLiteral("playback/resume-choice"));
                settings.sync();
                resetResumeChoiceButton->setText(
                    QStringLiteral("No remembered resume choice"));
                if (m_runtimeLogger) {
                    m_runtimeLogger->append(
                        QStringLiteral("RESUME: remembered choice reset"));
                }
            });
    form->addRow(QStringLiteral("Resume playback"), resetResumeChoiceButton);

    auto* doubleClickButton = new QComboBox(&dialog);
    doubleClickButton->addItem(QStringLiteral("Left button"), static_cast<int>(Qt::LeftButton));
    doubleClickButton->addItem(QStringLiteral("Middle button"), static_cast<int>(Qt::MiddleButton));
    doubleClickButton->addItem(QStringLiteral("Right button"), static_cast<int>(Qt::RightButton));
    doubleClickButton->addItem(QStringLiteral("Disabled"), static_cast<int>(Qt::NoButton));
    selectData(doubleClickButton, static_cast<int>(m_doubleClickButton));
    form->addRow(QStringLiteral("Double-click zones"), doubleClickButton);

    // Place the Mouse / touchpad heading directly after the Font size row.
    auto* mouseTouchpadHeading = new QLabel(QStringLiteral("Mouse / touchpad"), content);
    mouseTouchpadHeading->setStyleSheet(QStringLiteral("font-weight:600;"));
    form->insertRow(2, mouseTouchpadHeading);

    auto* gamepadEnabled = new QCheckBox(QStringLiteral("Enable gamepad support"), &dialog);
    gamepadEnabled->setChecked(m_gamepadController && m_gamepadController->isEnabled());
    gamepadEnabled->setEnabled(m_gamepadController && m_gamepadController->isAvailable());
    auto* gamepadSettings = new QPushButton(QStringLiteral("Configure gamepad…"), &dialog);
    gamepadSettings->setEnabled(gamepadEnabled->isChecked());
    connect(gamepadEnabled, &QCheckBox::toggled, &dialog, [this, gamepadSettings](bool checked) {
        if (m_gamepadController) m_gamepadController->setEnabled(checked);
        gamepadSettings->setEnabled(checked);
    });
    connect(gamepadSettings, &QPushButton::clicked, &dialog, [this] { showGamepadDialog(); });
    auto* gamepadRow = new QWidget(&dialog);
    auto* gamepadRowLayout = new QHBoxLayout(gamepadRow);
    gamepadRowLayout->setContentsMargins(0, 0, 0, 0);
    gamepadRowLayout->addWidget(gamepadEnabled, 1);
    gamepadRowLayout->addWidget(gamepadSettings);
    form->addRow(QStringLiteral("Gamepad"), gamepadRow);

    contentLayout->addLayout(form);
    contentLayout->addWidget(new QLabel(QStringLiteral("Keyboard shortcuts"), content));

    auto* keyForm = new QFormLayout();
    auto* volumeUp = new QKeySequenceEdit(m_volumeUpKey, &dialog);
    auto* volumeDown = new QKeySequenceEdit(m_volumeDownKey, &dialog);
    auto* mute = new QKeySequenceEdit(m_muteKey, &dialog);
    auto* seekBack = new QKeySequenceEdit(m_seekBackwardKey, &dialog);
    auto* seekForward = new QKeySequenceEdit(m_seekForwardKey, &dialog);
    auto* loopA = new QKeySequenceEdit(m_loopAKey, &dialog);
    auto* loopB = new QKeySequenceEdit(m_loopBKey, &dialog);
    auto* loopClear = new QKeySequenceEdit(m_loopClearKey, &dialog);
    auto* zoomIn = new QKeySequenceEdit(m_zoomInKey, &dialog);
    auto* zoomOut = new QKeySequenceEdit(m_zoomOutKey, &dialog);
    auto* zoomReset = new QKeySequenceEdit(m_zoomResetKey, &dialog);
    auto* frameBack = new QKeySequenceEdit(m_frameBackKey, &dialog);
    auto* frameForward = new QKeySequenceEdit(m_frameForwardKey, &dialog);
    auto* switchSubtitles = new QKeySequenceEdit(m_switchSubtitlesKey, &dialog);
    auto* switchAudioTrack = new QKeySequenceEdit(m_switchAudioTrackKey, &dialog);
    auto* playNext = new QKeySequenceEdit(m_playNextKey, &dialog);
    auto* playPrevious = new QKeySequenceEdit(m_playPreviousKey, &dialog);
    auto* subtitlePosUp = new QKeySequenceEdit(m_subtitlePosUpKey, &dialog);
    auto* subtitlePosDown = new QKeySequenceEdit(m_subtitlePosDownKey, &dialog);
    auto* subtitleSizeUp = new QKeySequenceEdit(m_subtitleSizeUpKey, &dialog);
    auto* subtitleSizeDown = new QKeySequenceEdit(m_subtitleSizeDownKey, &dialog);
    auto* captureScreenshot = new QKeySequenceEdit(m_captureScreenshotKey, &dialog);
    auto* rotateVideo = new QKeySequenceEdit(m_rotateVideoKey, &dialog);
    auto* speedUp = new QKeySequenceEdit(m_speedUpKey, &dialog);
    auto* speedDown = new QKeySequenceEdit(m_speedDownKey, &dialog);
    auto* speedJump = new QComboBox(&dialog);
    for (int i = 2; i <= 20; ++i) {
        const double jump = i * 0.05;
        speedJump->addItem(QStringLiteral("%1x").arg(jump, 0, 'f', 2), jump);
    }
    selectData(speedJump, m_speedJump);
    auto* holdSpeed = new QKeySequenceEdit(m_holdSpeedKey, &dialog);
    const QList<QKeySequenceEdit*> edits = {volumeUp, volumeDown, mute, seekBack, seekForward, loopA, loopB, loopClear, zoomIn, zoomOut, zoomReset, frameBack, frameForward, switchSubtitles, switchAudioTrack, playNext, playPrevious, subtitlePosUp, subtitlePosDown, subtitleSizeUp, subtitleSizeDown, captureScreenshot, rotateVideo, speedUp, speedDown, holdSpeed};
    for (auto* edit : edits) edit->setClearButtonEnabled(false);

    auto addShortcut = [&keyForm, &dialog](const QString& label, QKeySequenceEdit* edit) {
        auto* row = new QWidget(&dialog);
        auto* rowLayout = new QHBoxLayout(row);
        rowLayout->setContentsMargins(0, 0, 0, 0);
        rowLayout->setSpacing(4);
        rowLayout->addWidget(edit, 1);
        auto* clearButton = new QToolButton(row);
        clearButton->setText(QStringLiteral("×"));
        clearButton->setToolTip(QStringLiteral("Clear shortcut"));
        clearButton->setFixedSize(28, 28);
        clearButton->setAutoRaise(true);
        clearButton->setStyleSheet(QStringLiteral("QToolButton{font-weight:600;color:#ddd;border:0;}QToolButton:hover{background:#3a3a3a;border-radius:4px;}"));
        QObject::connect(clearButton, &QToolButton::clicked, edit, &QKeySequenceEdit::clear);
        rowLayout->addWidget(clearButton);
        keyForm->addRow(label, row);
    };

    addShortcut(QStringLiteral("Volume up →"), volumeUp);
    addShortcut(QStringLiteral("Volume down →"), volumeDown);
    addShortcut(QStringLiteral("Mute / unmute →"), mute);
    addShortcut(QStringLiteral("Seek backward →"), seekBack);
    addShortcut(QStringLiteral("Seek forward →"), seekForward);
    addShortcut(QStringLiteral("Set loop start →"), loopA);
    addShortcut(QStringLiteral("Set loop end →"), loopB);
    addShortcut(QStringLiteral("Clear loop →"), loopClear);
    addShortcut(QStringLiteral("Zoom in →"), zoomIn);
    addShortcut(QStringLiteral("Zoom out →"), zoomOut);
    addShortcut(QStringLiteral("Reset zoom / pan →"), zoomReset);
    addShortcut(QStringLiteral("Previous frame →"), frameBack);
    addShortcut(QStringLiteral("Next frame →"), frameForward);
    addShortcut(QStringLiteral("Switch subtitles →"), switchSubtitles);
    addShortcut(QStringLiteral("Switch audio track →"), switchAudioTrack);
    addShortcut(QStringLiteral("Play next playlist item →"), playNext);
    addShortcut(QStringLiteral("Play previous playlist item →"), playPrevious);
    addShortcut(QStringLiteral("Lift subtitles up →"), subtitlePosUp);
    addShortcut(QStringLiteral("Lift subtitles down →"), subtitlePosDown);
    addShortcut(QStringLiteral("Increase subtitle text size →"), subtitleSizeUp);
    addShortcut(QStringLiteral("Decrease subtitle text size →"), subtitleSizeDown);
    addShortcut(QStringLiteral("Capture screenshot →"), captureScreenshot);
    addShortcut(QStringLiteral("Rotate video 90° clockwise →"), rotateVideo);
    addShortcut(QStringLiteral("Increase playback speed →"), speedUp);
    addShortcut(QStringLiteral("Decrease playback speed →"), speedDown);
    keyForm->addRow(QStringLiteral("Speed jump →"), speedJump);
    addShortcut(QStringLiteral("Temporary 2x playback speed →"), holdSpeed);
    contentLayout->addLayout(keyForm);

    auto* note = new QLabel(QStringLiteral("\nSeek duration applies to the arrow keys, wheel seek and double-click seek zones. Choose 5, 10 or 30 seconds, or a value from 1 to 120 minutes.\nThe −10s and +10s buttons always seek exactly 10 seconds.\n\nSpeed jump controls how much Alt + Up / Down changes playback speed; choose 0.10x to 1.00x in 0.05x steps.\nButton style and other changes are saved for the next launch.\nClear a shortcut to disable it.\n\nCut with zoom bakes positive video zoom/pan and the current 90°-step rotation into the A-B output and therefore re-encodes the video."), &dialog);
    note->setWordWrap(true);
    contentLayout->addWidget(note);
    content->setLayout(contentLayout);
    scrollArea->setWidget(content);
    mainLayout->addWidget(scrollArea, 1);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    auto* saveLog = buttons->addButton(QStringLiteral("Save Log"), QDialogButtonBox::ActionRole);
    saveLog->setToolTip(QStringLiteral("Save a diagnostic log report"));
    connect(saveLog, &QPushButton::clicked, &dialog, [this] { saveLogReport(); });
    auto* reset = buttons->addButton(QStringLiteral("Reset defaults"), QDialogButtonBox::ResetRole);
    mainLayout->addWidget(buttons);

    connect(reset, &QPushButton::clicked, &dialog, [&] {
        selectedFontPath.clear();
        selectedFontFamily = m_defaultApplicationFont.family();
        chooseFontButton->setText(QStringLiteral("System default"));
        fontSize->setValue(m_defaultApplicationFont.pointSize() > 0 ? m_defaultApplicationFont.pointSize() : 10);
        selectData(seekDuration, 60);
        selectData(seekWheel, QStringLiteral("wheel"));
        selectData(zoomWheel, QStringLiteral("alt-wheel"));
        selectData(volumeWheel, QStringLiteral("ctrl-wheel"));
        timerPositionButton->setChecked(true);
        showVolumeOsd->setChecked(true);
        showSeekOsd->setChecked(true);
        selectData(mainPanelStyle, true);
        selectData(mouseFocusMode, true);
        verboseLoggingButton->setChecked(false);
        selectData(panButton, static_cast<int>(Qt::MiddleButton));
        selectData(doubleClickButton, static_cast<int>(Qt::LeftButton));
        volumeUp->setKeySequence(QKeySequence(Qt::SHIFT | Qt::Key_V));
        volumeDown->setKeySequence(QKeySequence(Qt::Key_V));
        mute->setKeySequence(QKeySequence(Qt::Key_M));
        seekBack->setKeySequence(QKeySequence(Qt::Key_Left));
        seekForward->setKeySequence(QKeySequence(Qt::Key_Right));
        loopA->setKeySequence(QKeySequence(Qt::Key_A));
        loopB->setKeySequence(QKeySequence(Qt::Key_B));
        loopClear->setKeySequence(QKeySequence(Qt::Key_L));
        zoomIn->setKeySequence(QKeySequence(Qt::SHIFT | Qt::Key_Equal));
        zoomOut->setKeySequence(QKeySequence(Qt::Key_Minus));
        zoomReset->setKeySequence(QKeySequence(Qt::Key_Z));
        frameBack->setKeySequence(QKeySequence(Qt::Key_Comma));
        frameForward->setKeySequence(QKeySequence(Qt::Key_Period));
        switchSubtitles->setKeySequence(QKeySequence(Qt::Key_S));
        playNext->setKeySequence(QKeySequence(Qt::ControlModifier | Qt::Key_Up));
        playPrevious->setKeySequence(QKeySequence(Qt::ControlModifier | Qt::Key_Down));
        subtitlePosUp->setKeySequence(QKeySequence(Qt::SHIFT | Qt::Key_Up));
        subtitlePosDown->setKeySequence(QKeySequence(Qt::SHIFT | Qt::Key_Down));
        subtitleSizeUp->setKeySequence(QKeySequence(Qt::SHIFT | Qt::Key_I));
        subtitleSizeDown->setKeySequence(QKeySequence(Qt::Key_I));
        captureScreenshot->setKeySequence(QKeySequence(Qt::Key_C));
        rotateVideo->setKeySequence(QKeySequence(Qt::Key_R));
        speedUp->setKeySequence(QKeySequence(Qt::AltModifier | Qt::Key_Up));
        speedDown->setKeySequence(QKeySequence(Qt::AltModifier | Qt::Key_Down));
        speedJump->setCurrentIndex(speedJump->findData(0.10));
        holdSpeed->setKeySequence(QKeySequence(Qt::Key_2));
        cutWithZoomButton->setChecked(false);
        pauseDuringCutButton->setChecked(true);
    });

    connect(buttons, &QDialogButtonBox::accepted, &dialog, [&] {
        const QStringList wheelModes = {seekWheel->currentData().toString(), zoomWheel->currentData().toString(), volumeWheel->currentData().toString()};
        for (int i = 0; i < wheelModes.size(); ++i) {
            if (wheelModes[i] == QStringLiteral("off")) continue;
            for (int j = i + 1; j < wheelModes.size(); ++j) {
                if (wheelModes[i] == wheelModes[j]) {
                    QMessageBox::warning(&dialog, QStringLiteral("Controls"), QStringLiteral("The same wheel gesture is assigned to more than one action. Please choose different gestures."));
                    return;
                }
            }
        }
        selectedFontFamily = selectedFontFamily.trimmed();
        const int selectedFontSize = fontSize->value();
        m_seekDurationSeconds = seekDuration->currentData().toInt();
        m_seekWheelMode = seekWheel->currentData().toString();
        m_zoomWheelMode = zoomWheel->currentData().toString();
        m_volumeWheelMode = volumeWheel->currentData().toString();
        m_timerBesideProgress = timerPositionButton->isChecked();
        m_showVolumeOsd = showVolumeOsd->isChecked();
        m_showSeekOsd = showSeekOsd->isChecked();
        m_showFullscreenTitleBar = showFullscreenTitleBar->isChecked();
        if (m_fullscreenTitleBar && !m_showFullscreenTitleBar) {
            m_fullscreenTitleBarHideTimer.stop();
            m_fullscreenTitleBar->hide();
        }
        m_mainPanelIcons = mainPanelStyle->currentData().toBool();
        m_returnFocusToVideoAfterMouseAction = mouseFocusMode->currentData().toBool();
        applyControlFocusPolicy();
        m_verboseLogging = verboseLoggingButton->isChecked();
        if (m_mpv) {
            const int logResult = mpv_request_log_messages(m_mpv, m_verboseLogging ? "info" : "no");
            if (m_runtimeLogger) {
                m_runtimeLogger->append(QStringLiteral("VERBOSE LOGGING: %1 (mpv log level result=%2)")
                    .arg(m_verboseLogging ? QStringLiteral("enabled") : QStringLiteral("disabled"))
                    .arg(logResult));
            }
        }
        m_panButton = static_cast<Qt::MouseButton>(panButton->currentData().toInt());
        m_doubleClickButton = static_cast<Qt::MouseButton>(doubleClickButton->currentData().toInt());
        m_volumeUpKey = volumeUp->keySequence();
        m_volumeDownKey = volumeDown->keySequence();
        m_muteKey = mute->keySequence();
        m_seekBackwardKey = seekBack->keySequence();
        m_seekForwardKey = seekForward->keySequence();
        m_loopAKey = loopA->keySequence();
        m_loopBKey = loopB->keySequence();
        m_loopClearKey = loopClear->keySequence();
        m_zoomInKey = zoomIn->keySequence();
        m_zoomOutKey = zoomOut->keySequence();
        m_zoomResetKey = zoomReset->keySequence();
        m_frameBackKey = frameBack->keySequence();
        m_frameForwardKey = frameForward->keySequence();
        m_switchSubtitlesKey = switchSubtitles->keySequence();
        m_switchAudioTrackKey = switchAudioTrack->keySequence();
        m_playNextKey = playNext->keySequence();
        m_playPreviousKey = playPrevious->keySequence();
        m_subtitlePosUpKey = subtitlePosUp->keySequence();
        m_subtitlePosDownKey = subtitlePosDown->keySequence();
        m_subtitleSizeUpKey = subtitleSizeUp->keySequence();
        m_subtitleSizeDownKey = subtitleSizeDown->keySequence();
        m_captureScreenshotKey = captureScreenshot->keySequence();
        m_rotateVideoKey = rotateVideo->keySequence();
        m_speedUpKey = speedUp->keySequence();
        m_speedDownKey = speedDown->keySequence();
        m_speedJump = std::clamp(speedJump->currentData().toDouble(), 0.10, 1.00);
        if (m_speedUpShortcut) m_speedUpShortcut->setKey(m_speedUpKey);
        if (m_speedDownShortcut) m_speedDownShortcut->setKey(m_speedDownKey);
        m_holdSpeedKey = holdSpeed->keySequence();
        m_cutWithZoom = cutWithZoomButton->isChecked();

        if (m_controlSettings) {
            m_controlSettings->seekDurationSeconds = m_seekDurationSeconds;
            m_controlSettings->fontPath = selectedFontPath;
            m_controlSettings->fontFamily = selectedFontFamily == m_defaultApplicationFont.family() && selectedFontPath.isEmpty() ? QString() : selectedFontFamily;
            m_controlSettings->fontSize = selectedFontSize;
            m_controlSettings->seekWheelMode = m_seekWheelMode;
            m_controlSettings->zoomWheelMode = m_zoomWheelMode;
            m_controlSettings->volumeWheelMode = m_volumeWheelMode;
            m_controlSettings->timerBesideProgress = m_timerBesideProgress;
            m_controlSettings->showVolumeOsd = m_showVolumeOsd;
            m_controlSettings->showSeekOsd = m_showSeekOsd;
            m_controlSettings->showFullscreenTitleBar = m_showFullscreenTitleBar;
            m_controlSettings->mainPanelIcons = m_mainPanelIcons;
            m_controlSettings->mainPanelIconSize = std::clamp(mainPanelIconSize->value(), 12, 36);
            m_mainPanelIconSize = m_controlSettings->mainPanelIconSize;
            m_controlSettings->returnFocusToVideoAfterMouseAction = m_returnFocusToVideoAfterMouseAction;
            m_controlSettings->verboseLogging = m_verboseLogging;
            m_controlSettings->panButton = m_panButton;
            m_controlSettings->doubleClickButton = m_doubleClickButton;
            m_controlSettings->volumeUpKey = m_volumeUpKey;
            m_controlSettings->volumeDownKey = m_volumeDownKey;
            m_controlSettings->muteKey = m_muteKey;
            m_controlSettings->seekBackwardKey = m_seekBackwardKey;
            m_controlSettings->seekForwardKey = m_seekForwardKey;
            m_controlSettings->loopAKey = m_loopAKey;
            m_controlSettings->loopBKey = m_loopBKey;
            m_controlSettings->loopClearKey = m_loopClearKey;
            m_controlSettings->zoomInKey = m_zoomInKey;
            m_controlSettings->zoomOutKey = m_zoomOutKey;
            m_controlSettings->zoomResetKey = m_zoomResetKey;
            m_controlSettings->frameBackKey = m_frameBackKey;
            m_controlSettings->frameForwardKey = m_frameForwardKey;
            m_controlSettings->switchSubtitlesKey = m_switchSubtitlesKey;
            m_controlSettings->switchAudioTrackKey = m_switchAudioTrackKey;
            m_controlSettings->playNextKey = m_playNextKey;
            m_controlSettings->playPreviousKey = m_playPreviousKey;
            m_controlSettings->subtitlePosUpKey = m_subtitlePosUpKey;
            m_controlSettings->subtitlePosDownKey = m_subtitlePosDownKey;
            m_controlSettings->subtitleSizeUpKey = m_subtitleSizeUpKey;
            m_controlSettings->subtitleSizeDownKey = m_subtitleSizeDownKey;
            m_controlSettings->captureScreenshotKey = m_captureScreenshotKey;
            m_controlSettings->rotateVideoKey = m_rotateVideoKey;
            m_controlSettings->speedUpKey = m_speedUpKey;
            m_controlSettings->speedDownKey = m_speedDownKey;
            m_controlSettings->speedJump = m_speedJump;
            m_controlSettings->holdSpeedKey = m_holdSpeedKey;
            m_controlSettings->cutWithZoom = m_cutWithZoom;
            m_controlSettings->pauseDuringAbCut = pauseDuringCutButton->isChecked();
            m_controlSettings->save();
            applyInterfaceFont(m_controlSettings->fontPath, m_controlSettings->fontFamily, m_controlSettings->fontSize);
        }
        updateSeekButtonLabels();
        applyMainPanelButtonMode();
        dialog.accept();
    });
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);

    // Keep the complete shortcut rows visible at larger font sizes whenever
    // the screen has room, and open the independent window near the player.
    dialog.adjustSize();
    dialog.resize(std::min(availableWidth - 40,
                           std::max(controlsWidth, dialog.sizeHint().width())),
                  560);
    dialog.move(frameGeometry().center() - dialog.rect().center());
    dialog.exec();
    m_controlsDialog = nullptr;
}

void MainWindow::mpvWakeupCallback(void* context) {
    auto* window = static_cast<MainWindow*>(context);
    if (!window) return;

    // mpv may call this from arbitrary threads. The callback must only notify
    // the GUI thread; all libmpv API work remains in pumpMpvEvents().
    //
    // Coalesce wakeups so a burst of mpv events results in one Qt event rather
    // than an unbounded queue of identical wakeup notifications.
    if (!window->m_mpvWakeQueued.exchange(true)) {
        emit window->mpvWakeup();
    }
}

QString MainWindow::mpvEventName(int eventId) const {
    switch (eventId) {
    case MPV_EVENT_NONE: return QStringLiteral("NONE");
    case MPV_EVENT_SHUTDOWN: return QStringLiteral("SHUTDOWN");
    case MPV_EVENT_START_FILE: return QStringLiteral("START_FILE");
    case MPV_EVENT_END_FILE: return QStringLiteral("END_FILE");
    case MPV_EVENT_FILE_LOADED: return QStringLiteral("FILE_LOADED");
    case MPV_EVENT_IDLE: return QStringLiteral("IDLE");
    case MPV_EVENT_TICK: return QStringLiteral("TICK");
    case MPV_EVENT_CLIENT_MESSAGE: return QStringLiteral("CLIENT_MESSAGE");
    case MPV_EVENT_VIDEO_RECONFIG: return QStringLiteral("VIDEO_RECONFIG");
    case MPV_EVENT_AUDIO_RECONFIG: return QStringLiteral("AUDIO_RECONFIG");
    case MPV_EVENT_SEEK: return QStringLiteral("SEEK");
    case MPV_EVENT_PLAYBACK_RESTART: return QStringLiteral("PLAYBACK_RESTART");
    case MPV_EVENT_PROPERTY_CHANGE: return QStringLiteral("PROPERTY_CHANGE");
    case MPV_EVENT_QUEUE_OVERFLOW: return QStringLiteral("QUEUE_OVERFLOW");
    case MPV_EVENT_LOG_MESSAGE: return QStringLiteral("LOG_MESSAGE");
    case MPV_EVENT_GET_PROPERTY_REPLY: return QStringLiteral("GET_PROPERTY_REPLY");
    case MPV_EVENT_SET_PROPERTY_REPLY: return QStringLiteral("SET_PROPERTY_REPLY");
    case MPV_EVENT_COMMAND_REPLY: return QStringLiteral("COMMAND_REPLY");
    default: return QStringLiteral("EVENT_%1").arg(eventId);
    }
}

bool MainWindow::initializeMpv() {
    if (m_runtimeLogger) m_runtimeLogger->initialize();
    m_runtimeLogger->append(QStringLiteral("initializeMpv: creating libmpv instance"));
    std::setlocale(LC_NUMERIC, "C");
    m_mpv = mpv_create();
    if (!m_mpv) { showError(QStringLiteral("Could not create libmpv instance.")); return false; }

    // libmpv's wakeup callback integrates its event queue with Qt's event loop.
    // Unlike the old fixed 10 ms timer, the GUI thread sleeps normally and is
    // woken only when libmpv has client events to deliver.
    mpv_set_wakeup_callback(m_mpv, &MainWindow::mpvWakeupCallback, this);

    const QByteArray wid = QByteArray::number(static_cast<qulonglong>(m_videoWidget->winId()));
    if (mpv_set_option_string(m_mpv, "wid", wid.constData()) < 0 ||
        mpv_set_option_string(m_mpv, "terminal", "no") < 0 ||
        mpv_set_option_string(m_mpv, "osc", "no") < 0 ||
        mpv_set_option_string(m_mpv, "idle", "yes") < 0 ||
        mpv_set_option_string(m_mpv, "keep-open", "no") < 0 ||
        mpv_set_option_string(m_mpv, "hwdec", "auto") < 0 ||
        mpv_set_option_string(m_mpv, "input-vo-keyboard", "no") < 0 ||
        mpv_set_option_string(m_mpv, "input-cursor-passthrough", "yes") < 0 ||
        mpv_set_option_string(m_mpv, "stop-screensaver", "yes") < 0 ||
        // Keep the video edge-to-edge in the available viewport while
        // preserving its native/container aspect ratio. Panscan=1 would
        // deliberately crop the image to fill the viewport.
        mpv_set_option_string(m_mpv, "panscan", "0.0") < 0 ||
        mpv_set_option_string(m_mpv, "keepaspect", "yes") < 0 ||
        mpv_set_option_string(m_mpv, "keepaspect-window", "yes") < 0) {
        showError(QStringLiteral("Could not configure libmpv.")); return false;
    }
    if (mpv_initialize(m_mpv) < 0) {
        m_runtimeLogger->append(QStringLiteral("initializeMpv: mpv_initialize FAILED"));
        showError(QStringLiteral("Could not initialize libmpv.")); return false;
    }
    m_runtimeLogger->append(QStringLiteral("initializeMpv: mpv_initialize succeeded"));
    // Observe UI state asynchronously: synchronous get_property calls on the
    // GUI thread can wait behind the decoder/core under load.
    mpv_observe_property(m_mpv, 1, "time-pos", MPV_FORMAT_DOUBLE);
    mpv_observe_property(m_mpv, 2, "duration", MPV_FORMAT_DOUBLE);
    mpv_observe_property(m_mpv, 3, "pause", MPV_FORMAT_FLAG);
    mpv_observe_property(m_mpv, 4, "mute", MPV_FORMAT_FLAG);
    mpv_observe_property(m_mpv, 5, "volume", MPV_FORMAT_DOUBLE);
    mpv_observe_property(m_mpv, 6, "hwdec-current", MPV_FORMAT_STRING);

    // Normal playback keeps mpv informational logging disabled because it can be
    // high-frequency. Verbose logging is an explicit opt-in from Controls.
    // Keep warnings/errors enabled during ordinary playback so rejected audio
    // filters are visible in diagnostics; verbose mode additionally enables info.
    const int logResult = mpv_request_log_messages(m_mpv, m_verboseLogging ? "info" : "warn");
    m_runtimeLogger->append(QStringLiteral("initializeMpv: mpv log level=%1, result=%2")
        .arg(m_verboseLogging ? QStringLiteral("info") : QStringLiteral("warn"))
        .arg(logResult));
    setPropertyDouble("saturation", m_saturation);
    setPropertyDouble("brightness", m_brightness);
    setPropertyDouble("contrast", m_contrast);
    setPropertyDouble("volume", 60.0);
    return true;
}

void MainWindow::loadFile(const QString& path) {
    if (!m_mpv || path.isEmpty()) return;
    clearAbLoop();
    const QFileInfo inputInfo(path);
    const QString suffix = inputInfo.suffix().toLower();
    if ((suffix == QStringLiteral("m3u") || suffix == QStringLiteral("m3u8")) &&
        loadPlaylistFile(path, false)) return;
    const QString absolute = inputInfo.absoluteFilePath();
    addToPlaylist(absolute);
    const int index = m_playlistController ? m_playlistController->indexOf(absolute) : -1;
    if (index >= 0) playPlaylistIndex(index);
    else {
        const QByteArray encoded = absolute.toUtf8();
        const char* args[] = {"loadfile", encoded.constData(), "replace", nullptr};
        mpv_command_async(m_mpv, 0, args);
    }
}

void MainWindow::addToPlaylist(const QString& path) {
    if (!m_playlistController || !m_playlist || path.isEmpty()) return;
    const QString absolute = QFileInfo(path).absoluteFilePath();
    const int existingIndex = m_playlistController->indexOf(absolute);
    if (existingIndex >= 0) {
        m_playlistController->setCurrentIndex(existingIndex);
        m_playlist->setCurrentRow(existingIndex);
        return;
    }
    const bool added = m_playlistController->addPath(absolute);
    if (!added) return;
    auto* item = new QListWidgetItem(m_playlist);
    item->setToolTip(absolute);
    item->setData(Qt::UserRole, absolute);

    auto* rowWidget = new QWidget(m_playlist);
    auto* rowLayout = new QHBoxLayout(rowWidget);
    rowLayout->setContentsMargins(6, 2, 4, 2);
    rowLayout->setSpacing(4);

    auto* removeButton = new QPushButton(QStringLiteral("x"), rowWidget);
    removeButton->setFixedSize(24, 24);
    removeButton->setToolTip(QStringLiteral("Remove this file from the playlist"));
    removeButton->setStyleSheet(QStringLiteral(
        "QPushButton{background:#2b2b2b;color:#ddd;border:0;border-radius:4px;font-weight:700;}"
        "QPushButton:hover{background:#8b2f2f;color:#fff;}"));
    connect(removeButton, &QPushButton::clicked, this, [this, item] {
        if (m_playlist) removePlaylistItem(m_playlist->row(item));
    });
    rowLayout->addWidget(removeButton);

    auto* fileLabel = new QLabel(QFileInfo(absolute).fileName(), rowWidget);
    fileLabel->setToolTip(absolute);
    fileLabel->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    fileLabel->setTextInteractionFlags(Qt::NoTextInteraction);
    fileLabel->setProperty("playlist-path", absolute);
    fileLabel->installEventFilter(this);
    rowLayout->addWidget(fileLabel, 1);

    m_playlist->setItemWidget(item, rowWidget);
    item->setSizeHint(rowWidget->sizeHint());

    if (m_playlistController->count() == 1) {
        m_playlistController->setCurrentIndex(0);
        m_playlist->setCurrentRow(0);
    }
    updatePlaylistCurrentRowStyle();
}

void MainWindow::playPlaylistIndex(int index, bool promptResume) {
    if (!m_playlistController || !m_playlist || index < 0 || index >= m_playlistController->count()) return;
    saveCurrentPlaybackPosition();

    // Skip entries that have disappeared since they were added to the playlist.
    // Keep scanning forward so one missing item never blocks the remaining queue.
    QString path;
    int playableIndex = index;
    for (; playableIndex < m_playlistController->count(); ++playableIndex) {
        path = m_playlistController->pathAt(playableIndex);
        if (!path.isEmpty() && QFileInfo(path).isFile()) break;

        const QString missingName = QFileInfo(path).fileName().isEmpty()
            ? QStringLiteral("Unknown file") : QFileInfo(path).fileName();
        const QString notice = QStringLiteral("Missing file skipped: %1").arg(missingName);
        showPlaybackOsd(notice);
        m_runtimeLogger->append(QStringLiteral("PLAYLIST SKIP MISSING: %1").arg(path));
    }
    if (playableIndex >= m_playlistController->count()) {
        m_runtimeLogger->append(QStringLiteral("PLAYLIST: no playable items remain after index %1").arg(index));
        return;
    }

    // A newly selected file starts with normal hardware decoding and
    // no manual rotation or flip transforms.
    if (m_videoTransformer) m_videoTransformer->reset();

    m_playlistController->setCurrentIndex(playableIndex);
    m_playlist->setCurrentRow(playableIndex);
    updatePlaylistCurrentRowStyle();
    const QByteArray encoded = path.toUtf8();
    const char* args[] = {"loadfile", encoded.constData(), "replace", nullptr};
    if (m_mpv) mpv_command_async(m_mpv, 0, args);
    m_promptResumeNextLoad = promptResume;
    m_pendingResumePath = path;
    setWindowTitle(QStringLiteral("%1 - Rex Player").arg(QFileInfo(path).fileName()));
}

void MainWindow::updatePlaylistCurrentRowStyle() {
    if (!m_playlist) return;

    for (int i = 0; i < m_playlist->count(); ++i) {
        auto* rowWidget = m_playlist->itemWidget(m_playlist->item(i));
        if (!rowWidget) continue;

        const bool current = i == m_playlist->currentRow();
        rowWidget->setStyleSheet(current
            ? QStringLiteral(
                  "QWidget{background:#18352b;color:#e8f5ee;border-radius:4px;}"
                  "QLabel{background:transparent;color:#e8f5ee;}"
                  "QPushButton{background:#24463a;color:#dff3e8;border:0;border-radius:4px;font-weight:700;}"
                  "QPushButton:hover{background:#35634f;color:#fff;}")
            : QStringLiteral(
                  "QWidget{background:transparent;color:#eee;}"
                  "QLabel{background:transparent;color:#eee;}"
                  "QPushButton{background:#2b2b2b;color:#ddd;border:0;border-radius:4px;font-weight:700;}"
                  "QPushButton:hover{background:#8b2f2f;color:#fff;}"));
    }

    m_lastPlaylistHighlightIndex = m_playlist->currentRow();
}

void MainWindow::syncPlaylistSelection() {
    if (!m_playlistController || !m_playlist) return;

    const int index = m_playlistController->currentIndex();
    const int validIndex =
        (index >= 0 && index < m_playlist->count()) ? index : -1;

    // The UI timer runs every 250 ms; only touch selection styling when the
    // selected playlist item has actually changed.
    if (validIndex == m_lastPlaylistHighlightIndex) return;

    if (validIndex >= 0 && m_playlist->currentRow() != validIndex)
        m_playlist->setCurrentRow(validIndex);

    updatePlaylistCurrentRowStyle();
    m_lastPlaylistHighlightIndex = validIndex;
}

void MainWindow::command(const char** args) {
    if (!m_mpv || !args) return;
    QStringList parts;
    for (int i = 0; args[i] != nullptr; ++i) parts << QString::fromUtf8(args[i]);
    m_runtimeLogger->append(QStringLiteral("COMMAND async: %1").arg(parts.join(QStringLiteral(" | "))));
    const int result = mpv_command_async(m_mpv, 0, args);
    if (result < 0) {
        m_runtimeLogger->append(QStringLiteral("COMMAND submit FAILED: %1").arg(result));
    }
}
void MainWindow::togglePause() {
    if (!m_mpv) return;

    // mpv becomes idle after Stop. Treat Play as reload of the last selected
    // playlist item so the existing resume/start-over/ask preference is applied.
    int idleActive = 0;
    const bool isIdle = mpv_get_property(m_mpv, "idle-active", MPV_FORMAT_FLAG, &idleActive) >= 0 &&
                        idleActive != 0;
    if (isIdle) {
        int index = m_playlistController ? m_playlistController->currentIndex() : -1;
        if (index < 0 && m_playlistController && !m_pendingResumePath.isEmpty())
            index = m_playlistController->indexOf(m_pendingResumePath);
        if (index >= 0) {
            playPlaylistIndex(index, true);
            return;
        }
        if (!m_pendingResumePath.isEmpty() && QFileInfo::exists(m_pendingResumePath)) {
            loadFile(m_pendingResumePath);
            return;
        }
    }

    const char* args[] = {"cycle", "pause", nullptr};
    command(args);
}

void MainWindow::stopPlayback() {
    if (!m_mpv) return;
    saveCurrentPlaybackPosition();
    const char* args[] = {"stop", nullptr};
    command(args);
}
void MainWindow::seekBackward() {
    const QByteArray seconds = QByteArray::number(-m_seekDurationSeconds);
    const char* args[] = {"seek", seconds.constData(), "relative", "exact", nullptr};
    command(args);
    if (m_showSeekOsd) showSeekPlaybackOsd(-m_seekDurationSeconds);
}
void MainWindow::seekForward() {
    const QByteArray seconds = QByteArray::number(m_seekDurationSeconds);
    const char* args[] = {"seek", seconds.constData(), "relative", "exact", nullptr};
    command(args);
    if (m_showSeekOsd) showSeekPlaybackOsd(m_seekDurationSeconds);
}
void MainWindow::seekTo(int value) { const double duration = getPropertyDouble("duration"); if (duration > 0) setPropertyDouble("time-pos", duration * value / 1000.0); }
void MainWindow::setVolume(int value) {
    setPropertyDouble("volume", value);
    if (m_showVolumeOsd) showPlaybackOsd(QStringLiteral("Volume %1%").arg(value));
}
void MainWindow::volumeUp() { m_volumeSlider->setValue(std::clamp(m_volumeSlider->value() + 5, 0, 100)); }
void MainWindow::volumeDown() { m_volumeSlider->setValue(std::clamp(m_volumeSlider->value() - 5, 0, 100)); }
void MainWindow::toggleMute() { const char* args[] = {"cycle", "mute", nullptr}; command(args); }
double MainWindow::getPropertyDouble(const char* name) const { if (!m_mpv) return 0.0; double value = 0.0; return mpv_get_property(m_mpv, name, MPV_FORMAT_DOUBLE, &value) >= 0 ? value : 0.0; }
QString MainWindow::getPropertyString(const char* name) const { if (!m_mpv) return {}; char* value = nullptr; if (mpv_get_property(m_mpv, name, MPV_FORMAT_STRING, &value) < 0 || !value) return {}; const QString result = QString::fromUtf8(value); mpv_free(value); return result; }
void MainWindow::setPropertyDouble(const char* name, double value) {
    if (!m_mpv) return;
    const QString propertyName = QString::fromUtf8(name);
    // Pan values change on nearly every mouse-move event. Keep routine pan
    // updates out of normal logs; verbose mode still records them for diagnosis.
    if (m_verboseLogging || (propertyName != QStringLiteral("video-pan-x") &&
                             propertyName != QStringLiteral("video-pan-y"))) {
        m_runtimeLogger->append(QStringLiteral("SET_PROPERTY async: %1=%2")
            .arg(propertyName).arg(QString::number(value, 'g', 12)));
    }
    const int result = mpv_set_property_async(m_mpv, 0, name, MPV_FORMAT_DOUBLE, &value);
    if (result < 0) m_runtimeLogger->append(QStringLiteral("SET_PROPERTY submit FAILED: %1 result=%2").arg(QString::fromUtf8(name)).arg(result));
}

void MainWindow::applyBrightnessBoost() {
    // Avoid submitting video filters while idle or for audio-only media.
    if (!m_mpv || !m_hasVideoTrack) return;

    // FFmpeg's eq gamma is independent of mpv's VO brightness property.
    // 100% maps to gamma=1.0 (identity); 500% maps to gamma=3.0.
    // Higher gamma lifts shadow/mid-tone detail without changing the saved
    // value or runtime state of the regular Brightness slider.
    const int boost = std::clamp(m_brightnessBoost, 100, 500);
    const double gamma = 1.0 + (boost - 100) / 200.0;
    const QString filter = QStringLiteral("@rex-brightness:lavfi=[eq=gamma=%1:gamma_weight=0.85]")
        .arg(gamma, 0, 'f', 3);
    const QByteArray encoded = filter.toUtf8();
    const char* args[] = {"vf", "add", encoded.constData(), nullptr};
    const int result = mpv_command_async(m_mpv, kBrightnessBoostCommandId, args);

    if (m_runtimeLogger) {
        m_runtimeLogger->append(QStringLiteral("DISPLAY: submitting independent brightness filter: %1").arg(filter));
        if (result < 0) {
            m_runtimeLogger->append(QStringLiteral("DISPLAY: brightness filter command could not be queued: %1")
                .arg(QString::fromUtf8(mpv_error_string(result))));
        }
    }
}
void MainWindow::updateSeekButtonLabels() { if (!m_seekBackButton || !m_seekForwardButton) return; m_seekBackButton->setToolTip(QStringLiteral("Seek backward")); m_seekForwardButton->setToolTip(QStringLiteral("Seek forward")); }
void MainWindow::adjustVideoZoom(double amount) { setPropertyDouble("video-zoom", std::clamp(getPropertyDouble("video-zoom") + amount, -2.0, 3.0)); }
void MainWindow::resizeWindowForVideoAspect() {
    if (m_audioModeActive || !m_mpv || isFullScreen() || isMaximized() || isMinimized() || !m_videoWidget) return;

    int64_t displayWidth = 0;
    int64_t displayHeight = 0;
    const bool haveDisplayWidth =
        mpv_get_property(m_mpv, "video-out-params/dw", MPV_FORMAT_INT64, &displayWidth) >= 0;
    const bool haveDisplayHeight =
        mpv_get_property(m_mpv, "video-out-params/dh", MPV_FORMAT_INT64, &displayHeight) >= 0;

    if (!haveDisplayWidth || !haveDisplayHeight || displayWidth <= 0 || displayHeight <= 0) {
        mpv_get_property(m_mpv, "video-params/w", MPV_FORMAT_INT64, &displayWidth);
        mpv_get_property(m_mpv, "video-params/h", MPV_FORMAT_INT64, &displayHeight);
    }

    if (displayWidth <= 0 || displayHeight <= 0) return;

    const double aspect = static_cast<double>(displayWidth) /
                          static_cast<double>(displayHeight);
    if (!std::isfinite(aspect) || aspect <= 0.0) return;

    QScreen* currentScreen = screen();
    if (!currentScreen) currentScreen = QGuiApplication::primaryScreen();
    if (!currentScreen) return;

    const QRect available = currentScreen->availableGeometry();
    const int screenMargin = 32;
    const int controlsHeight = m_controls ? m_controls->sizeHint().height() : 0;
    const int maxVideoWidth = std::max(320, available.width() - screenMargin * 2);
    const int maxVideoHeight = std::max(180, available.height() - controlsHeight - screenMargin * 2);

    const int preferredWidth = std::clamp(m_videoWidget->width(), 640, 1400);
    int videoWidth = std::min(preferredWidth, maxVideoWidth);
    int videoHeight = static_cast<int>(std::lround(videoWidth / aspect));

    if (videoHeight > maxVideoHeight) {
        videoHeight = maxVideoHeight;
        videoWidth = static_cast<int>(std::lround(videoHeight * aspect));
    }

    videoWidth = std::clamp(videoWidth, 320, maxVideoWidth);
    videoHeight = std::clamp(
        static_cast<int>(std::lround(videoWidth / aspect)),
        180,
        maxVideoHeight);

    videoWidth = std::min(
        videoWidth,
        static_cast<int>(std::lround(videoHeight * aspect)));
    videoHeight = static_cast<int>(std::lround(videoWidth / aspect));

    const int targetHeight = videoHeight + controlsHeight;
    if (targetHeight <= 0 || videoWidth <= 0) return;

    resize(videoWidth, targetHeight);
}

void MainWindow::captureScreenshot() {
    if (!m_screenshotController || !m_mpv || getPropertyString("filename").isEmpty()) {
        showError(QStringLiteral("REX Player — No video is currently loaded"));
        return;
    }
    m_screenshotController->capture(windowTitle(), getPropertyString("path"));
}

void MainWindow::showDisplayDialog() {
    if (m_displayController) m_displayController->showDialog();
}

void MainWindow::saveLogReport() {
    if (m_diagnosticReporter) m_diagnosticReporter->saveReport();
}

void MainWindow::rotateVideo90() {
    if (!m_videoTransformer) return;
    const int nextRotation = (m_videoTransformer->rotation() + 90) % 360;
    m_videoTransformer->setRotation(nextRotation);
    m_runtimeLogger->append(QStringLiteral("USER ACTION: Rotate clicked; new rotation=%1").arg(nextRotation));
    m_videoTransformer->apply();
    QTimer::singleShot(100, this, &MainWindow::resizeWindowForVideoAspect);
}

void MainWindow::toggleFlipHorizontal() {
    if (!m_videoTransformer) return;
    m_videoTransformer->toggleFlipHorizontal();
    m_runtimeLogger->append(QStringLiteral("USER ACTION: Flip H clicked; new state=%1")
        .arg(m_videoTransformer->flipHorizontal() ? QStringLiteral("on") : QStringLiteral("off")));
    m_videoTransformer->apply();
    QTimer::singleShot(100, this, &MainWindow::resizeWindowForVideoAspect);
}

void MainWindow::toggleFlipVertical() {
    if (!m_videoTransformer) return;
    m_videoTransformer->toggleFlipVertical();
    m_runtimeLogger->append(QStringLiteral("USER ACTION: Flip V clicked; new state=%1")
        .arg(m_videoTransformer->flipVertical() ? QStringLiteral("on") : QStringLiteral("off")));
    m_videoTransformer->apply();
    QTimer::singleShot(100, this, &MainWindow::resizeWindowForVideoAspect);
}

void MainWindow::showCropDialog() {
    if (!m_mpv) return;
    int64_t sourceWidth = 0, sourceHeight = 0;
    mpv_get_property(m_mpv, "video-params/w", MPV_FORMAT_INT64, &sourceWidth);
    mpv_get_property(m_mpv, "video-params/h", MPV_FORMAT_INT64, &sourceHeight);
    const int maxWidth = std::max(2, static_cast<int>(sourceWidth > 0 ? sourceWidth : 7680));
    const int maxHeight = std::max(2, static_cast<int>(sourceHeight > 0 ? sourceHeight : 4320));
    QDialog dialog(this);
    dialog.setWindowTitle(QStringLiteral("Crop"));
    auto* layout = new QVBoxLayout(&dialog);
    auto* dimensions = new QHBoxLayout();
    auto* heightLabel = new QLabel(QStringLiteral("Height"), &dialog);
    auto* height = new QSpinBox(&dialog);
    height->setRange(2, maxHeight); height->setSingleStep(2); height->setSuffix(QStringLiteral(" px"));
    height->setValue(std::clamp(m_cropHeight, 2, maxHeight));
    auto* separator = new QLabel(QStringLiteral("×"), &dialog);
    auto* widthLabel = new QLabel(QStringLiteral("Width"), &dialog);
    auto* width = new QSpinBox(&dialog);
    width->setRange(2, maxWidth); width->setSingleStep(2); width->setSuffix(QStringLiteral(" px"));
    width->setValue(std::clamp(m_cropWidth, 2, maxWidth));
    dimensions->addWidget(heightLabel); dimensions->addWidget(height, 1); dimensions->addWidget(separator);
    dimensions->addWidget(widthLabel); dimensions->addWidget(width, 1); layout->addLayout(dimensions);
    auto* verticalLabel = new QLabel(QStringLiteral("Vertical position"), &dialog);
    auto* vertical = new QSlider(Qt::Horizontal, &dialog);
    vertical->setRange(0, 1000); vertical->setFixedWidth(200); vertical->setValue(m_cropYPercent);
    layout->addWidget(verticalLabel); layout->addWidget(vertical, 0, Qt::AlignLeft);
    auto* horizontalLabel = new QLabel(QStringLiteral("Horizontal position"), &dialog);
    auto* horizontal = new QSlider(Qt::Horizontal, &dialog);
    horizontal->setRange(0, 1000); horizontal->setFixedWidth(200); horizontal->setValue(m_cropXPercent);
    layout->addWidget(horizontalLabel); layout->addWidget(horizontal, 0, Qt::AlignLeft);
    auto updateCropValues = [this, height, width, vertical, horizontal] {
        m_cropHeight = height->value(); m_cropWidth = width->value();
        m_cropYPercent = vertical->value(); m_cropXPercent = horizontal->value();
        if (m_cropEnabled) applyVideoCrop();
    };
    connect(height, qOverload<int>(&QSpinBox::valueChanged), &dialog, [updateCropValues](int) { updateCropValues(); });
    connect(width, qOverload<int>(&QSpinBox::valueChanged), &dialog, [updateCropValues](int) { updateCropValues(); });
    connect(vertical, &QSlider::valueChanged, &dialog, [updateCropValues](int) { updateCropValues(); });
    connect(horizontal, &QSlider::valueChanged, &dialog, [updateCropValues](int) { updateCropValues(); });
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close, &dialog);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    layout->addWidget(buttons);
    if (m_cropEnabled) applyVideoCrop();
    dialog.exec();
}

void MainWindow::applyVideoCrop() {
    if (!m_mpv || !m_cropEnabled) return;
    int64_t sourceWidth = 0, sourceHeight = 0;
    mpv_get_property(m_mpv, "video-params/w", MPV_FORMAT_INT64, &sourceWidth);
    mpv_get_property(m_mpv, "video-params/h", MPV_FORMAT_INT64, &sourceHeight);
    if (sourceWidth < 2 || sourceHeight < 2) return;
    const int width = std::clamp(m_cropWidth, 2, static_cast<int>(sourceWidth));
    const int height = std::clamp(m_cropHeight, 2, static_cast<int>(sourceHeight));
    const double x = static_cast<double>(m_cropXPercent) / 1000.0;
    const double y = static_cast<double>(m_cropYPercent) / 1000.0;
    const QString filter = QStringLiteral("@rex-crop:crop=%1:%2:(iw-%1)*%3:(ih-%2)*%4")
        .arg(width).arg(height).arg(QString::number(x, 'f', 4), QString::number(y, 'f', 4));
    const char* removeArgs[] = {"vf", "remove", "@rex-crop", nullptr}; command(removeArgs);
    const QByteArray encoded = filter.toUtf8();
    const char* addArgs[] = {"vf", "add", encoded.constData(), nullptr}; command(addArgs);
    if (m_runtimeLogger) m_runtimeLogger->append(QStringLiteral("CROP: enabled width=%1 height=%2 x-position=%3 y-position=%4")
        .arg(width).arg(height).arg(m_cropXPercent).arg(m_cropYPercent));
}

void MainWindow::clearVideoCrop() {
    if (!m_mpv) return;
    const char* args[] = {"vf", "remove", "@rex-crop", nullptr}; command(args);
    if (m_runtimeLogger) m_runtimeLogger->append(QStringLiteral("CROP: disabled"));
}

void MainWindow::resetVideoTransform() { setPropertyDouble("video-zoom", 0.0); setPropertyDouble("video-pan-x", 0.0); setPropertyDouble("video-pan-y", 0.0); m_videoPanX = 0.0; m_videoPanY = 0.0; }
void MainWindow::setAbLoopStart() { if (getPropertyDouble("duration") <= 0.0) return; const double position = getPropertyDouble("time-pos"); clearAbLoop(); m_abLoopStart = position; setPropertyDouble("ab-loop-a", position); updateAbLoopLabel(); }
void MainWindow::setAbLoopEnd() { const double position = getPropertyDouble("time-pos"); if (m_abLoopStart < 0.0 || position <= m_abLoopStart) return; m_abLoopEnd = position; setPropertyDouble("ab-loop-a", m_abLoopStart); setPropertyDouble("ab-loop-b", m_abLoopEnd); updateAbLoopLabel(); }
void MainWindow::clearAbLoop() { static char noLoop[] = "no"; char* value = noLoop; if (m_mpv) { mpv_set_property_async(m_mpv, 0, "ab-loop-a", MPV_FORMAT_STRING, &value); mpv_set_property_async(m_mpv, 0, "ab-loop-b", MPV_FORMAT_STRING, &value); } m_abLoopStart = -1.0; m_abLoopEnd = -1.0; updateAbLoopLabel(); }
void MainWindow::updateAbLoopLabel() { if (!m_abLoopLabel) return; if (m_abLoopStart < 0.0) m_abLoopLabel->setText(QStringLiteral("A-B: Off")); else if (m_abLoopEnd < 0.0) m_abLoopLabel->setText(QStringLiteral("A-B: %1 — …").arg(formatTime(m_abLoopStart))); else m_abLoopLabel->setText(QStringLiteral("A-B: %1 — %2").arg(formatTime(m_abLoopStart), formatTime(m_abLoopEnd))); }
void MainWindow::stepFrame(bool forward) { const char* args[] = {forward ? "frame-step" : "frame-back-step", nullptr}; command(args); }
void MainWindow::toggleHardwareDecoding() { if (!m_mpv) return; const char* args[] = {"cycle-values", "hwdec", "auto", "no", nullptr}; command(args); }

void MainWindow::restoreCutPlaybackState() {
    if (!m_mpv) return;

    if (m_cutHwdecChanged) {
        const QByteArray original = m_cutOriginalHwdec.toUtf8();
        const int result = mpv_set_property_string(m_mpv, "hwdec", original.constData());
        const QString restoredHwdec = getPropertyString("hwdec").trimmed();
        const bool verified = result >= 0 && restoredHwdec == m_cutOriginalHwdec;
        if (m_runtimeLogger) {
            m_runtimeLogger->append(
                QStringLiteral("A-B CUT RESTORE: hwdec_requested=%1 result=%2 hwdec_observed=%3 verified=%4")
                    .arg(m_cutOriginalHwdec, QString::number(result), restoredHwdec,
                         verified ? QStringLiteral("yes") : QStringLiteral("no")));
        }
        m_cutHwdecChanged = false;
        m_cutOriginalHwdec.clear();
    } else if (m_runtimeLogger) {
        m_runtimeLogger->append(QStringLiteral("A-B CUT RESTORE: hwdec_changed=no; original setting left untouched"));
    }

    if (m_cutPlaybackPaused) {
        const char* restorePauseArgs[] = {
            "set", "pause", m_cutWasPaused ? "yes" : "no", nullptr
        };
        const int result = mpv_command(m_mpv, restorePauseArgs);
        const bool observedPaused = getPropertyDouble("pause") >= 0.5;
        const bool verified = result >= 0 && observedPaused == m_cutWasPaused;
        if (m_runtimeLogger) {
            m_runtimeLogger->append(
                QStringLiteral("A-B CUT RESTORE: playback_requested=%1 pause_command_result=%2 paused_observed=%3 verified=%4")
                    .arg(m_cutWasPaused ? QStringLiteral("paused") : QStringLiteral("playing"))
                    .arg(result)
                    .arg(observedPaused ? QStringLiteral("yes") : QStringLiteral("no"))
                    .arg(verified ? QStringLiteral("yes") : QStringLiteral("no")));
        }
        m_cutPlaybackPaused = false;
    } else if (m_runtimeLogger) {
        m_runtimeLogger->append(QStringLiteral("A-B CUT RESTORE: playback_state_changed_by_cut=no"));
    }
}

void MainWindow::cutAbSelection() {
    if (!m_mpv) return;
    if (m_abLoopStart < 0.0 || m_abLoopEnd <= m_abLoopStart) {
        QMessageBox::information(this, QStringLiteral("Cut A-B"), QStringLiteral("Set both A and B points first."));
        return;
    }
    if (m_cutProcess && m_cutProcess->state() != QProcess::NotRunning) {
        QMessageBox::information(this, QStringLiteral("Cut A-B"), QStringLiteral("An A-B cut is already in progress."));
        return;
    }

    const QString ffmpeg = findFfmpegExecutable();
    if (ffmpeg.isEmpty()) {
        m_runtimeLogger->append(QStringLiteral("A-B CUT: FFmpeg not found beside the application or on PATH"));
        QMessageBox::warning(this, QStringLiteral("FFmpeg not found"),
                             QStringLiteral("FFmpeg could not be found beside REX Player or on the system PATH. "
                                            "Please reinstall REX Player or install FFmpeg."));
        return;
    }
    m_runtimeLogger->append(QStringLiteral("A-B CUT: using FFmpeg executable: %1").arg(ffmpeg));

    QString inputPath = getPropertyString("path").trimmed();
    const QUrl inputUrl(inputPath);
    if (inputUrl.isLocalFile()) inputPath = inputUrl.toLocalFile();
    const QFileInfo inputInfo(inputPath);
    if (!inputInfo.isFile()) {
        QMessageBox::warning(this, QStringLiteral("Cut A-B"), QStringLiteral("The current media is not a local file."));
        return;
    }

    const double duration = m_abLoopEnd - m_abLoopStart;
    const QString start = QString::number(m_abLoopStart, 'f', 6);
    const QString length = QString::number(duration, 'f', 6);
    const QString suffix = inputInfo.suffix();
    const QString defaultName = inputInfo.dir().filePath(
        inputInfo.completeBaseName() + QStringLiteral("_AB_cut") +
        (suffix.isEmpty() ? QString() : QStringLiteral(".") + suffix));
    const QString filter = suffix.isEmpty()
        ? QStringLiteral("All files (*)")
        : QStringLiteral("%1 (*.%1);;All files (*)").arg(suffix);
    const QString outputPath = QFileDialog::getSaveFileName(this, QStringLiteral("Save A-B cut"), defaultName, filter);
    if (outputPath.isEmpty()) return;

    const QFileInfo outputInfo(outputPath);
    if (outputInfo.absoluteFilePath() == inputInfo.absoluteFilePath()) {
        QMessageBox::warning(this, QStringLiteral("Cut A-B"), QStringLiteral("The output file must be different from the input file."));
        return;
    }
    if (outputInfo.exists()) {
        const auto answer = QMessageBox::question(
            this, QStringLiteral("Overwrite file?"),
            QStringLiteral("%1 already exists. Replace it?").arg(outputInfo.fileName()),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
        if (answer != QMessageBox::Yes) return;
    }

    m_cutOutputPath = outputPath;
    m_cutFfmpegPath = ffmpeg;
    m_cutExpectedDurationUs = static_cast<qint64>(duration * 1000000.0);
    m_cutProgressUs = 0;
    if (m_cutProgressBar) {
        m_cutProgressBar->setValue(0);
        m_cutProgressBar->setToolTip(QStringLiteral("A-B cut started; estimating remaining time…"));
        m_cutProgressBar->setVisible(true);
    }
    m_cutSoftwareFallbackArgs.clear();
    m_cutEncoderName.clear();
    m_cutUsingHardwareEncoder = false;
    m_cutStartedAtMs = QDateTime::currentMSecsSinceEpoch();
    m_cutFrameCount = 0;
    m_cutProgressBuffer.clear();
    m_cutLastProgressAtMs = QDateTime::currentMSecsSinceEpoch();
    m_cutLastLoggedProgressFrame = -1;
    m_cutLastProgressLogAtMs = 0;
    m_cutProcess = new QProcess(this);
    m_cutProcess->setProcessChannelMode(QProcess::SeparateChannels);
    m_cutAbButton->setEnabled(false);

    // Parse FFmpeg's machine-readable progress stream for an accurate frame
    // count, without writing per-frame progress into the runtime log.
    connect(m_cutProcess, &QProcess::readyReadStandardOutput, this, [this] {
        m_cutProgressBuffer += QString::fromLocal8Bit(m_cutProcess->readAllStandardOutput());
        int newline = -1;
        while ((newline = m_cutProgressBuffer.indexOf(QLatin1Char('\n'))) >= 0) {
            const QString line = m_cutProgressBuffer.left(newline).trimmed();
            m_cutProgressBuffer.remove(0, newline + 1);
            if (line.startsWith(QStringLiteral("frame="))) {
                bool ok = false;
                const qint64 frames = line.mid(6).trimmed().toLongLong(&ok);
                if (ok && frames >= 0) {
                    m_cutFrameCount = frames;
                    m_cutLastProgressAtMs = QDateTime::currentMSecsSinceEpoch();
                    const qint64 now = QDateTime::currentMSecsSinceEpoch();
                    if (m_runtimeLogger && frames != m_cutLastLoggedProgressFrame &&
                        (m_cutLastProgressLogAtMs == 0 || now - m_cutLastProgressLogAtMs >= 5000)) {
                        m_cutLastLoggedProgressFrame = frames;
                        m_cutLastProgressLogAtMs = now;
                        m_runtimeLogger->append(QStringLiteral("A-B CUT PROGRESS: encoder=%1 frames=%2 elapsed_ms=%3")
                            .arg(m_cutEncoderName)
                            .arg(frames)
                            .arg(m_cutStartedAtMs > 0 ? now - m_cutStartedAtMs : 0));
                    }
                }
            } else if (line.startsWith(QStringLiteral("out_time_ms="))) {
                bool ok = false;
                const qint64 progressUs = line.mid(QStringLiteral("out_time_ms=").size()).trimmed().toLongLong(&ok);
                if (ok && progressUs >= 0) {
                    m_cutProgressUs = progressUs;
                    m_cutLastProgressAtMs = QDateTime::currentMSecsSinceEpoch();
                    if (m_cutProgressBar && m_cutExpectedDurationUs > 0) {
                        const int percent = static_cast<int>(std::clamp<qint64>(
                            progressUs * 100 / m_cutExpectedDurationUs, 0, 100));
                        m_cutProgressBar->setValue(percent);
                        const qint64 elapsedMs = m_cutStartedAtMs > 0
                            ? QDateTime::currentMSecsSinceEpoch() - m_cutStartedAtMs : 0;
                        QString etaText = QStringLiteral("Estimating time remaining…");
                        if (progressUs > 0 && elapsedMs > 0) {
                            const double fraction = std::min(1.0, static_cast<double>(progressUs) /
                                                                  static_cast<double>(m_cutExpectedDurationUs));
                            if (fraction > 0.001) {
                                const qint64 remainingSeconds = static_cast<qint64>(
                                    (static_cast<double>(elapsedMs) / fraction - elapsedMs) / 1000.0);
                                etaText = QStringLiteral("Estimated time remaining: %1")
                                    .arg(remainingSeconds < 60
                                             ? QStringLiteral("%1 sec").arg(std::max<qint64>(0, remainingSeconds))
                                             : QStringLiteral("%1 min %2 sec").arg(remainingSeconds / 60).arg(remainingSeconds % 60));
                            }
                        }
                        m_cutProgressBar->setToolTip(QStringLiteral("A-B cut: %1%\n%2")
                            .arg(percent).arg(etaText));
                    }
                }
            } else if (line.startsWith(QStringLiteral("out_time=")) ||
                       line.startsWith(QStringLiteral("progress="))) {
                m_cutLastProgressAtMs = QDateTime::currentMSecsSinceEpoch();
            }
        }
    });

    m_cutLastProgressAtMs = QDateTime::currentMSecsSinceEpoch();
    m_cutLastLoggedProgressFrame = -1;
    m_cutWatchdogTimer.stop();
    m_cutWatchdogTimer.setInterval(1000);
    m_cutWatchdogTimer.setSingleShot(false);
    if (!m_cutWatchdogConnected) {
        connect(&m_cutWatchdogTimer, &QTimer::timeout, this, [this] {
            if (!m_cutProcess || m_cutProcess->state() == QProcess::NotRunning) {
                m_cutWatchdogTimer.stop();
                return;
            }
            if (!m_cutUsingHardwareEncoder) return;
            const qint64 now = QDateTime::currentMSecsSinceEpoch();
            const qint64 silentMs = now - m_cutLastProgressAtMs;
            if (silentMs >= 20000) {
                if (m_runtimeLogger) {
                    m_runtimeLogger->append(QStringLiteral(
                        "A-B CUT WATCHDOG: hardware encoder=%1 made no progress for %2 ms; terminating hardware attempt to trigger software fallback")
                        .arg(m_cutEncoderName).arg(silentMs));
                }
                m_cutWatchdogTimer.stop();
                m_cutProcess->kill();
            }
        });
        m_cutWatchdogConnected = true;
    }
    m_cutWatchdogTimer.start();

    connect(m_cutProcess, &QProcess::finished, this, [this](int exitCode, QProcess::ExitStatus exitStatus) {
        m_cutWatchdogTimer.stop();
        const QString error = QString::fromLocal8Bit(m_cutProcess->readAllStandardError()).trimmed();
        const QString output = m_cutOutputPath;
        const bool success = exitStatus == QProcess::NormalExit && exitCode == 0 &&
                             QFileInfo::exists(output) && QFileInfo(output).size() > 0;

        // Hardware encoders can be listed by FFmpeg even when the installed
        // driver/GPU cannot initialize them. Retry the same transformed cut
        // once with the known-good software encoder instead of failing.
        if (!success && m_cutUsingHardwareEncoder && !m_cutSoftwareFallbackArgs.isEmpty()) {
            const bool partialRemoved = !QFileInfo::exists(output) || QFile::remove(output);
            const QString failedHardwareEncoder = m_cutEncoderName;
            m_cutUsingHardwareEncoder = false;
            m_cutEncoderName = QStringLiteral("libx264 (software fallback)");
            m_cutStartedAtMs = QDateTime::currentMSecsSinceEpoch();
            m_cutFrameCount = 0;
            m_cutProgressBuffer.clear();
            m_cutLastProgressAtMs = m_cutStartedAtMs;
            m_cutLastLoggedProgressFrame = -1;
            m_cutLastProgressLogAtMs = 0;
            m_cutWatchdogTimer.start();
            if (m_runtimeLogger) {
                m_runtimeLogger->append(
                    QStringLiteral("A-B CUT ENCODING FALLBACK: from=hardware encoder=%1 to=software encoder=%2 reason=hardware_attempt_failed exit_code=%3 partial_output_removed=%4 details=%5")
                        .arg(failedHardwareEncoder,
                             m_cutEncoderName,
                             QString::number(exitCode),
                             partialRemoved ? QStringLiteral("yes") : QStringLiteral("no"),
                             error.isEmpty() ? QStringLiteral("FFmpeg exited abnormally or returned no output")
                                             : error));
                m_runtimeLogger->append(
                    QStringLiteral("A-B CUT ENCODING: retrying with software encoder=%1 memory_guard=threads:2,preset:ultrafast")
                        .arg(m_cutEncoderName));
            }
            m_cutProcess->start(m_cutFfmpegPath, m_cutSoftwareFallbackArgs);
            if (m_runtimeLogger)
                m_runtimeLogger->append(QStringLiteral("A-B CUT ENCODING FALLBACK: software process start requested"));
            return;
        }

        // Keep the playback decoder and pause state unchanged across a hardware
        // failure/software retry. Restore both only after the final attempt.
        m_cutWatchdogTimer.stop();
        if (m_cutProgressBar) {
            m_cutProgressBar->setValue(success ? 100 : m_cutProgressBar->value());
            m_cutProgressBar->setToolTip(success ? QStringLiteral("A-B cut completed") : QStringLiteral("A-B cut finished with an error"));
            m_cutProgressBar->setVisible(false);
        }
        restoreCutPlaybackState();

        if (success) {
            showToast(QStringLiteral("A-B Cut Saved"));
            QString completionDetails =
                m_cutWithZoom &&
                (getPropertyDouble("video-zoom") > 0.0001 ||
                 std::abs(getPropertyDouble("video-pan-x")) > 0.0001 ||
                 std::abs(getPropertyDouble("video-pan-y")) > 0.0001 ||
                 std::abs(getPropertyDouble("video-rotate")) > 0.0001 ||
                 (m_videoTransformer && m_videoTransformer->hasTransforms()))
                ? QStringLiteral("The current zoom/pan/rotation/flip was baked into the video, so the video was re-encoded; audio/subtitles were copied when supported.")
                : QStringLiteral("Streams were copied without re-encoding. Because this is stream-copy cutting, the start may align to a nearby keyframe.");
            const qint64 elapsedMs = QDateTime::currentMSecsSinceEpoch() - m_cutStartedAtMs;
            double averageFps = 0.0;
            if (m_cutFrameCount > 0 && elapsedMs > 0 && !m_cutEncoderName.isEmpty()) {
                averageFps = static_cast<double>(m_cutFrameCount) * 1000.0 /
                             static_cast<double>(elapsedMs);
                completionDetails += QStringLiteral("\nAverage encoding FPS: %1")
                    .arg(averageFps, 0, 'f', 2);
            }
            if (!m_cutEncoderName.isEmpty()) {
                completionDetails += QStringLiteral("\n\nVideo encoder: %1").arg(m_cutEncoderName);
            }
            QMessageBox::information(
                this, QStringLiteral("A-B cut complete"),
                QStringLiteral("Saved:\n%1\n\n%2").arg(output, completionDetails));
            if (m_runtimeLogger) {
                if (m_cutEncoderName.contains(QStringLiteral("fallback"))) {
                    m_runtimeLogger->append(QStringLiteral("A-B CUT ENCODING FALLBACK: software retry completed successfully output=%1")
                        .arg(output));
                }
                m_runtimeLogger->append(
                    QStringLiteral("A-B CUT ENCODING RESULT: status=success mode=%1 encoder=%2 average_fps=%3 frames=%4 elapsed_ms=%5 output=%6")
                        .arg(m_cutEncoderName.contains(QStringLiteral("fallback"))
                                 ? QStringLiteral("software-fallback")
                                 : (m_cutUsingHardwareEncoder ? QStringLiteral("hardware") :
                                    (m_cutEncoderName.isEmpty() ? QStringLiteral("stream-copy") : QStringLiteral("software"))),
                             m_cutEncoderName.isEmpty() ? QStringLiteral("stream-copy") : m_cutEncoderName,
                             averageFps > 0.0 ? QString::number(averageFps, 'f', 2) : QStringLiteral("n/a"),
                             QString::number(m_cutFrameCount),
                             QString::number(elapsedMs),
                             output));
                m_runtimeLogger->append(QStringLiteral("A-B CUT: completed encoder=%1 output=%2")
                    .arg(m_cutEncoderName.isEmpty() ? QStringLiteral("stream copy") : m_cutEncoderName,
                         output));
            }
        } else {
            const bool memoryPressure = error.contains(QStringLiteral("out of memory"), Qt::CaseInsensitive) ||
                                        error.contains(QStringLiteral("cannot allocate memory"), Qt::CaseInsensitive) ||
                                        error.contains(QStringLiteral("memory allocation"), Qt::CaseInsensitive) ||
                                        exitCode == 137 || exitCode == 9;
            const bool partialRemoved = !QFileInfo::exists(output) || QFile::remove(output);
            QString detail = error.isEmpty()
                ? QStringLiteral("FFmpeg exited with code %1.").arg(exitCode)
                : error;
            if (memoryPressure) {
                detail = QStringLiteral("The cut failed because FFmpeg may have run out of memory or been terminated by the system. "
                                        "The incomplete output was removed. Try a shorter cut or a lower-resolution source.\n\n%1")
                             .arg(detail);
            }
            if (m_runtimeLogger) {
                m_runtimeLogger->append(
                    QStringLiteral("A-B CUT ENCODING RESULT: status=failed attempt=%1 exit_code=%2 exit_status=%3 memory_pressure_suspected=%4 partial_output_removed=%5 details=%6")
                        .arg(m_cutEncoderName.contains(QStringLiteral("fallback"))
                                 ? QStringLiteral("software-fallback")
                                 : (m_cutUsingHardwareEncoder ? QStringLiteral("hardware")
                                                              : (m_cutEncoderName.isEmpty() ? QStringLiteral("stream-copy") : QStringLiteral("software"))),
                             QString::number(exitCode),
                             exitStatus == QProcess::NormalExit ? QStringLiteral("normal") : QStringLiteral("crashed"),
                             memoryPressure ? QStringLiteral("yes") : QStringLiteral("no"),
                             partialRemoved ? QStringLiteral("yes") : QStringLiteral("no"),
                             detail));
                m_runtimeLogger->append(QStringLiteral("A-B CUT: failed; cleanup and playback-state restoration requested"));
            }
            QMessageBox::warning(this, QStringLiteral("A-B cut failed"), detail);
        }
        m_cutAbButton->setEnabled(true);
        m_cutProcess->deleteLater();
        m_cutProcess = nullptr;
        m_cutOutputPath.clear();
        m_cutFfmpegPath.clear();
        m_cutSoftwareFallbackArgs.clear();
        m_cutEncoderName.clear();
        m_cutUsingHardwareEncoder = false;
    });

    connect(m_cutProcess, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error != QProcess::FailedToStart) return;
        m_cutWatchdogTimer.stop();
        const QString message = QStringLiteral("FFmpeg could not be started: %1")
            .arg(m_cutProcess ? m_cutProcess->errorString() : QStringLiteral("unknown process error"));
        if (m_cutUsingHardwareEncoder && !m_cutSoftwareFallbackArgs.isEmpty() && m_cutProcess) {
            const QString failedEncoder = m_cutEncoderName;
            const bool partialRemoved = m_cutOutputPath.isEmpty() ||
                !QFileInfo::exists(m_cutOutputPath) || QFile::remove(m_cutOutputPath);
            m_cutUsingHardwareEncoder = false;
            m_cutEncoderName = QStringLiteral("libx264 (software fallback)");
            m_cutStartedAtMs = QDateTime::currentMSecsSinceEpoch();
            m_cutFrameCount = 0;
            m_cutProgressBuffer.clear();
            if (m_runtimeLogger) {
                m_runtimeLogger->append(
                    QStringLiteral("A-B CUT ENCODING FALLBACK: hardware process failed to start encoder=%1 software=%2 partial_output_removed=%3 details=%4")
                        .arg(failedEncoder, m_cutEncoderName,
                             partialRemoved ? QStringLiteral("yes") : QStringLiteral("no"), message));
                m_runtimeLogger->append(QStringLiteral("A-B CUT ENCODING FALLBACK: starting software retry"));
            }
            m_cutProcess->start(m_cutFfmpegPath, m_cutSoftwareFallbackArgs);
            return;
        }
        if (m_runtimeLogger) {
            m_runtimeLogger->append(QStringLiteral("A-B CUT ENCODING RESULT: status=process_start_failed encoder=%1 details=%2")
                .arg(m_cutEncoderName, message));
        }
        restoreCutPlaybackState();
        if (m_cutProcess) {
            m_cutProcess->deleteLater();
            m_cutProcess = nullptr;
        }
        if (m_cutAbButton) m_cutAbButton->setEnabled(true);
        if (m_cutProgressBar) {
            m_cutProgressBar->setVisible(false);
            m_cutProgressBar->setToolTip(QStringLiteral("A-B cut failed to start"));
        }
        const bool partialRemoved = m_cutOutputPath.isEmpty() ||
            !QFileInfo::exists(m_cutOutputPath) || QFile::remove(m_cutOutputPath);
        if (m_runtimeLogger)
            m_runtimeLogger->append(QStringLiteral("A-B CUT CLEANUP: partial_output_removed=%1")
                .arg(partialRemoved ? QStringLiteral("yes") : QStringLiteral("no")));
        m_cutOutputPath.clear();
        m_cutFfmpegPath.clear();
        m_cutSoftwareFallbackArgs.clear();
        m_cutEncoderName.clear();
        m_cutUsingHardwareEncoder = false;
        QMessageBox::warning(this, QStringLiteral("A-B cut failed"), message);
    });

    // Resolve the audio track currently selected by mpv. Internal tracks use
    // mpv's ff-index (the FFmpeg input stream index); external tracks must be
    // supplied as a second FFmpeg input because they are not part of input 0.
    QString selectedAudioExternalPath;
    int selectedAudioFfIndex = -1;
    mpv_node trackList{};
    if (mpv_get_property(m_mpv, "track-list", MPV_FORMAT_NODE, &trackList) >= 0 &&
        trackList.format == MPV_FORMAT_NODE_ARRAY && trackList.u.list) {
        for (int i = 0; i < trackList.u.list->num; ++i) {
            const mpv_node& track = trackList.u.list->values[i];
            if (track.format != MPV_FORMAT_NODE_MAP || !track.u.list) continue;
            if (MpvNodeUtils::nodeString(MpvNodeUtils::mapValue(track.u.list, "type")) !=
                QStringLiteral("audio")) continue;
            if (!MpvNodeUtils::nodeFlag(MpvNodeUtils::mapValue(track.u.list, "selected"))) continue;

            selectedAudioFfIndex =
                MpvNodeUtils::nodeInt(MpvNodeUtils::mapValue(track.u.list, "ff-index"));
            selectedAudioExternalPath =
                MpvNodeUtils::nodeString(MpvNodeUtils::mapValue(track.u.list, "external-filename"));
            break;
        }
    }
    mpv_free_node_contents(&trackList);
    if (!selectedAudioExternalPath.isEmpty() &&
        QFileInfo(selectedAudioExternalPath).isRelative()) {
        selectedAudioExternalPath =
            QDir(QFileInfo(inputPath).absolutePath()).filePath(selectedAudioExternalPath);
    }

    QStringList baseArgs = {
        QStringLiteral("-hide_banner"),
        QStringLiteral("-loglevel"), QStringLiteral("error"),
        QStringLiteral("-ss"), start,
        QStringLiteral("-i"), inputPath,
    };
    if (!selectedAudioExternalPath.isEmpty() &&
        QFileInfo::exists(selectedAudioExternalPath)) {
        // Seek the external track to the same A-point so its timeline remains
        // aligned with the source clip.
        baseArgs << QStringLiteral("-ss") << start
                 << QStringLiteral("-i") << selectedAudioExternalPath;
    }
    baseArgs << QStringLiteral("-t") << length
             << QStringLiteral("-map") << QStringLiteral("0")
             << QStringLiteral("-map") << QStringLiteral("-0:a");

    if (!selectedAudioExternalPath.isEmpty() &&
        QFileInfo::exists(selectedAudioExternalPath)) {
        baseArgs << QStringLiteral("-map") << QStringLiteral("1:a:0");
    } else if (selectedAudioFfIndex >= 0) {
        baseArgs << QStringLiteral("-map")
                 << QStringLiteral("0:%1").arg(selectedAudioFfIndex);
    } else if (m_runtimeLogger) {
        m_runtimeLogger->append(QStringLiteral(
            "A-B CUT AUDIO: no selected audio stream could be resolved; cut will contain no audio"));
    }
    if (selectedAudioFfIndex >= 0 || !selectedAudioExternalPath.isEmpty()) {
        // Only the selected track is mapped, so make it the default in players
        // that choose a default audio stream when opening the cut.
        baseArgs << QStringLiteral("-disposition:a:0") << QStringLiteral("default");
    }
    if (m_runtimeLogger) {
        m_runtimeLogger->append(
            QStringLiteral("A-B CUT AUDIO: selected_ff_index=%1 external=%2")
                .arg(selectedAudioFfIndex)
                .arg(selectedAudioExternalPath.isEmpty()
                         ? QStringLiteral("no")
                         : selectedAudioExternalPath));
    }

    const double zoom = getPropertyDouble("video-zoom");
    const double panX = getPropertyDouble("video-pan-x");
    const double panY = getPropertyDouble("video-pan-y");
    int64_t sourceWidth64 = 0;
    int64_t sourceHeight64 = 0;
    int64_t rotation64 = 0;
    const bool haveSourceWidth = mpv_get_property(m_mpv, "video-params/w", MPV_FORMAT_INT64, &sourceWidth64) >= 0;
    const bool haveSourceHeight = mpv_get_property(m_mpv, "video-params/h", MPV_FORMAT_INT64, &sourceHeight64) >= 0;
    mpv_get_property(m_mpv, "video-params/rotate", MPV_FORMAT_INT64, &rotation64);
    const int sourceWidth = haveSourceWidth ? std::max(0, static_cast<int>(sourceWidth64)) : 0;
    const int sourceHeight = haveSourceHeight ? std::max(0, static_cast<int>(sourceHeight64)) : 0;
    const int rotation = static_cast<int>(rotation64);
    const int normalizedRotation = ((rotation % 360) + 360) % 360;
    const double zoomFactor = std::pow(2.0, std::max(0.0, zoom));
    const bool bakeZoom = m_cutWithZoom && sourceWidth > 0 && sourceHeight > 0 && zoom > 0.0001;
    // The interactive crop is a playback filter. When transform-aware A-B
    // cutting is enabled, reproduce it in FFmpeg so the saved cut matches
    // the preview and can use the same hardware-encoder selection/fallback.
    const bool bakeManualCrop = m_cropEnabled && sourceWidth > 0 && sourceHeight > 0;
    // FFmpeg already applies the file's native rotation metadata during
    // transcoding. Only the user's additional manual rotation must be
    // explicitly filtered here.
    const bool bakeRotation = m_cutWithZoom && sourceWidth > 0 && sourceHeight > 0 &&
                               m_videoTransformer && m_videoTransformer->rotation() != 0;
    const bool bakeFlipHorizontal = m_cutWithZoom && sourceWidth > 0 && sourceHeight > 0 &&
                                     m_videoTransformer && m_videoTransformer->flipHorizontal();
    const bool bakeFlipVertical = m_cutWithZoom && sourceWidth > 0 && sourceHeight > 0 &&
                                   m_videoTransformer && m_videoTransformer->flipVertical();
    // mpv display controls are preview-only unless their equivalent FFmpeg
    // filter is included in the re-encoded output. Snapshot their current
    // values so the cut reflects what the user is seeing.
    const int cutSaturation = std::clamp(m_saturation, -100, 100);
    const int cutBrightness = std::clamp(m_brightness, -100, 100);
    const int cutContrast = std::clamp(m_contrast, -100, 100);
    const bool bakeDisplayAdjustments = m_cutWithZoom && sourceWidth > 0 && sourceHeight > 0 &&
        (cutSaturation != 0 || cutBrightness != 0 || cutContrast != 0);
    const bool bakeTransform = bakeZoom || bakeManualCrop || bakeRotation || bakeFlipHorizontal || bakeFlipVertical ||
                               bakeDisplayAdjustments ||
                               (m_videoTransformer && m_videoTransformer->hasTransforms());

    QStringList args = baseArgs;
    if (bakeTransform) {
        // Preserve REX Player's display transform order: manual rotation,
        // flips, then crop for the current zoom/pan region. Use FFmpeg's own
        // input-frame dimensions in the crop expressions: mpv's reported
        // dimensions can differ from FFmpeg's decoded frame dimensions
        // (notably with display-rotation metadata), causing crop to fail.
        QStringList filters;
        if (m_videoTransformer && m_videoTransformer->rotation() == 90) {
            filters << QStringLiteral("transpose=clock");
        } else if (m_videoTransformer && m_videoTransformer->rotation() == 180) {
            filters << QStringLiteral("hflip") << QStringLiteral("vflip");
        } else if (m_videoTransformer && m_videoTransformer->rotation() == 270) {
            filters << QStringLiteral("transpose=cclock");
        }
        if (bakeFlipHorizontal) filters << QStringLiteral("hflip");
        if (bakeFlipVertical) filters << QStringLiteral("vflip");

        if (bakeZoom) {
            // Compute crop size/position from the actual frame entering the
            // filter, after any preceding transpose/flip filters. Keep crop
            // dimensions even for common chroma-subsampled pixel formats.
            const QString zoomText = QString::number(zoomFactor, 'f', 8);
            const QString panXText = QString::number(panX, 'f', 8);
            const QString panYText = QString::number(panY, 'f', 8);
            const QString cropWidth = QStringLiteral("trunc(iw/%1/2)*2").arg(zoomText);
            const QString cropHeight = QStringLiteral("trunc(ih/%1/2)*2").arg(zoomText);
            const QString cropX = QStringLiteral("(iw-ow)/2-%1*iw").arg(panXText);
            const QString cropY = QStringLiteral("(ih-oh)/2-%1*ih").arg(panYText);
            filters << QStringLiteral("crop=%1:%2:%3:%4")
                .arg(cropWidth, cropHeight, cropX, cropY);
        }

        if (bakeManualCrop) {
            // Apply the user-defined crop after zoom/pan and rotation/flip.
            // Clamp to the actual frame entering this filter chain so rotated
            // or already-zoomed content cannot produce an invalid crop.
            const QString cropWidth = QStringLiteral("trunc(min(iw\\,%1)/2)*2").arg(m_cropWidth);
            const QString cropHeight = QStringLiteral("trunc(min(ih\\,%1)/2)*2").arg(m_cropHeight);
            const QString cropX = QStringLiteral("(iw-ow)*%1").arg(
                QString::number(static_cast<double>(m_cropXPercent) / 1000.0, 'f', 4));
            const QString cropY = QStringLiteral("(ih-oh)*%1").arg(
                QString::number(static_cast<double>(m_cropYPercent) / 1000.0, 'f', 4));
            filters << QStringLiteral("crop=%1:%2:%3:%4").arg(cropWidth, cropHeight, cropX, cropY);
        }

        if (bakeDisplayAdjustments) {
            // mpv display controls use neutral=0; FFmpeg's eq filter uses
            // neutral brightness=0 and neutral contrast/saturation=1.
            const double ffBrightness = static_cast<double>(cutBrightness) / 100.0;
            const double ffContrast = 1.0 + static_cast<double>(cutContrast) / 100.0;
            const double ffSaturation = 1.0 + static_cast<double>(cutSaturation) / 100.0;
            filters << QStringLiteral("eq=brightness=%1:contrast=%2:saturation=%3")
                .arg(QString::number(ffBrightness, 'f', 4),
                     QString::number(ffContrast, 'f', 4),
                     QString::number(ffSaturation, 'f', 4));
        }

        if (m_runtimeLogger) {
            m_runtimeLogger->append(
                QStringLiteral("A-B CUT CROP: baked=%1 width=%2 height=%3 x-position=%4 y-position=%5")
                    .arg(bakeManualCrop ? QStringLiteral("yes") : QStringLiteral("no"))
                    .arg(m_cropWidth).arg(m_cropHeight).arg(m_cropXPercent).arg(m_cropYPercent));
            m_runtimeLogger->append(
                QStringLiteral("A-B CUT DISPLAY: baked=%1 brightness=%2 contrast=%3 saturation=%4")
                    .arg(bakeDisplayAdjustments ? QStringLiteral("yes") : QStringLiteral("no"))
                    .arg(cutBrightness).arg(cutContrast).arg(cutSaturation));
        }

        const bool isWebm = suffix.compare(QStringLiteral("webm"), Qt::CaseInsensitive) == 0;
        QStringList softwareArgs = baseArgs;
        softwareArgs << QStringLiteral("-vf") << filters.join(QLatin1Char(','))
                     << QStringLiteral("-c:v")
                     << (isWebm ? QStringLiteral("libvpx-vp9") : QStringLiteral("libx264"));
        if (isWebm) {
            softwareArgs << QStringLiteral("-crf") << QStringLiteral("30")
                         << QStringLiteral("-b:v") << QStringLiteral("0");
        } else {
            softwareArgs << QStringLiteral("-preset") << QStringLiteral("medium")
                         << QStringLiteral("-crf") << QStringLiteral("18");
        }
        softwareArgs << QStringLiteral("-c:a") << QStringLiteral("copy")
                     << QStringLiteral("-c:s") << QStringLiteral("copy")
                     << QStringLiteral("-c:d") << QStringLiteral("copy")
                     << QStringLiteral("-avoid_negative_ts") << QStringLiteral("make_zero")
                     << QStringLiteral("-progress") << QStringLiteral("pipe:1")
                     << QStringLiteral("-nostats")
                     << QStringLiteral("-y") << outputPath;
        m_cutSoftwareFallbackArgs = isWebm ? QStringList() : softwareArgs;

        // Probe the installed FFmpeg encoder list. A listed encoder can still
        // fail at runtime (driver/device initialization), so keep software args
        // ready and retry them if the hardware attempt fails.
        QString availableEncoders;
        QProcess encoderProbe;
        encoderProbe.start(ffmpeg, {QStringLiteral("-hide_banner"), QStringLiteral("-encoders")});
        if (encoderProbe.waitForFinished(5000) && encoderProbe.exitCode() == 0)
            availableEncoders = QString::fromLocal8Bit(encoderProbe.readAllStandardOutput()) +
                                QString::fromLocal8Bit(encoderProbe.readAllStandardError());

        QString encoder;
        QString hardwareMode;
        if (!isWebm) {
            // A listed encoder is not proof that the device works. On Linux,
            // validate VAAPI by opening the render node and actually uploading
            // and encoding a frame before selecting it. Keep other platform
            // encoders behind the same initialization probe.
            QStringList candidates;
#ifdef Q_OS_WIN
            candidates << QStringLiteral("h264_amf") << QStringLiteral("h264_nvenc")
                       << QStringLiteral("h264_qsv");
#else
            candidates << QStringLiteral("h264_vaapi") << QStringLiteral("h264_nvenc")
                       << QStringLiteral("h264_qsv");
#endif
            for (const QString& candidate : candidates) {
                if (!availableEncoders.contains(candidate)) {
                    if (m_runtimeLogger)
                        m_runtimeLogger->append(QStringLiteral("A-B CUT ENCODING PROBE: encoder=%1 available=no").arg(candidate));
                    continue;
                }
                QStringList probeArgs = {
                    QStringLiteral("-hide_banner"), QStringLiteral("-loglevel"), QStringLiteral("error")
                };
                if (candidate == QStringLiteral("h264_vaapi")) {
                    if (!QFileInfo::exists(QStringLiteral("/dev/dri/renderD128"))) {
                        if (m_runtimeLogger)
                            m_runtimeLogger->append(QStringLiteral(
                                "A-B CUT ENCODING PROBE: encoder=h264_vaapi usable=no reason=render_node_missing path=/dev/dri/renderD128"));
                        continue;
                    }
                    probeArgs << QStringLiteral("-vaapi_device") << QStringLiteral("/dev/dri/renderD128");
                }
                // Use dimensions supported by common VAAPI encoders. Some AMD
                // drivers reject 64x64 even though normal video sizes work.
                probeArgs << QStringLiteral("-f") << QStringLiteral("lavfi")
                          << QStringLiteral("-i") << QStringLiteral("color=c=black:s=128x128:d=0.1");
                if (candidate == QStringLiteral("h264_vaapi"))
                    probeArgs << QStringLiteral("-vf") << QStringLiteral("format=nv12,hwupload");
                probeArgs << QStringLiteral("-frames:v") << QStringLiteral("1")
                          << QStringLiteral("-threads") << QStringLiteral("1")
                          << QStringLiteral("-c:v") << candidate;
                if (candidate == QStringLiteral("h264_vaapi"))
                    probeArgs << QStringLiteral("-qp") << QStringLiteral("18");
                probeArgs << QStringLiteral("-f") << QStringLiteral("null") << QStringLiteral("-");

                QProcess probe;
                probe.start(ffmpeg, probeArgs);
                const bool probeStarted = probe.waitForStarted(1000);
                const bool probeFinished = probeStarted && probe.waitForFinished(3500);
                if (!probeFinished) {
                    probe.kill();
                    probe.waitForFinished(500);
                }
                const QString probeError = QString::fromLocal8Bit(probe.readAllStandardError()).trimmed();
                const bool usable = probeFinished && probe.exitStatus() == QProcess::NormalExit &&
                                    probe.exitCode() == 0;
                if (m_runtimeLogger) {
                    m_runtimeLogger->append(
                        QStringLiteral("A-B CUT ENCODING PROBE: encoder=%1 usable=%2 exit_code=%3 details=%4")
                            .arg(candidate, usable ? QStringLiteral("yes") : QStringLiteral("no"))
                            .arg(probeFinished ? QString::number(probe.exitCode()) : QStringLiteral("timeout"))
                            .arg(probeError.isEmpty() ? QStringLiteral("none") : probeError));
                }
                if (usable) {
                    encoder = candidate;
                    hardwareMode = candidate == QStringLiteral("h264_vaapi") ? QStringLiteral("vaapi")
                                 : candidate == QStringLiteral("h264_nvenc") ? QStringLiteral("nvenc")
                                 : candidate == QStringLiteral("h264_amf") ? QStringLiteral("amf")
                                 : QStringLiteral("qsv");
                    break;
                }
            }
        }

        if (!encoder.isEmpty()) {
            QStringList hardwareFilters = filters;
            QStringList hardwareArgs = baseArgs;
            if (hardwareMode == QStringLiteral("vaapi")) {
                const int inputIndex = hardwareArgs.indexOf(QStringLiteral("-i"));
                if (inputIndex >= 0) {
                    hardwareArgs.insert(inputIndex, QStringLiteral("/dev/dri/renderD128"));
                    hardwareArgs.insert(inputIndex, QStringLiteral("-vaapi_device"));
                }
                hardwareFilters << QStringLiteral("format=nv12") << QStringLiteral("hwupload");
            }
            hardwareArgs << QStringLiteral("-vf") << hardwareFilters.join(QLatin1Char(','))
                         << QStringLiteral("-c:v") << encoder;
            if (hardwareMode == QStringLiteral("vaapi")) {
                hardwareArgs << QStringLiteral("-qp") << QStringLiteral("18");
            } else if (hardwareMode == QStringLiteral("nvenc")) {
                hardwareArgs << QStringLiteral("-preset") << QStringLiteral("p4")
                             << QStringLiteral("-cq") << QStringLiteral("18")
                             << QStringLiteral("-b:v") << QStringLiteral("0");
            } else if (hardwareMode == QStringLiteral("amf")) {
                hardwareArgs << QStringLiteral("-quality") << QStringLiteral("quality")
                             << QStringLiteral("-qp_i") << QStringLiteral("18")
                             << QStringLiteral("-qp_p") << QStringLiteral("18");
            } else if (hardwareMode == QStringLiteral("qsv")) {
                hardwareArgs << QStringLiteral("-global_quality") << QStringLiteral("18")
                             << QStringLiteral("-preset") << QStringLiteral("medium");
            }
            hardwareArgs << QStringLiteral("-c:a") << QStringLiteral("copy")
                         << QStringLiteral("-c:s") << QStringLiteral("copy")
                         << QStringLiteral("-c:d") << QStringLiteral("copy")
                         << QStringLiteral("-avoid_negative_ts") << QStringLiteral("make_zero")
                         << QStringLiteral("-progress") << QStringLiteral("pipe:1")
                         << QStringLiteral("-nostats")
                         << QStringLiteral("-y") << outputPath;
            args = hardwareArgs;
            m_cutUsingHardwareEncoder = true;
            m_cutEncoderName = encoder;
            if (m_runtimeLogger) {
                m_runtimeLogger->append(QStringLiteral("A-B CUT ENCODING: selected=hardware encoder=%1 backend=%2")
                    .arg(encoder, hardwareMode));
            }
        } else {
            args = softwareArgs;
            m_cutUsingHardwareEncoder = false;
            m_cutEncoderName = isWebm ? QStringLiteral("libvpx-vp9") : QStringLiteral("libx264");
            if (m_runtimeLogger) {
                m_runtimeLogger->append(QStringLiteral("A-B CUT ENCODING: selected=software encoder=%1 reason=%2")
                    .arg(m_cutEncoderName, isWebm ? QStringLiteral("webm uses VP9 software encoding")
                                                   : QStringLiteral("no compatible hardware encoder found")));
            }
        }
        if (m_runtimeLogger)
            m_runtimeLogger->append(QStringLiteral("A-B CUT: transform re-encode zoom=%1 pan_x=%2 pan_y=%3 rotation=%4 flip_h=%5 flip_v=%6")
                .arg(bakeZoom ? QStringLiteral("yes") : QStringLiteral("no"))
                .arg(panX, 0, 'f', 4).arg(panY, 0, 'f', 4)
                .arg(m_videoTransformer ? m_videoTransformer->rotation() : 0)
                .arg(bakeFlipHorizontal ? QStringLiteral("yes") : QStringLiteral("no"))
                .arg(bakeFlipVertical ? QStringLiteral("yes") : QStringLiteral("no")));
    } else {
        // No visual transform needs to be baked. Keep the original fast
        // stream-copy path.
        args << QStringLiteral("-c") << QStringLiteral("copy")
             << QStringLiteral("-avoid_negative_ts") << QStringLiteral("make_zero")
             << QStringLiteral("-progress") << QStringLiteral("pipe:1")
             << QStringLiteral("-nostats")
             << QStringLiteral("-y") << outputPath;
        m_cutEncoderName.clear();
    }

    // Keep MPV playback on software decoding while FFmpeg performs a transformed
    // cut, reducing the chance of competing hardware decode/encode pipelines.
    m_cutHwdecChanged = false;
    m_cutOriginalHwdec.clear();
    if (bakeTransform) {
        m_cutOriginalHwdec = getPropertyString("hwdec").trimmed();
        if (m_cutOriginalHwdec.isEmpty()) m_cutOriginalHwdec = QStringLiteral("auto");
        if (m_cutOriginalHwdec.compare(QStringLiteral("no"), Qt::CaseInsensitive) != 0) {
            const QByteArray softwareHwdec = QByteArrayLiteral("no");
            const int hwdecResult = mpv_set_property_string(m_mpv, "hwdec", softwareHwdec.constData());
            m_cutHwdecChanged = hwdecResult >= 0;
            if (m_runtimeLogger) {
                m_runtimeLogger->append(
                    QStringLiteral("A-B CUT DECODER: requested=software original=%1 result=%2 changed=%3")
                        .arg(m_cutOriginalHwdec).arg(hwdecResult)
                        .arg(m_cutHwdecChanged ? QStringLiteral("yes") : QStringLiteral("no")));
            }
        } else if (m_runtimeLogger) {
            m_runtimeLogger->append(QStringLiteral("A-B CUT DECODER: already using software decoding (hwdec=no)"));
        }
    }

    // Pausing during A-B cuts is configurable in the Controls window.
    // Preserve and restore the original playback state only when enabled.
    m_cutWasPaused = getPropertyDouble("pause") >= 0.5;
    m_cutPlaybackPaused = false;
    int pauseResult = -1;
    const bool pauseDuringCut = m_controlSettings ? m_controlSettings->pauseDuringAbCut : true;
    if (pauseDuringCut) {
        const char* pauseArgs[] = {"set", "pause", "yes", nullptr};
        pauseResult = mpv_command(m_mpv, pauseArgs);
        m_cutPlaybackPaused = pauseResult >= 0;
    }
    if (m_runtimeLogger) {
        m_runtimeLogger->append(
            QStringLiteral("A-B CUT: pause_during_cut=%1 pause_command_result=%2 was_paused=%3 encoder=%4")
                .arg(pauseDuringCut ? QStringLiteral("yes") : QStringLiteral("no"))
                .arg(pauseResult)
                .arg(m_cutWasPaused ? QStringLiteral("yes") : QStringLiteral("no"))
                .arg(m_cutEncoderName.isEmpty() ? QStringLiteral("stream-copy") : m_cutEncoderName));
    }
    m_cutLastProgressAtMs = QDateTime::currentMSecsSinceEpoch();
    m_cutWatchdogTimer.start();
    m_cutProcess->start(ffmpeg, args);
}

QString MainWindow::diagnosticControlState() const {
    QString state;
    QTextStream out(&state);
    out << "A-B start: " << m_abLoopStart << "\n";
    out << "A-B end: " << m_abLoopEnd << "\n";
    out << "Interface font family: " << QApplication::font().family() << "\n";
    out << "Interface font size: " << QApplication::font().pointSizeF() << "\n";
    out << "Custom font file: " << (m_controlSettings ? m_controlSettings->fontPath : QString()) << "\n";
    out << "Seek duration (seconds): " << m_seekDurationSeconds << "\n";
    out << "Seek wheel: " << m_seekWheelMode << "\n";
    out << "Zoom wheel: " << m_zoomWheelMode << "\n";
    out << "Volume wheel: " << m_volumeWheelMode << "\n";
    out << "Pan gesture: Alt + Ctrl + configured pan-button drag\n";
    out << "Double-click button: " << static_cast<int>(m_doubleClickButton) << "\n";
    out << "Double-click zones: " << (m_doubleClickZones ? "enabled" : "disabled") << "\n";
    out << "Verbose logging: " << (m_verboseLogging ? "enabled" : "disabled") << "\n";
    out << "Volume up shortcut: " << m_volumeUpKey.toString() << "\n";
    out << "Volume down shortcut: " << m_volumeDownKey.toString() << "\n";
    out << "Mute shortcut: " << m_muteKey.toString() << "\n";
    out << "Seek backward shortcut: " << m_seekBackwardKey.toString() << "\n";
    out << "Seek forward shortcut: " << m_seekForwardKey.toString() << "\n";
    out << "Loop A shortcut: " << m_loopAKey.toString() << "\n";
    out << "Loop B shortcut: " << m_loopBKey.toString() << "\n";
    out << "Loop clear shortcut: " << m_loopClearKey.toString() << "\n";
    out << "Zoom in shortcut: " << m_zoomInKey.toString() << "\n";
    out << "Zoom out shortcut: " << m_zoomOutKey.toString() << "\n";
    out << "Zoom reset shortcut: " << m_zoomResetKey.toString() << "\n";
    out << "Frame back shortcut: " << m_frameBackKey.toString() << "\n";
    out << "Frame forward shortcut: " << m_frameForwardKey.toString() << "\n";
    out << "Switch subtitles shortcut: " << m_switchSubtitlesKey.toString() << "\n";
    out << "Autoplay next item: "
        << ((m_playlistController && m_playlistController->autoplay()) ? "enabled" : "disabled") << "\n";
    out << "Loop playlist: "
        << ((m_playlistController && m_playlistController->loop()) ? "enabled" : "disabled") << "\n";

    out << "\nPlaylist\n--------\n";
    if (m_playlist) {
        out << "Count: " << m_playlist->count() << "\n";
        out << "Current index: "
            << (m_playlistController ? m_playlistController->currentIndex() : -1) << "\n";
        for (int i = 0; i < m_playlist->count(); ++i) {
            const auto* item = m_playlist->item(i);
            if (item) out << (i + 1) << ": " << item->data(Qt::UserRole).toString() << "\n";
        }
    }
    return state;
}



void MainWindow::updatePlaybackInhibit(bool active) {
    if (m_playbackInhibitor) m_playbackInhibitor->setActive(active);
}

void MainWindow::updateHardwareButton() {
    if (!m_hwButton || !m_mpv) return;
    const QString current = m_uiHardwareDecoder;
    if (m_lastHardwareDecoder == current) return;
    m_lastHardwareDecoder = current;
    const bool hardwareActive = !current.isEmpty() && current != QStringLiteral("no");

    if (m_mainPanelIcons) {
        m_hwButton->setText(QString());
        m_hwButton->setIcon(makeMainPanelIcon(MainPanelIcon::Hardware));
    } else {
        m_hwButton->setIcon(QIcon());
        m_hwButton->setText(hardwareActive ? QStringLiteral("HW") : QStringLiteral("SW"));
    }

    m_hwButton->setToolTip(
        hardwareActive
            ? QStringLiteral("Hardware decoding active (%1). Click to switch to software decoding.").arg(current)
            : QStringLiteral("Software decoding active. Click to enable hardware decoding when supported."));
}

void MainWindow::showTracksMenu() {
    if (m_trackController) m_trackController->showMenu(qobject_cast<QWidget*>(sender()), m_videoWidget);
}

void MainWindow::increasePlaybackSpeed() {
    const double current = getPropertyDouble("speed");
    const double base = std::isfinite(current) ? current : 1.0;
    const double next = std::clamp(std::round((base + m_speedJump) * 20.0) / 20.0, 0.25, 3.0);
    setPropertyDouble("speed", next);
    showPlaybackOsd(QStringLiteral("Speed %1x").arg(next, 0, 'f', 2));
    if (m_runtimeLogger) {
        m_runtimeLogger->append(
            QStringLiteral("PLAYBACK SPEED: %1x").arg(next, 0, 'f', 2));
    }
}

void MainWindow::decreasePlaybackSpeed() {
    const double current = getPropertyDouble("speed");
    const double base = std::isfinite(current) ? current : 1.0;
    const double next = std::clamp(std::round((base - m_speedJump) * 20.0) / 20.0, 0.25, 3.0);
    setPropertyDouble("speed", next);
    showPlaybackOsd(QStringLiteral("Speed %1x").arg(next, 0, 'f', 2));
    if (m_runtimeLogger) {
        m_runtimeLogger->append(
            QStringLiteral("PLAYBACK SPEED: %1x").arg(next, 0, 'f', 2));
    }
}

void MainWindow::showSpeedMenu() {
    if (!m_speedButton) return;

    QMenu menu(this);
    menu.setStyleSheet(QStringLiteral(
        "QMenu{padding:2px;}"
        "QListWidget{background:#222;color:#fff;border:0;outline:0;}"
        "QListWidget::item{padding:5px 12px;min-height:22px;}"
        "QListWidget::item:selected{background:#3a3a3a;color:#fff;}"
        "QListWidget::item:hover{background:#303030;}"
        "QScrollBar:vertical{width:10px;background:#171717;margin:0;}"
        "QScrollBar::handle:vertical{background:#555;border-radius:4px;min-height:24px;}"
        "QScrollBar::add-line:vertical,QScrollBar::sub-line:vertical{height:0;}"
    ));

    auto* speedList = new QListWidget(&menu);
    speedList->setSelectionMode(QAbstractItemView::SingleSelection);
    speedList->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    speedList->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    speedList->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    speedList->setFixedWidth(96);
    speedList->setFixedHeight(320);

    const double currentSpeed = std::clamp(getPropertyDouble("speed"), 0.25, 3.0);

    for (int i = 5; i <= 60; ++i) {
        const double speed = i * 0.05;
        const QString label = QStringLiteral("%1x").arg(speed, 0, 'f', 2);
        auto* item = new QListWidgetItem(label, speedList);
        item->setData(Qt::UserRole, speed);
        if (std::abs(currentSpeed - speed) < 0.001) {
            item->setSelected(true);
            speedList->setCurrentItem(item);
        }
    }

    auto* widgetAction = new QWidgetAction(&menu);
    widgetAction->setDefaultWidget(speedList);
    menu.addAction(widgetAction);

    connect(speedList, &QListWidget::itemClicked, &menu,
            [this, &menu](QListWidgetItem* item) {
        if (!item) return;
        const double speed = item->data(Qt::UserRole).toDouble();
        setPropertyDouble("speed", speed);
        showPlaybackOsd(QStringLiteral("Speed %1x").arg(speed, 0, 'f', 2));
        if (m_runtimeLogger) {
            m_runtimeLogger->append(
                QStringLiteral("PLAYBACK SPEED: %1x").arg(speed, 0, 'f', 2));
        }
        menu.close();
    });

    // Place the popup above the Speed button.
    const QSize menuSize = menu.sizeHint();
    const QPoint buttonTopLeft = m_speedButton->mapToGlobal(QPoint(0, 0));
    int x = buttonTopLeft.x();
    int y = buttonTopLeft.y() - menuSize.height();

    if (QScreen* screen = m_speedButton->screen()) {
        const QRect available = screen->availableGeometry();
        x = std::clamp(
            x,
            available.left(),
            std::max(available.left(), available.right() - menuSize.width() + 1));
        y = std::max(available.top(), y);
    }

    menu.exec(QPoint(x, y));
}
void MainWindow::applyEqualizer() {
    if (!m_mpv) return;

    const char* removeArgs[] = {"change-list", "af", "remove", "@rex-equalizer", nullptr};
    const int removeResult = mpv_command_async(m_mpv, kEqualizerRemoveCommandId, removeArgs);
    if (removeResult < 0 && m_runtimeLogger) {
        m_runtimeLogger->append(QStringLiteral("EQUALIZER: could not queue old-filter removal: %1")
            .arg(QString::fromUtf8(mpv_error_string(removeResult))));
    }

    if (!m_equalizerEnabled && !m_powerBarEnabled && m_stereoSeparationPercent == 100) {
        if (m_runtimeLogger) m_runtimeLogger->append(QStringLiteral("EQUALIZER: disabled; power bar disabled"));
        return;
    }

    QStringList filters;

    if (m_equalizerEnabled) {
        const std::array<int, 10> frequencies{{31, 62, 125, 250, 500, 1000, 2000, 4000, 8000, 16000}};
        for (int i = 0; i < 10; ++i) {
            filters << QStringLiteral("equalizer=f=%1:t=o:w=1:g=%2")
                .arg(frequencies[static_cast<size_t>(i)])
                .arg(m_equalizerGains[static_cast<size_t>(i)]);
        }
    }

    if (m_stereoSeparationPercent != 100) {
        // Centre the low end before widening: convert L/R to Mid/Side, apply
        // a 4th-order (24 dB/oct) high-pass only to Side, then reconstruct L/R.
        // This makes bass below roughly 120 Hz effectively mono while keeping
        // the original centre signal and the upper stereo image intact.
        // FFmpeg's channel selector FR addresses the second channel (Side)
        // after the L/R -> M/S conversion.
        filters << QStringLiteral("stereotools=mode=lr>ms");
        filters << QStringLiteral("highpass=f=120:p=2:channels=FR");
        filters << QStringLiteral("highpass=f=120:p=2:channels=FR");
        filters << QStringLiteral("stereotools=mode=ms>lr");

        // FFmpeg extrastereo scales the L-R (Side) component around the
        // unchanged L+R (Mid) component: 0 = mono, 1 = original, 3 = 3x Side.
        const double multiplier = m_stereoSeparationPercent / 100.0;
        filters << QStringLiteral("extrastereo=m=%1").arg(multiplier, 0, 'f', 3);
    }

    if (m_powerBarEnabled) {
        const double multiplier = m_powerBarPercent / 100.0;
        filters << QStringLiteral("volume=%1").arg(multiplier, 0, 'f', 2);
    }

    const QString filter = QStringLiteral("@rex-equalizer:lavfi=[%1]")
        .arg(filters.join(QLatin1Char(',')));
    const QByteArray encoded = filter.toUtf8();
    const char* addArgs[] = {"change-list", "af", "append", encoded.constData(), nullptr};
    const int addResult = mpv_command_async(m_mpv, kEqualizerAddCommandId, addArgs);
    if (m_runtimeLogger) {
        m_runtimeLogger->append(QStringLiteral("EQUALIZER: submitting audio filter chain: %1").arg(filter));
        if (addResult < 0) {
            m_runtimeLogger->append(QStringLiteral("EQUALIZER: could not queue filter chain: %1")
                .arg(QString::fromUtf8(mpv_error_string(addResult))));
        }
    }

    if (m_runtimeLogger) {
        m_runtimeLogger->append(
            QStringLiteral("EQUALIZER: %1 gains=%2; STEREO SEPARATION: %3% (bass centred below 120 Hz when adjusted); POWER BAR: %4 at %5%")
                .arg(m_equalizerEnabled ? QStringLiteral("enabled") : QStringLiteral("disabled"))
                .arg(QStringList{
                    QString::number(m_equalizerGains[0]),
                    QString::number(m_equalizerGains[1]),
                    QString::number(m_equalizerGains[2]),
                    QString::number(m_equalizerGains[3]),
                    QString::number(m_equalizerGains[4]),
                    QString::number(m_equalizerGains[5]),
                    QString::number(m_equalizerGains[6]),
                    QString::number(m_equalizerGains[7]),
                    QString::number(m_equalizerGains[8]),
                    QString::number(m_equalizerGains[9])
                }.join(QStringLiteral(",")))
                .arg(m_stereoSeparationPercent)
                .arg(m_powerBarEnabled ? QStringLiteral("enabled") : QStringLiteral("disabled"))
                .arg(m_powerBarPercent, 0, 'f', 0));
    }
}

void MainWindow::showEqualizerDialog() {
    if (!m_mpv) return;

    // Make this a genuinely independent top-level window. A transient child
    // dialog can be grouped/moved with the player by some Wayland compositors.
    QDialog dialog(nullptr, Qt::Window);
    dialog.setWindowTitle(QStringLiteral("10-Band Sound Equalizer"));
    dialog.setModal(true);
    dialog.resize(720, 560); // 30% taller than the previous 430 px layout.

    auto* layout = new QVBoxLayout(&dialog);
    auto* enableRow = new QHBoxLayout();
    auto* enable = new QCheckBox(QStringLiteral("Enable Equalizer"), &dialog);
    enable->setChecked(m_equalizerEnabled);
    enableRow->addWidget(enable);
    auto* resetCurveButton = new QPushButton(QStringLiteral("Reset Curve"), &dialog);
    auto* resetOffsetButton = new QPushButton(QStringLiteral("Reset Offset"), &dialog);
    auto* resetStereoButton = new QPushButton(QStringLiteral("Reset Stereo Separation"), &dialog);
    enableRow->addWidget(resetCurveButton);
    enableRow->addWidget(resetOffsetButton);
    enableRow->addWidget(resetStereoButton);
    layout->addLayout(enableRow);

    auto* presetRow = new QHBoxLayout();
    presetRow->addWidget(new QLabel(QStringLiteral("Preset:"), &dialog));
    auto* preset = new QComboBox(&dialog);
    preset->addItem(QStringLiteral("Custom"), QStringLiteral("custom"));
    preset->addItem(QStringLiteral("Separation Boost"), QStringLiteral("separation"));
    preset->addItem(QStringLiteral("Bass and Treble"), QStringLiteral("bass-treble"));
    presetRow->addWidget(preset, 1);
    layout->addLayout(presetRow);

    const std::array<QString, 10> labels{{
        QStringLiteral("31 Hz"), QStringLiteral("62 Hz"), QStringLiteral("125 Hz"),
        QStringLiteral("250 Hz"), QStringLiteral("500 Hz"), QStringLiteral("1 kHz"),
        QStringLiteral("2 kHz"), QStringLiteral("4 kHz"), QStringLiteral("8 kHz"),
        QStringLiteral("16 kHz")
    }};
    auto* slidersLayout = new QHBoxLayout();
    slidersLayout->setContentsMargins(4, 4, 4, 4);
    slidersLayout->setSpacing(5);
    std::array<QSlider*, 10> sliders{};
    std::array<QLabel*, 10> gainValues{};
    bool applyingPreset = false;
    bool updatingMasterGains = false;

    auto syncGains = [this, &sliders] {
        const int offsetDb = qRound(m_equalizerOffsetPercent / 10.0);
        for (int i = 0; i < 10; ++i) {
            const int actual = sliders[static_cast<size_t>(i)]->value();
            m_equalizerGains[static_cast<size_t>(i)] = actual;
            const double curve = m_equalizerCurvePercent / 100.0;
            const int base = curve > 0.001
                ? static_cast<int>(std::lround((actual - offsetDb) / curve))
                : actual - offsetDb;
            m_equalizerMasterBaseGains[static_cast<size_t>(i)] = std::clamp(base, -12, 12);
        }
        m_equalizerMasterBaseInitialized = true;
    };

    if (!m_equalizerMasterBaseInitialized) {
        m_equalizerMasterBaseGains = m_equalizerGains;
        m_equalizerMasterBaseInitialized = true;
    }
    auto updateMasterGains = [this, &sliders, &gainValues, preset, &updatingMasterGains] {
        updatingMasterGains = true;
        preset->setCurrentIndex(0);
        const int offsetDb = qRound(m_equalizerOffsetPercent / 10.0);
        for (int i = 0; i < 10; ++i) {
            const int scaled = static_cast<int>(std::lround(
                m_equalizerMasterBaseGains[static_cast<size_t>(i)] * m_equalizerCurvePercent / 100.0));
            const int adjusted = std::clamp(scaled + offsetDb, -12, 12);
            sliders[static_cast<size_t>(i)]->setValue(adjusted);
            gainValues[static_cast<size_t>(i)]->setText(QStringLiteral("%1 dB").arg(adjusted));
            m_equalizerGains[static_cast<size_t>(i)] = adjusted;
        }
        updatingMasterGains = false;
        // Apply while the master slider is moving, not only after the dialog
        // closes or another control happens to trigger an update.
        if (m_equalizerEnabled) applyEqualizer();
    };

    // Keep both master sliders together, with their reset control directly below.
    auto* masterControlsLayout = new QVBoxLayout();
    auto* masterControlsRow = new QHBoxLayout();
    masterControlsLayout->addLayout(masterControlsRow);

    // Additive master control: 10% equals a 1 dB offset on every band.
    auto* offsetColumn = new QVBoxLayout();
    offsetColumn->setContentsMargins(0, 0, 6, 0);
    offsetColumn->setSpacing(6);
    auto* offsetValue = new QLabel(QStringLiteral("%1%").arg(m_equalizerOffsetPercent), &dialog);
    offsetValue->setAlignment(Qt::AlignHCenter | Qt::AlignVCenter);
    auto* offsetSlider = new QSlider(Qt::Vertical, &dialog);
    offsetSlider->setRange(-120, 120);
    offsetSlider->setSingleStep(10);
    offsetSlider->setPageStep(20);
    offsetSlider->setValue(m_equalizerOffsetPercent);
    offsetSlider->setToolTip(QStringLiteral("Add/subtract the same gain on every band: 10% = 1 dB"));
    offsetSlider->setStyleSheet(QStringLiteral(
        "QSlider::groove:vertical{background:#555;width:6px;border-radius:3px;}"
        "QSlider::sub-page:vertical{background:#f1c40f;border-radius:3px;}"
        "QSlider::add-page:vertical{background:#444;border-radius:3px;}"
        "QSlider::handle:vertical{background:#f1c40f;border:1px solid #c9a20a;height:14px;margin:0 -5px;border-radius:7px;}"));
    offsetSlider->setFixedWidth(30);
    offsetSlider->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Expanding);
    auto* offsetName = new QLabel(QStringLiteral("Offset"), &dialog);
    offsetName->setAlignment(Qt::AlignHCenter | Qt::AlignVCenter);
    offsetColumn->addWidget(offsetValue);
    offsetColumn->addWidget(offsetSlider, 1, Qt::AlignHCenter);
    offsetColumn->addWidget(offsetName);
    masterControlsRow->addLayout(offsetColumn);

    // Curve control scales the saved base curve proportionally.
    auto* masterColumn = new QVBoxLayout();
    masterColumn->setContentsMargins(0, 0, 6, 0);
    masterColumn->setSpacing(6);
    auto* masterValue = new QLabel(QStringLiteral("%1%").arg(m_equalizerCurvePercent), &dialog);
    masterValue->setAlignment(Qt::AlignHCenter | Qt::AlignVCenter);
    auto* masterSlider = new QSlider(Qt::Vertical, &dialog);
    masterSlider->setRange(0, 200);
    masterSlider->setSingleStep(5);
    masterSlider->setPageStep(20);
    masterSlider->setValue(m_equalizerCurvePercent);
    masterSlider->setToolTip(QStringLiteral("Scale all EQ bands proportionally: 0% to 200%"));
    masterSlider->setStyleSheet(QStringLiteral(
        "QSlider::groove:vertical{background:#555;width:6px;border-radius:3px;}"
        "QSlider::sub-page:vertical{background:#f1c40f;border-radius:3px;}"
        "QSlider::add-page:vertical{background:#444;border-radius:3px;}"
        "QSlider::handle:vertical{background:#f1c40f;border:1px solid #c9a20a;height:14px;margin:0 -5px;border-radius:7px;}"));
    masterSlider->setFixedWidth(30);
    masterSlider->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Expanding);
    auto* masterName = new QLabel(QStringLiteral("Curve"), &dialog);
    masterName->setAlignment(Qt::AlignHCenter | Qt::AlignVCenter);
    masterColumn->addWidget(masterValue);
    masterColumn->addWidget(masterSlider, 1, Qt::AlignHCenter);
    masterColumn->addWidget(masterName);
    masterControlsRow->addLayout(masterColumn);

    connect(offsetSlider, &QSlider::valueChanged, &dialog,
            [this, offsetValue, &updateMasterGains](int value) {
        m_equalizerOffsetPercent = value;
        offsetValue->setText(QStringLiteral("%1%").arg(value > 0 ? QStringLiteral("+%1").arg(value) : QString::number(value)));
        updateMasterGains();
    });
    connect(masterSlider, &QSlider::valueChanged, &dialog,
            [this, masterValue, &updateMasterGains](int value) {
        m_equalizerCurvePercent = value;
        masterValue->setText(QStringLiteral("%1%").arg(value));
        updateMasterGains();
    });

    slidersLayout->addLayout(masterControlsLayout);

    for (int i = 0; i < 10; ++i) {
        auto* column = new QVBoxLayout();
        column->setContentsMargins(0, 0, 0, 0);
        column->setSpacing(6);
        auto* value = new QLabel(QStringLiteral("%1 dB").arg(m_equalizerGains[static_cast<size_t>(i)]), &dialog);
        value->setAlignment(Qt::AlignHCenter | Qt::AlignVCenter);
        auto* slider = new QSlider(Qt::Vertical, &dialog);
        slider->setRange(-12, 12);
        slider->setSingleStep(1);
        slider->setPageStep(3);
        slider->setValue(m_equalizerGains[static_cast<size_t>(i)]);
        slider->setToolTip(labels[static_cast<size_t>(i)]);
        slider->setFixedWidth(28);
        slider->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Expanding);
        column->addWidget(value);
        column->addWidget(slider, 1, Qt::AlignHCenter);
        auto* name = new QLabel(labels[static_cast<size_t>(i)], &dialog);
        name->setAlignment(Qt::AlignHCenter | Qt::AlignVCenter);
        column->addWidget(name);
        slidersLayout->addLayout(column, 1);
        sliders[static_cast<size_t>(i)] = slider;
        gainValues[static_cast<size_t>(i)] = value;

        connect(slider, &QSlider::valueChanged, &dialog,
                [this, value, preset, &applyingPreset, &updatingMasterGains, &syncGains](int gain) {
            value->setText(QStringLiteral("%1 dB").arg(gain));
            if (!applyingPreset && !updatingMasterGains) {
                preset->setCurrentIndex(0);
                // A band edit becomes the new base curve, so subsequent Curve
                // and Offset changes build on the edited values.
                syncGains();
                if (m_equalizerEnabled) applyEqualizer();
            }
        });
    }
    layout->addLayout(slidersLayout);

    connect(preset, qOverload<int>(&QComboBox::currentIndexChanged), &dialog,
            [this, preset, &sliders, enable, &applyingPreset, masterSlider, offsetSlider](int) {
        const QString id = preset->currentData().toString();
        std::array<int, 10> gains{};
        if (id == QStringLiteral("separation")) {
            gains = {{-1, -1, -1, -1, 0, 1, 2, 2, 1, 0}};
        } else if (id == QStringLiteral("bass-treble")) {
            gains = {{4, 4, 3, 1, 0, -1, 0, 2, 3, 4}};
        } else {
            return;
        }
        applyingPreset = true;
        m_equalizerCurvePercent = 100;
        m_equalizerOffsetPercent = 0;
        m_equalizerMasterBaseGains = gains;
        m_equalizerMasterBaseInitialized = true;
        masterSlider->setValue(100);
        offsetSlider->setValue(0);
        for (int i = 0; i < 10; ++i) {
            m_equalizerGains[static_cast<size_t>(i)] = gains[static_cast<size_t>(i)];
            sliders[static_cast<size_t>(i)]->setValue(gains[static_cast<size_t>(i)]);
        }
        applyingPreset = false;
        if (!m_equalizerEnabled) {
            m_equalizerEnabled = true;
            enable->setChecked(true);
        } else {
            applyEqualizer();
        }
    });

    auto* powerLabel = new QLabel(QStringLiteral("Power Bar — Volume Boost"), &dialog);
    powerLabel->setStyleSheet(QStringLiteral("font-weight:600; margin-top:8px;"));
    layout->addWidget(powerLabel);
    auto* powerEnable = new QCheckBox(QStringLiteral("Enable Power Bar"), &dialog);
    powerEnable->setChecked(m_powerBarEnabled);
    layout->addWidget(powerEnable);
    auto* powerValue = new QLabel(QStringLiteral("%1%").arg(m_powerBarPercent, 0, 'f', 0), &dialog);
    powerValue->setAlignment(Qt::AlignCenter);
    auto* powerSlider = new QSlider(Qt::Horizontal, &dialog);
    powerSlider->setRange(100, 700);
    powerSlider->setSingleStep(5);
    powerSlider->setPageStep(25);
    powerSlider->setValue(static_cast<int>(std::lround(m_powerBarPercent)));
    powerSlider->setEnabled(m_powerBarEnabled);
    powerSlider->setToolTip(QStringLiteral("Volume boost: 100% to 700%"));
    powerSlider->setStyleSheet(QStringLiteral(
        "QSlider::groove:horizontal{background:#555;height:6px;border-radius:3px;}"
        "QSlider::sub-page:horizontal{background:#e53935;border-radius:3px;}"
        "QSlider::add-page:horizontal{background:#444;border-radius:3px;}"
        "QSlider::handle:horizontal{background:#e53935;border:1px solid #b71c1c;width:14px;margin:-5px 0;border-radius:7px;}"));
    layout->addWidget(powerValue);
    layout->addWidget(powerSlider);
    auto* stereoLabel = new QLabel(
        QStringLiteral("Stereo Separation — %1%  (0% Mono  •  100% Original  •  300% Extra Wide)")
            .arg(m_stereoSeparationPercent), &dialog);
    stereoLabel->setAlignment(Qt::AlignCenter);
    layout->addWidget(stereoLabel);
    auto* stereoSlider = new QSlider(Qt::Horizontal, &dialog);
    stereoSlider->setRange(0, 300);
    stereoSlider->setSingleStep(5);
    stereoSlider->setPageStep(25);
    stereoSlider->setTickInterval(5);
    stereoSlider->setValue(m_stereoSeparationPercent);
    stereoSlider->setToolTip(QStringLiteral(
        "Adjust stereo width. 0% folds to mono, 100% preserves the original stereo image, "
        "and values above 100% widen the left/right difference."));
    layout->addWidget(stereoSlider);
    connect(stereoSlider, &QSlider::valueChanged, &dialog, [this, stereoSlider, stereoLabel](int value) {
        const int snappedValue = std::clamp(static_cast<int>(std::lround(value / 5.0)) * 5, 0, 300);
        if (snappedValue != value) {
            const QSignalBlocker blocker(stereoSlider);
            stereoSlider->setValue(snappedValue);
        }
        value = snappedValue;
        m_stereoSeparationPercent = value;
        stereoLabel->setText(
            QStringLiteral("Stereo Separation — %1%  (0% Mono  •  100% Original  •  300% Extra Wide)")
                .arg(value));
        applyEqualizer();
    });

    connect(resetCurveButton, &QPushButton::clicked, &dialog,
            [this, masterSlider, &updateMasterGains] {
        m_equalizerCurvePercent = 100;
        masterSlider->setValue(100);
        updateMasterGains();
        if (m_equalizerEnabled) applyEqualizer();
    });
    connect(resetOffsetButton, &QPushButton::clicked, &dialog,
            [this, offsetSlider, &updateMasterGains] {
        m_equalizerOffsetPercent = 0;
        offsetSlider->setValue(0);
        updateMasterGains();
        if (m_equalizerEnabled) applyEqualizer();
    });
    connect(resetStereoButton, &QPushButton::clicked, &dialog,
            [this, stereoSlider, stereoLabel] {
        m_stereoSeparationPercent = 100;
        stereoSlider->setValue(100);
        stereoLabel->setText(
            QStringLiteral("Stereo Separation — 100%  (0% Mono  •  100% Original  •  300% Extra Wide)"));
        applyEqualizer();
    });
    connect(powerSlider, &QSlider::valueChanged, &dialog, [this, powerValue](int value) {
        m_powerBarPercent = std::clamp(static_cast<double>(value), 100.0, 700.0);
        powerValue->setText(QStringLiteral("%1%").arg(value));
        if (m_powerBarEnabled) applyEqualizer();
    });
    connect(powerEnable, &QCheckBox::toggled, &dialog, [this, &dialog, powerEnable, powerSlider](bool enabled) {
        if (enabled) {
            const auto answer = QMessageBox::warning(
                &dialog, QStringLiteral("Enable Power Bar?"),
                QStringLiteral("Boosting the volume above 100% can cause clipping and sound distortion, especially with loud audio. Continue?"),
                QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
            if (answer != QMessageBox::Yes) {
                powerEnable->setChecked(false);
                return;
            }
        }
        m_powerBarEnabled = enabled;
        powerSlider->setEnabled(enabled);
        applyEqualizer();
    });

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close, &dialog);
    layout->addWidget(buttons);
    connect(enable, &QCheckBox::toggled, &dialog, [this](bool enabled) {
        m_equalizerEnabled = enabled;
        applyEqualizer();
    });
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    dialog.exec();
}

void MainWindow::saveSelectedAudioTrack() {
    if (!m_mpv || !m_audioExporter) return;

    if (m_audioExporter->isRunning()) {
        QMessageBox::information(this, QStringLiteral("Save Audio"),
                                 QStringLiteral("An audio export is already in progress."));
        return;
    }

    mpv_node tracks{};
    if (mpv_get_property(m_mpv, "track-list", MPV_FORMAT_NODE, &tracks) < 0 ||
        tracks.format != MPV_FORMAT_NODE_ARRAY || !tracks.u.list) {
        mpv_free_node_contents(&tracks);
        m_runtimeLogger->append(QStringLiteral("AUDIO SAVE: could not read track-list"));
        QMessageBox::warning(this, QStringLiteral("Save Audio"),
                             QStringLiteral("Could not read the current audio track."));
        return;
    }

    int selectedId = -1;
    int ffIndex = -1;
    int selectedAudioIndex = -1;
    int audioIndex = 0;
    QString trackTitle;
    QString codec;
    QString externalFilename;

    for (int i = 0; i < tracks.u.list->num; ++i) {
        const mpv_node& track = tracks.u.list->values[i];
        if (track.format != MPV_FORMAT_NODE_MAP || !track.u.list) continue;
        if (MpvNodeUtils::nodeString(MpvNodeUtils::mapValue(track.u.list, "type")) != QStringLiteral("audio")) {
            continue;
        }

        const bool isSelected = MpvNodeUtils::nodeFlag(
            MpvNodeUtils::mapValue(track.u.list, "selected"));
        if (isSelected) selectedAudioIndex = audioIndex;

        if (isSelected) {
            selectedId = MpvNodeUtils::nodeInt(MpvNodeUtils::mapValue(track.u.list, "id"));
            ffIndex = MpvNodeUtils::nodeInt(MpvNodeUtils::mapValue(track.u.list, "ff-index"));
            trackTitle = MpvNodeUtils::nodeString(MpvNodeUtils::mapValue(track.u.list, "title"));
            codec = MpvNodeUtils::nodeString(MpvNodeUtils::mapValue(track.u.list, "codec"))
                        .trimmed().toLower();
            externalFilename =
                MpvNodeUtils::nodeString(MpvNodeUtils::mapValue(track.u.list, "external-filename"));
        }

        ++audioIndex;
        if (isSelected) break;
    }
    mpv_free_node_contents(&tracks);

    if (selectedId < 0) {
        m_runtimeLogger->append(QStringLiteral("AUDIO SAVE: no selected audio track"));
        QMessageBox::information(this, QStringLiteral("Save Audio"),
                                 QStringLiteral("No audio track is currently selected."));
        return;
    }

    QString inputPath = externalFilename.trimmed();
    if (inputPath.isEmpty()) inputPath = getPropertyString("path").trimmed();
    const QUrl inputUrl(inputPath);
    if (inputUrl.isLocalFile()) inputPath = inputUrl.toLocalFile();

    if (inputPath.isEmpty()) {
        m_runtimeLogger->append(QStringLiteral("AUDIO SAVE: selected track %1 has no source path").arg(selectedId));
        QMessageBox::warning(this, QStringLiteral("Save Audio"),
                             QStringLiteral("The selected audio track has no accessible source."));
        return;
    }

    const QFileInfo inputInfo(inputPath);
    const QString sourcePath = inputInfo.isFile() ? inputInfo.absoluteFilePath() : inputPath;

    QString extension = QStringLiteral("mka");
    if (codec == QStringLiteral("mp3")) extension = QStringLiteral("mp3");
    else if (codec == QStringLiteral("aac") || codec == QStringLiteral("alac")) extension = QStringLiteral("m4a");
    else if (codec == QStringLiteral("flac")) extension = QStringLiteral("flac");
    else if (codec == QStringLiteral("opus")) extension = QStringLiteral("opus");
    else if (codec == QStringLiteral("vorbis")) extension = QStringLiteral("ogg");
    else if (codec == QStringLiteral("pcm_s16le") || codec == QStringLiteral("pcm_s24le") ||
             codec == QStringLiteral("pcm_s32le") || codec == QStringLiteral("pcm_f32le")) {
        extension = QStringLiteral("wav");
    } else if (codec == QStringLiteral("ac3")) extension = QStringLiteral("ac3");
    else if (codec == QStringLiteral("eac3")) extension = QStringLiteral("eac3");
    else if (codec == QStringLiteral("dts")) extension = QStringLiteral("dts");

    QString baseName = QFileInfo(getPropertyString("filename")).completeBaseName();
    if (baseName.isEmpty()) baseName = QStringLiteral("audio");
    if (!trackTitle.isEmpty()) {
        QString safeTitle = trackTitle;
        safeTitle.replace(QRegularExpression(QStringLiteral("[^A-Za-z0-9._-]+")),
                          QStringLiteral("_"));
        safeTitle = safeTitle.trimmed();
        if (!safeTitle.isEmpty()) baseName += QStringLiteral("_") + safeTitle;
    }

    QString musicDir = QStandardPaths::writableLocation(QStandardPaths::MusicLocation);
    if (musicDir.isEmpty()) musicDir = QDir::homePath();
    const QString defaultName =
        QDir(musicDir).filePath(baseName + QStringLiteral(".") + extension);
    const QString filter =
        QStringLiteral("Audio files (*.%1);;Matroska audio (*.mka);;All files (*)").arg(extension);

    const QString outputPath = QFileDialog::getSaveFileName(
        this, QStringLiteral("Save selected audio track"), defaultName, filter);
    if (outputPath.isEmpty()) {
        m_runtimeLogger->append(QStringLiteral("AUDIO SAVE: user cancelled save dialog"));
        return;
    }

    const QFileInfo outputInfo(outputPath);
    if (inputInfo.isFile() && outputInfo.absoluteFilePath() == inputInfo.absoluteFilePath()) {
        QMessageBox::warning(this, QStringLiteral("Save Audio"),
                             QStringLiteral("The output file must be different from the source media."));
        return;
    }

    if (outputInfo.exists()) {
        const auto answer = QMessageBox::question(
            this, QStringLiteral("Overwrite file?"),
            QStringLiteral("%1 already exists. Replace it?").arg(outputInfo.fileName()),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
        if (answer != QMessageBox::Yes) return;
    }

    const QString ffmpeg = findFfmpegExecutable();
    if (ffmpeg.isEmpty()) {
        m_runtimeLogger->append(QStringLiteral("AUDIO SAVE: FFmpeg not found beside the application or on PATH"));
        QMessageBox::warning(
            this, QStringLiteral("Save Audio"),
            QStringLiteral("FFmpeg could not be found beside REX Player or on the system PATH. "
                           "Please reinstall REX Player or install FFmpeg."));
        return;
    }
    m_runtimeLogger->append(QStringLiteral("AUDIO SAVE: using FFmpeg executable: %1").arg(ffmpeg));

    const QString mapSpecifier = ffIndex >= 0
        ? QStringLiteral("0:%1").arg(ffIndex)
        : QStringLiteral("0:a:%1").arg(std::max(0, selectedAudioIndex));

    m_runtimeLogger->append(QStringLiteral(
        "AUDIO SAVE: selected id=%1 audio-index=%2 ff-index=%3 codec=%4 external=%5")
        .arg(selectedId)
        .arg(selectedAudioIndex)
        .arg(ffIndex)
        .arg(codec.isEmpty() ? QStringLiteral("<unknown>") : codec)
        .arg(externalFilename.isEmpty() ? QStringLiteral("no") : externalFilename));
    m_runtimeLogger->append(QStringLiteral("AUDIO SAVE: input=%1 output=%2 map=%3")
                         .arg(sourcePath, outputPath, mapSpecifier));

    m_saveAudioButton->setEnabled(false);

    QString startError;
    if (!m_audioExporter->start(ffmpeg, sourcePath, mapSpecifier, outputPath, &startError)) {
        m_saveAudioButton->setEnabled(true);
        QMessageBox::warning(
            this, QStringLiteral("Save Audio"),
            QStringLiteral("Could not start FFmpeg:\n%1").arg(startError));
    }
}

void MainWindow::saveCurrentPlaybackPosition() {
    if (!m_mpv || m_pendingResumePath.isEmpty()) return;
    const double pos = getPropertyDouble("time-pos");
    const double duration = getPropertyDouble("duration");
    if (!std::isfinite(pos) || pos <= 0.5 || duration <= 0.0) return;
    if (m_playbackPositions) {
        m_playbackPositions->save(m_pendingResumePath, pos);
    }
}

void MainWindow::pumpMpvEvents() {
    // This slot runs on the Qt GUI thread through the queued wakeup signal.
    m_mpvWakeQueued.store(false);
    if (!m_mpv) return;
    while (true) {
        mpv_event* event = mpv_wait_event(m_mpv, 0);
        if (!event || event->event_id == MPV_EVENT_NONE) break;

        if (event->event_id == MPV_EVENT_PROPERTY_CHANGE && event->data) {
            const auto* property = static_cast<mpv_event_property*>(event->data);
            if (property->data) {
                switch (event->reply_userdata) {
                case 1: if (property->format == MPV_FORMAT_DOUBLE) m_uiPosition = *static_cast<double*>(property->data); break;
                case 2: if (property->format == MPV_FORMAT_DOUBLE) m_uiDuration = *static_cast<double*>(property->data); break;
                case 3:
                    if (property->format == MPV_FORMAT_FLAG) {
                        const bool wasPaused = m_uiPaused;
                        m_uiPaused = *static_cast<int*>(property->data) != 0;
                        if (m_uiPaused && !wasPaused) saveCurrentPlaybackPosition();
                    }
                    break;
                case 4: if (property->format == MPV_FORMAT_FLAG) m_uiMuted = *static_cast<int*>(property->data) != 0; break;
                case 5: if (property->format == MPV_FORMAT_DOUBLE) m_uiVolume = *static_cast<double*>(property->data); break;
                case 6:
                    if (property->format == MPV_FORMAT_STRING) {
                        const char* value = *static_cast<char**>(property->data);
                        m_uiHardwareDecoder = QString::fromUtf8(value ? value : "").trimmed().toLower();
                        updateHardwareButton();
                    }
                    break;
                default: break;
                }
            }
        }
        if (event->event_id == MPV_EVENT_SEEK) m_resumeSaveAfterSeek = true;
        if (event->event_id == MPV_EVENT_PLAYBACK_RESTART && m_resumeSaveAfterSeek) {
            m_resumeSaveAfterSeek = false;
            saveCurrentPlaybackPosition();
        }
        const bool importantEvent =
            event->event_id == MPV_EVENT_START_FILE ||
            event->event_id == MPV_EVENT_FILE_LOADED ||
            event->event_id == MPV_EVENT_END_FILE ||
            event->event_id == MPV_EVENT_SHUTDOWN;
        if ((m_verboseLogging && event->event_id != MPV_EVENT_PROPERTY_CHANGE) || importantEvent) {
            m_runtimeLogger->append(
                QStringLiteral("MPV_EVENT: %1 (%2)")
                    .arg(mpvEventName(event->event_id))
                    .arg(event->event_id));
        }

        if (event->event_id == MPV_EVENT_COMMAND_REPLY &&
            event->reply_userdata == kBrightnessBoostCommandId) {
            if (event->error < 0) {
                m_runtimeLogger->append(QStringLiteral("DISPLAY: mpv brightness filter rejected: %1")
                    .arg(QString::fromUtf8(mpv_error_string(event->error))));
            } else {
                m_runtimeLogger->append(QStringLiteral("DISPLAY: mpv brightness filter accepted"));
            }
        }

        if (event->event_id == MPV_EVENT_COMMAND_REPLY &&
            (event->reply_userdata == kEqualizerRemoveCommandId ||
             event->reply_userdata == kEqualizerAddCommandId)) {
            const bool adding = event->reply_userdata == kEqualizerAddCommandId;
            const QString operation = adding
                ? QStringLiteral("filter-chain append")
                : QStringLiteral("previous filter removal");
            if (event->error < 0) {
                m_runtimeLogger->append(QStringLiteral("EQUALIZER: mpv %1 failed: %2")
                    .arg(operation, QString::fromUtf8(mpv_error_string(event->error))));
            } else {
                m_runtimeLogger->append(QStringLiteral("EQUALIZER: mpv %1 accepted")
                    .arg(operation));
            }
        }

        if (event->event_id == MPV_EVENT_LOG_MESSAGE && event->data) {
            const auto* log = static_cast<mpv_event_log_message*>(event->data);
            const QString level = QString::fromUtf8(log->level ? log->level : "").trimmed().toLower();
            if (m_verboseLogging ||
                level == QStringLiteral("error") ||
                level == QStringLiteral("warn") ||
                level == QStringLiteral("fatal")) {
                m_runtimeLogger->append(QStringLiteral("MPV_LOG [%1] %2: %3")
                    .arg(level)
                    .arg(QString::fromUtf8(log->prefix ? log->prefix : ""))
                    .arg(QString::fromUtf8(log->text ? log->text : "").trimmed()));
            }
        }
        if (event->event_id == MPV_EVENT_FILE_LOADED) {
            // Reapply after every load because mpv may rebuild the video filter
            // chain when a new file or decoder is selected.
            m_brightnessBoostTimer.start(0);

            // Update the native window title from the file mpv actually loaded.
            // This is deliberately done on FILE_LOADED rather than only when
            // issuing loadfile, so the title stays correct for every loading
            // path (startup argument, Open, drag/drop, playlist and next/previous).
            const QString loadedFilename = getPropertyString("filename").trimmed();
            const QString loadedPath = getPropertyString("path").trimmed();
            const QString titleName = !loadedFilename.isEmpty()
                ? QFileInfo(loadedFilename).fileName()
                : QFileInfo(loadedPath).fileName();
            if (!titleName.isEmpty()) {
                setWindowTitle(QStringLiteral("%1 - Rex Player").arg(titleName));
                m_runtimeLogger->append(
                    QStringLiteral("WINDOW TITLE: %1 - Rex Player").arg(titleName));
            }

            // Transform state is reset by playPlaylistIndex() when a genuinely
            // new file is selected. Do not reset it here: video-reload is also
            // used to rebuild the decoder for transform mode, and that reload
            // Preserve the requested rotation and flip state.
            if (m_videoTransformer) m_videoTransformer->apply();
            m_hasVideoTrack = !getPropertyString("video-codec").trimmed().isEmpty();
            // Audio-only files always use Audio Mode. For video files, preserve
            // the user's current mode across playlist navigation instead of
            // forcing Video Mode every time a new item finishes loading.
            if (!m_hasVideoTrack) setAudioMode(true);
            if (m_audioModeButton) m_audioModeButton->setVisible(m_hasVideoTrack);
            updateAudioModeInfo();
            // The video viewport is embedded in the Qt window, so mpv cannot
            // resize the parent window itself. Resize the normal window here
            // using mpv's actual display dimensions. This makes the windowed
            // video area match the video aspect ratio exactly, allowing the
            // edge-to-edge viewport to fill without cropping or distortion.
            if (!isFullScreen() && !isMaximized()) {
                QTimer::singleShot(0, this, &MainWindow::resizeWindowForVideoAspect);
            }
            if (m_promptResumeNextLoad && !m_pendingResumePath.isEmpty()) {
                const double saved =
                    m_playbackPositions ? m_playbackPositions->load(m_pendingResumePath) : 0.0;
                const double duration = getPropertyDouble("duration");
                m_promptResumeNextLoad = false;
                if (saved >= 5.0 && duration > 0.0 && saved < duration - 5.0) {
                    QSettings resumeSettings(
                        QStringLiteral("REX Player"), QStringLiteral("REX Player"));
                    constexpr int kNoRememberedResumeChoice = -1;
                    constexpr int kStartFromBeginning = 0;
                    constexpr int kResumeFromLastPosition = 1;
                    const int rememberedChoice = resumeSettings.value(
                        QStringLiteral("playback/resume-choice"),
                        kNoRememberedResumeChoice).toInt();

                    if (rememberedChoice == kResumeFromLastPosition) {
                        m_runtimeLogger->append(
                            QStringLiteral("RESUME: applying remembered choice = resume"));
                        setPropertyDouble("time-pos", saved);
                    } else if (rememberedChoice == kStartFromBeginning) {
                        m_runtimeLogger->append(
                            QStringLiteral("RESUME: applying remembered choice = start"));
                        setPropertyDouble("time-pos", 0.0);
                    } else {
                        QMessageBox box(
                            QMessageBox::Question,
                            QStringLiteral("Resume playback?"),
                            QStringLiteral(
                                "This video was previously played at %1.\n\n"
                                "Choose whether to start over or continue from the last played position.")
                                .arg(formatTime(saved)),
                            QMessageBox::NoButton,
                            this);

                        auto* rememberChoice = new QCheckBox(
                            QStringLiteral("Remember my choice"), &box);
                        rememberChoice->setToolTip(
                            QStringLiteral(
                                "Use this choice automatically for future resume prompts. "
                                "The setting can be reset from Controls."));
                        box.setCheckBox(rememberChoice);

                        auto* startOver = box.addButton(
                            QStringLiteral("Start from beginning"), QMessageBox::NoRole);
                        auto* resume = box.addButton(
                            QStringLiteral("Resume from last position"), QMessageBox::YesRole);
                        box.setDefaultButton(static_cast<QPushButton*>(resume));
                        box.exec();

                        const bool shouldResume = box.clickedButton() == resume;
                        const bool shouldStartOver = box.clickedButton() == startOver;

                        if (rememberChoice->isChecked() && (shouldResume || shouldStartOver)) {
                            resumeSettings.setValue(
                                QStringLiteral("playback/resume-choice"),
                                shouldResume ? kResumeFromLastPosition : kStartFromBeginning);
                            resumeSettings.sync();
                            m_runtimeLogger->append(
                                QStringLiteral("RESUME: remembered choice = %1")
                                    .arg(shouldResume ? QStringLiteral("resume")
                                                       : QStringLiteral("start")));
                        }

                        if (shouldResume) {
                            setPropertyDouble("time-pos", saved);
                        } else if (shouldStartOver) {
                            setPropertyDouble("time-pos", 0.0);
                        }
                    }
                }
            }
        } else if (event->event_id == MPV_EVENT_END_FILE) {
            auto* end = static_cast<mpv_event_end_file*>(event->data);
            if (end && end->reason == MPV_END_FILE_REASON_ERROR &&
                m_playlistController && m_playlistController->currentIndex() >= 0) {
                const QString failedPath = m_playlistController->pathAt(m_playlistController->currentIndex());
                if (!failedPath.isEmpty() && !QFileInfo(failedPath).isFile()) {
                    const QString missingName = QFileInfo(failedPath).fileName();
                    showPlaybackOsd(QStringLiteral("Missing file skipped: %1").arg(missingName));
                    m_runtimeLogger->append(QStringLiteral("PLAYLIST LOAD ERROR — missing file: %1").arg(failedPath));
                    const int next = m_playlistController->nextIndex();
                    if (next >= 0) playPlaylistIndex(next, false);
                    else if (m_playlistController->autoplay() && m_playlistController->loop() &&
                             m_playlistController->count() > 0) playPlaylistIndex(0, false);
                }
            }
            if (end && end->reason == MPV_END_FILE_REASON_EOF) {
                // Release the display inhibitor immediately at EOF.
                updatePlaybackInhibit(false);

                const bool hasNext = m_playlist &&
                                     m_playlistController &&
                                     m_playlistController->nextIndex() >= 0;
                const bool hasPlaylist = m_playlistController && m_playlistController->count() > 0;
                if (m_playlistController && m_playlistController->autoplay() && hasNext) {
                    playNext();
                } else if (m_playlistController && m_playlistController->autoplay() && m_playlistController->loop() && hasPlaylist) {
                    if (m_playlistController->shuffleEnabled()) {
                        m_playlistController->restartShuffleCycle();
                        playNext();
                    } else {
                        playPlaylistIndex(0, false);
                    }
                } else if (isFullScreen()) {
                    // Return to the normal window when playback really ends.
                    toggleFullscreen();
                }
            }
        } else if (event->event_id == MPV_EVENT_SHUTDOWN) {
            close();
            break;
        }
    }
}



void MainWindow::updatePlaybackUi() {
    if (!m_mpv) return;
    const double pos = m_uiPosition;
    const double duration = m_uiDuration;
    const bool paused = m_uiPaused;
    if (!m_seeking) m_seekSlider->setValue(duration > 0 ? static_cast<int>(std::clamp(pos / duration, 0.0, 1.0) * 1000.0) : 0);
    const double remaining = std::max(0.0, duration - pos);
    const QString rightTime = m_showRemainingTime ? QStringLiteral("- %1").arg(formatTime(remaining)) : formatTime(duration);
    const QString currentText = formatTime(pos);
    m_timeLabel->setText(QStringLiteral("%1 / %2").arg(currentText, rightTime));
    if (m_audioClockLabel)
        m_audioClockLabel->setText(QStringLiteral("%1 / %2").arg(currentText, formatTime(duration)));
    m_currentTimeLabel->setText(currentText);
    m_progressTimeLabel->setText(rightTime);
    m_timeLabel->setVisible(!m_timerBesideProgress && !m_audioModeActive);
    // The elapsed-time clock at the lower-left is intentionally hidden in Audio Mode.
    m_currentTimeLabel->setVisible(m_timerBesideProgress && !m_audioModeActive);
    m_progressTimeLabel->setVisible(m_timerBesideProgress && !m_audioModeActive);
    updatePlayButton(paused != 0);
    const bool muted = m_uiMuted;
    updateVolumeMuteButton(muted != 0);
    const int volume = static_cast<int>(std::clamp(m_uiVolume, 0.0, 100.0));
    if (m_audioModeVolumeSlider && m_audioModeVolumeSlider->value() != volume) {
        const bool wasBlocked = m_audioModeVolumeSlider->blockSignals(true);
        m_audioModeVolumeSlider->setValue(volume);
        m_audioModeVolumeSlider->blockSignals(wasBlocked);
    }

    // Decoder status is delivered through mpv's asynchronous property events.

    QString currentPath;
    // The path is only needed while resolving a pending resume entry. Avoid
    // another synchronous string query during ordinary playback.
    if (!m_pendingResumePath.isEmpty()) currentPath = getPropertyString("path");
    updatePlaybackInhibit(paused == 0 && (duration > 0.0 || !currentPath.isEmpty()));
    if (!currentPath.isEmpty() && m_pendingResumePath == currentPath &&
        (QDateTime::currentMSecsSinceEpoch() - m_lastPositionSaveMs) >= 15000) {
        saveCurrentPlaybackPosition();
        m_lastPositionSaveMs = QDateTime::currentMSecsSinceEpoch();
    }
    syncPlaylistSelection();
    const qint64 nowForPlaylistCheck = QDateTime::currentMSecsSinceEpoch();
    if (m_playlistDock && m_playlistDock->isVisible() && !isMinimized() &&
        m_playlist && m_playlist->count() > 0 &&
        nowForPlaylistCheck - m_lastPlaylistMissingCheckMs >= 5000) {
        m_lastPlaylistMissingCheckMs = nowForPlaylistCheck;
        updateMissingPlaylistItems();
    }
}

void MainWindow::updatePlayButton(bool paused) {
    if (!m_playButton) return;
    const int state = paused ? 1 : 0;
    if (m_lastPausedState == state) return;
    m_lastPausedState = state;
    if (m_mainPanelIcons) {
        m_playButton->setText(QString());
        m_playButton->setIcon(makeMainPanelIcon(paused ? MainPanelIcon::Play : MainPanelIcon::Pause));
    } else {
        m_playButton->setIcon(QIcon());
        m_playButton->setText(paused ? QStringLiteral("▶") : QStringLiteral("Ⅱ"));
    }
}

void MainWindow::updateVolumeMuteButton(bool muted) {
    const int state = muted ? 1 : 0;
    if (m_lastMutedState == state) return;
    m_lastMutedState = state;
    const QString tooltip = muted ? QStringLiteral("Unmute playback")
                                  : QStringLiteral("Mute playback");
    auto updateButton = [this, muted, tooltip](QPushButton* button) {
        if (!button) return;
        button->setToolTip(tooltip);
        if (m_mainPanelIcons) {
            button->setText(QString());
            button->setIcon(makeMainPanelIcon(
                muted ? MainPanelIcon::MutedSpeaker : MainPanelIcon::Speaker));
            button->setIconSize(QSize(m_mainPanelIconSize, m_mainPanelIconSize));
            button->setFixedSize(m_mainPanelIconSize + 14,
                                 std::max(30, m_mainPanelIconSize + 10));
        } else {
            button->setIcon(QIcon());
            button->setText(muted ? QStringLiteral("Muted") : QStringLiteral("Volume"));
            button->setMinimumSize(0, 30);
            button->setMaximumSize(QWIDGETSIZE_MAX, 30);
            button->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
        }
    };
    updateButton(m_volumeMuteButton);
    updateButton(m_audioModeVolumeMuteButton);
}
void MainWindow::increaseSubtitlePosition() {
    const double current = std::clamp(getPropertyDouble("sub-pos"), 0.0, 150.0);
    setPropertyDouble("sub-pos", std::max(0.0, current - 1.0));
}

void MainWindow::decreaseSubtitlePosition() {
    const double current = std::clamp(getPropertyDouble("sub-pos"), 0.0, 150.0);
    setPropertyDouble("sub-pos", std::min(150.0, current + 1.0));
}

void MainWindow::cycleSubtitles() {
    if (m_trackController) m_trackController->cycleSubtitles();
}

void MainWindow::cycleAudioTrack() {
    if (m_trackController) m_trackController->cycleAudioTracks();
}

void MainWindow::increaseSubtitleSize() { const double current = getPropertyDouble("sub-scale"); setPropertyDouble("sub-scale", std::clamp((current > 0.0 ? current : 1.0) + 0.1, 0.1, 100.0)); }
void MainWindow::decreaseSubtitleSize() { const double current = getPropertyDouble("sub-scale"); setPropertyDouble("sub-scale", std::clamp((current > 0.0 ? current : 1.0) - 0.1, 0.1, 100.0)); }
QString MainWindow::formatTime(double seconds) const { if (!std::isfinite(seconds) || seconds < 0) seconds = 0; const int total = static_cast<int>(seconds); const int h = total / 3600, m = (total % 3600) / 60, s = total % 60; return h > 0 ? QStringLiteral("%1:%2:%3").arg(h).arg(m,2,10,QLatin1Char('0')).arg(s,2,10,QLatin1Char('0')) : QStringLiteral("%1:%2").arg(m).arg(s,2,10,QLatin1Char('0')); }
void MainWindow::openFile() { const QString path = QFileDialog::getOpenFileName(this, QStringLiteral("Open video")); if (!path.isEmpty()) loadFile(path); }
void MainWindow::addFiles() {
    const QStringList paths = QFileDialog::getOpenFileNames(this, QStringLiteral("Add media files"));
    if (paths.isEmpty() || !m_playlistController || !m_playlist) return;
    const int currentIndex = m_playlistController->currentIndex();
    const bool wasEmpty = m_playlistController->count() == 0;
    for (const QString& path : paths) addToPlaylist(path);
    if (wasEmpty && m_playlistController->count() > 0) {
        m_playlistController->setCurrentIndex(0);
        m_playlist->setCurrentRow(0);
        playlistActivated();
    } else if (currentIndex >= 0 && currentIndex < m_playlist->count()) {
        m_playlistController->setCurrentIndex(currentIndex);
        m_playlist->setCurrentRow(currentIndex);
    }
}
void MainWindow::addFolder() {
    const QString path = QFileDialog::getExistingDirectory(this, QStringLiteral("Add media folder"));
    if (path.isEmpty() || !m_playlistController || !m_playlist) return;
    const int currentIndex = m_playlistController->currentIndex();
    const bool wasEmpty = m_playlistController->count() == 0;
    QDir dir(path);
    const QFileInfoList files = dir.entryInfoList(QDir::Files | QDir::Readable, QDir::Name | QDir::IgnoreCase);
    for (const QFileInfo& info : files) if (isMediaFile(info)) addToPlaylist(info.absoluteFilePath());
    if (wasEmpty && m_playlistController->count() > 0) {
        m_playlistController->setCurrentIndex(0);
        m_playlist->setCurrentRow(0);
        playlistActivated();
    } else if (currentIndex >= 0 && currentIndex < m_playlist->count()) {
        m_playlistController->setCurrentIndex(currentIndex);
        m_playlist->setCurrentRow(currentIndex);
    }
}
void MainWindow::savePlaylist() {
    if (!m_playlist || m_playlist->count() == 0) {
        QMessageBox::information(this, QStringLiteral("Save playlist"),
                                 QStringLiteral("The playlist is empty."));
        return;
    }

    const QString path = QFileDialog::getSaveFileName(
        this, QStringLiteral("Save playlist"), QString(),
        QStringLiteral("M3U8 Playlist (*.m3u8);;M3U Playlist (*.m3u);;All files (*.*)"));
    if (path.isEmpty()) return;

    QString savePath = path;
    if (QFileInfo(savePath).suffix().isEmpty()) savePath += QStringLiteral(".m3u8");

    QFile file(savePath);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text | QIODevice::Truncate)) {
        m_runtimeLogger->append(QStringLiteral("PLAYLIST SAVE: failed: %1").arg(file.errorString()));
        QMessageBox::warning(this, QStringLiteral("Save playlist"),
                             QStringLiteral("Could not save the playlist:\n%1").arg(file.errorString()));
        return;
    }

    QTextStream stream(&file);
    stream.setEncoding(QStringConverter::Utf8);
    stream << QStringLiteral("#EXTM3U\n");
    for (int i = 0; i < m_playlist->count(); ++i) {
        const QString mediaPath = m_playlist->item(i)->data(Qt::UserRole).toString();
        if (!mediaPath.isEmpty()) stream << mediaPath << QLatin1Char('\n');
    }
    file.close();
    m_runtimeLogger->append(QStringLiteral("PLAYLIST SAVE: saved %1 item(s) to %2")
                             .arg(m_playlist->count()).arg(savePath));
}

bool MainWindow::loadPlaylistFile(const QString& path, bool reportErrors) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        if (m_runtimeLogger) m_runtimeLogger->append(
            QStringLiteral("PLAYLIST OPEN: failed: %1").arg(file.errorString()));
        if (reportErrors) {
            QMessageBox::warning(this, QStringLiteral("Open playlist"),
                                 QStringLiteral("Could not open the playlist:\n%1").arg(file.errorString()));
        }
        return false;
    }

    QStringList entries;
    bool isHlsManifest = false;
    QTextStream stream(&file);
    stream.setEncoding(QStringConverter::Utf8);
    while (!stream.atEnd()) {
        const QString line = stream.readLine().trimmed();
        if (line.isEmpty()) continue;
        if (line.startsWith(QLatin1Char('#'))) {
            // HLS manifests are media streams, not file playlists. Leave those
            // to libmpv, which understands their segment and variant directives.
            if (line.startsWith(QStringLiteral("#EXT-X-"), Qt::CaseInsensitive))
                isHlsManifest = true;
            continue;
        }
        entries.append(line);
    }
    file.close();

    if (isHlsManifest || entries.isEmpty()) return false;

    m_playlist->clear();
    m_playlistController->clear();
    int missingCount = 0;
    const QDir playlistDir = QFileInfo(path).absoluteDir();
    for (const QString& entry : entries) {
        QFileInfo resolvedInfo(entry);
        if (resolvedInfo.isRelative())
            resolvedInfo = QFileInfo(playlistDir, entry);
        const QString resolvedPath = resolvedInfo.absoluteFilePath();
        if (!resolvedInfo.exists() || !resolvedInfo.isFile()) ++missingCount;
        // Keep missing entries visible so users can identify and remove them.
        addToPlaylist(resolvedPath);
    }

    updateMissingPlaylistItems();

    // Start with the first playable entry, but preserve missing entries and
    // their original order in the visible playlist.
    int firstPlayable = -1;
    for (int i = 0; i < m_playlistController->count(); ++i) {
        if (QFileInfo(m_playlistController->pathAt(i)).isFile()) {
            firstPlayable = i;
            break;
        }
    }
    if (firstPlayable >= 0) {
        m_playlistController->setCurrentIndex(firstPlayable);
        m_playlist->setCurrentRow(firstPlayable);
        playlistActivated();
    } else if (m_playlistController->count() > 0) {
        m_playlistController->setCurrentIndex(0);
        m_playlist->setCurrentRow(0);
    }

    if (m_runtimeLogger) {
        m_runtimeLogger->append(QStringLiteral(
            "PLAYLIST OPEN: loaded %1 item(s) from %2; missing=%3")
            .arg(m_playlistController->count()).arg(path).arg(missingCount));
    }
    if (reportErrors && missingCount > 0) {
        QMessageBox::information(
            this, QStringLiteral("Open playlist"),
            QStringLiteral("%1 missing playlist item(s) were retained and marked with strikethrough.")
                .arg(missingCount));
    }
    return true;
}

void MainWindow::openPlaylist() {
    const QString path = QFileDialog::getOpenFileName(
        this, QStringLiteral("Open playlist"), QString(),
        QStringLiteral("Playlist files (*.m3u8 *.m3u);;All files (*.*)"));
    if (path.isEmpty()) return;
    if (!loadPlaylistFile(path, true)) {
        // A valid HLS manifest is still playable directly through libmpv.
        const QFileInfo info(path);
        if (info.exists() && info.isFile()) loadFile(path);
    }
}

void MainWindow::updateMissingPlaylistItems() {
    if (!m_playlist || !m_playlistController) return;
    const int count = std::min(m_playlist->count(), m_playlistController->count());
    for (int i = 0; i < count; ++i) {
        const QString path = m_playlistController->pathAt(i);
        const bool missing = !QFileInfo(path).isFile();
        auto* rowWidget = m_playlist->itemWidget(m_playlist->item(i));
        if (!rowWidget) continue;
        auto* label = rowWidget->findChild<QLabel*>();
        if (!label) continue;
        QFont font = label->font();
        if (font.strikeOut() != missing) {
            font.setStrikeOut(missing);
            label->setFont(font);
        }
        const QString style = missing ? QStringLiteral("color:#888;") : QString();
        if (label->styleSheet() != style) label->setStyleSheet(style);
        const QString tooltip = missing
            ? QStringLiteral("%1\nFile is missing").arg(path)
            : path;
        if (label->toolTip() != tooltip) label->setToolTip(tooltip);
    }
}

void MainWindow::removePlaylistItem(int index) {
    if (!m_playlistController || !m_playlist || index < 0 || index >= m_playlist->count()) return;

    const QString removedPath = m_playlistController->pathAt(index);
    const bool wasCurrent = index == m_playlistController->currentIndex();
    QListWidgetItem* item = m_playlist->takeItem(index);
    delete item;
    m_playlistController->removeAt(index);

    if (m_playlist->count() == 0) {
        m_playlistController->clear();
        m_lastPlaylistHighlightIndex = -2;
    } else if (wasCurrent) {
        const int nextSelection = std::clamp(index, 0, m_playlist->count() - 1);
        m_playlistController->setCurrentIndex(nextSelection);
        m_playlist->setCurrentRow(nextSelection);
    } else {
        syncPlaylistSelection();
    }

    m_runtimeLogger->append(
        QStringLiteral("PLAYLIST REMOVE: %1").arg(removedPath));
}

void MainWindow::clearPlaylist() {
    if (m_playlist) m_playlist->clear();
    if (m_playlistController) m_playlistController->clear();
    m_lastPlaylistHighlightIndex = -2;
}
void MainWindow::playlistActivated() {
    if (m_playlistController && m_playlist && m_playlist->currentItem()) {
        m_playlistController->setCurrentIndex(m_playlist->currentRow());
        playPlaylistIndex(m_playlist->currentRow());
    }
}
void MainWindow::playPrevious() {
    if (!m_playlistController || m_playlistController->count() == 0) return;
    const int index = m_playlistController->previousIndex();
    if (index >= 0) playPlaylistIndex(index);
}
void MainWindow::playNext() {
    if (!m_playlistController || m_playlistController->count() == 0) return;
    const int index = m_playlistController->nextIndex();
    if (index >= 0) playPlaylistIndex(index, false);
}
void MainWindow::dragEnterEvent(QDragEnterEvent* event) { if (event->mimeData()->hasUrls()) event->acceptProposedAction(); }
void MainWindow::dropEvent(QDropEvent* event) {
    const auto urls = event->mimeData()->urls();
    const int currentIndex = m_playlistController ? m_playlistController->currentIndex() : -1;
    const bool wasEmpty = m_playlistController && m_playlistController->count() == 0;
    for (const auto& url : urls) if (url.isLocalFile()) addToPlaylist(url.toLocalFile());
    if (m_playlist) {
        if (wasEmpty && m_playlistController->count() > 0) {
            m_playlistController->setCurrentIndex(0);
            m_playlist->setCurrentRow(0);
            playlistActivated();
        } else if (currentIndex >= 0 && currentIndex < m_playlist->count()) {
            m_playlistController->setCurrentIndex(currentIndex);
            m_playlist->setCurrentRow(currentIndex);
        }
    }
    if (!urls.isEmpty()) event->acceptProposedAction();
}

bool MainWindow::keyMatches(QKeyEvent* event, const QKeySequence& sequence) const {
    if (sequence.isEmpty()) return false;
    const int key = event->key();
    if (key == Qt::Key_unknown) return false;
    const int combined = key | static_cast<int>(event->modifiers() & (Qt::ShiftModifier | Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier));
    return QKeySequence(combined).matches(sequence) == QKeySequence::ExactMatch;
}

#ifdef Q_OS_WIN
bool MainWindow::nativeEvent(const QByteArray& eventType, void* message, qintptr* result) {
    auto* msg = static_cast<MSG*>(message);
    if (msg && msg->message == WM_APPCOMMAND) {
        int paused = 0;
        int idle = 0;
        if (m_mpv) {
            mpv_get_property(m_mpv, "pause", MPV_FORMAT_FLAG, &paused);
            mpv_get_property(m_mpv, "idle-active", MPV_FORMAT_FLAG, &idle);
        }
        switch (GET_APPCOMMAND_LPARAM(msg->lParam)) {
        case APPCOMMAND_MEDIA_PLAY_PAUSE:
            togglePause();
            if (result) *result = 1;
            return true;
        case APPCOMMAND_MEDIA_PLAY:
            if (paused || idle) togglePause();
            if (result) *result = 1;
            return true;
        case APPCOMMAND_MEDIA_PAUSE:
            if (!paused && !idle) togglePause();
            if (result) *result = 1;
            return true;
        case APPCOMMAND_MEDIA_STOP:
            stopPlayback();
            if (result) *result = 1;
            return true;
        default:
            break;
        }
    }
    return QMainWindow::nativeEvent(eventType, message, result);
}
#endif

void MainWindow::keyPressEvent(QKeyEvent* event) {
    if (event->key() == Qt::Key_Escape && event->modifiers() == Qt::NoModifier) {
        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        if (m_lastEscapePressMs > 0 && now - m_lastEscapePressMs <= 1000) {
            m_lastEscapePressMs = 0;
            close();
        } else {
            m_lastEscapePressMs = now;
            if (isFullScreen()) toggleFullscreen();
        }
        event->accept();
        return;
    }
    if (keyMatches(event, m_subtitleSizeUpKey)) { increaseSubtitleSize(); event->accept(); return; }
    if (keyMatches(event, m_subtitleSizeDownKey)) { decreaseSubtitleSize(); event->accept(); return; }
    if (keyMatches(event, m_captureScreenshotKey)) { captureScreenshot(); event->accept(); return; }
    if (keyMatches(event, m_rotateVideoKey)) { rotateVideo90(); event->accept(); return; }
    if (!event->isAutoRepeat() && event->key() == Qt::Key_1 &&
        event->modifiers() == Qt::NoModifier) {
        setPropertyDouble("speed", 1.0);
        showPlaybackOsd(QStringLiteral("Speed 1.00x"));
        if (m_runtimeLogger) m_runtimeLogger->append(QStringLiteral("PLAYBACK SPEED: reset to 1.00x (key 1)"));
        event->accept();
        return;
    }
    if (keyMatches(event, m_holdSpeedKey)) {
        if (!m_holdSpeedActive) {
            // Key 2 is a temporary 2x playback hold. Always return to the
            // normal playback speed when the key is released. Do not read
            // mpv's current speed here: the speed property is changed
            // asynchronously, so a duplicate Windows key event can otherwise
            // capture the temporary 2x value and make the hold restore to 2x.
            m_holdSpeedPrevious = 1.0;
            m_holdSpeedActive = true;
            m_holdSpeedKeyCode = event->key();
            setPropertyDouble("speed", 2.0);
            showPlaybackOsd(QStringLiteral("Speed 2.00x"));
            if (m_runtimeLogger) m_runtimeLogger->append(QStringLiteral("PLAYBACK SPEED HOLD: 2.00x"));
        }
        event->accept();
        return;
    }
    if (keyMatches(event, m_volumeUpKey)) { volumeUp(); event->accept(); return; }
    if (keyMatches(event, m_volumeDownKey)) { volumeDown(); event->accept(); return; }
    if (keyMatches(event, m_muteKey)) { toggleMute(); event->accept(); return; }
    if (keyMatches(event, m_seekBackwardKey)) { seekBackward(); event->accept(); return; }
    if (keyMatches(event, m_seekForwardKey)) { seekForward(); event->accept(); return; }
    if (keyMatches(event, m_loopAKey)) { setAbLoopStart(); event->accept(); return; }
    if (keyMatches(event, m_loopBKey)) { setAbLoopEnd(); event->accept(); return; }
    if (keyMatches(event, m_loopClearKey)) { clearAbLoop(); event->accept(); return; }
    if (keyMatches(event, m_zoomInKey)) { adjustVideoZoom(0.1); event->accept(); return; }
    if (keyMatches(event, m_zoomOutKey)) { adjustVideoZoom(-0.1); event->accept(); return; }
    if (keyMatches(event, m_zoomResetKey)) { resetVideoTransform(); event->accept(); return; }
    if (keyMatches(event, m_frameBackKey)) { stepFrame(false); event->accept(); return; }
    if (keyMatches(event, m_frameForwardKey)) { stepFrame(true); event->accept(); return; }
    if (keyMatches(event, m_playNextKey)) { playNext(); event->accept(); return; }
    if (keyMatches(event, m_playPreviousKey)) { playPrevious(); event->accept(); return; }
    if (keyMatches(event, m_subtitlePosUpKey)) { increaseSubtitlePosition(); event->accept(); return; }
    if (keyMatches(event, m_subtitlePosDownKey)) { decreaseSubtitlePosition(); event->accept(); return; }
    if (keyMatches(event, m_switchSubtitlesKey)) { cycleSubtitles(); event->accept(); return; }
    if (keyMatches(event, m_switchAudioTrackKey)) { cycleAudioTrack(); event->accept(); return; }

    switch (event->key()) {
    case Qt::Key_Space: togglePause(); break;
    case Qt::Key_Up: playPrevious(); break;
    case Qt::Key_Down: playNext(); break;
    case Qt::Key_F11: toggleFullscreen(); break;
    case Qt::Key_Escape: if (isFullScreen()) toggleFullscreen(); break;
    case Qt::Key_Return:
    case Qt::Key_Enter: toggleFullscreen(); break;
    default: QMainWindow::keyPressEvent(event); break;
    }
}


void MainWindow::restoreHoldSpeed() {
    if (!m_holdSpeedActive) return;
    const double restoreSpeed = (std::isfinite(m_holdSpeedPrevious) && m_holdSpeedPrevious > 0.0)
        ? m_holdSpeedPrevious : 1.0;
    m_holdSpeedActive = false;
    m_holdSpeedKeyCode = Qt::Key_unknown;
    setPropertyDouble("speed", restoreSpeed);
    showPlaybackOsd(QStringLiteral("Speed %1x").arg(restoreSpeed, 0, 'f', 2));
    if (m_runtimeLogger) {
        m_runtimeLogger->append(QStringLiteral("PLAYBACK SPEED HOLD: restored %1x").arg(restoreSpeed, 0, 'f', 2));
    }
}

void MainWindow::keyReleaseEvent(QKeyEvent* event) {
    if (m_holdSpeedActive && event->key() == m_holdSpeedKeyCode) {
        restoreHoldSpeed();
        event->accept();
        return;
    }
    QMainWindow::keyReleaseEvent(event);
}

bool MainWindow::eventFilter(QObject* watched, QEvent* event) {
    // Touchpad pinch gestures arrive as native zoom gestures on platforms
    // that expose them through Qt. Positive magnification zooms in; negative
    // magnification zooms out. mpv's video-zoom is measured in powers of two,
    // so convert the native scale delta to the equivalent logarithmic step.
    if (watched == m_videoWidget && event->type() == QEvent::NativeGesture) {
        auto* gesture = static_cast<QNativeGestureEvent*>(event);
        if (gesture->gestureType() == Qt::ZoomNativeGesture &&
            !m_audioModeActive && m_mpv) {
            const double magnification = gesture->value();
            if (std::isfinite(magnification) && magnification > -1.0 &&
                std::abs(magnification) > 0.0001) {
                adjustVideoZoom(std::log2(1.0 + magnification));
            }
            event->accept();
            return true;
        }
    }

    // The libmpv video surface is a native child window on Windows. It can
    // become the actual keyboard event receiver instead of MainWindow.
    // Route player key events through the same handlers so shortcuts and
    // key-release actions work regardless of which player child has focus.
    if (watched == m_videoWidget) {
        if (event->type() == QEvent::KeyPress) {
            keyPressEvent(static_cast<QKeyEvent*>(event));
            return true;
        }
        if (event->type() == QEvent::KeyRelease) {
            keyReleaseEvent(static_cast<QKeyEvent*>(event));
            return true;
        }
    }

    // Never leave temporary 2x playback active when Windows deactivates the
    // application before a key-release event can reach the focused widget.
    if (watched == qApp &&
        (event->type() == QEvent::ApplicationDeactivate || event->type() == QEvent::WindowDeactivate)) {
        restoreHoldSpeed();
    }

    // Clicking a playback control gives that widget keyboard focus by default.
    // Optionally return focus to the video shortly after the mouse action has
    // completed so keyboard shortcuts continue to target the player.
    if (m_returnFocusToVideoAfterMouseAction &&
        m_controls && m_videoWidget &&
        watched && watched != m_videoWidget &&
        event->type() == QEvent::MouseButtonRelease) {
        auto* widget = qobject_cast<QWidget*>(watched);
        if (widget && m_controls->isAncestorOf(widget) &&
            widget->focusPolicy() != Qt::NoFocus) {
            QTimer::singleShot(20, this, [this] {
                if (!m_returnFocusToVideoAfterMouseAction || !m_videoWidget ||
                    !isActiveWindow())
                    return;
                // Do not steal focus from an open menu or modal dialog.
                if (QApplication::activePopupWidget() || QApplication::activeModalWidget())
                    return;
                m_videoWidget->setFocus(Qt::OtherFocusReason);
            });
        }
    }

    if (m_playlist && watched && watched->property("playlist-path").isValid()) {
        const QString path = watched->property("playlist-path").toString();
        const int index = m_playlistController ? m_playlistController->indexOf(path) : -1;
        if (index >= 0 && index < m_playlist->count()) {
            if (event->type() == QEvent::MouseButtonPress) {
                const auto* mouseEvent = static_cast<QMouseEvent*>(event);
                if (mouseEvent->button() == Qt::LeftButton) {
                    m_playlist->setCurrentRow(index);
                    m_playlistController->setCurrentIndex(index);
                    updatePlaylistCurrentRowStyle();
                }
            } else if (event->type() == QEvent::MouseButtonDblClick) {
                const auto* mouseEvent = static_cast<QMouseEvent*>(event);
                if (mouseEvent->button() == Qt::LeftButton) {
                    m_playlist->setCurrentRow(index);
                    m_playlistController->setCurrentIndex(index);
                    playlistActivated();
                    return true;
                }
            }
        }
    }

    if ((watched == m_timeLabel || watched == m_progressTimeLabel) &&
        event->type() == QEvent::MouseButtonPress) {
        m_showRemainingTime = !m_showRemainingTime;
        updatePlaybackUi();
        return true;
    }

    if (watched == m_fullscreenTitleBar || watched == m_fullscreenTitleLabel ||
        watched == m_fullscreenMinimizeButton || watched == m_fullscreenRestoreButton ||
        watched == m_fullscreenCloseButton) {
        if (isFullScreen() && m_showFullscreenTitleBar &&
            (event->type() == QEvent::Enter || event->type() == QEvent::MouseMove)) {
            m_fullscreenTitleBar->show();
            m_fullscreenTitleBar->raise();
            m_fullscreenTitleBarHideTimer.start();
        } else if (isFullScreen() && event->type() == QEvent::Leave) {
            m_fullscreenTitleBarHideTimer.start();
        }
        return QMainWindow::eventFilter(watched, event);
    }

    if (watched == m_videoWidget) {
        if (event->type() == QEvent::Enter || event->type() == QEvent::MouseMove) {
            m_videoWidget->setCursor(Qt::ArrowCursor);
            m_cursorHideTimer.start();
        } else if (event->type() == QEvent::Leave) {
            m_cursorHideTimer.stop();
            m_videoWidget->setCursor(Qt::ArrowCursor);
        }
        if (event->type() == QEvent::MouseMove && isFullScreen()) {
            setControlsVisible(true);
            m_fullscreenHideTimer.start();
            const auto* mouseEvent = static_cast<QMouseEvent*>(event);
            if (m_showFullscreenTitleBar && mouseEvent->position().y() <= 48 && m_fullscreenTitleBar) {
                m_fullscreenTitleBar->show();
                m_fullscreenTitleBar->raise();
                m_fullscreenTitleBarHideTimer.start();
            } else if (m_fullscreenTitleBar && m_fullscreenTitleBar->isVisible()) {
                m_fullscreenTitleBarHideTimer.start();
            }
        }
    }

    if (watched == m_seekSlider && event->type() == QEvent::MouseButtonPress) {
        const auto* e = static_cast<QMouseEvent*>(event);
        if (e->button() == Qt::LeftButton) {
            QStyleOptionSlider opt;
            opt.initFrom(m_seekSlider);
            opt.orientation = Qt::Horizontal;
            opt.minimum = m_seekSlider->minimum();
            opt.maximum = m_seekSlider->maximum();
            opt.sliderPosition = m_seekSlider->sliderPosition();
            const QRect handle = m_seekSlider->style()->subControlRect(
                QStyle::CC_Slider, &opt, QStyle::SC_SliderHandle, m_seekSlider);
            if (!handle.contains(e->position().toPoint())) {
                const QRect groove = m_seekSlider->style()->subControlRect(
                    QStyle::CC_Slider, &opt, QStyle::SC_SliderGroove, m_seekSlider);
                const int span = std::max(1, groove.width());
                const int x = static_cast<int>(e->position().x());
                const int position = std::clamp(x - groove.left(), 0, span);
                const int value = QStyle::sliderValueFromPosition(
                    opt.minimum, opt.maximum, position, span, opt.upsideDown);
                m_seekSlider->setValue(value);
                m_seeking = false;
                seekTo(value);
                return true;
            }
        }
        return QMainWindow::eventFilter(watched, event);
    }

    if (watched != m_videoWidget) return QMainWindow::eventFilter(watched, event);

    if (event->type() == QEvent::MouseButtonDblClick) {
        const auto* e = static_cast<QMouseEvent*>(event);
        if (m_doubleClickZones && m_doubleClickButton != Qt::NoButton && e->button() == m_doubleClickButton) {
            const qreal x = e->position().x();
            const qreal width = m_videoWidget->width();
            if (x < width / 3.0) seekBackward();
            else if (x > width * 2.0 / 3.0) seekForward();
            else togglePause();
            return true;
        }
    }

    if (event->type() == QEvent::MouseButtonPress) {
        const auto* e = static_cast<QMouseEvent*>(event);
        const Qt::KeyboardModifiers modifiers = e->modifiers() & (Qt::ShiftModifier | Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier);
        if (m_panButton != Qt::NoButton && e->button() == m_panButton &&
            modifiers == (Qt::AltModifier | Qt::ControlModifier)) {
            m_panningVideo = true;
            m_panStart = e->position();
            m_videoPanX = getPropertyDouble("video-pan-x");
            m_videoPanY = getPropertyDouble("video-pan-y");
            return true;
        }
    }

    if (event->type() == QEvent::MouseMove && m_panningVideo) {
        const auto* e = static_cast<QMouseEvent*>(event);
        const QPointF delta = e->position() - m_panStart;
        const double width = std::max(1, m_videoWidget->width());
        const double height = std::max(1, m_videoWidget->height());
        m_videoPanX = std::clamp(m_videoPanX + delta.x() / width, -1.0, 1.0);
        m_videoPanY = std::clamp(m_videoPanY + delta.y() / height, -1.0, 1.0);
        setPropertyDouble("video-pan-x", m_videoPanX);
        setPropertyDouble("video-pan-y", m_videoPanY);
        m_panStart = e->position();
        return true;
    }

    if (event->type() == QEvent::MouseButtonRelease) {
        const auto* e = static_cast<QMouseEvent*>(event);
        if (e->button() == m_panButton && m_panningVideo) {
            m_panningVideo = false;
            return true;
        }
    }

    if (event->type() == QEvent::Wheel) {
        const auto* e = static_cast<QWheelEvent*>(event);
        const int delta = !e->angleDelta().isNull() ? e->angleDelta().y() : e->pixelDelta().y();
        if (delta == 0) return false;
        const Qt::KeyboardModifiers modifiers = e->modifiers() & (Qt::ShiftModifier | Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier);
        if (wheelModeMatches(m_zoomWheelMode, modifiers)) {
            adjustVideoZoom(delta > 0 ? 0.1 : -0.1);
            return true;
        }
        if (wheelModeMatches(m_volumeWheelMode, modifiers)) {
            m_volumeSlider->setValue(std::clamp(m_volumeSlider->value() + (delta > 0 ? 5 : -5), 0, 100));
            return true;
        }
        if (wheelModeMatches(m_seekWheelMode, modifiers)) {
            if (delta > 0) seekForward();
            else seekBackward();
            return true;
        }
        return false;
    }

    return QMainWindow::eventFilter(watched, event);
}

void MainWindow::toggleControls() {
    // SDL polling continues during modal dialogs; close the existing window
    // on a second press instead of opening another nested copy.
    if (m_videoInfoDialog) {
        m_videoInfoDialog->close();
        return;
    }

    QDialog dialog(this);
    m_videoInfoDialog = &dialog;
    dialog.setWindowTitle(QStringLiteral("Video Information"));
    dialog.setModal(true);
    dialog.resize(720, 700);

    auto* mainLayout = new QVBoxLayout(&dialog);
    auto* scrollArea = new QScrollArea(&dialog);
    scrollArea->setWidgetResizable(true);
    auto* content = new QWidget(scrollArea);
    auto* layout = new QVBoxLayout(content);
    layout->setContentsMargins(12, 12, 12, 12);
    layout->setSpacing(8);

    auto valueOrDash = [this](const char* property) {
        const QString value = getPropertyString(property).trimmed();
        return value.isEmpty() ? QStringLiteral("—") : value;
    };
    auto numberOrDash = [this](const char* property, int decimals = 2) {
        const double value = getPropertyDouble(property);
        return value > 0.0 ? QString::number(value, 'f', decimals) : QStringLiteral("—");
    };
    auto addSection = [&layout](const QString& title) {
        auto* label = new QLabel(title, layout->parentWidget());
        label->setStyleSheet(QStringLiteral("font-weight:600; margin-top:6px;"));
        layout->addWidget(label);
    };
    auto addRow = [&layout](const QString& name, const QString& value) {
        auto* row = new QFormLayout();
        row->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
        auto* label = new QLabel(value, layout->parentWidget());
        label->setTextInteractionFlags(Qt::TextSelectableByMouse);
        label->setWordWrap(true);
        row->addRow(name, label);
        layout->addLayout(row);
    };

    if (!m_mpv || getPropertyString("filename").isEmpty()) {
        layout->addWidget(new QLabel(QStringLiteral("No media is currently loaded."), content));
    } else {
        addSection(QStringLiteral("File"));
        addRow(QStringLiteral("File name"), valueOrDash("filename"));
        addRow(QStringLiteral("Title"), valueOrDash("media-title"));
        addRow(QStringLiteral("Path"), valueOrDash("path"));
        addRow(QStringLiteral("Container"), valueOrDash("file-format"));
        addRow(QStringLiteral("File size"), valueOrDash("file-size"));
        addRow(QStringLiteral("Duration"), formatTime(getPropertyDouble("duration")));
        addRow(QStringLiteral("Overall bitrate"), valueOrDash("bitrate"));

        addSection(QStringLiteral("Video"));
        addRow(QStringLiteral("Codec"), valueOrDash("video-codec"));
        addRow(QStringLiteral("Format"), valueOrDash("video-format"));
        addRow(QStringLiteral("Resolution"), QStringLiteral("%1 × %2").arg(numberOrDash("width", 0), numberOrDash("height", 0)));
        addRow(QStringLiteral("FPS"), valueOrDash("container-fps"));
        addRow(QStringLiteral("Bitrate"), valueOrDash("video-bitrate"));
        addRow(QStringLiteral("Pixel format"), valueOrDash("video-params/pixelformat"));
        addRow(QStringLiteral("Chroma location"), valueOrDash("video-params/chroma-location"));
        addRow(QStringLiteral("Color matrix"), valueOrDash("video-params/colormatrix"));
        addRow(QStringLiteral("Color primaries"), valueOrDash("video-params/primaries"));
        addRow(QStringLiteral("Transfer"), valueOrDash("video-params/transfer"));
        addRow(QStringLiteral("Rotation"), valueOrDash("video-params/rotate"));
        addRow(QStringLiteral("Aspect ratio"), valueOrDash("video-params/aspect"));
        addRow(QStringLiteral("HW decoder"), valueOrDash("hwdec-current"));

        addSection(QStringLiteral("Audio"));
        addRow(QStringLiteral("Codec"), valueOrDash("audio-codec-name"));
        addRow(QStringLiteral("Format"), valueOrDash("audio-format"));
        addRow(QStringLiteral("Sample rate"), valueOrDash("audio-params/samplerate"));
        addRow(QStringLiteral("Channels"), valueOrDash("audio-params/channel-count"));
        addRow(QStringLiteral("Channel layout"), valueOrDash("audio-params/channel-layout"));
        addRow(QStringLiteral("Bitrate"), valueOrDash("audio-bitrate"));

        addSection(QStringLiteral("Tracks"));
        mpv_node tracks{};
        bool haveTracks = false;
        if (mpv_get_property(m_mpv, "track-list", MPV_FORMAT_NODE, &tracks) >= 0 &&
            tracks.format == MPV_FORMAT_NODE_ARRAY && tracks.u.list) {
            for (int i = 0; i < tracks.u.list->num; ++i) {
                const mpv_node& track = tracks.u.list->values[i];
                if (track.format != MPV_FORMAT_NODE_MAP || !track.u.list) continue;
                const QString type = MpvNodeUtils::nodeString(MpvNodeUtils::mapValue(track.u.list, "type"));
                const int id = MpvNodeUtils::nodeInt(MpvNodeUtils::mapValue(track.u.list, "id"));
                if (id < 0) continue;
                QString label = MpvNodeUtils::nodeString(MpvNodeUtils::mapValue(track.u.list, "title"));
                const QString lang = MpvNodeUtils::nodeString(MpvNodeUtils::mapValue(track.u.list, "lang"));
                const QString codec = MpvNodeUtils::nodeString(MpvNodeUtils::mapValue(track.u.list, "codec"));
                const QString external = MpvNodeUtils::nodeString(MpvNodeUtils::mapValue(track.u.list, "external-filename"));
                const bool selected = MpvNodeUtils::nodeFlag(MpvNodeUtils::mapValue(track.u.list, "selected"));
                if (label.isEmpty()) label = lang;
                if (label.isEmpty()) label = external.isEmpty() ? QStringLiteral("Track") : QFileInfo(external).fileName();
                if (label.isEmpty()) label = QStringLiteral("Track");
                QString details = QStringLiteral("#%1 — %2").arg(id).arg(label);
                if (!lang.isEmpty() && label != lang) details += QStringLiteral(" [%1]").arg(lang);
                if (!codec.isEmpty()) details += QStringLiteral(" • %1").arg(codec);
                if (!external.isEmpty()) details += QStringLiteral(" • %1").arg(QFileInfo(external).fileName());
                if (selected) details += QStringLiteral("  ✓ Active");
                const QString section = type == QStringLiteral("video") ? QStringLiteral("Video track")
                    : type == QStringLiteral("audio") ? QStringLiteral("Audio track")
                    : type == QStringLiteral("sub") ? QStringLiteral("Subtitle track")
                    : QStringLiteral("Other track");
                addRow(section, details);
                haveTracks = true;
            }
        }
        mpv_free_node_contents(&tracks);
        if (!haveTracks) addRow(QStringLiteral("Available"), QStringLiteral("No track information available."));

        addSection(QStringLiteral("Playback / Output"));
        addRow(QStringLiteral("Position"), QStringLiteral("%1 / %2").arg(formatTime(getPropertyDouble("time-pos")), formatTime(getPropertyDouble("duration"))));
        addRow(QStringLiteral("Speed"), numberOrDash("speed"));
        addRow(QStringLiteral("Pause"), valueOrDash("pause"));
        addRow(QStringLiteral("Video output"), valueOrDash("vo"));
        addRow(QStringLiteral("GPU API"), valueOrDash("gpu-api"));
        addRow(QStringLiteral("Hardware decoding"), valueOrDash("hwdec-current"));
    }

    scrollArea->setWidget(content);
    mainLayout->addWidget(scrollArea, 1);
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close, &dialog);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    mainLayout->addWidget(buttons);
    dialog.exec();
    m_videoInfoDialog = nullptr;
}

void MainWindow::toggleFullscreen() {
    if (isFullScreen()) {
        m_fullscreenHideTimer.stop();
        m_fullscreenTitleBarHideTimer.stop();
        if (m_fullscreenTitleBar) m_fullscreenTitleBar->hide();
        if (m_rootWidget && m_controls) {
            setControlsVisible(true);
            m_controls->setParent(m_rootWidget);
            m_controls->show();
            auto* rootLayout = qobject_cast<QVBoxLayout*>(m_rootWidget->layout());
            if (rootLayout) {
                rootLayout->addWidget(m_controls);
            }
        }
        if (m_playlistDock) m_playlistDock->setVisible(m_playlistWasVisibleBeforeFullscreen);
        if (m_wasMaximizedBeforeFullscreen) showMaximized();
        else showNormal();
        return;
    }

    m_wasMaximizedBeforeFullscreen = isMaximized();
    m_playlistWasVisibleBeforeFullscreen = m_playlistDock && m_playlistDock->isVisible();
    if (m_playlistDock) m_playlistDock->hide();

    // Keep the video viewport at the full-screen size. The controls are an
    // overlay rather than part of the vertical layout, so showing/hiding them
    // cannot change the video's scale.
    if (m_rootWidget && m_controls) {
        auto* rootLayout = qobject_cast<QVBoxLayout*>(m_rootWidget->layout());
        if (rootLayout) rootLayout->removeWidget(m_controls);
        m_controls->setParent(m_rootWidget);
        m_controls->raise();
        m_controls->setGeometry(0, std::max(0, m_rootWidget->height() - m_controls->sizeHint().height()),
                                 m_rootWidget->width(), m_controls->sizeHint().height());
    }
    setControlsVisible(false);
    showFullScreen();
    if (m_fullscreenTitleBar && m_rootWidget) {
        m_fullscreenTitleBar->setGeometry(0, 0, m_rootWidget->width(),
                                           m_fullscreenTitleBar->height());
        m_fullscreenTitleBar->hide();
    }
    if (m_rootWidget && m_controls) {
        m_controls->setGeometry(0, std::max(0, m_rootWidget->height() - m_controls->sizeHint().height()),
                                 m_rootWidget->width(), m_controls->sizeHint().height());
        m_controls->raise();
    }
}

void MainWindow::setControlsVisible(bool visible) { if (m_controls) m_controls->setVisible(visible); }

void MainWindow::toggleAudioMode() {
    if (!m_hasVideoTrack) return;
    setAudioMode(!m_audioModeActive);
}

void MainWindow::setAudioMode(bool enabled) {
    const bool wasAudioModeActive = m_audioModeActive;
    if (enabled && !wasAudioModeActive && !isFullScreen() && !isMaximized() && !isMinimized()) {
        m_preAudioModeSize = size();
        m_audioModeSavedWindowSize = true;
        resize(560, 520);
    } else if (!enabled && wasAudioModeActive && m_audioModeSavedWindowSize) {
        resize(m_preAudioModeSize);
        m_audioModeSavedWindowSize = false;
    }
    m_audioModeActive = enabled;
    if (m_videoWidget) m_videoWidget->setVisible(!enabled);
    if (m_audioModeWidget) m_audioModeWidget->setVisible(enabled);
    if (enabled && m_playlistDock) m_playlistDock->hide();
    if (m_controls) {
        const auto controls = m_controls->findChildren<QWidget*>(QString(), Qt::FindDirectChildrenOnly);
        for (QWidget* control : controls) {
            if (enabled) {
                if (!wasAudioModeActive)
                    control->setProperty("audio-mode-was-hidden", control->isHidden());
                control->setVisible(control->property("audio-mode-visible").toBool());
            } else if (wasAudioModeActive &&
                       control->property("audio-mode-was-hidden").isValid()) {
                control->setVisible(!control->property("audio-mode-was-hidden").toBool());
                control->setProperty("audio-mode-was-hidden", QVariant());
            }
        }
    }
    if (m_audioModeButton) {
        m_audioModeButton->setVisible(!enabled || m_hasVideoTrack);
        const MainPanelIcon icon = enabled ? MainPanelIcon::VideoMode : MainPanelIcon::Headphones;
        const QString label = enabled ? QStringLiteral("Video Mode") : QStringLiteral("Music Mode");
        const QString tip = enabled ? QStringLiteral("Switch to Video Mode") : QStringLiteral("Switch to Music Mode");
        m_audioModeButton->setProperty("main-panel-icon", static_cast<int>(icon));
        m_audioModeButton->setProperty("main-panel-text", label);
        m_audioModeButton->setToolTip(tip);
        m_audioModeButton->setAccessibleName(label);
        if (m_mainPanelIcons) m_audioModeButton->setIcon(makeMainPanelIcon(icon));
        else m_audioModeButton->setText(label);
    }
    if (enabled) updateAudioModeInfo();
}

void MainWindow::updateAudioModeInfo() {
    if (!m_mpv || !m_audioModeWidget) return;
    QString title = getPropertyString("media-title").trimmed();
    if (title.isEmpty()) title = getPropertyString("filename").trimmed();
    if (title.isEmpty()) title = QStringLiteral("REX Player");
    const QString codec = getPropertyString("audio-codec-name").trimmed().toUpper();
    const QString sampleRate = getPropertyString("audio-params/samplerate").trimmed();
    const QString channels = getPropertyString("audio-params/channel-count").trimmed();
    const QString bitrate = getPropertyString("audio-bitrate").trimmed();
    QStringList details;
    if (!codec.isEmpty()) details << codec;
    if (!bitrate.isEmpty()) details << QStringLiteral("%1 kb/s").arg(QString::number(bitrate.toDouble() / 1000.0, 'f', 0));
    if (!sampleRate.isEmpty()) details << QStringLiteral("%1 kHz").arg(QString::number(sampleRate.toDouble() / 1000.0, 'f', 1));
    if (!channels.isEmpty()) details << QStringLiteral("%1 ch").arg(channels);
    m_audioTitleLabel->setText(title);
    m_audioDetailsLabel->setText(details.isEmpty() ? QStringLiteral("Audio playback") : details.join(QStringLiteral("   •   ")));
}

void MainWindow::togglePlaylist() {
    if (!m_playlistDock) return;
    m_playlistDock->setVisible(!m_playlistDock->isVisible());

    // Let Qt finish the dock layout change before recalculating the window
    // size. Without this, the video widget can still report the old width.
    QTimer::singleShot(0, this, &MainWindow::resizeWindowForVideoAspect);
}
void MainWindow::resizeEvent(QResizeEvent* event) {
    QMainWindow::resizeEvent(event);
    if (isFullScreen() && m_rootWidget && m_fullscreenTitleBar) {
        m_fullscreenTitleBar->setGeometry(0, 0, m_rootWidget->width(),
                                           m_fullscreenTitleBar->height());
        if (m_fullscreenTitleBar->isVisible()) m_fullscreenTitleBar->raise();
    }
    if (isFullScreen() && m_rootWidget && m_controls && m_controls->parentWidget() == m_rootWidget) {
        const int height = m_controls->sizeHint().height();
        m_controls->setGeometry(0, std::max(0, m_rootWidget->height() - height),
                                 m_rootWidget->width(), height);
        m_controls->raise();
    }
}

void MainWindow::closeEvent(QCloseEvent* event) { saveCurrentPlaybackPosition(); if (m_mpv) { const char* args[] = {"quit", nullptr}; mpv_command(m_mpv, args); } QMainWindow::closeEvent(event); }
void MainWindow::showToast(const QString& message) {
    if (!m_toastLabel || !m_rootWidget) return;

    m_toastLabel->setText(message);
    m_toastLabel->adjustSize();

    const int controlsHeight =
        (m_controls && m_controls->isVisible()) ? m_controls->height() : 0;
    const int bottomMargin = controlsHeight + 16;
    const int x = std::max(0, (m_rootWidget->width() - m_toastLabel->width()) / 2);
    const int y = std::max(0, m_rootWidget->height() -
                              bottomMargin - m_toastLabel->height());

    m_toastLabel->move(x, y);
    m_toastLabel->raise();
    m_toastLabel->show();
    m_toastTimer.start(1800);
}

void MainWindow::showPlaybackOsd(const QString& message) {
    if (!m_playbackOsdLabel || !m_rootWidget) return;
    m_seekOsdActive = false;
    m_seekOsdTotalSeconds = 0;
    m_playbackOsdLabel->setFont(QApplication::font());
    m_playbackOsdLabel->setText(message);
    m_playbackOsdLabel->adjustSize();
    const int x = std::max(0, (m_rootWidget->width() - m_playbackOsdLabel->width()) / 2);
    m_playbackOsdLabel->move(x, 24);
    m_playbackOsdLabel->raise();
    m_playbackOsdLabel->show();
    m_playbackOsdTimer.start(1200);
}

void MainWindow::showSeekPlaybackOsd(int seconds) {
    if (!m_playbackOsdLabel || !m_rootWidget) return;
    if (m_playbackOsdTimer.isActive() && m_seekOsdActive)
        m_seekOsdTotalSeconds += seconds;
    else
        m_seekOsdTotalSeconds = seconds;
    m_seekOsdActive = true;
    const QString sign = m_seekOsdTotalSeconds > 0 ? QStringLiteral("+") : QString();
    m_playbackOsdLabel->setFont(QApplication::font());
    m_playbackOsdLabel->setText(QStringLiteral("%1%2 seconds").arg(sign).arg(m_seekOsdTotalSeconds));
    m_playbackOsdLabel->adjustSize();
    const int x = std::max(0, (m_rootWidget->width() - m_playbackOsdLabel->width()) / 2);
    m_playbackOsdLabel->move(x, 24);
    m_playbackOsdLabel->raise();
    m_playbackOsdLabel->show();
    m_playbackOsdTimer.start(1200);
}

void MainWindow::showError(const QString& message) { setWindowTitle(QStringLiteral("REX Player — %1").arg(message)); }
