#pragma once

#include <QObject>
#include <atomic>
#include <thread>
#include <vector>

// Finds files with the same contents. This is the one part of Disk Lens that
// reads files, so it runs only when asked.
class Duplicates : public QObject {
    Q_OBJECT

public:
    struct File {
        quint32 id;
        quint64 length;
        QByteArray path;
    };
    struct Group {
        quint64 length = 0;
        std::vector<quint32> ids;
        quint64 wasted() const { return length * (ids.size() - 1); }
    };

    explicit Duplicates(QObject *parent = nullptr) : QObject(parent) {}
    ~Duplicates() override { cancel(); }

    void start(std::vector<File> files);
    void cancel();
    double progress() const { return m_total ? std::min(1.0, double(m_read) / double(m_total)) : 0.0; }

signals:
    void finished(std::vector<Duplicates::Group> groups);

private:
    std::thread m_thread;
    std::atomic<bool> m_stop{false};
    std::atomic<quint64> m_read{0}, m_total{0};
    int m_generation = 0;
};
