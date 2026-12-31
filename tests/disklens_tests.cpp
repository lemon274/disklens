#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocalServer>
#include <QLocalSocket>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickItem>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QRegularExpression>
#include <QTemporaryDir>
#include <QtTest>
#include <sys/stat.h>
#include <unistd.h>

#include "backend.h"
#include "icons.h"
#include "spacemap.h"
#include "theme.h"
#include "translator.h"

namespace {

bool write(const QString &path, const QByteArray &contents) {
    QFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(contents) == contents.size();
}

int lines(const QString &path) {
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll().count('\n') : 0;
}

// The window's item with this objectName. What a Repeater, ListView or Loader
// makes isn't a QObject child of the window, so findChild never finds it; walk
// the items instead. Popups aren't items: find those with findChild.
QQuickItem *item(QQuickItem *from, const QString &name) {
    for (auto *child : from->childItems()) {
        if (child->objectName() == name)
            return child;
        if (auto *found = item(child, name))
            return found;
    }
    return nullptr;
}

// A hyprctl that answers with response.json beside it and counts its calls.
QString fakeHyprctl(const QString &directory) {
    const QString command = directory + "/hyprctl";
    write(command, "#!/bin/bash\necho >> '" + directory.toUtf8() + "/calls'\ncat '" + directory.toUtf8()
                       + "/response.json'\n");
    QFile::setPermissions(command, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
    return command;
}

QJsonObject readCatalog(const QString &path) {
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(file.readAll()).object() : QJsonObject();
}

// The placeholders in a text, sorted: %1 to %99, and the count (%n, %Ln).
QStringList placeholders(const QString &text) {
    static const QRegularExpression placeholder("%L?(?:[1-9][0-9]?|n)");
    QStringList found;
    for (auto it = placeholder.globalMatch(text); it.hasNext();)
        found << it.next().captured();
    found.sort();
    return found;
}

// Every text the sources hand to qsTr() or tr(), and whether a call passes it
// a count. It walks the code a token at a time, so a string never hides a
// comment or the other way round, C++'s adjacent literals join, and QML's
// single quotes count. A text that isn't a literal can't be in a catalog.
QMap<QString, bool> translatables(const QString &folder, QStringList *problems) {
    QMap<QString, bool> found;
    for (const QFileInfo &info : QDir(folder).entryInfoList({"*.qml", "*.js", "*.cpp", "*.h"}, QDir::Files)) {
        QFile file(info.filePath());
        if (!file.open(QIODevice::ReadOnly))
            continue;
        const QString code = QString::fromUtf8(file.readAll());
        qsizetype i = 0;
        auto literal = [&](QString *text) {
            const QChar quote = code[i++];
            for (; i < code.size() && code[i] != quote; ++i) {
                if (code[i] == '\\' && i + 1 < code.size()) {
                    const QChar escaped = code[++i];
                    const int digits = escaped == 'u' ? 4 : escaped == 'x' ? 2 : 0;
                    bool hex = false;
                    const ushort unit = code.mid(i + 1, digits).toUShort(&hex, 16);
                    if (digits && hex) {
                        *text += QChar(unit);
                        i += digits;
                    } else {
                        *text += escaped == 'n' ? QChar('\n') : escaped == 't' ? QChar('\t') : escaped;
                    }
                } else {
                    *text += code[i];
                }
            }
            ++i;
        };
        auto skipSpace = [&] {
            while (i < code.size() && code[i].isSpace())
                ++i;
        };
        while (i < code.size()) {
            const QChar c = code[i];
            if (code.mid(i, 2) == "//") {
                i = code.indexOf('\n', i);
                if (i < 0)
                    break;
            } else if (code.mid(i, 2) == "/*") {
                i = code.indexOf("*/", i + 2);
                if (i < 0)
                    break;
                i += 2;
            } else if (c == '"' || c == '\'') {
                QString skipped;
                literal(&skipped);
            } else if (c.isLetter() || c == '_') {
                const qsizetype start = i;
                while (i < code.size() && (code[i].isLetterOrNumber() || code[i] == '_'))
                    ++i;
                const QString word = code.mid(start, i - start);
                skipSpace();
                if ((word != "qsTr" && word != "tr") || i >= code.size() || code[i] != '(')
                    continue;
                ++i;
                skipSpace();
                if (i >= code.size() || (code[i] != '"' && code[i] != '\'')) {
                    *problems << info.fileName() + ": not a literal: " + code.mid(start, 40);
                    continue;
                }
                QString text;
                do {
                    literal(&text);
                    skipSpace();
                } while (i < code.size() && code[i] == '"');
                // The arguments after the text, to the call's closing parenthesis.
                int depth = 0, commas = 0;
                while (i < code.size()) {
                    const QChar d = code[i];
                    if (d == '"' || d == '\'') {
                        QString skipped;
                        literal(&skipped);
                        continue;
                    }
                    if (d == '(' || d == '[' || d == '{')
                        ++depth;
                    else if ((d == ')' || d == ']' || d == '}') && depth-- == 0)
                        break;
                    else if (d == ',' && depth == 0)
                        ++commas;
                    ++i;
                }
                found[text] = found.value(text) || commas >= 2;
            } else {
                ++i;
            }
        }
    }
    return found;
}

// A folder of its own for each test, inside the project's test area: nothing
// here looks at or touches anything else on the disk.
QString testArea() { return QFileInfo(QFINDTESTDATA("../testarea/make.py")).absolutePath() + "/tmp-XXXXXX"; }

bool hole(const QString &path, qint64 size, qint64 days = 1) {
    QFile file(path);
    return QDir().mkpath(QFileInfo(path).path()) && file.open(QIODevice::WriteOnly) && file.resize(size)
           && file.setFileTime(QDateTime::currentDateTime().addDays(-days), QFileDevice::FileModificationTime);
}

// A desktop that writes down what it was asked, and trashes into its own folder.
class FakeDesktop : public Desktop {
public:
    explicit FakeDesktop(const QString &home) : m_home(QFile::encodeName(home)) {}

    QByteArray home() const override { return m_home; }
    QList<Drive> drives() const override { return pretend; }
    void reveal(const QByteArray &path, bool folder) override { asked << (folder ? "folder " : "item ") + QString::fromUtf8(path); }
    void open(const QByteArray &path) override { asked << "open " + QString::fromUtf8(path); }
    void terminal(const QByteArray &path) override { asked << "terminal " + QString::fromUtf8(path); }
    void copy(const QString &text) override { asked << "copy " + text; }
    void pickFolder(const QString &) override { asked << "pick"; }
    QString trash(const QByteArray &path, QString *error) override {
        const QString to = bin.filePath(QFileInfo(QString::fromUtf8(path)).fileName());
        if (QFile::rename(QString::fromUtf8(path), to))
            return to;
        *error = "no";
        return {};
    }

    QStringList asked;
    QList<Drive> pretend;
    QTemporaryDir bin{testArea()};

private:
    QByteArray m_home;
};

int find(Backend &backend, const QString &path) {
    for (quint32 i = 0; i < backend.tree()->size(); ++i)
        if (backend.tree()->displayPath(i) == path)
            return int(i);
    return -1;
}

bool scan(Backend &backend, const QString &path) {
    backend.scan(path);
    return QTest::qWaitFor([&] { return backend.state() == "ready"; }, 10000);
}

} // namespace

class DiskLensTests : public QObject {
    Q_OBJECT

private slots:
    void initTestCase() { QQuickStyle::setStyle("Material"); }

