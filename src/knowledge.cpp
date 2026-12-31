#include "knowledge.h"

#include <QHash>
#include <QSet>
#include <algorithm>
#include <queue>

namespace {

constexpr quint64 BigFile = 100'000'000;
constexpr qint64 Year = 365 * 24 * 3600;

QByteArray extensionOf(QByteArrayView name) {
    const qsizetype dot = name.lastIndexOf('.');
    return dot > 0 ? name.sliced(dot + 1).toByteArray().toLower() : QByteArray();
}

} // namespace

QByteArray Knowledge::insideHome(const QByteArray &path) const {
    // Scanning a whole drive meets other people's homes too, and old ones in backups.
    if (const qsizetype homes = path.lastIndexOf("/home/"); homes >= 0) {
        const qsizetype slash = path.indexOf('/', homes + 6);
        return slash < 0 ? QByteArray() : path.sliced(slash + 1);
    }
    return path.startsWith(m_home + '/') ? path.sliced(m_home.size() + 1) : QByteArray();
}

Knowledge::Kind Knowledge::kindOf(quint32 id) const {
    const Node &node = m_tree.node(id);
    const QByteArrayView name = m_tree.name(id);
    if (node.flags & Node::Snapshots)
        return Snapshots;
    if (!node.folder()) {
        if (node.flags & Node::Special)
            return None;
        static const QHash<QByteArray, Kind> files{
            {"qcow2", VmDisks}, {"vdi", VmDisks}, {"vmdk", VmDisks}, {"vhdx", VmDisks}, {"vhd", VmDisks},
            {"iso", DiskImages}, {"img", DiskImages}, {"dmg", DiskImages},
            {"gguf", AiModels}, {"safetensors", AiModels}, {"ckpt", AiModels}};
        // Tiny files with these endings are something else, and not worth listing.
        if (const Kind kind = files.value(extensionOf(name), None); kind != None && node.length >= 1'000'000)
            return kind;
        return m_tree.bytes(id) >= BigFile && node.modified && m_now - node.modified > Year ? OldBig : None;
    }

    // Names first, as nearly every folder is ruled out here.
    static const QSet<QByteArray> interesting{
        "node_modules", "target", ".venv", "venv", "env", ".git", "Trash", ".Trash", ".cache", "Steam", "steamapps",
        ".ollama", "ollama", ".lmstudio", "huggingface", "pkg", "log", "coredump", "docker", "containers", "flatpak", "app",
        ".npm", "registry", ".gradle", ".m2", "mod", "pnpm", ".pnpm-store", ".rustup", ".bun", ".nuget", ".next",
        ".turbo", "Downloads", "build", "_build", "out", ".snapshots"};
    if (!interesting.contains(name.toByteArray()) && !name.startsWith(".Trash-") && !name.startsWith("cmake-build")
        && !name.startsWith("build"))
        return None;
    const QByteArray path = m_tree.path(id);
    const QByteArray inside = insideHome(path);
    auto sibling = [&](const char *other) { return id != FileTree::Root && m_tree.child(node.parent, other); };

    if (name == "node_modules") return NodeModules;
    if (name == ".next" || name == ".turbo") return BuildOutput;
    if (name == "target") return sibling("Cargo.toml") || sibling("pom.xml") || m_tree.child(id, "CACHEDIR.TAG") ? BuildOutput : None;
    if (name.startsWith("build") || name.startsWith("cmake-build") || name == "_build" || name == "out")
        return m_tree.child(id, "CMakeCache.txt") || m_tree.child(id, "build.ninja") || m_tree.child(id, "meson-info")
                       || sibling("build.gradle") || sibling("build.gradle.kts") ? BuildOutput : None;
    if (name == ".venv" || name == "venv" || name == "env") return m_tree.child(id, "pyvenv.cfg") ? PythonEnv : None;
    if (name == ".git") return m_tree.child(id, "objects") ? GitHistory : None;
    if (name == ".Trash" || name.startsWith(".Trash-") || path.endsWith(".local/share/Trash")) return Trash;
    if (name == "steamapps" || path.endsWith(".local/share/Steam")) return Games;
    if (name == ".ollama" || name == ".lmstudio" || name == "huggingface" || path.endsWith("/var/lib/ollama")) return AiModels;
    if (path.endsWith("/var/cache/pacman/pkg")) return PackageCache;
    if (path.endsWith("/var/log")) return Logs;
    if (path.endsWith("/var/lib/systemd/coredump")) return CrashDumps;
    if (path.endsWith("/var/lib/docker") || path.endsWith("/var/lib/containers") || inside == ".local/share/containers") return Containers;
    if (path.endsWith("/var/lib/flatpak") || inside == ".local/share/flatpak" || inside == ".var/app") return Flatpak;
    if (inside == ".cache") return AppCache;
    if (inside == "Downloads") return Downloads;
    if (path.endsWith("/.cargo/registry") || path.endsWith("/go/pkg/mod") || path.endsWith(".local/share/pnpm")
        || (name.startsWith('.') && QSet<QByteArray>{".npm", ".gradle", ".m2", ".pnpm-store", ".rustup", ".bun", ".nuget"}.contains(name.toByteArray())))
        return DevCache;
    return None;
}

