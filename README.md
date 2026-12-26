# Unabara

<p align="center">
  <img src="resources/images/unabara-logo.svg" alt="Unabara Logo" width="200"/>
</p>

Unabara puts your dive computer's data on your scuba diving videos. It reads your dive log, draws a customizable dive-computer overlay and a dive profile, and either burns them into your footage or hands them to your video editor with a transparent background.

## Features

- **Import Dive Logs**: Import Subsurface (XML/SSRF), UDDF and FIT dive logs — FIT covers Garmin and Suunto dive computers (e.g. Descent, Nautic). Unabara supports most kinds of diving: from single tank recreational dives to multi-tanks technical dives in Open Circuit or Closed Circuit Rebreather.
- **Visual Timeline**: View and navigate your dive data on an interactive timeline — zoom and pan to focus on any part of the dive, collapse it when you need the room.
- **Several Videos per Dive**: Import all of a dive's clips at once. Each clip has its own band on the timeline and keeps its own sync and color correction; the overlay placement you choose is shared by all the dive's clips of the same picture size. All of it is remembered the next time you open the dive.
- **Graphical Video Sync**: Play your footage in Unabara and line it up with your dive by eye — the timeline cursor follows the video, so you match the overlay to your dive computer. Clips with an embedded timecode sync by themselves, and per-camera sync profiles make the next dives a one-click job.
- **Composited Export**: Get finished videos — footage, dive computer overlay and dive profile, sound kept — straight from the Video tab: one clip, or every enabled clip of the dive in one batch (one file per clip).
- **Underwater Color Correction**: Three sliders (red recovery, water tint, clarity) correct your footage in the preview and in the export, optionally linked to your depth so the correction follows the dive. Neutral-color picker, `.cube` LUT import and presets included.
- **Visual Overlay Editor**: One canvas, two views — arrange cells in Edit mode (drag, snap to grid, resize handles, alignment anchors and guides) and check the exact export pixels in Render mode. The Cells list controls which telemetry appears: depth, temperature, dive time, NDL/TTS, deco stop depth and time, tank pressure, breathing gas, CNS, mean/max depth, and CCR PO₂ cells — with optional per-cell or global labels.
- **Text Styling**: Independent label and value colors, and text shadows in three styles (crisp offset, soft blur, outline) — set globally or overridden per cell.
- **Templates**: 23 bundled templates, from dive-computer faces to the HUD, Social (vertical video) and Broadcast (lower third) families — or design and save your own. A template can carry a color scheme that themes the dive profile to match.
- **Dive Profile Graph**: Generate a customizable depth-over-time dive profile (grid, colors, line thickness, position indicator) that can be composited as its own overlay.
- **Undo/Redo**: Full edit history in the template editor — step back and forward through your changes with the toolbar buttons or your system's usual shortcuts.
- **Export Options**:
  - A finished video with the overlays burned into your footage (H.264, HEVC or ProRes)
  - Transparent overlays for your video editor: a PNG image sequence, or a video in a transparency-capable format (ProRes 4444, VP9)
  - The full dive, the visible timeline range, or exactly a clip's range
  - An export never overwrites an earlier one
- **One Interface Everywhere**: Unabara draws its own interface — the same on Windows, macOS and Linux, in three styles, each light or dark.

## Screenshots

