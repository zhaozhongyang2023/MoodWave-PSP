# MoodWave PSP · Community

A native PSP music client. Use the Memory Stick offline, or pair with a compatible MoodWave Hub on a trusted LAN. The game menu selects a soundtrack manually for whatever you are playing, including games on another device.

## Build

Install PSPSDK with libjpeg and libmpg123. Install Python 3, Pillow, NumPy, pypinyin and Debian fonts-noto-cjk. Generate the neutral offline artwork and build.

```sh
python3 resources.py
make
mkdir -p PSP/GAME/MOODWAVE
cp EBOOT.PBP *.jpg arm.bin glyphs.bin pinyin.txt PSP/GAME/MOODWAVE/
```

Copy the folder to the Memory Stick. Keep existing configuration, favorites and listening records. Put your MP3s in MUSIC. On the Wi-Fi screen press Triangle for offline playback. Without saved Wi-Fi profiles the client opens the local library.

For online mode, choose your Wi-Fi profile and enter the compatible Hub IPv4 address and temporary code. Hold SELECT on launch to pair again. Use a trusted, isolated LAN only. The PSP transport is plain HTTP. Never publish hub.cfg or pair over public Wi-Fi.

The C sources, tests, Makefile and resource generator are MIT licensed. Third-party libraries, fonts and input dictionaries retain their respective licenses. This repository excludes the commercial server, proprietary characters, artwork, music and keys. The generated build uses neutral graphics. The MoodWave name remains with its owner.

## Controls

D-pad moves focus. Circle selects, Cross returns from a list, Square favorites the highlighted track, Triangle opens local music. Playback also supports the compatible wired remote.