Knowledge::About Knowledge::about(Kind kind) {
    switch (kind) {
    case NodeModules:
        return {tr("JavaScript packages"), tr("Libraries a web project downloaded for itself. Every project keeps its own copy, so they add up. Installing the project again brings them back."), "npm install", Safe, true, "package"};
    case BuildOutput:
        return {tr("Build leftovers"), tr("Files a compiler made from source code. The next build makes them again, only slower the first time."), {}, Safe, true, "hammer"};
    case PythonEnv:
        return {tr("Python environments"), tr("A private copy of Python and its packages for one project. It can be made again from the project's list of requirements."), {}, Check, true, "package"};
    case GitHistory:
        return {tr("Git history"), tr("Every past version of a project. Removing it throws the history away, but Git can often pack it smaller."), "git gc", Keep, true, "branch"};
    case Trash:
        return {tr("Trash"), tr("Things you already deleted. They keep taking space until the trash is emptied in the file manager."), {}, Safe, true, "trash"};
    case AppCache:
        return {tr("App caches"), tr("Copies apps keep to be faster: web pages, thumbnails, downloads. Apps make them again when needed. Close an app before clearing its cache."), {}, Safe, true, "bolt"};
    case DevCache:
        return {tr("Developer downloads"), tr("Packages and toolchains that npm, Cargo, Go, Gradle and others keep for reuse. They are downloaded again when a project needs them."), {}, Check, true, "package"};
    case Games:
        return {tr("Games"), tr("Installed Steam games. Uninstall the ones you no longer play from Steam itself, so it knows they are gone."), {}, Check, true, "game"};
    case AiModels:
        return {tr("AI models"), tr("Downloaded model files, often many gigabytes each. Remove the ones you no longer run, and download them again if you change your mind."), {}, Check, true, "chip"};
    case PackageCache:
        return {tr("Installed package archives"), tr("Pacman keeps every package it downloads, old versions too. This command keeps only the newest few of each."), "sudo paccache -r", Safe, true, "package"};
    case Logs:
        return {tr("System logs"), tr("The system's diary. This command trims it to a sensible size without touching anything else."), "sudo journalctl --vacuum-size=200M", Safe, true, "document"};
    case CrashDumps:
        return {tr("Crash reports"), tr("Memory saved when programs crashed. Only useful for finding out why, and the system clears old ones itself in time."), {}, Safe, true, "alert"};
    case Containers:
        return {tr("Containers"), tr("Images and data from Docker or Podman. Clear unused ones with its own command, never by hand."), "docker system prune", Check, true, "package"};
    case Flatpak:
        return {tr("Flatpak apps"), tr("Apps installed through Flatpak, with the runtimes they share and their data. This command removes runtimes nothing uses."), "flatpak uninstall --unused", Check, true, "package"};
    case Snapshots:
        return {tr("System snapshots"), tr("Earlier states of the system, kept so an update can be undone. They share space with the live files, so their real size can't be told from a scan and isn't counted here."), "sudo snapper list", Keep, true, "clock"};
    case Downloads:
        return {tr("Downloads"), tr("Everything saved from the web. Usually full of installers and archives that were needed once."), {}, Check, true, "download"};
    case VmDisks:
        return {tr("Virtual machine disks"), tr("The whole drive of a virtual machine, in one file. Removing it deletes that machine and everything in it."), {}, Check, true, "disk"};
    case DiskImages:
        return {tr("Installer images"), tr("Images of discs or USB sticks, mostly used once to install a system. They can usually be downloaded again."), {}, Check, true, "disk"};
    case OldBig:
        return {tr("Big files untouched for a year"), tr("Large files nothing has changed in over a year. Good candidates for an external drive."), {}, Check, true, "clock"};
    default:
        return {};
    }
}