![Unabara main interface](https://github.com/arnauddupuis/unabara/wiki/medias/main-interface-screenshot.png)


## Documentation

The complete documentation is available on the [wiki](https://github.com/arnauddupuis/unabara/wiki).

To quickly be up and running have a look at the quick [start guide](https://github.com/arnauddupuis/unabara/wiki/quick-start-guide).

The complete changelog is available on the [release page](https://github.com/arnauddupuis/unabara/releases).


## Example

Here is a (low resolution) example of what you can generate with Unabara (open circuit, 4 tanks technical dive).

https://github.com/user-attachments/assets/ee493dfc-49ae-4302-8b2a-13acf3607847

And a higher resolution one (CCR technical dive):

https://github.com/user-attachments/assets/e921109f-2616-48b3-8ceb-769361843e74


## Requirements

- FFmpeg (required for direct video export). Starting with 0.4, FFmpeg is bundled in the Windows, macOS and Flatpak packages, so you only need to install it yourself when building from source or using another Linux package.

## Installation

Pre-built packages are available on the [Releases page](https://github.com/arnauddupuis/unabara/releases). Download the appropriate package for your operating system:

### Windows

1. Download `unabara-windows-x.x.x.zip`
2. Extract the archive to a folder of your choice
3. Run `unabara.exe`

FFmpeg (`ffmpeg.exe`, `ffprobe.exe`) is bundled next to `unabara.exe` starting with 0.4 — no separate install needed. For older releases, install FFmpeg from the [FFmpeg website](https://ffmpeg.org/download.html) or with [Chocolatey](https://github.com/chocolatey/choco/releases): `choco install ffmpeg`

### macOS

Requires macOS 12 (Monterey) or newer.

1. Download `unabara-macos-universal-x.x.x.dmg`
2. Open the DMG file
3. Drag the Unabara app to your Applications folder
4. Launch Unabara from Applications

FFmpeg is bundled inside the app starting with 0.4 — no separate install needed. For older releases, install it using [Homebrew](https://brew.sh/): `brew install ffmpeg`

### Linux (Flatpak)

1. Download `unabara-linux-x.x.x.flatpak`
2. Install the Flatpak package:
   ```bash
   flatpak install unabara-linux-x.x.x.flatpak
   ```
3. Launch Unabara from your application menu, or run:
   ```bash
   flatpak run org.unabara.unabara
   ```

FFmpeg is included in the Flatpak starting with 0.4. The Flatpak uses the KDE runtime 6.10, which Flatpak installs from Flathub along with Unabara. If the install stops because the runtime is not found, add Flathub first: `flatpak remote-add --if-not-exists flathub https://flathub.org/repo/flathub.flatpakrepo`

## Building from Source

### Dependencies

- Qt 6.8.0 or newer (Core, Gui, Quick, Qml, QuickControls2, Xml, Concurrent, Widgets, Network, Multimedia, DBus) — macOS builds require Qt 6.9.3+
- CMake 3.16 or newer
- C++17 compatible compiler (GCC 9+, Clang 10+, MSVC 2019+)

### Linux

```bash
# Install dependencies (Ubuntu/Debian)
sudo apt install build-essential cmake qt6-base-dev qt6-declarative-dev libqt6xml6-dev qt6-multimedia-dev

# Install dependencies (Fedora)
sudo dnf install cmake gcc-c++ qt6-qtbase-devel qt6-qtdeclarative-devel qt6-qtbase-private-devel qt6-qtmultimedia-devel

# Install dependencies (Arch Linux)
sudo pacman -S cmake base-devel qt6-base qt6-declarative qt6-multimedia

# Clone the repository
git clone https://github.com/arnauddupuis/unabara.git
cd unabara

# Create build directory
mkdir build && cd build

# Configure and build
cmake ..
cmake --build .

# Run the application
./bin/unabara
```

### macOS

```bash
# Install dependencies with Homebrew
brew install qt6 cmake

# Clone the repository
git clone https://github.com/arnauddupuis/unabara.git
cd unabara

# Create build directory
mkdir build && cd build

# Configure and build
cmake .. -DQt6_DIR=$(brew --prefix qt6)/lib/cmake/Qt6
cmake --build .

# Run the application
./bin/unabara
```

### Windows

1. Install [Qt 6.8+](https://www.qt.io/download) or newer
2. Install [CMake](https://cmake.org/download/)
3. Install [Visual Studio 2019](https://visualstudio.microsoft.com/downloads/) or newer with C++ desktop development workload

```powershell
# Clone the repository
git clone https://github.com/arnauddupuis/unabara.git
cd unabara

# Create build directory
mkdir build
cd build

# Configure and build
cmake .. -DCMAKE_PREFIX_PATH=C:\path\to\Qt\6.9.3\msvc2019_64
cmake --build . --config Release

# Run the application
.\bin\Release\unabara.exe
```

### Running the tests

The test suite (parsers, dive data model, overlay geometry and templates, export math, golden renders, video export, and the interface itself) requires Python 3:

```bash
cmake .. -DUNABARA_BUILD_TESTS=ON
cmake --build .
ctest --output-on-failure
```

Tests that rely on real dive computer logs are skipped automatically when no
sample files are present in `tests/data/`.

## Video Export

Direct video export uses FFmpeg. Starting with 0.4, FFmpeg is bundled with the pre-built packages (Windows ZIP, macOS DMG and Flatpak), so there is nothing to install. The bundled builds are GPL-licensed; their license text ships alongside them as `ffmpeg-LICENSE.txt` (next to `unabara.exe` on Windows, in `Contents/Resources` on macOS, under `/app/share/licenses` in the Flatpak).

You only need to install FFmpeg yourself when building Unabara from source, when running on Linux outside the Flatpak, or with releases older than 0.4:

- **Linux**:
   - _Ubuntu/Debian_: `sudo apt install ffmpeg`
   - _Fedora_: `sudo dnf install ffmpeg`
   - _Arch Linux_: `sudo pacman -S ffmpeg`
- **macOS**: `brew install ffmpeg` ([Homebrew](https://brew.sh) needs to be installed on your mac beforehand)
- **Windows**: Download from the [FFmpeg website](https://ffmpeg.org/download.html) ([direct download link](https://github.com/BtbN/FFmpeg-Builds/releases/download/latest/ffmpeg-master-latest-win64-gpl-shared.zip)). Alternatively, with the [Chocolatey package manager](https://github.com/chocolatey/choco/releases): open a command prompt as administrator and run `choco install ffmpeg`

Unabara looks for FFmpeg next to itself, in the usual install folders (on Windows: `C:\Program Files\ffmpeg\bin`) and on your PATH. If you put it somewhere else, set its location in **Settings → FFmpeg**, which also shows which FFmpeg Unabara uses.

## Usage

1. Launch Unabara
2. Import a dive log file (Subsurface XML/SSRF, UDDF or FIT format)
3. Pick a template, then arrange the overlay on the canvas: show or hide cells in the Cells section, drag and resize them in Edit, and check the result in Render
4. Optionally import the dive's videos, and on the Video tab sync each clip with the dive, place the overlays on the picture and correct the color
5. Export: a finished video with the overlays in it, or the overlays alone (image sequence or video file) for your video editor

## License

Unabara is licensed under the GNU General Public License v2.0.

Unabara bundles the [Orbitron](https://fonts.google.com/specimen/Orbitron) and
[Share Tech Mono](https://fonts.google.com/specimen/Share+Tech+Mono) typefaces,
both licensed under the SIL Open Font License 1.1 (see
`resources/fonts/OFL-Orbitron.txt` and `resources/fonts/OFL-ShareTechMono.txt`),
and the [DejaVu Sans](https://dejavu-fonts.github.io/) typeface as the default
overlay font, under the DejaVu Fonts License (see
`resources/fonts/LICENSE-DejaVu.txt`).

## Name Origin

"Unabara" (海原) is a Japanese word meaning "the ocean" or "the great expanse of the sea."