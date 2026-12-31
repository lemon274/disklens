#pragma once

#include <QHash>
#include <QObject>
#include <atomic>
#include <memory>
#include <mutex>
#include <thread>

#include "filetree.h"

// Lists a folder and everything under it on worker threads. It reads names,
// sizes and dates, never a file's contents, follows no links, and stays on the
// drive it started on.
class Scanner : public QObject {
    Q_OBJECT

public:
    explicit Scanner(QObject *parent = nullptr) : QObject(parent) {}
    ~Scanner() override { cancel(); }

    void start(const QByteArray &path);
    void cancel();
    bool running() const { return m_running; }

    quint64 files() const { return m_files; }
    quint64 folders() const { return m_folders; }
    quint64 bytes() const { return m_bytes; }
    QString currentPath() const;

    // The mount table: each mount point and the device behind it.
    using Mounts = QHash<QByteArray, QByteArray>;
    static Mounts readMounts(const QByteArray &mountinfo);

signals:
    void finished(std::shared_ptr<FileTree> tree);

private:
    void run(QByteArray path, int generation);

    std::thread m_thread;
    std::atomic<bool> m_stop{false};
    std::atomic<quint64> m_files{0}, m_folders{0}, m_bytes{0};
    mutable std::mutex m_pathMutex;
    QByteArray m_path;
    bool m_running = false;
    int m_generation = 0;
};
