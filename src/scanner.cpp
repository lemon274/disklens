#include "scanner.h"

#include <QFile>
#include <algorithm>
#include <cerrno>
#include <condition_variable>
#include <deque>
#include <dirent.h>
#include <fcntl.h>
#include <set>
#include <sys/stat.h>
#include <unistd.h>

namespace {

struct Job {
    quint32 id;
    dev_t device;
    QByteArray path;
};

using FileKey = std::pair<dev_t, ino_t>;

QByteArray join(const QByteArray &folder, const char *name) {
    return folder.endsWith('/') ? folder + name : folder + '/' + name;
}

int openFolder(const QByteArray &path) {
    // Looking at a folder shouldn't mark it as used, but only its owner may ask for that.
    constexpr int flags = O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC | O_NONBLOCK;
    const int fd = open(path.constData(), flags | O_NOATIME);
    return fd < 0 && errno == EPERM ? open(path.constData(), flags) : fd;
}

QByteArray sourceOf(QByteArray path, const Scanner::Mounts &mounts) {
    for (;;) {
        if (const auto it = mounts.find(path); it != mounts.end())
            return *it;
        if (path == "/" || path.isEmpty())
            return {};
        path.truncate(std::max<qsizetype>(1, path.lastIndexOf('/')));
    }
}

} // namespace

Scanner::Mounts Scanner::readMounts(const QByteArray &mountinfo) {
    Mounts mounts;
    for (const QByteArray &line : mountinfo.split('\n')) {
        const QList<QByteArray> fields = line.split(' ');
        const qsizetype dash = fields.indexOf("-");
        if (fields.size() < 7 || dash < 0 || dash + 2 >= fields.size())
            continue;
        // Spaces and the like in a mount point are written as octal: \040.
        const QByteArray &raw = fields[4];
        QByteArray point;
        for (qsizetype i = 0; i < raw.size(); ++i) {
            if (raw[i] == '\\' && i + 3 < raw.size()) {
                point += char(raw.mid(i + 1, 3).toInt(nullptr, 8));
                i += 3;
            } else {
                point += raw[i];
            }
        }
        // A later line is mounted over an earlier one.
        mounts.insert(point, fields[dash + 2]);
    }
    return mounts;
}

QString Scanner::currentPath() const {
    const std::lock_guard lock(m_pathMutex);
    return QString::fromUtf8(m_path);
}

void Scanner::start(const QByteArray &path) {
    cancel();
    m_files = m_folders = m_bytes = 0;
    m_stop = false;
    m_running = true;
    m_path = path;
    m_thread = std::thread(&Scanner::run, this, path, ++m_generation);
}

void Scanner::cancel() {
    m_stop = true;
    if (m_thread.joinable())
        m_thread.join();
    m_running = false;
    // A result already on its way to the GUI thread belongs to the old scan.
    ++m_generation;
}

