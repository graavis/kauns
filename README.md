# Kauns

> turn up the shame

A versatile vocal plugin with a single dial. Pick one of ten presets, turn the face until it looks happy, done.

![The Kauns window](docs/window.png)

Kauns is Latvian for "shame". The dial goes from your dry voice to the full effect. Behind it are EQ, compression, saturation, lo-fi, a doubler, a chorus, reverb and an echo that follows your song's tempo.

| Preset | What it does |
|---|---|
| **Finest Hour** | Shiny, wide, echo on the beat |
| **Angry Neighbour** | Loud, gritty, in your face |
| **Porridge** | Thick and warm |
| **Whispers in the Dark** | All breath, right in your ear |
| **Superglue** | Sits in the mix, light echo |
| **Too Confident** | Three of you, wide and up front |
| **Three Blankets** | Dark, soft, a slow wobble |
| **Drive-Through Order** | A small broken speaker |
| **Crying on the Bus** | Thin, wet, looking out the window |
| **Karaoke Regret** | Too much echo, on purpose |

The arrows step through the presets, and clicking the name shows them all. Double-click the face to go back to 50. Drag the bottom right corner to resize the window.

## Install

Close your music app and get the download for your system from [Releases](../../releases):

| | Mac | Windows | Linux |
|---|---|---|---|
| Download | [Kauns-Mac.pkg](../../releases/latest/download/Kauns-Mac.pkg) | [Kauns-Windows.zip](../../releases/latest/download/Kauns-Windows.zip) | [Kauns-Linux.tar.gz](../../releases/latest/download/Kauns-Linux.tar.gz) |
| Format | Audio Unit and VST3 | VST3 | VST3 |
| Needs | macOS 11 or later, Apple silicon or Intel | 64-bit Windows 10 or 11 | A 64-bit Intel or AMD computer and glibc 2.35 or later |

The Mac and Windows installers are not signed, so your computer will warn you the first time.

- **Mac:** open the `.pkg`. If macOS blocks it, go to System Settings > Privacy & Security and choose Open Anyway. In Logic, Kauns is then under Audio FX > Audio Units > Dāvis.
- **Windows:** unzip, and open the `.exe`. If Windows says it protected your PC, choose More info, then Run anyway.
- **Linux:** unpack the download and run `./install.sh` in that folder. `./install.sh remove` takes it out again.

Updating? Install over the old version. You can check your download against `SHA256SUMS.txt` under [Releases](../../releases).

## What has been tested

- **Mac:** used on a Mac, and checked with Apple's `auval`.
- **Windows and Linux:** built, installed and checked by machines only. No person has used it there yet.

If something is wrong, please [open an issue](../../issues).

## Build

Needs CMake 3.22+ and a C++20 compiler (Xcode or its command line tools on Mac, Visual Studio 2022 on Windows).
JUCE is downloaded automatically.

    cmake -B build -DCMAKE_BUILD_TYPE=Release
    cmake --build build --config Release --parallel

Add `-DCOPY_PLUGIN=ON` to install into your user plugin folders, or `-DBUILD_TESTS=ON` to build the `Tests` program.
On Linux, first install: `libasound2-dev libcurl4-openssl-dev libfreetype-dev libfontconfig1-dev libx11-dev libxext-dev libxi-dev libxrandr-dev libxinerama-dev libxcursor-dev`.

## Layout

- `dsp/VoiceChain.h`: all the sound. No dependencies.
- `presets/*.preset`: one text file per preset. New ones also need a line at the end of `kPresets` in `src/PluginProcessor.h`.
- `src/`: the plugin and its window.
- `packaging/`: the installers for the three systems.

## Update notice

Kauns can show a small notice when a newer version is out. It asks GitHub for the newest version number at most once a day, only when you open its window, and sends nothing about you or your music. It never downloads or installs anything. Click "Kauns" in the window to turn the checks off. To build a copy that never uses the network, leave `KAUNS_UPDATE_REPO` in `CMakeLists.txt` empty.

## Releases

Raise the version in `CMakeLists.txt` and push it to `main`. When the build has passed, open Actions > Prepare release > Run workflow on GitHub. It puts the tested installers in a draft under Releases. Nothing is public until a person publishes the draft.

## Licence

AGPL-3.0-only. Built with [JUCE](https://juce.com), used under the AGPLv3.
