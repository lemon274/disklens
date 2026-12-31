#include "category.h"

#include <QHash>

namespace {

const QHash<QByteArray, Category::Id> &extensions() {
    static const QHash<QByteArray, Category::Id> table = [] {
        QHash<QByteArray, Category::Id> map;
        auto add = [&](Category::Id id, const char *list) {
            for (const QByteArray &extension : QByteArray(list).split(' '))
                map.insert(extension, id);
        };
        add(Category::Video, "mp4 mkv mov avi webm m4v mpg mpeg wmv flv mts m2ts vob ogv 3gp mxf braw");
        add(Category::Archive, "zip tar gz tgz xz zst bz2 7z rar lz4 lzma cab iso img dmg qcow2 vdi vmdk vhd vhdx "
                               "ova bak squashfs sfs wim tzst txz");
        add(Category::Code, "c h cc cpp cxx hpp hh rs go py pyc pyi js mjs cjs ts tsx jsx java kt swift rb php cs lua sh "
                            "bash zsh fish html htm css scss sass less vue svelte qml sql json yaml yml toml xml ini "
                            "conf cfg cmake ninja map lock pack idx rmeta rlib o obj d class ipynb patch diff zig "
                            "ex exs hs ml scala dart asm s");
        add(Category::Document, "pdf doc docx odt rtf txt md tex xls xlsx ods csv tsv ppt pptx odp key pages numbers "
                                "epub mobi azw3 djvu log org rst");
        add(Category::Image, "jpg jpeg png gif webp avif heic heif bmp tif tiff svg ico psd xcf kra raw cr2 cr3 nef arw "
                             "dng orf rw2 raf jxl ai eps blend exr hdr");
        add(Category::App, "so a dll exe msi appimage deb rpm jar war apk aab ko bin wasm node flatpak snap elf pak "
                           "vpk ucas utoc pck wad bundle uasset ttf otf woff woff2 ttc dylib");
        add(Category::Audio, "mp3 flac wav ogg opus m4a aac wma aiff aif mid midi ape alac dsf m4b");
        add(Category::Data, "db sqlite sqlite3 db3 gguf safetensors ckpt pt pth onnx h5 hdf5 npy npz parquet arrow "
                            "feather pkl mdb accdb dat dump rdb ldb sst tfrecord lmdb mbtiles journal");
        return map;
    }();
    return table;
}

} // namespace

Category::Id Category::of(QByteArrayView fileName) {
    // Versioned libraries: libfoo.so.6 ends in a number, not in an extension.
    if (fileName.indexOf(QByteArrayView(".so.")) > 0)
        return App;
    const qsizetype dot = fileName.lastIndexOf('.');
    if (dot <= 0 || fileName.size() - dot > 13)
        return Other;
    return extensions().value(fileName.sliced(dot + 1).toByteArray().toLower(), Other);
}

QString Category::key(Id id) {
    static const char *keys[] = {"video", "archive", "code", "document", "image", "app", "audio", "data", "other"};
    return QString::fromLatin1(keys[id < Count ? id : Other]);
}

QString Category::title(Id id) {
    switch (id) {
    case Video: return tr("Videos");
    case Archive: return tr("Archives and disk images");
    case Code: return tr("Code and build files");
    case Document: return tr("Documents and logs");
    case Image: return tr("Pictures");
    case App: return tr("Apps, games and libraries");
    case Audio: return tr("Music and sound");
    case Data: return tr("Databases and AI models");
    default: return tr("Everything else");
    }
}

QColor Category::color(Id id, bool light) {
    static const char *dark[] = {"#338ced", "#e76624", "#00a888", "#d28e05", "#e24d8b", "#0aac23", "#9887ef", "#eb6263", "#7c7c84"};
    static const char *bright[] = {"#257de0", "#f47230", "#00b894", "#f2a600", "#ee7fac", "#008a17", "#6a4ce2", "#ec4647", "#8e8e96"};
    const int i = id < Count ? id : Other;
    return QColor(QString::fromLatin1(light ? bright[i] : dark[i]));
}
