# Disk Lens

See what fills your disk, what it is, and where it sits.

![Why it's full](docs/why.png)

- **Why it's full**: the few places that explain most of the space, what kinds of files they are, how old they are, and what could go, with advice for each.
- **Map**: every folder as tiles or rings sized by the space they take, beside a list you can sort.
- **Biggest files**: every file, largest first, narrowed by name, kind and age.
- **Duplicates**: files with the same contents.
- Anything you pick can be opened in the file manager or a terminal, or moved to the trash and put back.

![Map](docs/map.png)

## What it reads

Nothing is scanned until you pick a drive or folder. A scan reads names, sizes and dates, never what is inside files. Only **Find duplicates** reads contents, and only when you press it. Nothing is sent anywhere, and no results are saved.

It stays on the drive you picked and follows no links. System folders can't be trashed from the app.

## Build and run

```sh
bin/build
build/disklens            # pick what to scan
build/disklens ~/Videos   # scan this right away
cmake --install build --prefix ~/.local   # add it to the app launcher
xargs rm < build/install_manifest.txt     # take it out again
```

## Try it on a made-up disk

```sh
testarea/make.py
build/disklens --file-size testarea/files
```

The files in it are nearly all empty holes that claim a size, so it shows 351 GB and takes about 12 MB. `--file-size` measures by the claimed size.

## Shortcuts

| Key | Does |
|---|---|
| `1` `2` `3` `4` | Switch between the views |
| `↑` `↓` | Pick another |
| `→` `Enter` | Go into the folder |
| `←` `Backspace` | Go up a folder |
| `Space` | Open it in the file manager |
| `T` | Open a terminal there |
| `C` | Copy the path |
| `Delete` | Move it to the trash |
| `Ctrl+Z` | Put it back from the trash |
| `V` | Tiles or rings |
| `S` | Space on disk or file size |
| `/` | Find by name |
| `R` | Scan again |
| `O` | Choose a folder to scan |
| `H` | Drives and folders |
| `Esc` | Let go, or stop |
| `?` | Show the shortcuts |
| `Q` | Quit |

## Tests

`bin/test` builds and runs them. They only touch folders they make inside `testarea/`. After changing a text, run `scripts/strings.py`.