    void scanAddsUp() {
        QTemporaryDir disk(testArea());
        QVERIFY(hole(disk.filePath("a/one.mp4"), 3'000'000));
        QVERIFY(hole(disk.filePath("a/b/two.iso"), 2'000'000));
        QVERIFY(hole(disk.filePath("three.txt"), 500));
        // A second name for the same file, and a link out of the folder.
        QCOMPARE(link(qPrintable(disk.filePath("a/one.mp4")), qPrintable(disk.filePath("again.mp4"))), 0);
        QCOMPARE(symlink("/", qPrintable(disk.filePath("out"))), 0);

        FakeDesktop desktop(disk.path());
        Backend backend(&desktop);
        backend.setMeasuresLength(true);
        QVERIFY(scan(backend, disk.path()));
        const auto tree = backend.tree();
        // The link counts as the name it is, not as what it points to.
        QCOMPARE(tree->bytes(0), quint64(5'000'500 + 1));
        QCOMPARE(tree->node(0).files, 5u);
        QCOMPARE(tree->bytes(quint32(find(backend, disk.filePath("a/b")))), quint64(2'000'000));
        QCOMPARE(tree->node(quint32(find(backend, disk.filePath("out")))).children, 0u);
        // Holes take no space.
        backend.setMeasuresLength(false);
        QVERIFY(tree->bytes(0) < 1'000'000);
    }

    void scanReportsLockedFolders() {
        QTemporaryDir disk(testArea());
        QVERIFY(QDir(disk.path()).mkpath("locked"));
        QCOMPARE(chmod(qPrintable(disk.filePath("locked")), 0), 0);
        FakeDesktop desktop(disk.path());
        Backend backend(&desktop);
        QVERIFY(scan(backend, disk.path()));
        const bool root = geteuid() == 0; // Root can read everything.
        QCOMPARE(backend.summary().value("locked").toInt(), root ? 0 : 1);
        chmod(qPrintable(disk.filePath("locked")), 0700);
    }

