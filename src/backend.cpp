#include "backend.h"

#include <QColor>
#include <QDateTime>
#include <QFile>
#include <QLocale>
#include <algorithm>
#include <climits>
#include <cstdlib>
#include <sys/stat.h>

namespace {

constexpr size_t MostResults = 2000;
constexpr quint64 SmallestDuplicate = 1'000'000;
constexpr qint64 Day = 24 * 3600;

} // namespace

Backend::Backend(Desktop *desktop, QObject *parent) : QObject(parent), m_desktop(desktop) {
    // Progress has no event of its own worth sending: the workers count
    // thousands of files a millisecond. The timers run only during the work.
    m_tick.setInterval(80);
    connect(&m_tick, &QTimer::timeout, this, [this] {
        if (m_state == "scanning")
            emit progressed();
        if (m_duplicateState == "looking")
            emit duplicatesChanged();
    });
    m_searchDelay.setInterval(150);
    m_searchDelay.setSingleShot(true);
    connect(&m_searchDelay, &QTimer::timeout, this, &Backend::refreshResults);
    connect(&m_scanner, &Scanner::finished, this, &Backend::show);
    connect(&m_duplicateFinder, &Duplicates::finished, this, [this](const std::vector<Duplicates::Group> &groups) {
        m_duplicates = groups;
        m_duplicateState = "done";
        m_tick.stop();
        emit duplicatesChanged();
    });
    connect(m_desktop, &Desktop::folderPicked, this, [this](const QByteArray &path) { scan(QString::fromUtf8(path)); });
    connect(m_desktop, &Desktop::failed, this, [this](const QString &message) { say(message); });
    m_drives = m_desktop->drives();
}

// ---- Scanning

QVariantList Backend::drives() const {
    QVariantList list;
    for (const Drive &drive : m_drives)
        list << QVariantMap{{"name", drive.name}, {"path", QString::fromUtf8(drive.path)}, {"device", drive.device},
                            {"fileSystem", drive.fileSystem}, {"total", double(drive.total)}, {"free", double(drive.free)},
                            {"used", double(drive.used)}, {"fraction", drive.total ? double(drive.used) / double(drive.total) : 0.0}};
    return list;
}

void Backend::refreshDrives() {
    m_drives = m_desktop->drives();
    emit drivesChanged();
}

double Backend::scanProgress() const {
    return m_expected ? std::min(0.99, double(m_scanner.bytes()) / double(m_expected)) : -1.0;
}

void Backend::scan(const QString &path) {
    // Links on the way are resolved once here; the scan itself follows none.
    char *resolved = realpath(QFile::encodeName(path).constData(), nullptr);
    const QByteArray target = resolved ? QByteArray(resolved) : QByteArray();
    free(resolved);
    struct stat info = {};
    if (target.isEmpty() || stat(target.constData(), &info) != 0 || !S_ISDIR(info.st_mode)) {
        say(tr("There is no folder at %1.").arg(path));
        return;
    }
    say({});
    stopDuplicates();
    refreshDrives();
    m_scanTarget = target;
    m_expected = 0;
    for (const Drive &drive : std::as_const(m_drives))
        if (drive.path == target)
            m_expected = drive.used;
    m_scanTime.start();
    m_scanner.start(target);
    m_tick.start();
    setState("scanning");
    emit progressed();
}

void Backend::pickFolder() { m_desktop->pickFolder(tr("Choose a folder to scan")); }

void Backend::rescan() {
    if (m_tree)
        scan(QString::fromUtf8(m_tree->path(FileTree::Root)));
}

void Backend::stop() {
    if (m_state != "scanning")
        return;
    m_scanner.cancel();
    m_tick.stop();
    // Stopping a rescan leaves the results it was going to replace.
    setState(m_tree ? "ready" : "start");
}

void Backend::close() {
    stop();
    stopDuplicates();
    refreshDrives();
    setState("start");
}

