sidplayfp
=========

sidplayfp is a console C64 music player which uses the libsidplayfp engine
to provide the best SID listening experience.

https://github.com/libsidplayfp/sidplayfp

### Optional studio mixer

Use the libsidplayfp 2.6.0 release tarball (SHA256
`cc6bb9418ad3f64772c54c011552b113f8ef82f9820d74d4c2fed5976d4905e9`).
From a clean sidplayfp checkout with configure generated, set LIBSRC to
the absolute path of the unpacked library. Build privately, not system-wide:

    studio=$(mktemp -d)
    patch -d "$LIBSRC" -p1 -i "$PWD/studio/voices.patch"
    (cd "$LIBSRC" && ./configure --prefix="$studio/local" --disable-shared --enable-static --disable-tests --disable-hardsid && make -j4 install)
    mkdir "$studio/player"
    source_dir=$PWD
    cd "$studio/player"
    PKG_CONFIG_PATH="$studio/local/lib/pkgconfig" CPPFLAGS=-DMIRA_SID_LEVELS "$source_dir/configure" --disable-lto --enable-midi
    make -j4 src/sidplayfp

Use `--levels=100,100,100,100` at startup or `levels 100,100,100,100`
on the control socket. Values are percentages for voices 1–3 (shared
across emulated chips, before filtering, 0–100%) and master (after stretching,
0–200%). Boosted samples saturate at the signed 16-bit limits.

### Linux DJ controls (this fork)

Build with ALSA and SoundTouch development packages and `./configure --enable-midi`.
Use `--disable-midi` to omit the feature. Without DJ flags playback is unchanged.

    SID_CONTROL_DIR=/absolute/private/dir sidplayfp --midi=follow --bpm=125 tune.sid

The player connects ALSA **Midi Through:0** to **SIDPlayFP:Clock In**
when the port opens. Route just one clock master to Midi Through.
Set `SID_MIDI_SOURCE` to another ALSA client:port or `none` for manual
routing. If unavailable, the input stays open for a manual connection.
Use `--midi=off` for free playback with the input available for later switching.
Follow waits for Start, Continue or the studio M1 downbeat marker and a clock
pulse. Stop or lost clock pauses progress; it does not rewind. Follow adjusts
tempo from 24 PPQN clock with pitch-preserving stretch (0.25–4x). Set the
tune's **original** BPM (default 125), not the target. There is no automatic
beat detection, phase correction or output latency compensation.

For Dog, use an existing player-owned 0700 directory as SID_CONTROL_DIR
on both sides (or set audio_sid_control_dir in Dog). For shared access use
mode 2770 and DJ_CONTROL_GID on both sides. The socket is optional.
Owner commands on TCP/Bash: `.sid status`, `.sid sync off`, `.sid sync follow`,
`.sid bpm 116.55`, `.sid stop` (pause), `.sid play`, `.sid restart`,
`.sid prev`, `.sid next`, `.sid tune 2`. Dotted aliases such as `.sid.sync 1`
also work. Tune numbers start at 1.

Isolated Linux test (requires ALSA sequencer, sends only to its own port):

    g++ -std=c++17 -Isrc test/midi.cpp -lasound -lSoundTouch -o test-midi
    ./test-midi

Copyright (c) 2000 Simon White  
Copyright (c) 2007-2010 Antti Lankila  
Copyright (c) 2010-2026 Leandro Nini (drfiemost@users.sourceforge.net)


stilview
========

STILView is a command-line driven program to help you retrieve
the entries stored in STIL fast and accurately.

Copyright (c) 1998, 2002 LaLa  
Copyright (c) 2013-2017 Leandro Nini (drfiemost@users.sourceforge.net)

-----------------------------------------------------------------------------

_This program is free software; you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation; either version 2 of the License, or
 (at your option) any later version._

_This program is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details._

_You should have received a copy of the GNU General Public License
 along with this program; if not, write to the Free Software
 Foundation, Inc., 59 Temple Place, Suite 330, Boston, MA  02111-1307  USA_

-----------------------------------------------------------------------------

Documentation
-------------
https://github.com/libsidplayfp/sidplayfp/wiki

-----------------------------------------------------------------------------

NOTE:
-----
ROM dumps are not embedded and must be supplied by the user.
These ROMs are optional and most tunes should work fine without them,
but compatibility is not guaranteed.
Check `sidplayfp.ini`'s documentation for configuration details
and default search paths.

-----------------------------------------------------------------------------

## Build

This package uses autotools, so the usual `./configure && make` is enough to build
the programs. If cloning the bare sources, the package needs to be bootstrapped
in advance with `autoreconf -vfi`.
Requires [libsidplayfp](https://github.com/libsidplayfp/libsidplayfp) version 2 or later.

In addition to the standard build options the following are available:

* `--enable-lto`:
enable Link Time Optimization if supported by compiler
(disabled by default)

* `--enable-debug`:
compile with debugging messages,
disabled by default

* `--enable-jack`:
compile with Jack support,
disabled by default

* `--disable-pulseaudio`:
compile without Pulseaudio support,
enabled by default

-----------------------------------------------------------------------------

# 3rd party software

* miniaudio 0.11.26  
  https://github.com/mackron/miniaudio  
  distributed under MIT license

* fmt 12.2.1  
  https://github.com/fmtlib/fmt  
  distributed under MIT license

* filesystem 1.5.16  
  https://github.com/gulrak/filesystem  
  distributed under MIT license
