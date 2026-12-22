# Makara

A video player for Linux that shows your own film and series files as a poster library. There is no server to set up
and no account to create: point it at a folder, on an external disk if you like, and watch.

![Home page with a featured film and the "Continue watching" shelf](docs/screenshots/home.png)

![Movies page with a grid of posters](docs/screenshots/movies.png)

*The titles and artwork in these screenshots are made up.*

## Features

**Library**
- Recognises films and series from file and folder names, and fetches posters, overviews and genres from TMDB
- Shelves for what you are watching, what is new and each genre, plus search
- Remembers external disks by their identity. Unplug one and its films stay in the library until it is back
- A page for files that could not be matched, where you can pick the right title yourself
- Never writes to, renames or deletes anything in your video folders

**Player**
- Built on [mpv](https://mpv.io), with hardware decoding when it is available
- Resumes where you stopped, with the same audio track, subtitle and subtitle delay
- Plays the next episode after a countdown (can be turned off)
- Loads subtitle files from your computer, or finds them on OpenSubtitles
- Playback speed, A-B repeat and full keyboard control
- Opens any other video too: press Ctrl+O, drop it on the window or pass it on the command line

The interface is available in English and Turkish.

## Requirements

Makara is developed and tested on **Ubuntu 26.04 with GNOME on Wayland**. Other distributions may work if they have
Qt 6.10, libmpv 0.41 and MpvQt 1.1, but this has not been tried.

## Install

### Ubuntu package

1. Download `makara_0.1.1_amd64.deb` from the [Releases](https://github.com/eneskelesdev/makara/releases) page. It is for
   Ubuntu 26.04 on 64-bit Intel and AMD computers.
2. In the folder you downloaded it to, run this. It also installs what Makara needs:

```bash
sudo apt install ./makara_0.1.1_amd64.deb
```

Makara now appears in your applications menu. To remove it, run `sudo apt remove makara`.

### From source

Install the dependencies:

```bash
sudo apt install \
  git g++ cmake ninja-build pkg-config \
  qt6-base-dev qt6-declarative-dev qt6-declarative-dev-tools qt6-tools-dev qt6-tools-dev-tools qt6-l10n-tools \
  qt6-svg-dev qt6-wayland \
  qml6-module-qtquick qml6-module-qtquick-controls qml6-module-qtquick-layouts qml6-module-qtquick-window \
  qml6-module-qtquick-dialogs qml6-module-qtquick-templates qml6-module-qtquick-effects qml6-module-qtquick-shapes \
  qml6-module-qtqml-workerscript qml6-module-qtqml-models qml6-module-qtcore \
  libmpv-dev libmpvqt-dev qtkeychain-qt6-dev libudev-dev
```

Then build and install it for your user:

```bash
git clone https://github.com/eneskelesdev/makara.git
cd makara
cmake --preset release -DMAKARA_BUILD_TESTS=OFF
cmake --build --preset release
cmake --install build/release --prefix ~/.local
```

If Makara does not appear in your applications menu, log out and back in. To remove it, delete
`~/.local/bin/makara`, `~/.local/share/applications/makara.desktop`,
`~/.local/share/icons/hicolor/scalable/apps/makara.svg` and `~/.local/share/doc/makara`.

Removing the app keeps your library data, which is in `~/.local/share/makara`.

## Getting started

1. **Get a TMDB API key.** It is free: create an account on [themoviedb.org](https://www.themoviedb.org) and request a
   key under Settings > API. Paste it in Makara. Without a key, files are found but have no posters or descriptions.
2. **Add a folder** with your films or series.
3. **Optional:** add your own [OpenSubtitles](https://www.opensubtitles.com) account and API key under
   Settings > Subtitles to search for subtitles from the player.

Names like these are recognised best:

```
Movies/Film Title (2019)/Film Title (2019).mkv
Series/Show Title/Season 1/Show Title - S01E02.mkv
```

## Keyboard shortcuts

| Key | Action |
|---|---|
| Space | Play / pause |
| ← / → | Back / forward 5 seconds (with Shift: 30 seconds) |
| ↑ / ↓ | Volume |
| M | Mute |
| F | Full screen |
| A / S | Next audio track / next subtitle |
| Z / X | Subtitle delay down / up (Shift+Z resets it) |
| [ / ] | Slower / faster (Backspace resets the speed) |
| L | A-B repeat: set start, set end, clear |
| Esc | Leave full screen, or close the player |
| Ctrl+O | Open a video file |
| Ctrl+F | Search the library |

## Privacy

Makara talks only to TMDB and, if you set it up, OpenSubtitles. There is no telemetry. To find information, it sends TMDB
the titles taken from your file names. A subtitle search sends OpenSubtitles the title or a fingerprint of the file, never
the video itself. Keys and passwords are stored in your system keyring. If there is none,
they go into a file on your computer instead, and Settings tells you so.

## Development

```bash
cmake --preset dev
cmake --build --preset dev
ctest --preset dev
tools/lint.sh
```

The tests need a few more packages, listed with all the commands in [CLAUDE.md](CLAUDE.md). Code and commit messages are in
English; the design and architecture notes in `docs/` are in Turkish.

## License

Makara is free software under the [GNU General Public License, version 3 or later](LICENSE). The components it uses are
listed in [THIRD_PARTY.md](THIRD_PARTY.md).

This product uses the TMDB API but is not endorsed or certified by TMDB.