void Backend::reopen() {
    if (m_tree && m_state == "start")
        setState("ready");
}

void Backend::show(std::shared_ptr<FileTree> tree) {
    // A rescan comes back to the folder it was asked from, if it's still there.
    QByteArray before;
    if (m_tree && m_tree->path(FileTree::Root) == tree->path(FileTree::Root))
        before = m_tree->path(m_current);
    m_tick.stop();
    m_seconds = double(m_scanTime.elapsed()) / 1000.0;
    m_now = QDateTime::currentSecsSinceEpoch();
    m_tree = std::move(tree);
    m_tree->setMeasuresLength(m_measuresLength);
    m_tree->setHome(m_desktop->home());
    m_knowledge = std::make_unique<Knowledge>(*m_tree, m_desktop->home(), m_now);
    m_current = FileTree::Root;
    const QByteArray root = m_tree->path(FileTree::Root);
    if (before.size() > root.size()) {
        for (const QByteArray &name : before.sliced(root == "/" ? 1 : root.size() + 1).split('/')) {
            const quint32 next = m_tree->child(m_current, name);
            if (next == FileTree::Root || !m_tree->node(next).folder())
                break;
            m_current = next;
        }
    }
    m_selected = -1;
    // What was trashed belongs to the old scan's numbering.
    m_trashed.clear();
    m_duplicates.clear();
    m_duplicateState = "idle";
    m_query.clear();
    m_category = m_age = -1;
    recount();
    setState("ready");
    emit filterChanged();
    emit duplicatesChanged();
    emit messageChanged();
}

void Backend::setMeasuresLength(bool on) {
    if (on == m_measuresLength)
        return;
    m_measuresLength = on;
    if (m_tree) {
        m_tree->setMeasuresLength(on);
        recount();
    } else {
        emit treeChanged();
    }
}

int Backend::ageOf(const Node &node) const {
    const qint64 days = (m_now - qint64(node.modified)) / Day;
    return days < 30 ? 0 : days < 365 ? 1 : days < 2 * 365 ? 2 : 3;
}

