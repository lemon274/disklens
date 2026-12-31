#include "duplicates.h"

#include <QCryptographicHash>
#include <algorithm>
#include <fcntl.h>
#include <map>
#include <sys/stat.h>
#include <unistd.h>

namespace {

constexpr quint64 Sample = 64 * 1024;

// The digest of a whole file, or of its two ends. Empty when it can't be read
// or is no longer the file that was scanned.
QByteArray digest(const Duplicates::File &file, bool whole, const std::atomic<bool> &stop, std::atomic<quint64> &read) {
    // Not blocking on, or following, whatever may have replaced the file since.
    const int fd = open(file.path.constData(), O_RDONLY | O_NOFOLLOW | O_CLOEXEC | O_NONBLOCK);
    if (fd < 0)
        return {};
    struct stat info = {};
    QByteArray result;
    if (fstat(fd, &info) == 0 && S_ISREG(info.st_mode) && quint64(info.st_size) == file.length) {
        QCryptographicHash hash(QCryptographicHash::Blake2b_256);
        std::vector<char> buffer(whole ? 1 << 20 : Sample);
        bool good = true;
        auto take = [&](quint64 from, quint64 until) {
            while (good && from < until && !stop) {
                const ssize_t got = pread(fd, buffer.data(), std::min<quint64>(buffer.size(), until - from), off_t(from));
                good = got > 0;
                if (good) {
                    hash.addData(QByteArrayView(buffer.data(), got));
                    from += quint64(got);
                    if (whole)
                        read += quint64(got);
                }
            }
        };
        if (whole) {
            take(0, file.length);
        } else {
            take(0, std::min(Sample, file.length));
            take(file.length - std::min(Sample, file.length), file.length);
        }
        if (good && !stop)
            result = hash.result();
    }
    close(fd);
    return result;
}

using Sets = std::vector<std::vector<Duplicates::File>>;

Sets split(const Sets &sets, bool whole, const std::atomic<bool> &stop, std::atomic<quint64> &read) {
    Sets result;
    for (const auto &set : sets) {
        std::map<QByteArray, std::vector<Duplicates::File>> same;
        for (const auto &file : set)
            if (const QByteArray key = digest(file, whole, stop, read); !key.isEmpty())
                same[key].push_back(file);
        for (auto &[key, files] : same)
            if (files.size() > 1)
                result.push_back(std::move(files));
    }
    return result;
}

} // namespace

void Duplicates::start(std::vector<File> files) {
    cancel();
    m_stop = false;
    m_read = m_total = 0;
    m_thread = std::thread([this, files = std::move(files), generation = ++m_generation] {
        std::map<quint64, std::vector<File>> sizes;
        for (const File &file : files)
            sizes[file.length].push_back(file);
        Sets sets;
        for (auto &[length, same] : sizes)
            if (same.size() > 1)
                sets.push_back(std::move(same));
        // The ends rule nearly everything out; only what is left is read whole.
        sets = split(sets, false, m_stop, m_read);
        quint64 total = 0;
        for (const auto &set : sets)
            total += set.size() * set.front().length;
        m_total = total;
        sets = split(sets, true, m_stop, m_read);
        if (m_stop)
            return;
        std::vector<Group> groups;
        for (const auto &set : sets) {
            Group group;
            group.length = set.front().length;
            for (const File &file : set)
                group.ids.push_back(file.id);
            groups.push_back(std::move(group));
        }
        std::sort(groups.begin(), groups.end(), [](const Group &a, const Group &b) { return a.wasted() > b.wasted(); });
        QMetaObject::invokeMethod(this, [this, groups, generation] {
            if (generation == m_generation)
                emit finished(groups);
        }, Qt::QueuedConnection);
    });
}

void Duplicates::cancel() {
    m_stop = true;
    if (m_thread.joinable())
        m_thread.join();
    ++m_generation;
}
