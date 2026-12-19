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

The tools folder is not for the game: it holds the two scripts that make
a car's sound from your own FH6 files (see below). You don't need to copy
it into your Azimuth folder.


With the FH2 Car Converter
~~~~~~~~~~~~~~~~~~~~~~~~~~

The FH2 Car Converter (https://github.com/Trinculo54/FH2-Car-Converter)
gives FH6 cars their own engine sound with this mod. Unpack this zip into
a folder of its own and keep it as it is, then set the converter's
SynthWrapper.dll setting to the fh2-mods\SynthWrapper.dll in that folder.
The converter copies the DLL into your Azimuth folder itself, and finds
the scripts it runs in the tools folder beside fh2-mods:

    <this zip's folder>\fh2-mods\SynthWrapper.dll
    <this zip's folder>\tools\fh6_grains_to_fh2.py
    <this zip's folder>\tools\make_manifest.py

The scripts need Python 3 with numpy, as the converter does.


Settings
~~~~~~~~

In the game: MODS, then SynthWrapper. A switch for the whole mod (needs a
restart), FH6's own mix (each part at the level FH6 plays it; off: as
recorded), FH6's bang on an upshift, its pops when you lift off and its
lumpy idle with a race camshaft (all three need FH6's own mix), the
engine easing off for each upshift as it does in FH6, its full rise from
idle to full throttle as FH6 has it, a volume for every part of the sound, engine and turbo pitch,
which gearbox whine plays and how the rev limiter sounds. A slider is heard as it moves and is saved
a second later. Every setting, and a few more, is in SynthWrapper.ini
with a note on what it does.


Good to know
~~~~~~~~~~~~

  - A car's sound is loaded the first time you hear the car, and freed a
    minute after you leave it. In that first fraction of a second the car
    plays its FH2 sound.
  - With FH6's own mix on, a volume at 100 is FH6's level for that part.
    If you turned parts up or down before 0.9, put them back to 100
    (the gear lever to 40, the reverse tone to 50) and adjust from there.
  - The gear lever and the cabin hum are heard in the cockpit camera only,
    as in FH6.
  - The lumpy idle with a race camshaft is heard off the throttle only, on
    cars with an exhaust sound of their own. CamLope=2 in SynthWrapper.ini
    keeps it on the throttle too, under 1,500 rpm, as FH6 has it.
  - A car idles at its own revs, its sound slowed to them where the car
    idles lower than the sound's rev range starts, as in FH6. "Idle at the
    car's own revs" on the MODS page switches that off (the idle then
    sits higher on such cars, as before 0.9).
  - On a light, steady throttle the engine keeps an evener level than
    before 0.9, where it could sag and swell by a few dB. "Steady
    part-throttle level" on the MODS page switches that off.
  - With the clutch in or in neutral the engine's note follows the rev
    counter straight away: a blip at a standstill, a rev-matched
    downshift. "Quick revs with the clutch in" on the MODS page switches
    that off. In gear the revs are eased as before ("Rev smoothing").
  - In gear the note is not left more than about a semitone behind the
    rev counter: wheelspin, a hard lift, the revs dropping after a gear
    change. "Revs catch up in gear" on the MODS page switches that off.
  - Where two recordings of the engine play together the level stays
    that of the recordings (before 0.9 it rose by up to 3 dB there).
    "Even level between recordings" on the MODS page switches that off.
  - "Steady choice of recording" on the MODS page (off by default) is one
    to try: in gear the choice between the engine's steady recordings
    and its accelerating ones then goes by the trend of the revs, so a
    steady pull stays on one of them instead of flicking between the
    two. The accelerating sound comes in a little later for it.
  - Gearbox whine follows the gearbox you have fitted (before 0.9 it
    followed the engine's upgrade). "Gearbox whine type" on the MODS page
    picks one yourself, or "By engine upgrade" for the earlier way.
  - Other drivers' cars with FH6 sounds are mixed the way FH6 mixes a
    car that isn't yours: a louder turbo and backfires, a steady gearbox
    whine, no lift at idle. "FH6's mix for other cars" on the MODS page
    switches that off (they are then mixed like your own car).
  - "FH6's low cut" on the MODS page (on by default) takes the deep
    throb under an idling engine (under about 40 Hz) off FH6 engine
    sounds and makes the bass just above it a touch fuller. Switch it
    off for FH2's own mixer as it is. LowCut=2 in SynthWrapper.ini
    takes the throb off and leaves the bass as it was.
  - FH6 engine sounds get the tone FH6's own mixer gives them: a little
    brighter at the top and a touch less boom at 120 Hz, and on your own
    car the exhaust a little crisper. "FH6's equalisers" on the MODS
    page switches that off.
  - FH6 engine sounds are as bright as FH6 plays them: everything from
    about 350 Hz up a little stronger. "FH6's brightness" on the MODS
    page switches that off.
  - "Cinematic mode" on the MODS page (off by default) is not FH6's
    sound: it makes every car boomy and loud, the way a film would mix
    it, with a bigger echo in tunnels and louder bangs and pops.
    "Cinematic strength" sets how far it goes. It keeps the engine's
    peaks under full scale at the default volume; if the sound still
    distorts with it, turn the strength or the engine sound volume down.
  - If the game is a build SynthWrapper doesn't know, it stays off and
    says so in fh2-mods\platform.log. Problems are reported there too.


Uninstall
~~~~~~~~~

Delete fh2-mods\SynthWrapper.dll and the fh2-mods\SynthWrapper folder.


Licence
~~~~~~~

GPL-3.0, see LICENSE.txt. FH6's audio is not part of this mod.