void Backend::recount() {
    const quint64 total = m_tree->bytes(FileTree::Root);
    auto share = [total](quint64 part) { return total ? double(part) / double(total) : 0.0; };

    quint64 perCategory[Category::Count] = {}, perAge[4] = {};
    quint32 inCategory[Category::Count] = {}, inAge[4] = {};
    quint32 folders = 0, locked = 0, snapshots = 0;
    std::vector<bool> removed(m_tree->size());
    for (quint32 i = 0; i < m_tree->size(); ++i) {
        const Node &node = m_tree->node(i);
        removed[i] = node.removed() || (i != FileTree::Root && removed[node.parent]);
        if (removed[i])
            continue;
        if (node.folder()) {
            ++folders;
            locked += node.flags & Node::Unreadable ? 1 : 0;
            snapshots += node.flags & Node::Snapshots ? 1 : 0;
            continue;
        }
        const int age = ageOf(node);
        perCategory[node.category] += m_tree->bytes(i);
        perAge[age] += m_tree->bytes(i);
        ++inCategory[node.category];
        ++inAge[age];
    }

    m_categories.clear();
    for (int c = 0; c < Category::Count; ++c)
        m_categories << QVariantMap{{"category", c}, {"title", Category::title(Category::Id(c))}, {"bytes", double(perCategory[c])},
                                    {"files", int(inCategory[c])}, {"share", share(perCategory[c])}};
    m_ages.clear();
    const QString titles[] = {tr("In the last month"), tr("In the last year"), tr("One to two years ago"), tr("Longer ago")};
    for (int a = 0; a < 4; ++a)
        m_ages << QVariantMap{{"title", titles[a]}, {"bytes", double(perAge[a])}, {"files", int(inAge[a])}, {"share", share(perAge[a])}};

    m_hotSpots.clear();
    double explained = 0;
    for (quint32 id : m_knowledge->hotSpots(8)) {
        QVariantMap spot = brief(int(id));
        spot["about"] = m_knowledge->describe(id).title;
        explained += share(m_tree->bytes(id));
        m_hotSpots << spot;
    }

    m_findings.clear();
    double clearable = 0;
    for (const Knowledge::Finding &finding : m_knowledge->findings()) {
        const Knowledge::About about = Knowledge::about(finding.kind);
        QVariantList places;
        for (size_t i = 0; i < finding.ids.size() && i < 30; ++i)
            places << brief(int(finding.ids[i]));
        if (about.safety == Knowledge::Safe)
            clearable += double(finding.bytes);
        m_findings << QVariantMap{{"title", about.title}, {"text", about.text}, {"command", about.command}, {"safety", int(about.safety)},
                                  {"icon", about.icon}, {"bytes", double(finding.bytes)}, {"share", share(finding.bytes)},
                                  {"count", int(finding.ids.size())}, {"places", places}};
    }

    Drive drive;
    for (const Drive &candidate : std::as_const(m_drives))
        if (candidate.path == m_tree->path(FileTree::Root))
            drive = candidate;
    const Node &root = m_tree->node(FileTree::Root);
    m_summary = {{"bytes", double(total)}, {"files", int(root.files)}, {"folders", int(folders)}, {"seconds", m_seconds},
                 {"locked", int(locked)}, {"snapshots", int(snapshots)}, {"explained", explained}, {"clearable", clearable},
                 {"wholeDrive", drive.total > 0}, {"driveName", drive.name}, {"driveTotal", double(drive.total)},
                 {"driveUsed", double(drive.used)}, {"driveFree", double(drive.free)},
                 // How long files are says nothing about what the drive holds.
                 {"unseen", !m_measuresLength && drive.total && drive.used > root.disk ? double(drive.used - root.disk) : 0.0}};
    refreshContents();
    refreshResults();
    refreshDetails();
    emit treeChanged();
    emit currentChanged();
    emit duplicatesChanged();
}

void Backend::retranslate() {
    refreshDrives();
    if (m_tree)
        recount();
}

// ---- Moving around

bool Backend::gone(quint32 id) const {
    for (;; id = m_tree->node(id).parent) {
        if (m_tree->node(id).removed())
            return true;
        if (id == FileTree::Root)
            return false;
    }
}

QVariantList Backend::crumbs() const {
    QVariantList list;
    if (!m_tree)
        return list;
    for (quint32 id = m_current;; id = m_tree->node(id).parent) {
        list.prepend(QVariantMap{{"nodeId", int(id)}, {"name", m_tree->displayName(id)}});
        if (id == FileTree::Root)
            return list;
    }
}

void Backend::refreshContents() {
    std::vector<quint32> ids = m_tree->children(m_current);
    const FileTree &tree = *m_tree;
    // Already largest first, which stays the order among equals.
    if (m_sortBy == "name")
        std::stable_sort(ids.begin(), ids.end(), [&](quint32 a, quint32 b) {
            return QString::localeAwareCompare(tree.displayName(a), tree.displayName(b)) < 0;
        });
    else if (m_sortBy == "files")
        std::stable_sort(ids.begin(), ids.end(), [&](quint32 a, quint32 b) { return tree.node(a).files > tree.node(b).files; });
    else if (m_sortBy == "modified")
        std::stable_sort(ids.begin(), ids.end(), [&](quint32 a, quint32 b) { return tree.node(a).modified > tree.node(b).modified; });
    m_contents.show(m_tree, std::move(ids), m_tree->bytes(m_current));
}

void Backend::setSortBy(const QString &key) {
    if (key == m_sortBy)
        return;
    m_sortBy = key;
    if (m_tree)
        refreshContents();
    emit currentChanged();
}

