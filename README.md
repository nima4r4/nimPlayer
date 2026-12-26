<p align="center"><img src="docs/screenshots/start.jpg" width="640" alt="nimPlayer start screen with a neon heartbeat"></p>

<h1 align="center">nimPlayer</h1>

<p align="center">A video player for Windows with a new look, playlist tabs and a heartbeat that follows the sound.<br>
Fork of <a href="https://github.com/Aleksoid1978/MPC-BE">Media Player Classic – Black Edition (MPC-BE)</a></p>

<p align="center"><b>English</b> · <a href="README.de.md">Deutsch</a></p>

![nimPlayer with the theme "Heartbeat colorful" and a playlist with tabs](docs/screenshots/tabs.jpg)

nimPlayer plays everything MPC-BE plays, with the same built-in codecs. This page shows what is different.

## Download

**[Download the latest version](../../releases/latest)** (64-bit Windows, ZIP file)

Unpack the ZIP file and start `mpc-be64.exe`, there is nothing to install. The program is not signed, so Windows may show a warning at the first start.

Under `Options > Miscellaneous`, the button `Check now` looks for a newer version on this page.

## Ten themes

Seven calm themes with flat buttons and three heartbeat themes with slanted tiles. The accent color is free to choose, and the control bar has three sizes. Change the theme in `View > Theme` or on the options page `Design`, which shows every change right away.

![All ten themes](docs/screenshots/themes.jpg)

## The heartbeat follows the sound

In the heartbeat themes, the seek bar and the current row of the playlist show the sound level of the film as a heartbeat. It beats when there is something to hear and is a flat line when it is quiet. (Not with bitstream/SPDIF output, where the player cannot measure the sound.)

Point at the seek bar to see a preview of the scene.

![Preview above the seek bar](docs/screenshots/preview.jpg)

## Playlist

- **Tabs:** A file you double-click in Explorer opens in its own tab, so your current playlist is not lost. Every tab remembers its file and position, even after a restart.
- **Groups:** Group the files by name, type, date or size. For dates, the player chooses days, weeks, months or years itself. Sizes work like in Windows Explorer or in fixed steps from over 10 GB down. Groups fold in and out, and each has its own color.
- **Positions:** The playlist remembers where you stopped in each of its files.
- **Buttons at the bottom:** search, add a folder, clear the list, menu.

![Playlist grouped by file size](docs/screenshots/groups.jpg)

## Change folders quickly

The small arrow beside the folder button lists the neighbouring folders. One click plays the next one.

![List of neighbouring folders](docs/screenshots/folders.jpg)

## Fullscreen

The bars belong to the theme here too: file name and window buttons at the top, seek bar and controls at the bottom, and the playlist at the side if you want it.

![Fullscreen with playlist](docs/screenshots/fullscreen.jpg)

## Mouse

| Action | Function |
| --- | --- |
| Click on the video | Pause / play |
| Turn the wheel | Jump 20 seconds |
| Click the wheel | Switch the wheel to 50 seconds, 120 seconds, volume and back |
| Tilt the wheel left / right | Previous / next file |
| Hold the right button and drag left / right | Previous / next file |

You can assign all of this yourself on the options page `Mouse`.

![Options page for the mouse](docs/screenshots/options-mouse.jpg)

A short message in the look of the theme shows what the wheel, a jump or the volume does.

![Message on the video](docs/screenshots/message.jpg)

## Drag and drop

Drop a file on the left half to play it now, or on the right half to add it to the playlist.

![Two targets for a dragged file](docs/screenshots/drop.jpg)

## Options you can find your way in

- **Quick start:** the most important switches on one page
- **Search:** type a word and jump to the option
- **Simple and expert view:** the simple view hides rarely used pages, nothing was removed
- **Explanations** for the options, and a window that grows with its text
- **Profiles:** store all options under a name and switch between them, or start with Cinema, Music or Everyday

| Quick start | Design |
| --- | --- |
| ![Quick start](docs/screenshots/options-quick.jpg) | ![Design](docs/screenshots/options-design.jpg) |

![Profiles](docs/screenshots/options-profiles.jpg)

## Also new

- `Delete` moves the current file to the Recycle Bin after asking
- The menu is in the title bar, which leaves more room for the video
- A fix for a freeze when changing files quickly. If the player ever hangs, the next start offers to close it, and a log (`%APPDATA%\MPC-BE\mpcPlayerNim.log`, without file names) helps to find the cause

## Requirements

- 64-bit Windows 7 or newer
- Processor with SSE2, graphics card with DirectX 9.0c (Pixel Shader 3.0)

nimPlayer stores its settings in the same place as MPC-BE. If you use both on one computer, they share their options.

## Suggestions are welcome

Do you have an idea or found a bug? Open an [issue](../../issues) or send a [pull request](../../pulls). Every change is reviewed, and only the owner of this repository decides what goes in.

## Building

nimPlayer is built like MPC-BE, see [docs/Compilation.txt](docs/Compilation.txt). The downloads are built on GitHub by [this workflow](.github/workflows/release.yml), from the source code of their tag.

## License and credits

nimPlayer is a modified version of [MPC-BE](https://github.com/Aleksoid1978/MPC-BE), changed since December 2026, starting from MPC-BE commit `7931938a0`. It is not made or supported by the MPC-BE team, so please report problems with nimPlayer here and not there.

The code is licensed under the [GNU GPL v3](LICENSE.txt), like MPC-BE. If you pass on a modified version, you must make its source code available under the same license.

Thank you to the authors of MPC-BE, MPC-HC and the original Media Player Classic by Gabest. They are listed in [docs/Authors.txt](docs/Authors.txt), and the third-party code is listed in the [README of MPC-BE](docs/README.md).

The film in the screenshots is the start image of nimPlayer, and the file names are examples.
