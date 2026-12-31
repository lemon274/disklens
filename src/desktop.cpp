#include "desktop.h"

#include <QClipboard>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusObjectPath>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QProcess>
#include <QSet>
#include <QStorageInfo>
#include <QUrl>
#include <cerrno>
#include <cstdio>
#include <cstring>
#include <fcntl.h>

namespace {

// Built from the raw bytes, as a file name need not be valid text.
QString uriOf(const QByteArray &path) { return "file://" + QString::fromLatin1(path.toPercentEncoding("/")); }

} // namespace

QByteArray Desktop::home() const { return QFile::encodeName(QDir::homePath()); }

QList<Drive> Desktop::drives() const {
    // One entry per device: Btrfs mounts the same drive at several places, and
    // the shortest of them is the one that holds the others.
    QHash<QByteArray, Drive> found;
    for (const QStorageInfo &volume : QStorageInfo::mountedVolumes()) {
        const QByteArray device = volume.device();
        if (!volume.isValid() || !volume.isReady() || volume.bytesTotal() <= 0 || !device.startsWith("/dev/") || device.startsWith("/dev/loop"))
            continue;
        Drive drive;
        drive.path = QFile::encodeName(volume.rootPath());
        if (found.contains(device) && found[device].path.size() <= drive.path.size())
            continue;
        drive.device = QString::fromUtf8(device);
        drive.name = drive.path == "/" ? tr("System drive") : volume.name().isEmpty() ? QFileInfo(volume.rootPath()).fileName() : volume.name();
        drive.fileSystem = QString::fromUtf8(volume.fileSystemType());
        drive.total = quint64(volume.bytesTotal());
        drive.free = quint64(volume.bytesAvailable());
        drive.used = quint64(volume.bytesTotal() - volume.bytesFree());
        found.insert(device, drive);
    }
    QList<Drive> drives = found.values();
    std::sort(drives.begin(), drives.end(), [](const Drive &a, const Drive &b) { return a.path < b.path; });
    return drives;
}

void Desktop::reveal(const QByteArray &path, bool folder) {
    // The interface every file manager shares. Asking for the item rather than
    // its folder leaves a file selected among its neighbors.
    QDBusMessage call = QDBusMessage::createMethodCall("org.freedesktop.FileManager1", "/org/freedesktop/FileManager1",
                                                       "org.freedesktop.FileManager1", folder ? "ShowFolders" : "ShowItems");
    call << QStringList{uriOf(path)} << QString();
    auto *watcher = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(call), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, path, folder](QDBusPendingCallWatcher *done) {
        done->deleteLater();
        if (done->isError())
            open(folder ? path : path.left(std::max<qsizetype>(1, path.lastIndexOf('/'))));
    });
}

void Desktop::open(const QByteArray &path) {
    if (!QProcess::startDetached("xdg-open", {uriOf(path)}))
        emit failed(tr("Couldn't open it: xdg-open is missing."));
}

void Desktop::terminal(const QByteArray &folder) {
    if (!QProcess::startDetached("xdg-terminal-exec", {}, QFile::decodeName(folder)))
        emit failed(tr("Couldn't open a terminal: xdg-terminal-exec is missing."));
}

void Desktop::copy(const QString &text) { QGuiApplication::clipboard()->setText(text); }

void Desktop::pickFolder(const QString &title) {
    if (!m_request.isEmpty())
        return;
    QDBusConnection bus = QDBusConnection::sessionBus();
    const QString token = "disklens" + QString::number(QCoreApplication::applicationPid());
    // Listening before asking: a quick answer would otherwise be missed. The
    // portal documents how the request's address is made up.
    m_request = "/org/freedesktop/portal/desktop/request/" + bus.baseService().mid(1).replace('.', '_') + '/' + token;
    bus.connect("org.freedesktop.portal.Desktop", m_request, "org.freedesktop.portal.Request", "Response", this,
                SLOT(pickerAnswered(uint, QVariantMap)));
    QDBusMessage call = QDBusMessage::createMethodCall("org.freedesktop.portal.Desktop", "/org/freedesktop/portal/desktop",
                                                       "org.freedesktop.portal.FileChooser", "OpenFile");
    call << QString() << title << QVariantMap{{"handle_token", token}, {"directory", true}, {"modal", true}};
    auto *watcher = new QDBusPendingCallWatcher(bus.asyncCall(call), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this](QDBusPendingCallWatcher *done) {
        done->deleteLater();
        if (done->isError()) {
            pickerAnswered(2, {});
            emit failed(tr("Couldn't open the folder picker: %1").arg(done->error().message()));
        }
    });
}

void Desktop::pickerAnswered(uint response, const QVariantMap &results) {
    QDBusConnection::sessionBus().disconnect("org.freedesktop.portal.Desktop", m_request, "org.freedesktop.portal.Request",
                                             "Response", this, SLOT(pickerAnswered(uint, QVariantMap)));
    m_request.clear();
    const QStringList uris = results.value("uris").toStringList();
    if (response == 0 && !uris.isEmpty())
        emit folderPicked(QByteArray::fromPercentEncoding(uris.first().toLatin1().mid(int(strlen("file://")))));
}

QString Desktop::trash(const QByteArray &path, QString *error) {
    QFile file(QFile::decodeName(path));
    if (QFile::encodeName(file.fileName()) != path) {
        *error = tr("Its name isn't valid text. Remove it from the file manager.");
        return {};
    }
    if (!file.moveToTrash()) {
        *error = file.errorString();
        return {};
    }
    return file.fileName();
}

bool Desktop::untrash(const QString &inTrash, const QByteArray &original, QString *error) {
    // Never over something that has taken its place since.
    if (renameat2(AT_FDCWD, QFile::encodeName(inTrash).constData(), AT_FDCWD, original.constData(), RENAME_NOREPLACE) != 0) {
        *error = QString::fromLocal8Bit(strerror(errno));
        return false;
    }
    const QFileInfo info(inTrash);
    QFile::remove(QDir(info.path() + "/../info").filePath(info.fileName() + ".trashinfo"));
    return true;
}