void Scanner::run(QByteArray rootPath, int generation) {
    auto tree = std::make_shared<FileTree>(rootPath);
    Mounts mounts;
    if (QFile file("/proc/self/mountinfo"); file.open(QIODevice::ReadOnly))
        mounts = readMounts(file.readAll());
    const QByteArray source = sourceOf(rootPath, mounts);

    std::mutex mutex;
    std::condition_variable wake;
    std::deque<Job> jobs;
    int busy = 0;
    std::set<FileKey> linked, entered;

    struct stat rootInfo = {};
    if (stat(rootPath.constData(), &rootInfo) == 0) {
        entered.insert({rootInfo.st_dev, rootInfo.st_ino});
        jobs.push_back({FileTree::Root, rootInfo.st_dev, rootPath});
    } else {
        tree->addFlags(FileTree::Root, Node::Unreadable);
    }

    auto list = [&](const Job &job) {
        DIR *folder = nullptr;
        const int fd = openFolder(job.path);
        if (fd >= 0 && !(folder = fdopendir(fd)))
            close(fd);
        if (!folder) {
            // One deleted since its parent was listed isn't worth a warning.
            if (errno != ENOENT) {
                const std::lock_guard lock(mutex);
                tree->addFlags(job.id, Node::Unreadable);
            }
            return;
        }
        {
            const std::lock_guard lock(m_pathMutex);
            m_path = job.path;
        }

        std::vector<FileTree::Entry> entries;
        std::vector<std::pair<size_t, struct stat>> crossings, links;
        std::vector<std::pair<size_t, dev_t>> below;
        quint64 files = 0, bytes = 0;
        while (const dirent *found = readdir(folder)) {
            if (m_stop)
                break;
            const char *name = found->d_name;
            if (!qstrcmp(name, ".") || !qstrcmp(name, ".."))
                continue;
            FileTree::Entry entry;
            entry.name = name;
            const auto mount = mounts.constFind(join(job.path, name));
            // Decided from the mount table alone, as asking a network drive
            // that has gone away about itself can hang for minutes.
            if (mount != mounts.constEnd() && *mount != source) {
                entry.node.flags = Node::Folder | Node::OtherDrive;
                entries.push_back(entry);
                continue;
            }
            struct stat info = {};
            if (fstatat(fd, name, &info, AT_SYMLINK_NOFOLLOW | AT_NO_AUTOMOUNT) != 0)
                continue;
            Node &n = entry.node;
            n.disk = quint64(info.st_blocks) * 512;
            n.modified = quint32(std::clamp<qint64>(info.st_mtim.tv_sec, 0, UINT32_MAX));
            const size_t at = entries.size();
            if (S_ISDIR(info.st_mode)) {
                n.flags = Node::Folder;
                if (info.st_dev != job.device) {
                    // On Btrfs, every subvolume is a device of its own.
                    if (entry.name == ".snapshots" || job.path.contains("/.snapshots"))
                        n.flags |= Node::Snapshots;
                    else
                        crossings.push_back({at, info});
                } else if (mount != mounts.constEnd()) {
                    n.flags |= Node::CountedOnce;
                } else {
                    below.push_back({at, info.st_dev});
                }
                if (n.flags != Node::Folder)
                    n.disk = 0;
            } else {
                n.length = quint64(std::max<off_t>(0, info.st_size));
                n.category = Category::of(entry.name);
                if (!S_ISREG(info.st_mode)) {
                    n.flags = Node::Special;
                    n.category = Category::Other;
                } else if (info.st_nlink > 1) {
                    links.push_back({at, info});
                }
                ++files;
            }
            bytes += n.disk;
            entries.push_back(entry);
        }
        closedir(folder);

        const std::lock_guard lock(mutex);
        for (const auto &[at, info] : links) {
            if (!linked.insert({info.st_dev, info.st_ino}).second) {
                bytes -= entries[at].node.disk;
                entries[at].node.disk = entries[at].node.length = 0;
                entries[at].node.flags |= Node::CountedOnce;
            }
        }
        for (const auto &[at, info] : crossings) {
            if (entered.insert({info.st_dev, info.st_ino}).second)
                below.push_back({at, info.st_dev});
            else
                entries[at].node.flags |= Node::CountedOnce;
        }
        const quint32 first = tree->append(job.id, entries);
        for (const auto &[at, device] : below)
            jobs.push_back({first + quint32(at), device, join(job.path, entries[at].name.constData())});
        m_files += files;
        m_bytes += bytes;
        ++m_folders;
        if (!below.empty())
            wake.notify_all();
    };

    auto work = [&] {
        std::unique_lock lock(mutex);
        for (;;) {
            wake.wait(lock, [&] { return m_stop || !jobs.empty() || busy == 0; });
            if (m_stop || jobs.empty()) {
                wake.notify_all();
                return;
            }
            // Newest first keeps the queue as short as the tree is deep.
            const Job job = std::move(jobs.back());
            jobs.pop_back();
            ++busy;
            lock.unlock();
            list(job);
            lock.lock();
            --busy;
            if (busy == 0 && jobs.empty())
                wake.notify_all();
        }
    };

    std::vector<std::thread> workers;
    const unsigned count = std::clamp(std::thread::hardware_concurrency(), 2u, 8u);
    for (unsigned i = 0; i < count; ++i)
        workers.emplace_back(work);
    for (std::thread &worker : workers)
        worker.join();
    if (m_stop)
        return;

    tree->finish();
    QMetaObject::invokeMethod(this, [this, tree, generation] {
        if (generation != m_generation)
            return;
        m_running = false;
        emit finished(tree);
    }, Qt::QueuedConnection);
}
