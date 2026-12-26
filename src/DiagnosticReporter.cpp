#include "DiagnosticReporter.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QMessageBox>
#include <QSysInfo>
#include <QTextStream>
#include <QWidget>

#include <utility>
#include <cstdint>

#include "MpvNodeUtils.h"
#include "PlaylistController.h"
#include "RuntimeLogger.h"

#include <mpv/client.h>

DiagnosticReporter::DiagnosticReporter(mpv_handle* mpv, RuntimeLogger* logger,
                                       PlaylistController* playlistController,
                                       QWidget* parent)
    : QObject(parent),
      m_mpv(mpv),
      m_logger(logger),
      m_playlistController(playlistController),
      m_parentWidget(parent) {}

void DiagnosticReporter::setControlStateProvider(std::function<QString()> provider) {
    m_controlStateProvider = std::move(provider);
}

void DiagnosticReporter::log(const QString& message) const {
    if (m_logger) m_logger->append(message);
}

void DiagnosticReporter::saveReport() {
    const QString timestamp =
        QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd_HHmmss"));
    const QString defaultName =
        QDir::home().filePath(QStringLiteral("REX_Player_Log_%1.txt").arg(timestamp));

    log(QStringLiteral("DIAGNOSTIC REPORT: opening save dialog"));
    const QString path = QFileDialog::getSaveFileName(
        m_parentWidget, QStringLiteral("Save REX Player log report"), defaultName,
        QStringLiteral("Text files (*.txt);;All files (*)"));
    if (path.isEmpty()) {
        log(QStringLiteral("DIAGNOSTIC REPORT: user cancelled"));
        return;
    }

    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text | QIODevice::Truncate)) {
        log(QStringLiteral("DIAGNOSTIC REPORT: failed to open output: %1")
                .arg(file.errorString()));
        QMessageBox::warning(
            m_parentWidget, QStringLiteral("Save Log"),
            QStringLiteral("Could not write the log report:\n%1").arg(file.errorString()));
        return;
    }

    QTextStream out(&file);
    out << "REX Player - Diagnostic Log Report\n";
    out << "=================================\n\n";
    out << "Generated: " << QDateTime::currentDateTime().toString(Qt::ISODate) << "\n";
    out << "Application: " << QCoreApplication::applicationName() << " "
        << QCoreApplication::applicationVersion() << "\n";
    out << "Qt: " << QT_VERSION_STR << "\n";
    out << "OS: " << QSysInfo::prettyProductName() << "\n";
    out << "Kernel: " << QSysInfo::kernelType() << " "
        << QSysInfo::kernelVersion() << "\n";
    out << "CPU architecture: " << QSysInfo::currentCpuArchitecture() << "\n";
    out << "Build ABI: " << QSysInfo::buildAbi() << "\n";
    out << "Host name: " << QSysInfo::machineHostName() << "\n";
    out << "LC_NUMERIC: " << qgetenv("LC_NUMERIC") << "\n";
    out << "QT_QPA_PLATFORM: " << qgetenv("QT_QPA_PLATFORM") << "\n";
    out << "WAYLAND_DISPLAY: " << qgetenv("WAYLAND_DISPLAY") << "\n";
    out << "DISPLAY: " << qgetenv("DISPLAY") << "\n\n";

    auto writeString = [&out, this](const char* key, const char* label) {
        if (!m_mpv) return;
        const QString value = [&] {
            char* raw = nullptr;
            if (mpv_get_property(m_mpv, key, MPV_FORMAT_STRING, &raw) < 0 || !raw)
                return QString();
            const QString result = QString::fromUtf8(raw);
            mpv_free(raw);
            return result;
        }();
        if (!value.isEmpty()) out << label << ": " << value << "\n";
    };

    auto writeDouble = [&out, this](const char* key, const char* label) {
        if (!m_mpv) return;
        double value = 0.0;
        if (mpv_get_property(m_mpv, key, MPV_FORMAT_DOUBLE, &value) >= 0 &&
            std::isfinite(value)) {
            out << label << ": " << QString::number(value, 'g', 12) << "\n";
        }
    };

    auto writeInt64 = [&out, this](const char* key, const char* label) {
        if (!m_mpv) return;
        std::int64_t value = 0;
        if (mpv_get_property(m_mpv, key, MPV_FORMAT_INT64, &value) >= 0) {
            out << label << ": " << value << "\n";
        }
    };

    out << "Playback / Media\n----------------\n";
    writeString("path", "Path");
    writeString("filename", "Filename");
    writeString("media-title", "Media title");
    writeString("file-format", "Container");
    writeDouble("duration", "Duration (s)");
    writeDouble("bitrate", "Overall bitrate");
    writeString("video-codec", "Video codec");
    writeString("video-format", "Video format");
    writeDouble("video-params/w", "Video width");
    writeDouble("video-params/h", "Video height");
    writeDouble("container-fps", "Container FPS");
    writeDouble("video-bitrate", "Video bitrate");
    writeString("video-params/pixelformat", "Pixel format");
    writeString("video-params/chroma-location", "Chroma location");
    writeString("video-params/colormatrix", "Color matrix");
    writeString("video-params/primaries", "Color primaries");
    writeString("video-params/transfer", "Color transfer");
    writeDouble("video-params/rotate", "Rotation");
    writeString("audio-codec-name", "Audio codec");
    writeString("audio-params/format", "Audio format");
    writeInt64("audio-params/samplerate", "Audio sample rate (Hz)");
    writeInt64("audio-params/channel-count", "Audio channel count");
    writeString("audio-params/channel-layout", "Audio channel layout");
    writeDouble("audio-bitrate", "Audio bitrate");
    writeString("hwdec", "HW decoder setting");
    writeString("hwdec-current", "Active HW decoder");
    writeString("vo", "Video output");
    writeString("gpu-api", "GPU API");
    writeDouble("time-pos", "Position (s)");
    writeDouble("speed", "Speed");
    writeDouble("video-zoom", "Video zoom");
    writeDouble("saturation", "Saturation");
    writeDouble("brightness", "Brightness");
    writeDouble("contrast", "Contrast");
    writeDouble("video-pan-x", "Video pan X");
    writeDouble("video-pan-y", "Video pan Y");
    writeString("pause", "Paused");

    out << "\nPlayback performance snapshot\n-----------------------------\n";
    // Availability depends on mpv version, output driver and playback state.
    writeInt64("decoder-frame-drop-count", "Decoder dropped frames");
    writeInt64("frame-drop-count", "Output dropped frames");
    writeInt64("mistimed-frame-count", "Mistimed frames");
    writeInt64("vo-delayed-frame-count", "Delayed output frames");
    writeDouble("estimated-vf-fps", "Estimated video FPS");
    writeDouble("display-fps", "Display FPS");
    writeDouble("avsync", "A/V sync difference (s)");
    writeDouble("audio-pts", "Audio PTS (s)");
    writeDouble("demuxer-cache-duration", "Demuxer cache duration (s)");
    writeInt64("demuxer-cache-state/fw-bytes", "Forward cache bytes");
    writeDouble("cache-buffering-state", "Cache buffering (%)");
    writeDouble("audio-delay", "Audio delay setting (s)");
    writeDouble("video-params/sig-peak", "Video signal peak");
    writeString("current-ao", "Current audio output");
    writeString("paused-for-cache", "Paused for cache");
    writeString("core-idle", "Core idle");
    writeString("audio-device", "Audio device");

    out << "\nTracks\n------\n";
    mpv_node tracks{};
    if (m_mpv && mpv_get_property(m_mpv, "track-list", MPV_FORMAT_NODE, &tracks) >= 0 &&
        tracks.format == MPV_FORMAT_NODE_ARRAY && tracks.u.list) {
        for (int i = 0; i < tracks.u.list->num; ++i) {
            const mpv_node& track = tracks.u.list->values[i];
            if (track.format != MPV_FORMAT_NODE_MAP || !track.u.list) continue;
            out << "Track " << (i + 1)
                << ": type=" << MpvNodeUtils::nodeString(MpvNodeUtils::mapValue(track.u.list, "type"))
                << ", id=" << MpvNodeUtils::nodeInt(MpvNodeUtils::mapValue(track.u.list, "id"))
                << ", lang=" << MpvNodeUtils::nodeString(MpvNodeUtils::mapValue(track.u.list, "lang"))
                << ", title=" << MpvNodeUtils::nodeString(MpvNodeUtils::mapValue(track.u.list, "title"))
                << ", codec=" << MpvNodeUtils::nodeString(MpvNodeUtils::mapValue(track.u.list, "codec"))
                << ", external=" << MpvNodeUtils::nodeString(MpvNodeUtils::mapValue(track.u.list, "external-filename"))
                << ", selected=" << (MpvNodeUtils::nodeFlag(MpvNodeUtils::mapValue(track.u.list, "selected")) ? "yes" : "no")
                << "\n";
        }
        mpv_free_node_contents(&tracks);
    } else {
        out << "Unable to read track-list.\n";
    }

    out << "\nA-B / Controls\n--------------\n";
    if (m_controlStateProvider) {
        out << m_controlStateProvider();
    } else {
        out << "Control state unavailable.\n";
    }

    out << "\nRuntime Log\n-----------\n";
    if (m_logger) {
        const QString runtimeLog = m_logger->contents();
        if (!runtimeLog.isEmpty()) out << runtimeLog;
        else out << "Runtime log unavailable or empty.\n";
    } else {
        out << "Runtime logger unavailable.\n";
    }

    out << "\nEnd of report\n";
    file.close();

    log(QStringLiteral("DIAGNOSTIC REPORT: saved to %1").arg(path));
    QMessageBox::information(
        m_parentWidget, QStringLiteral("Log saved"),
        QStringLiteral("Diagnostic report saved to:\n%1").arg(path));
}
