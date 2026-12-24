# hostview: the interface on a PC

The Switch build needs devkitPro and a console to look at. This folder builds the same sources for Linux (WSL
works) against a small fake of libnx, renders them off screen with Mesa and saves screenshots, driven by a
script of button presses. It is for checking layout and flows, not performance.

What is faked (`shim/`, `host.cpp`): the controller and the touch screen (from the script), the profile, the
save mount (a folder) and EGL (an off-screen 1280x720 surface).

## Requirements

`g++`, Mesa (software rendering is enough) and the headers of glm, FreeType, EGL/OpenGL and libpng:

```bash
sudo apt-get install g++ libglm-dev libfreetype-dev libegl-dev libgl-dev libpng-dev
```

Without root, download the packages and extract them somewhere, then point `HOSTVIEW_SYSROOT` at it:

```bash
mkdir -p ~/hostview-sysroot/debs && cd ~/hostview-sysroot/debs
apt-get download libglm-dev libfreetype-dev libegl-dev libgl-dev libopengl-dev libglx-dev libpng-dev
for f in *.deb; do dpkg -x "$f" ../root; done
export HOSTVIEW_SYSROOT=~/hostview-sysroot/root
```

## Use

```bash
tools/hostview/build.sh
HOSTVIEW_SAVE_DIR=/path/to/a/save tools/hostview/run.sh app tools/hostview/scripts/tour.txt /tmp/shots
```

The app draws text with the console's own font, which the pl service hands over on the Switch. On the PC it
comes from `HOSTVIEW_SYSTEM_FONT`: a `.ttf` of the standard font taken from a firmware dump (system archive
`0100000000000811`, `nintendo_udsg-r_std_003.bfttf` with its obfuscation undone). `HOSTVIEW_EXT_FONT` is the one with the symbols of the buttons (`nintendo_ext_003.bfttf`). They are
Nintendo's, so they are not in the repository.

The save folder is a copy of a save of the game (`slot_00/progress.sav`, `slot_00/caption.sav`, ... `slot_05`). Modes and variables are
described at the top of `run.sh`; `host.cpp` lists the script commands:

```text
wait 10            ten frames
press ZL           a button for one frame (A B X Y L R ZL ZR LS RS PLUS MINUS UP DOWN LEFT RIGHT)
hold RIGHT 60      a button held for 60 frames
lstick 1 0 30      left stick to the right for 30 frames (rstick: zoom)
touch 900 300 2    a finger at pixel 900,300 for two frames
shot 06-card       save <output folder>/06-card.png
```

`scripts/tour.txt` walks through the main screens: the map of each layer, the legend, the cards and the notices.

## With the game running

`HOSTVIEW_LIVE_SAVE=/path/to/progress.sav` makes a running game out of that save (`extra/HostCheatService.cpp`): its memory, laid out as
version 1.2.1 has it, is what the app reads. Use it with the modes `running` and `running-nobackup`. `HOSTVIEW_LIVE_LINK=x,height,z` puts Link
somewhere; the head of that file has the others.
