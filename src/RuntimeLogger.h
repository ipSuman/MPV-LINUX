#pragma once

#include <QObject>
#include <QTimer>
#include <QStringList>

class RuntimeLogger final : public QObject {
    Q_OBJECT
public:
    explicit RuntimeLogger(QObject* parent = nullptr);
    ~RuntimeLogger() override;

    bool initialize();
    void append(const QString& message);
    bool isEnabled() const { return m_enabled; }
    void setEnabled(bool enabled);
    QString path() const;
    QString contents() const;

private:
    void flush();

    bool m_enabled = true;
    QString m_path;
    QStringList m_pending;
    QTimer m_flushTimer;
};