    void scanStopsAndRefuses() {
        QTemporaryDir disk(testArea());
        FakeDesktop desktop(disk.path());
        Backend backend(&desktop);
        backend.scan(disk.filePath("missing"));
        QCOMPARE(backend.state(), QString("start"));
        QVERIFY(backend.message().contains("missing"));
        backend.scan(disk.path());
        backend.stop();
        QTest::qWait(50);
        QCOMPARE(backend.state(), QString("start"));
        QVERIFY(!backend.tree());
    }

    void readsTheMountTable() {
        const auto mounts = Scanner::readMounts("22 1 0:21 /@ / rw shared:1 - btrfs /dev/sda2 rw,subvol=/@\n"
                                                "30 22 0:21 /@home /home rw - btrfs /dev/sda2 rw\n"
                                                "41 22 8:17 / /mnt/My\\040Disk rw - ext4 /dev/sdb1 rw\n"
                                                "nonsense\n");
        QCOMPARE(mounts.size(), 3);
        QCOMPARE(mounts.value("/home"), QByteArray("/dev/sda2"));
        QCOMPARE(mounts.value("/mnt/My Disk"), QByteArray("/dev/sdb1"));
    }

    void categoriesComeFromTheName() {
        QCOMPARE(Category::of("Film.MKV"), Category::Video);
        QCOMPARE(Category::of("libcuda.so.590.1"), Category::App);
        QCOMPARE(Category::of("backup.tar.zst"), Category::Archive);
        QCOMPARE(Category::of(".bashrc"), Category::Other);
        QCOMPARE(Category::of("README"), Category::Other);
    }

    void knowsTheUsualSuspects() {
        QTemporaryDir disk(testArea());
        const QString home = disk.filePath("home/alex");
        QVERIFY(hole(home + "/site/node_modules/a/index.js", 5'000'000));
        QVERIFY(hole(home + "/rust/Cargo.toml", 100));
        QVERIFY(hole(home + "/rust/target/debug/app", 7'000'000));
        QVERIFY(hole(home + "/shooting/target/score.txt", 9'000'000)); // Not a build.
        QVERIFY(hole(home + "/.cache/app/data", 3'000'000));
        QVERIFY(hole(home + "/.cache/huggingface/m.safetensors", 4'000'000));
        QVERIFY(hole(home + "/old.bin", 200'000'000, 800));
        FakeDesktop desktop(home);
        Backend backend(&desktop);
        backend.setMeasuresLength(true);
        QVERIFY(scan(backend, disk.path()));
        QMap<QString, double> found;
        for (const QVariant &finding : backend.findings())
            found[finding.toMap().value("title").toString()] = finding.toMap().value("bytes").toDouble();
        const QMap<QString, double> wanted{{"JavaScript packages", 5e6}, {"Build leftovers", 7e6}, {"App caches", 3e6},
                                           {"AI models", 4e6}, {"Big files untouched for a year", 2e8}};
        QCOMPARE(found, wanted);
    }

    void protectsWhatMattersMost() {
        for (const char *path : {"/", "/home", "/home/alex", "/usr/lib/x", "/etc", "/var/log", "/home/alex/.config", "/home/alex/.ssh"})
            QVERIFY2(Knowledge::isProtected(path, "/home/alex"), path);
        for (const char *path : {"/home/alex/Downloads", "/home/alex/.cache/app", "/mnt/disk/film.mkv", "/usrlocal"})
            QVERIFY2(!Knowledge::isProtected(path, "/home/alex"), path);
    }

    void movesAroundAndActs() {
        QTemporaryDir disk(testArea());
        QVERIFY(hole(disk.filePath("a/b/two.iso"), 2'000'000));
        QVERIFY(hole(disk.filePath("a/one.mp4"), 3'000'000));
        FakeDesktop desktop(disk.path());
        Backend backend(&desktop);
        backend.setMeasuresLength(true);
        QVERIFY(scan(backend, disk.path()));
        const int a = find(backend, disk.filePath("a")), b = find(backend, disk.filePath("a/b")), iso = find(backend, disk.filePath("a/b/two.iso"));
        backend.locate(iso);
        QCOMPARE(backend.currentId(), b);
        QCOMPARE(backend.selectedId(), iso);
        QCOMPARE(backend.crumbs().size(), 3);
        backend.up();
        QCOMPARE(backend.currentId(), a);
        QCOMPARE(backend.selectedId(), b);
        QCOMPARE(backend.contents()->idAt(0), find(backend, disk.filePath("a/one.mp4")));

        backend.reveal(iso);
        backend.reveal(b);
        backend.openTerminal(iso);
        QCOMPARE(desktop.asked, (QStringList{"item " + disk.filePath("a/b/two.iso"), "folder " + disk.filePath("a/b"), "terminal " + disk.filePath("a/b")}));

        // A rescan comes back to the same folder.
        backend.scan(disk.path());
        QTRY_COMPARE(backend.state(), QString("ready"));
        QCOMPARE(backend.brief(backend.currentId()).value("path").toString(), disk.filePath("a"));
    }