Knowledge::About Knowledge::describe(quint32 id) const {
    const Node &node = m_tree.node(id);
    const QByteArray path = m_tree.path(id);
    const QByteArray name = m_tree.name(id).toByteArray();
    auto plain = [](const QString &title, const QString &text, const char *icon = "folder") {
        About about;
        about.title = title;
        about.text = text;
        about.icon = QString::fromLatin1(icon);
        return about;
    };
    if (node.flags & Node::OtherDrive)
        return plain(tr("Another drive"), tr("Something else is connected at this folder, so it takes no space here. Scan it on its own to see inside."), "disk");
    if (const Kind kind = kindOf(id); kind != None && kind != OldBig)
        return about(kind);
    if (node.flags & Node::Unreadable)
        return plain(tr("Locked folder"), tr("Your user isn't allowed to look inside, so its size is unknown."), "lock");
    if (node.flags & Node::CountedOnce)
        return plain(tr("Counted elsewhere"), tr("The same data has another name on this drive. It takes space once, so it is counted once."), "copy");
    if (node.flags & Node::Special)
        return plain(tr("Link or device"), tr("Points to something else and takes almost no space itself."), "link");

    // The folder this one sits in may say it all: a cache's own folders are caches.
    for (quint32 up = id; up != FileTree::Root;) {
        up = m_tree.node(up).parent;
        const Kind kind = kindOf(up);
        if (kind == None || kind == Downloads)
            continue;
        About inside = about(kind);
        inside.text = tr("Part of: %1.").arg(inside.title) + ' ' + inside.text;
        return inside;
    }

    if (node.folder()) {
        if (path == m_home) return plain(tr("Your home folder"), tr("Your documents, settings and app data. Usually where the space goes."), "home");
        if (path == "/") return plain(tr("The whole system"), tr("The top of the drive: the system, its apps and every user's files."), "disk");
        const QByteArray inside = insideHome(path);
        if (path == "/usr" || path.startsWith("/usr/")) return plain(tr("Installed programs"), tr("Belongs to the system's packages. Remove apps with the package manager, never by hand."), "package");
        if (path == "/var" || path.startsWith("/var/")) return plain(tr("System data"), tr("Logs, caches and databases the system's services keep."), "database");
        if (path == "/home") return plain(tr("Everyone's home folders"), tr("One folder for each user of this computer."), "home");
        if (path == "/opt" || path.startsWith("/opt/")) return plain(tr("Large add-on apps"), tr("Apps installed outside the usual place, often big ones."), "package");
        if (path == "/etc" || path == "/boot") return plain(tr("System settings"), tr("Needed for the computer to start and run. Leave it alone."), "lock");
        if (inside.startsWith(".config")) return plain(tr("App settings"), tr("How your apps are set up. Some apps also keep data and caches here."), "settings");
        if (inside.startsWith(".local/share")) return plain(tr("App data"), tr("What your apps store: libraries, histories, saved games. Deleting it resets the app."), "database");
        if (node.files == 0) return plain(tr("Empty folder"), tr("There are no files inside."));
        return plain(tr("Folder"), tr("Mostly %1.").arg(Category::title(Category::Id(node.category)).toLower()));
    }

    static const char *icons[] = {"video", "archive", "code", "document", "image", "package", "music", "database", "file"};
    About file = plain(Category::title(Category::Id(node.category)), QString(), icons[node.category]);
    switch (node.category) {
    case Category::Video: file.text = tr("A video. These are the largest files most people have."); break;
    case Category::Archive: file.text = tr("A packed file. If it has been unpacked already, the archive may not be needed."); break;
    case Category::Code: file.text = tr("Source code, settings, or something a build made."); break;
    case Category::Document: file.text = tr("A document or a log."); break;
    case Category::Image: file.text = tr("A picture or a design file."); break;
    case Category::App: file.text = tr("Part of a program or a game. Remove it by uninstalling, not by hand."); break;
    case Category::Audio: file.text = tr("Music or a recording."); break;
    case Category::Data: file.text = tr("Data an app relies on. Find out which app before removing it."); break;
    default: file.text = tr("The name doesn't say what this is. Look at the folder it is in for a hint."); break;
    }
    if (kindOf(id) == OldBig)
        file.text += ' ' + tr("Nothing has changed it in over a year.");
    return file;
}

