# HUE-1: rules for working here

## Crashes are unacceptable

This firmware runs on other people's FM-1s. A crash is a release blocker, however rare, and nothing may ever leave an
FM-1 that doesn't start.

Before any firmware file is given to anyone, the owner included:

1. `./test.sh` passes. `release.sh` runs it and refuses to build otherwise.
2. `./stress.sh` passes: random hands on everything, with memory checks, then the real `.fwsc` in the strict emulator.
3. Every new screen, button, setting or connection is in `hue1/tests/`, and the random tests reach it. Check that they
   do (coverage, or a value in the flash): a test that never got there proves nothing.
4. A crash that was found gets a test that fails on the old code and passes on the new.
5. A change to input, drawing, sound, saving or connections is read by an independent reviewer looking only for crashes,
   stuck states and lost saves.
6. The tests run on the final file, not on a build from before the last edit.

Say what was not tested. The simulator and the emulator have no radio and no real USB device: Bluetooth, headphones and
USB keyboards count as untested until they were tried on a real FM-1. A public release waits for the owner's word that the
file works on theirs.

Code: a button may change the screen only in `input(1)`, never while one is being drawn. The app writes only its own save
sectors (`APP_STORE_MAP`). Anything read from flash, MIDI or a radio is checked before it is used as an index.