void Backend::enter(int id) {
    if (!has(id) || !m_tree->node(quint32(id)).folder() || quint32(id) == m_current)
        return;
    // Going up, the folder just left stays selected, so going back is one key.
    const quint32 left = m_current;
    m_current = quint32(id);
    refreshContents();
    int selected = -1;
    if (left != m_current && m_tree->within(left, m_current)) {
        quint32 step = left;
        while (m_tree->node(step).parent != m_current)
            step = m_tree->node(step).parent;
        selected = int(step);
    }
    emit currentChanged();
    select(selected);
}

void Backend::up() {
    if (m_tree && m_current != FileTree::Root)
        enter(int(m_tree->node(m_current).parent));
}

void Backend::select(int id) {
    m_selected = has(id) ? id : -1;
    refreshDetails();
}

void Backend::locate(int id) {
    if (!has(id))
        return;
    if (id != int(FileTree::Root))
        enter(int(m_tree->node(quint32(id)).parent));
    select(id);
}

QVariantMap Backend::brief(int id) const {
    if (!has(id))
        return {};
    const quint32 node = quint32(id);
    const quint64 total = m_tree->bytes(FileTree::Root);
    return {{"nodeId", id}, {"name", m_tree->displayName(node)}, {"path", m_tree->displayPath(node)}, {"shortPath", m_tree->shortPath(node)},
            {"bytes", double(m_tree->bytes(node))}, {"share", total ? double(m_tree->bytes(node)) / double(total) : 0.0},
            {"folder", m_tree->node(node).folder()}, {"files", int(m_tree->node(node).files)},
            {"category", int(m_tree->node(node).category)}, {"modified", double(m_tree->node(node).modified)}};
}

void Backend::refreshDetails() {
    m_details.clear();
    if (m_tree) {
        // With nothing picked, the pane speaks about the folder on screen.
        const quint32 id = has(m_selected) ? quint32(m_selected) : m_current;
        if (int(id) != m_selected)
            m_selected = -1;
        const Node &node = m_tree->node(id);
        const Knowledge::About about = m_knowledge->describe(id);
        m_details = brief(int(id));
        m_details.insert({{"picked", m_selected >= 0}, {"about", about.title}, {"text", about.text}, {"command", about.command},
                          {"icon", about.icon}, {"judged", about.judged}, {"safety", int(about.safety)},
                          {"disk", double(node.disk)}, {"length", double(node.length)}, {"trashProblem", trashProblem(int(id))},
                          {"ofFolder", id != FileTree::Root && m_tree->bytes(node.parent)
                                           ? double(m_tree->bytes(id)) / double(m_tree->bytes(node.parent)) : 1.0}});
    }
    emit selectionChanged();
}

// ---- Finding files

void Backend::setQuery(const QString &query) {
    if (query == m_query)
        return;
    m_query = query;
    emit filterChanged();
    m_searchDelay.start();
}

void Backend::setCategory(int category) {
    m_category = category;
    emit filterChanged();
    refreshResults();
}

void Backend::setAge(int age) {
    m_age = age;
    emit filterChanged();
    refreshResults();
}

void Backend::clearFilters() {
    m_query.clear();
    m_category = m_age = -1;
    emit filterChanged();
    refreshResults();
}