    void filtersFiles() {
        QTemporaryDir disk(testArea());
        QVERIFY(hole(disk.filePath("Films/old film.mp4"), 3'000'000, 900));
        QVERIFY(hole(disk.filePath("Films/new.mp4"), 2'000'000, 2));
        QVERIFY(hole(disk.filePath("song.flac"), 1'000'000, 2));
        FakeDesktop desktop(disk.path());
        Backend backend(&desktop);
        backend.setMeasuresLength(true);
        QVERIFY(scan(backend, disk.path()));
        QCOMPARE(backend.resultCount(), 3);
        backend.setCategory(Category::Video);
        QCOMPARE(backend.resultCount(), 2);
        backend.setAge(3);
        QCOMPARE(backend.resultCount(), 1);
        QCOMPARE(backend.resultBytes(), 3e6);
        backend.clearFilters();
        // A name finds folders too, whatever its capitals.
        backend.setQuery("FILM");
        QTRY_COMPARE(backend.resultCount(), 2);
    }

    void trashesAndPutsBack() {
        QTemporaryDir disk(testArea());
        QVERIFY(hole(disk.filePath("a/big.iso"), 2'000'000));
        QVERIFY(hole(disk.filePath("a/small.txt"), 1000));
        FakeDesktop desktop(disk.filePath("home"));
        Backend backend(&desktop);
        backend.setMeasuresLength(true);
        QVERIFY(scan(backend, disk.path()));
        const int big = find(backend, disk.filePath("a/big.iso")), small = find(backend, disk.filePath("a/small.txt"));
        QVERIFY(!backend.trashProblem(0).isEmpty());

        backend.trash(big);
        QVERIFY(!QFile::exists(disk.filePath("a/big.iso")));
        QCOMPARE(backend.summary().value("bytes").toDouble(), 1000.0);
        QVERIFY(backend.offersUndo());
        QCOMPARE(backend.brief(big), QVariantMap());

        // Something new in its place is never written over.
        QVERIFY(hole(disk.filePath("a/big.iso"), 5));
        backend.undoTrash();
        QCOMPARE(QFileInfo(disk.filePath("a/big.iso")).size(), 5);
        QVERIFY(QFile::remove(disk.filePath("a/big.iso")));
        backend.undoTrash();
        QCOMPARE(QFileInfo(disk.filePath("a/big.iso")).size(), 2'000'000);
        QCOMPARE(backend.summary().value("bytes").toDouble(), 2'001'000.0);

        // One that changed since the scan isn't the one that was shown.
        QVERIFY(hole(disk.filePath("a/small.txt"), 2000));
        backend.trash(small);
        QVERIFY(QFile::exists(disk.filePath("a/small.txt")));
        QVERIFY(backend.message().contains("changed"));
    }

    void usesTheRealTrashFormat() {
        // The real desktop, with a home folder of its own.
        QTemporaryDir home(testArea());
        const QByteArray oldHome = qgetenv("HOME"), oldData = qgetenv("XDG_DATA_HOME");
        qputenv("HOME", QFile::encodeName(home.path()));
        qputenv("XDG_DATA_HOME", QFile::encodeName(home.filePath("data")));
        QVERIFY(hole(home.filePath("folder/file.bin"), 10) && QDir(home.path()).mkpath("data"));
        Desktop desktop;
        QString error;
        const QByteArray path = QFile::encodeName(home.filePath("folder"));
        const QString inTrash = desktop.trash(path, &error);
        const bool there = QFile::exists(inTrash + "/file.bin"), info = QFile::exists(home.filePath("data/Trash/info/folder.trashinfo"));
        const bool back = desktop.untrash(inTrash, path, &error);
        qputenv("HOME", oldHome);
        oldData.isNull() ? qunsetenv("XDG_DATA_HOME") : qputenv("XDG_DATA_HOME", oldData);
        QVERIFY2(inTrash.startsWith(home.path()), qPrintable(inTrash + error));
        QVERIFY(there && info && back);
        QVERIFY(QFile::exists(home.filePath("folder/file.bin")));
        QVERIFY(!QFile::exists(home.filePath("data/Trash/info/folder.trashinfo")));
    }

