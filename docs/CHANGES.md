# Changes

| Version | What |
|---|---|
| 0.1.0-0.1.13 | FH2's own dormant "PG Engine Synth" DSP fed FH6's grains (converter, CRLF .eng, whole-cycle loops, 16-bit scale); Engine+Exhaust merged; RPM/throttle easing; loops-only A/B; aligned loops and a compensated crossfade |
| 0.2.0 | P2: our own synth (the C++ port of prototype B) as our own FMOD DSP; matches B offline at 152 dB |
| 0.2.1 | probe: recording on the first full-throttle pull; the engine group's fields logged (gear, clutch, torques, boost) |
| 0.3.0-0.3.2 | P3: clean shifts, FH6's gear crack, the rev limiter (bounces on top of the engine); recordings saved as they go |
| 0.4.0 | P4: supercharger grain set (RPM x3, boost), backfire pops, throttle body |
| 0.4.1-0.4.2 | probes for P5; the 0.1.9 chain logger removed (it polled a channel group the upgrade screen freed: a crash) |
| 0.5.0-0.5.2 | P5: car packs declare their engine sound (platform list, name swap at the event path builder); upgrade levels; a separately recorded exhaust plays in the Engine group; recording off by default |
| 0.6.0 | the tunnel boom: the car's own reverb, from the game's tunnel send |
| 0.7.0-0.7.3 | a car pack's car is never silent (a stock sound name in its SQL, renamed to its own); a sweep's top grains; electric cars (Data_Motor renamed; equal loop and grain rates as a switch) |
| 0.7.4 | the throttle body only on a stab at or above ThrottleBodyMinRpm (3,000), as loud as the revs against the redline (it clicked on every blip) |
