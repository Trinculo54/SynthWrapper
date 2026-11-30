SynthWrapper
============

FH6 engine sounds for Forza Horizon 2 (Azimuth). Car packs made from FH6
cars bring FH6's engine sound with them; SynthWrapper is what plays it: the
engine, exhaust and intake by revs and throttle, the supercharger, the
turbo and its blow-off valve, gearbox whine, the gear lever, the rev
limiter, backfires and the tunnel echo. Cars without such a sound keep
their FH2 sound. The game's files are never touched.

Project page and source: https://github.com/Trinculo54/SynthWrapper


Needs
~~~~~

  - FH2 Mod Platform 2.9.0 or later (car packs):
    https://github.com/Trinculo54/fh2-mod-platform
  - A car pack with an engine sound of its own (an engine-synth folder).
    This zip has no car and no audio.


Install
~~~~~~~

Copy the fh2-mods folder from this zip into your Azimuth folder (the one
with azimuth.exe), so that you have:

    fh2-mods\SynthWrapper.dll
    fh2-mods\SynthWrapper\SynthWrapper.ini

Updating: copy SynthWrapper.dll only, and keep your SynthWrapper.ini, or
your volume settings go back to the defaults.


Settings
~~~~~~~~

In the game: MODS, then SynthWrapper. A switch for the whole mod (needs a
restart), a volume for every part of the sound, engine and turbo pitch,
and which gearbox whine plays. A slider is heard as it moves and is saved
a second later. Every setting, and a few more, is in SynthWrapper.ini
with a note on what it does.


Good to know
~~~~~~~~~~~~

  - A car's sound is loaded the first time you hear the car, and freed a
    minute after you leave it. In that first fraction of a second the car
    plays its FH2 sound.
  - Gearbox whine follows the engine's upgrade level, not the gearbox's.
    "Gearbox whine type" on the MODS page picks one yourself.
  - If the game is a build SynthWrapper doesn't know, it stays off and
    says so in fh2-mods\platform.log. Problems are reported there too.


Uninstall
~~~~~~~~~

Delete fh2-mods\SynthWrapper.dll and the fh2-mods\SynthWrapper folder.


Licence
~~~~~~~

GPL-3.0, see LICENSE.txt. FH6's audio is not part of this mod.