void Knowledge::collect(quint32 id, Kind inherited, std::vector<Finding> &found) const {
    const Node &node = m_tree.node(id);
    if (node.removed())
        return;
    const Kind own = kindOf(id);
    // A cache or Downloads folder is opened up, as an AI model or a disk image
    // inside is better told apart than called a cache.
    const bool container = own == AppCache || own == Downloads;
    const Kind kind = own == None || (own == OldBig && inherited != None) ? inherited : own;
    if (kind != None && !container) {
        found[kind].bytes += m_tree.bytes(id);
        found[kind].ids.push_back(id);
        return;
    }
    for (quint32 i = node.first; i < node.first + node.children; ++i)
        collect(i, container ? own : None, found);
}

std::vector<Knowledge::Finding> Knowledge::findings() const {
    std::vector<Finding> found(KindCount);
    collect(FileTree::Root, None, found);
    for (int kind = 0; kind < KindCount; ++kind) {
        found[kind].kind = Kind(kind);
        std::sort(found[kind].ids.begin(), found[kind].ids.end(),
                  [this](quint32 a, quint32 b) { return m_tree.bytes(a) > m_tree.bytes(b); });
    }
    found.erase(std::remove_if(found.begin(), found.end(), [](const Finding &f) { return f.bytes == 0 && f.kind != Snapshots; }), found.end());
    found.erase(std::remove_if(found.begin(), found.end(), [](const Finding &f) { return f.ids.empty(); }), found.end());
    std::sort(found.begin(), found.end(), [](const Finding &a, const Finding &b) { return a.bytes > b.bytes; });
    return found;
}

std::vector<quint32> Knowledge::hotSpots(size_t most) const {
    const quint64 total = m_tree.bytes(FileTree::Root);
    auto smaller = [this](quint32 a, quint32 b) { return m_tree.bytes(a) < m_tree.bytes(b); };
    std::priority_queue<quint32, std::vector<quint32>, decltype(smaller)> open(smaller);
    open.push(FileTree::Root);
    std::vector<quint32> spots;
    while (!open.empty() && spots.size() < most) {
        const quint32 id = open.top();
        open.pop();
        const quint64 bytes = m_tree.bytes(id);
        if (!bytes || bytes * 200 < total)
            break;
        // "Your home folder is full" explains nothing. Go on down while a few
        // folders inside account for it, and stop where the space spreads out.
        const Node &node = m_tree.node(id);
        if (node.folder() && (id == FileTree::Root || kindOf(id) == None || kindOf(id) == Downloads || kindOf(id) == AppCache)) {
            const std::vector<quint32> children = m_tree.children(id);
            quint64 top = 0;
            for (size_t i = 0; i < children.size() && i < 3; ++i)
                top += m_tree.bytes(children[i]);
            const bool few = children.size() && m_tree.bytes(children[0]) * 3 > bytes && top * 10 > bytes * 7;
            if (id == FileTree::Root || few || (bytes * 4 > total && top * 2 > bytes)) {
                for (quint32 child : children)
                    open.push(child);
                continue;
            }
        }
        spots.push_back(id);
    }
    return spots;
}

bool Knowledge::isProtected(const QByteArray &path, const QByteArray &home) {
    static const QSet<QByteArray> exact{"/", "/home", "/root", "/mnt", "/media", "/run", "/srv", "/tmp"};
    if (exact.contains(path) || path == home || home.startsWith(path + '/'))
        return true;
    for (const char *system : {"/usr", "/etc", "/var", "/boot", "/bin", "/sbin", "/lib", "/lib64", "/opt", "/proc", "/sys", "/dev", "/efi", "/nix"})
        if (path == system || path.startsWith(QByteArray(system) + '/'))
            return true;
    for (const char *own : {".config", ".local", ".local/share", ".local/state", ".local/bin", ".ssh", ".gnupg", ".local/share/Trash", ".cache"})
        if (path == home + '/' + own)
            return true;
    return false;
}