void Backend::refreshResults() {
    m_searchDelay.stop();
    if (!m_tree)
        return;
    const QString query = m_query.trimmed();
    std::vector<quint32> ids;
    std::vector<bool> removed(m_tree->size());
    quint64 bytes = 0;
    for (quint32 i = 0; i < m_tree->size(); ++i) {
        const Node &node = m_tree->node(i);
        removed[i] = node.removed() || (i != FileTree::Root && removed[node.parent]);
        // Folders only answer to their name: otherwise they'd bury the files.
        if (removed[i] || i == FileTree::Root || (node.folder() && (query.isEmpty() || m_category >= 0 || m_age >= 0)))
            continue;
        if ((m_category >= 0 && node.category != m_category) || (m_age >= 0 && ageOf(node) != m_age))
            continue;
        if (!query.isEmpty() && !m_tree->displayName(i).contains(query, Qt::CaseInsensitive))
            continue;
        ids.push_back(i);
        // A folder's bytes are its files', which may be listed themselves.
        if (!node.folder())
            bytes += m_tree->bytes(i);
    }
    m_resultCount = int(ids.size());
    m_resultBytes = double(bytes);
    const size_t shown = std::min(ids.size(), MostResults);
    std::partial_sort(ids.begin(), ids.begin() + qsizetype(shown), ids.end(), [this](quint32 a, quint32 b) {
        return m_tree->bytes(a) != m_tree->bytes(b) ? m_tree->bytes(a) > m_tree->bytes(b) : a < b;
    });
    ids.resize(shown);
    m_results.show(m_tree, std::move(ids), m_tree->bytes(FileTree::Root));
    emit resultsChanged();
}

// ---- Acting on something

void Backend::reveal(int id) {
    if (has(id))
        m_desktop->reveal(m_tree->path(quint32(id)), m_tree->node(quint32(id)).folder());
}

void Backend::openFile(int id) {
    if (has(id))
        m_desktop->open(m_tree->path(quint32(id)));
}

void Backend::openTerminal(int id) {
    if (!has(id))
        return;
    const quint32 node = quint32(id);
    m_desktop->terminal(m_tree->path(m_tree->node(node).folder() ? node : m_tree->node(node).parent));
}

void Backend::copyPath(int id) {
    if (has(id))
        copyText(m_tree->displayPath(quint32(id)));
}

void Backend::copyText(const QString &text) {
    m_desktop->copy(text);
    say(tr("Copied: %1").arg(text));
}

QString Backend::trashProblem(int id) const {
    if (!has(id))
        return tr("It is no longer there.");
    if (id == int(FileTree::Root))
        return tr("This is the folder you scanned.");
    const QByteArray path = m_tree->path(quint32(id));
    if (Knowledge::isProtected(path, m_desktop->home()))
        return tr("The system or your account needs this folder.");
    if (m_tree->node(quint32(id)).flags & (Node::OtherDrive | Node::Snapshots))
        return tr("This isn't an ordinary folder.");
    for (quint32 up = quint32(id);; up = m_tree->node(up).parent) {
        if (m_knowledge->kindOf(up) == Knowledge::Trash)
            return tr("It is already in the trash. Empty the trash from the file manager.");
        if (up == FileTree::Root)
            return {};
    }
}

void Backend::trash(int id) {
    if (const QString problem = trashProblem(id); !problem.isEmpty()) {
        say(problem);
        return;
    }
    const quint32 node = quint32(id);
    const QByteArray path = m_tree->path(node);
    // The scan may be hours old. What is trashed has to be what was shown.
    struct stat info = {};
    const bool present = lstat(path.constData(), &info) == 0;
    const bool folder = m_tree->node(node).folder();
    if (!present || S_ISDIR(info.st_mode) != folder
        || (!folder && !(m_tree->node(node).flags & Node::CountedOnce) && quint64(info.st_size) != m_tree->node(node).length)) {
        say(tr("%1 has changed since the scan. Scan again first.").arg(m_tree->displayName(node)));
        return;
    }
    QString error;
    const QString inTrash = m_desktop->trash(path, &error);
    if (inTrash.isEmpty()) {
        say(tr("Couldn't move %1 to the trash: %2").arg(m_tree->displayName(node), error));
        return;
    }
    const QString name = m_tree->displayName(node), size = bytes(double(m_tree->bytes(node)));
    m_trashed.append({node, inTrash, path});
    if (m_tree->within(m_current, node))
        m_current = m_tree->node(node).parent;
    m_tree->remove(node);
    recount();
    say(tr("%1 is in the trash. Emptying the trash frees its %2.").arg(name, size), true);
}