    void findsRealCopiesOnly() {
        QTemporaryDir disk(testArea());
        QByteArray content(1'500'000, 'x');
        QVERIFY(write(disk.filePath("a.bin"), content) && write(disk.filePath("b.bin"), content));
        content[700'000] = 'y'; // The same size and ends.
        QVERIFY(write(disk.filePath("c.bin"), content));
        QCOMPARE(link(qPrintable(disk.filePath("a.bin")), qPrintable(disk.filePath("hard.bin"))), 0);
        FakeDesktop desktop(disk.filePath("home"));
        Backend backend(&desktop);
        QVERIFY(scan(backend, disk.path()));
        backend.findDuplicates();
        QTRY_COMPARE(backend.duplicateState(), QString("done"));
        QCOMPARE(backend.duplicates().size(), 1);
        const QVariantList copies = backend.duplicates().first().toMap().value("copies").toList();
        QCOMPARE(copies.size(), 2);
        QCOMPARE(backend.duplicateBytes(), 1.5e6);
        backend.trash(copies.first().toMap().value("nodeId").toInt());
        QCOMPARE(backend.duplicates().size(), 0);
    }

    void themeFallsBack() {
        QTemporaryDir dir;
        Theme theme(dir.path());
        QCOMPARE(theme.accent(), QColor("#FFD60A"));
        QCOMPARE(theme.accentForeground(), QColor("black"));
        QVERIFY(!theme.light());
        QCOMPARE(theme.radius(), 0);
    }

    void themeReadsThePalette() {
        QTemporaryDir dir;
        QVERIFY(QDir(dir.path()).mkpath("theme"));
        QVERIFY(write(dir.path() + "/theme/colors.toml", "mode = \"light\"\n"
                                                         "theme_type = \"dark\"\n"
                                                         "accent = \"#112233\"\n"
                                                         "bg = #fafafa # paper\n"
                                                         "foreground = '#202020'\n"
                                                         "color1 = \"#aa0000\"\n"));

        Theme theme(dir.path());
        QCOMPARE(theme.accent(), QColor("#112233"));
        QCOMPARE(theme.accentForeground(), QColor("white"));
        QCOMPARE(theme.background(), QColor("#fafafa"));
        QCOMPARE(theme.foreground(), QColor("#202020"));
        QCOMPARE(theme.colors().value("red").value<QColor>(), QColor("#aa0000"));
        QVERIFY(theme.light());
    }

    void themeAsksHyprlandAgainOnlyWhenItReloads() {
        // The fake Hyprland lives outside the theme directory, whose changes
        // the Theme also follows.
        QTemporaryDir dir, hypr;
        const QString command = fakeHyprctl(hypr.path());
        QVERIFY(write(hypr.filePath("response.json"), "{\"int\":4}"));
        QLocalServer events;
        QVERIFY(events.listen(hypr.filePath("events.sock")));

        // Once on start, and once more when the event socket connects.
        Theme theme(dir.path(), nullptr, command, events.fullServerName());
        QTRY_VERIFY(events.hasPendingConnections());
        QLocalSocket *hyprland = events.nextPendingConnection();
        QTRY_COMPARE(lines(hypr.filePath("calls")), 2);
        QTRY_COMPARE(theme.radius(), 4);

        QVERIFY(write(hypr.filePath("response.json"), "{\"int\":10}"));
        QTest::qWait(300);
        QCOMPARE(lines(hypr.filePath("calls")), 2);
        // Events arrive in pieces; only a whole configreloaded line counts.
        hyprland->write("activewindow>>kitty,~\nconfigrel");
        hyprland->flush();
        QTest::qWait(100);
        QCOMPARE(lines(hypr.filePath("calls")), 2);
        hyprland->write("oaded>>\n");
        QTRY_COMPARE(theme.radius(), 10);
        QCOMPARE(lines(hypr.filePath("calls")), 3);
    }

    void themeReachesHyprlandOnceItListens() {
        QTemporaryDir dir, hypr;
        const QString command = fakeHyprctl(hypr.path());
        QVERIFY(write(hypr.filePath("response.json"), "{\"int\":4}"));
        Theme theme(dir.path(), nullptr, command, hypr.filePath("events.sock"));
        QTRY_COMPARE(theme.radius(), 4);

        QVERIFY(write(hypr.filePath("response.json"), "{\"int\":8}"));
        QLocalServer events;
        QVERIFY(events.listen(hypr.filePath("events.sock")));
        QTRY_VERIFY_WITH_TIMEOUT(events.hasPendingConnections(), 5000);
        QTRY_COMPARE(theme.radius(), 8);
    }

    void translatorFallsBackToEnglish() {
        QTemporaryDir dir;
        Translator translator(dir.path() + "/language", dir.path());
        QCOMPARE(translator.language(), QString("en"));
        QVERIFY(translator.translate("Main", "Save").isNull());
    }

    void translatorFollowsTheLanguageFile() {
        QTemporaryDir dir;
        QVERIFY(write(dir.path() + "/language", "pt-BR\n"));
        QVERIFY(write(dir.path() + "/pt.json", R"({"Save": "Guardar", "Open": "Abrir"})"));
        QVERIFY(write(dir.path() + "/pt-BR.json", R"({"Save": "Salvar"})"));

        Translator translator(dir.path() + "/language", dir.path());
        QCOMPARE(translator.language(), QString("pt-BR"));
        QCOMPARE(translator.translate("Main", "Save"), QString("Salvar"));
        QCOMPARE(translator.translate("Main", "Open"), QString("Abrir"));
        QVERIFY(translator.translate("Main", "Quit").isNull());
    }

    void translatorSeesAFirstPick() {
        // Before the first pick there is no ~/.config/omarchy to watch.
        QTemporaryDir dir;
        QVERIFY(write(dir.path() + "/da.json", R"({"Save": "Gem"})"));
        Translator translator(dir.path() + "/omarchy/language", dir.path());
        QVERIFY(QDir(dir.path()).mkpath("omarchy"));
        QVERIFY(write(dir.path() + "/omarchy/language", "da\n"));
        QTRY_COMPARE(translator.translate("Main", "Save"), QString("Gem"));
    }

    void translatorPicksPluralForms() {
        QTemporaryDir dir;
        QVERIFY(write(dir.path() + "/language", "ru\n"));
        QVERIFY(write(dir.path() + "/en.json", R"({"%n clips": {"one": "%n clip", "other": "%n clips"},
                                                   "%n files": {"one": "%n file", "other": "%n files"}})"));
        QVERIFY(write(dir.path() + "/ru.json", R"({"%n clips": {"one": "%n клип", "few": "%n клипа", "many": "%n клипов", "other": "%n клипа"}})"));

        Translator translator(dir.path() + "/language", dir.path());
        QCOMPARE(translator.translate("Main", "%n clips", nullptr, 21), QString("%n клип"));
        QCOMPARE(translator.translate("Main", "%n clips", nullptr, 22), QString("%n клипа"));
        QCOMPARE(translator.translate("Main", "%n clips", nullptr, 25), QString("%n клипов"));
        // An untranslated counted string falls back to English, with English rules.
        QCOMPARE(translator.translate("Main", "%n files", nullptr, 21), QString("%n files"));
    }

    void englishCatalogListsEveryString() {
        // en.json is what translators work from: every text the sources
        // translate is in it, as itself or, when counted, as its English
        // plural forms, and nothing else is.
        const QString sources = QFileInfo(QFINDTESTDATA("../src/Main.qml")).absolutePath();
        QStringList problems;
        const QMap<QString, bool> used = translatables(sources, &problems);
        const QJsonObject english = readCatalog(sources + "/i18n/en.json");
        for (auto it = used.begin(); it != used.end(); ++it) {
            const QJsonValue value = english.value(it.key());
            if (value.isUndefined())
                problems << "missing from en.json: " + it.key();
            else if (it.value() && (value.toObject().keys() != QStringList{"one", "other"}
                                    || value.toObject().value("other").toString() != it.key()))
                problems << "counted, so needs its one and other forms: " + it.key();
            else if (!it.value() && value.toString() != it.key())
                problems << "should be itself: " + it.key();
        }
        for (const QString &key : english.keys())
            if (!used.contains(key))
                problems << "in en.json but no source translates it: " + key;
        QVERIFY2(problems.isEmpty(), qPrintable(problems.join('\n')));
    }

    void catalogsMatchTheEnglishOne() {
        // A catalog may lack a string (it shows in English meanwhile), but what
        // it has translates something in en.json, with the same placeholders,
        // and a counted string has every form its language uses.
        const QString folder = QFileInfo(QFINDTESTDATA("../src/i18n/en.json")).absolutePath();
        const QJsonObject english = readCatalog(folder + "/en.json");
        QStringList problems;
        for (const QFileInfo &file : QDir(folder).entryInfoList({"*.json"}, QDir::Files)) {
            const QString code = file.completeBaseName();
            const QJsonObject catalog = readCatalog(file.filePath());
            if (catalog.isEmpty())
                problems << code + ": not a JSON object, or empty";
            // Some languages reach a form only at a million ("many" in French).
            QSet<QString> categories{"other", Translator::pluralCategory(code, 1000000)};
            for (long long n = 0; n <= 1000; ++n)
                categories << Translator::pluralCategory(code, n);
            for (auto it = catalog.begin(); it != catalog.end(); ++it) {
                const QString where = code + ": " + it.key() + ": ";
                const QJsonValue source = english.value(it.key());
                if (source.isUndefined()) {
                    problems << where + "not in en.json";
                } else if (source.isString()) {
                    if (!it.value().isString() || it.value().toString().isEmpty())
                        problems << where + "needs a translation";
                    else if (placeholders(it.value().toString()) != placeholders(it.key()))
                        problems << where + "has other placeholders than the English";
                } else {
                    const QJsonObject forms = it.value().toObject();
                    const QStringList wanted = placeholders(source.toObject().value("other").toString());
                    for (const QString &category : categories)
                        if (forms.value(category).toString().isEmpty())
                            problems << where + "needs its " + category + " form";
                    // A form other than "other" may say its number in words.
                    for (auto form = forms.begin(); form != forms.end(); ++form) {
                        const QStringList has = placeholders(form.value().toString());
                        QStringList needed = wanted;
                        if (form.key() != "other")
                            needed.removeIf([&](const QString &p) { return p.endsWith('n') && !has.contains(p); });
                        if (has != needed)
                            problems << where + form.key() + " has other placeholders than the English";
                    }
                }
            }
        }
        QVERIFY2(problems.isEmpty(), qPrintable(problems.join('\n')));
    }

    void windowWorksFromTheKeyboard() {
        // A temp language and theme, so the test never depends on the desktop's.
        // DISKLENS_SHOTS=<folder> saves a picture of each view, in the theme at
        // DISKLENS_SHOTS_THEME when that is set.
        QTemporaryDir dir, disk(testArea());
        QProcess::execute("python3", {QFINDTESTDATA("../testarea/make.py"), disk.path() + "/disk"});
        const QString root = disk.path() + "/disk";
        QVERIFY(QFile::exists(root + "/home/alex"));

        Translator translator(dir.path() + "/language");
        QCoreApplication::installTranslator(&translator);
        Theme theme(qEnvironmentVariable("DISKLENS_SHOTS_THEME", dir.path()));
        FakeDesktop desktop(root + "/home/alex");
        desktop.pretend = {{"System drive", QFile::encodeName(root), "/dev/nvme0n1p2", "btrfs", 512'000'000'000, 38'600'000'000, 473'400'000'000},
                           {"Archive", "/run/media/alex/Archive", "/dev/sda1", "ext4", 2'000'000'000'000, 1'240'000'000'000, 760'000'000'000}};
        Backend backend(&desktop);
        backend.setMeasuresLength(true);

        qmlRegisterType<SpaceMap>("DiskLens", 1, 0, "SpaceMap");
        QQmlApplicationEngine engine;
        engine.addImageProvider("icon", new Icons);
        QStringList warnings;
        connect(&engine, &QQmlEngine::warnings, this, [&](const QList<QQmlError> &errors) {
            for (const auto &error : errors)
                warnings << error.toString();
        });
        engine.rootContext()->setContextProperty("translator", &translator);
        engine.rootContext()->setContextProperty("theme", &theme);
        engine.rootContext()->setContextProperty("backend", &backend);
        engine.load(QUrl("qrc:/Main.qml"));
        QVERIFY(!engine.rootObjects().isEmpty());
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window);
        QVERIFY(QTest::qWaitForWindowExposed(window));
        window->requestActivate();
        QVERIFY(QTest::qWaitForWindowActive(window));
        const QString shots = qEnvironmentVariable("DISKLENS_SHOTS");
        auto shoot = [&](const QString &name) {
            if (shots.isEmpty())
                return;
            QTest::qWait(500);
            window->grabWindow().save(shots + '/' + name + ".png");
        };
        auto click = [&](const char *name) {
            auto *target = item(window->contentItem(), name);
            QVERIFY2(target, name);
            QTest::mouseClick(window, Qt::LeftButton, {}, target->mapToScene(QPointF(target->width() / 2, target->height() / 2)).toPoint());
        };

        // Nothing is scanned before something is picked.
        QCOMPARE(backend.state(), QString("start"));
        shoot("1-start");
        click("drive");
        QTRY_COMPARE(backend.state(), QString("ready"));
        QTRY_VERIFY(item(window->contentItem(), "headline")->property("text").toString().contains("places hold"));
        shoot("2-why");
        auto *why = item(window->contentItem(), "whyPage");
        why->setProperty("contentY", 720);
        shoot("2-why-more");
        why->setProperty("contentY", 0);

        // The map: into the biggest folder, back up, and what the arrows pick.
        QTest::keyClick(window, Qt::Key_2);
        auto *map = qobject_cast<SpaceMap *>(item(window->contentItem(), "map"));
        QVERIFY(map);
        QTRY_VERIFY(map->width() > 100);
        QTest::keyClick(window, Qt::Key_Down);
        const int home = backend.contents()->idAt(0);
        QCOMPARE(backend.selectedId(), home);
        QTest::keyClick(window, Qt::Key_Return);
        QCOMPARE(backend.currentId(), home);
        QTest::keyClick(window, Qt::Key_Left);
        QCOMPARE(backend.currentId(), 0);
        QCOMPARE(backend.selectedId(), home);

        // Pointing at a tile picks what is under the pointer.
        const int film = find(backend, root + "/home/alex/Videos/Wedding, full day.mkv");
        QVERIFY(film > 0);
        const QPointF at = map->centerOf(film);
        QVERIFY(at.x() > 0);
        QTest::mouseMove(window, map->mapToScene(at).toPoint());
        QTest::mouseClick(window, Qt::LeftButton, {}, map->mapToScene(at).toPoint());
        QCOMPARE(backend.selectedId(), film);
        QCOMPARE(item(window->contentItem(), "detailsName")->property("text").toString(), QString("Wedding, full day.mkv"));
        shoot("3-map");
        QTest::keyClick(window, Qt::Key_Space);
        QCOMPARE(desktop.asked.last(), "item " + root + "/home/alex/Videos/Wedding, full day.mkv");
        click("reveal");
        QCOMPARE(desktop.asked.size(), 2);

        QTest::keyClick(window, Qt::Key_V);
        const QPointF arc = map->centerOf(find(backend, root + "/home"));
        QCOMPARE(map->nodeAt(arc.x(), arc.y()), find(backend, root + "/home"));
        shoot("4-rings");
        QTest::keyClick(window, Qt::Key_V);

        // Typing searches, and its letters aren't taken for shortcuts.
        QTest::keyClick(window, Qt::Key_Slash);
        for (const char letter : QByteArray("tracq"))
            QTest::keyClick(window, letter);
        QTest::keyClick(window, Qt::Key_Backspace);
        QCOMPARE(backend.query(), QString("trac"));
        QTRY_COMPARE(backend.resultCount(), 120);
        shoot("5-files");
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_COMPARE(backend.query(), QString());

        QTest::keyClick(window, Qt::Key_4);
        QTest::qWait(50);
        shoot("6-duplicates-intro");
        click("findDuplicates");
        QTRY_COMPARE(backend.duplicateState(), QString("done"));
        QCOMPARE(backend.duplicates().size(), 2);
        shoot("7-duplicates");

        // Trashing asks first, and Ctrl+Z takes it back.
        QTest::keyClick(window, Qt::Key_2);
        backend.locate(film);
        auto *confirm = window->findChild<QObject *>("confirm");
        QTest::keyClick(window, Qt::Key_Delete);
        QTRY_VERIFY(confirm->property("opened").toBool());
        shoot("8-confirm");
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(!confirm->property("visible").toBool());
        QVERIFY(QFile::exists(root + "/home/alex/Videos/Wedding, full day.mkv"));
        QTest::keyClick(window, Qt::Key_Delete);
        QTRY_VERIFY(confirm->property("opened").toBool());
        QTest::keyClick(window, Qt::Key_Return);
        QTRY_VERIFY(!QFile::exists(root + "/home/alex/Videos/Wedding, full day.mkv"));
        QTRY_VERIFY(!confirm->property("visible").toBool());
        shoot("9-trashed");
        QTest::keyClick(window, Qt::Key_Z, Qt::ControlModifier);
        QTRY_VERIFY(QFile::exists(root + "/home/alex/Videos/Wedding, full day.mkv"));

        auto *help = window->findChild<QObject *>("help");
        QTest::keyClick(window, '?');
        QTRY_VERIFY(help->property("opened").toBool());
        shoot("10-help");
        // A Material popup animates out: `opened` drops at once, `visible` after.
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(!help->property("visible").toBool());

        window->resize(860, 560);
        shoot("11-small");
        QTest::keyClick(window, Qt::Key_1);
        shoot("12-small-why");
        QTest::keyClick(window, Qt::Key_H);
        QCOMPARE(backend.state(), QString("start"));

        // The locked folder in it would stop the clearing up.
        chmod(qPrintable(root + "/root"), 0700);
        QVERIFY2(warnings.isEmpty(), qPrintable(warnings.join('\n')));
        QCoreApplication::removeTranslator(&translator);
    }
};

QTEST_MAIN(DiskLensTests)
#include "disklens_tests.moc"
