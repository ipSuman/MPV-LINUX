#include "PlaylistController.h"

#include <QFileInfo>
#include <QSettings>
#include <QRandomGenerator>

PlaylistController::PlaylistController() {
    QSettings settings(QStringLiteral("REX Player"), QStringLiteral("REX Player"));
    m_autoplay = settings.value(QStringLiteral("playlist/autoplay"), true).toBool();
    m_loop = settings.value(QStringLiteral("playlist/loop"), false).toBool();
}

bool PlaylistController::addPath(const QString& path) {
    const QString absolute = QFileInfo(path).absoluteFilePath();
    if (absolute.isEmpty() || indexOf(absolute) >= 0) return false;
    m_paths.append(absolute);
    const int newIndex = m_paths.size() - 1;
    if (m_currentIndex < 0) m_currentIndex = 0;
    if (m_shuffleEnabled) {
        if (m_shuffleOrder.isEmpty()) {
            m_shuffleOrder.append(newIndex);
            m_shufflePosition = 0;
        } else {
            const int insertAt = QRandomGenerator::global()->bounded(
                m_shufflePosition + 1, m_shuffleOrder.size() + 1);
            m_shuffleOrder.insert(insertAt, newIndex);
        }
    }
    return true;
}

void PlaylistController::clear() {
    m_paths.clear();
    m_currentIndex = -1;
    m_shuffleOrder.clear();
    m_shufflePosition = -1;
}

bool PlaylistController::removeAt(int index) {
    if (index < 0 || index >= m_paths.size()) return false;
    m_paths.removeAt(index);
    for (int i = m_shuffleOrder.size() - 1; i >= 0; --i) {
        if (m_shuffleOrder.at(i) == index) m_shuffleOrder.removeAt(i);
        else if (m_shuffleOrder[i] > index) --m_shuffleOrder[i];
    }
    if (m_paths.isEmpty()) {
        m_currentIndex = -1;
    } else if (m_currentIndex > index) {
        --m_currentIndex;
    } else if (m_currentIndex == index) {
        m_currentIndex = index < m_paths.size() ? index : m_paths.size() - 1;
    }
    m_shufflePosition = m_shuffleEnabled ? m_shuffleOrder.indexOf(m_currentIndex) : -1;
    return true;
}

int PlaylistController::count() const {
    return m_paths.size();
}

int PlaylistController::currentIndex() const {
    return m_currentIndex;
}

void PlaylistController::setCurrentIndex(int index) {
    m_currentIndex = (index >= 0 && index < m_paths.size()) ? index : -1;
    if (!m_shuffleEnabled) return;

    m_shufflePosition = m_shuffleOrder.indexOf(m_currentIndex);
    if (m_currentIndex >= 0 && m_shufflePosition < 0) {
        const int insertAt = m_shufflePosition < 0
            ? m_shuffleOrder.size()
            : m_shufflePosition + 1;
        m_shuffleOrder.insert(insertAt, m_currentIndex);
        m_shufflePosition = insertAt;
    }
}

int PlaylistController::indexOf(const QString& path) const {
    const QString absolute = QFileInfo(path).absoluteFilePath();
    return m_paths.indexOf(absolute);
}

QString PlaylistController::pathAt(int index) const {
    return (index >= 0 && index < m_paths.size()) ? m_paths.at(index) : QString();
}

int PlaylistController::previousIndex() const {
    if (m_shuffleEnabled) {
        const int position = m_shufflePosition > 0 ? m_shufflePosition - 1 : -1;
        return position >= 0 && position < m_shuffleOrder.size()
            ? m_shuffleOrder.at(position) : -1;
    }
    return m_currentIndex > 0 ? m_currentIndex - 1 : -1;
}

int PlaylistController::nextIndex() const {
    if (m_shuffleEnabled) {
        const int position = m_shufflePosition + 1;
        return position >= 0 && position < m_shuffleOrder.size()
            ? m_shuffleOrder.at(position) : -1;
    }
    return m_currentIndex >= 0 && m_currentIndex + 1 < m_paths.size()
        ? m_currentIndex + 1
        : -1;
}

void PlaylistController::setShuffle(bool enabled) {
    if (m_shuffleEnabled == enabled) return;
    m_shuffleEnabled = enabled;
    m_shuffleOrder.clear();
    m_shufflePosition = -1;
    if (!enabled) return;

    if (m_currentIndex >= 0 && m_currentIndex < m_paths.size()) {
        m_shuffleOrder.append(m_currentIndex);
        m_shufflePosition = 0;
    }
    QVector<int> remaining;
    remaining.reserve(m_paths.size());
    for (int i = 0; i < m_paths.size(); ++i) {
        if (i != m_currentIndex) remaining.append(i);
    }
    for (int i = remaining.size() - 1; i > 0; --i) {
        const int j = QRandomGenerator::global()->bounded(i + 1);
        remaining.swapItemsAt(i, j);
    }
    for (int index : remaining) m_shuffleOrder.append(index);
}

void PlaylistController::restartShuffleCycle() {
    if (!m_shuffleEnabled) return;
    m_shuffleOrder.clear();
    m_shufflePosition = -1;
    if (m_currentIndex >= 0 && m_currentIndex < m_paths.size()) {
        m_shuffleOrder.append(m_currentIndex);
        m_shufflePosition = 0;
    }
    QVector<int> remaining;
    remaining.reserve(m_paths.size());
    for (int i = 0; i < m_paths.size(); ++i) {
        if (i != m_currentIndex) remaining.append(i);
    }
    for (int i = remaining.size() - 1; i > 0; --i) {
        const int j = QRandomGenerator::global()->bounded(i + 1);
        remaining.swapItemsAt(i, j);
    }
    for (int index : remaining) m_shuffleOrder.append(index);
}

void PlaylistController::setAutoplay(bool enabled) {
    m_autoplay = enabled;
    QSettings settings(QStringLiteral("REX Player"), QStringLiteral("REX Player"));
    settings.setValue(QStringLiteral("playlist/autoplay"), enabled);
    settings.sync();
}

void PlaylistController::setLoop(bool enabled) {
    m_loop = enabled;
    QSettings settings(QStringLiteral("REX Player"), QStringLiteral("REX Player"));
    settings.setValue(QStringLiteral("playlist/loop"), enabled);
    settings.sync();
}