void Backend::undoTrash() {
    if (m_trashed.isEmpty())
        return;
    const Trashed last = m_trashed.last();
    QString error;
    if (!m_desktop->untrash(last.inTrash, last.original, &error)) {
        say(tr("Couldn't put %1 back: %2").arg(m_tree->displayName(last.id), error));
        return;
    }
    m_trashed.removeLast();
    m_tree->restore(last.id);
    recount();
    say(tr("%1 is back where it was.").arg(m_tree->displayName(last.id)));
}

// ---- Duplicates

void Backend::findDuplicates() {
    if (!m_tree || m_state != "ready")
        return;
    std::vector<Duplicates::File> files;
    for (quint32 i = 0; i < m_tree->size(); ++i) {
        const Node &node = m_tree->node(i);
        // One counted under another name, or that is all hole, wastes nothing.
        if (!node.folder() && !(node.flags & (Node::Special | Node::CountedOnce)) && node.disk > 0 && node.length >= SmallestDuplicate && !gone(i))
            files.push_back({i, node.length, m_tree->path(i)});
    }
    m_duplicates.clear();
    m_duplicateState = "looking";
    m_duplicateFinder.start(std::move(files));
    m_tick.start();
    emit duplicatesChanged();
}

void Backend::stopDuplicates() {
    if (m_duplicateState != "looking")
        return;
    m_duplicateFinder.cancel();
    m_duplicateState = "idle";
    if (m_state != "scanning")
        m_tick.stop();
    emit duplicatesChanged();
}

QVariantList Backend::duplicates() const {
    QVariantList list;
    if (!m_tree)
        return list;
    for (const Duplicates::Group &group : m_duplicates) {
        QVariantList copies;
        for (quint32 id : group.ids)
            if (has(int(id)))
                copies << brief(int(id));
        if (copies.size() > 1)
            list << QVariantMap{{"length", double(group.length)}, {"wasted", double(group.length) * double(copies.size() - 1)}, {"copies", copies}};
        if (list.size() == 200)
            break;
    }
    return list;
}

double Backend::duplicateBytes() const {
    double total = 0;
    for (const Duplicates::Group &group : m_duplicates) {
        const auto left = std::count_if(group.ids.begin(), group.ids.end(), [this](quint32 id) { return has(int(id)); });
        total += double(group.length) * double(std::max<qsizetype>(0, left - 1));
    }
    return total;
}

// ---- Words and numbers

QString Backend::bytes(double value) const {
    // Powers of 1000, as drives are sold and file managers count.
    static const char *units[] = {"B", "KB", "MB", "GB", "TB", "PB"};
    int unit = 0;
    while (value >= 999.5 && unit < 5) {
        value /= 1000;
        ++unit;
    }
    return QLocale().toString(value, 'f', unit < 2 || value >= 99.95 ? 0 : 1) + ' ' + QLatin1String(units[unit]);
}

QString Backend::percent(double share) const {
    if (share > 0 && share < 0.01)
        return tr("under 1%");
    return tr("%1%").arg(QLocale().toString(qRound(share * 100)));
}

QString Backend::ago(double seconds) const {
    if (seconds <= 0)
        return tr("unknown");
    const qint64 days = (QDateTime::currentSecsSinceEpoch() - qint64(seconds)) / Day;
    if (days < 1) return tr("today");
    if (days < 60) return tr("%Ln days ago", "", int(days));
    if (days < 730) return tr("%Ln months ago", "", int(days / 30));
    return tr("%Ln years ago", "", int(std::min<qint64>(days / 365, INT_MAX)));
}

QColor Backend::categoryColor(int category, bool light) const {
    return Category::color(Category::Id(std::clamp(category, 0, int(Category::Other))), light);
}

void Backend::setState(const QString &state) {
    if (state == m_state)
        return;
    m_state = state;
    emit stateChanged();
}

void Backend::say(const QString &message, bool offerUndo) {
    m_message = message;
    m_offersUndo = offerUndo;
    emit messageChanged();
}
