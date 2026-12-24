# Putting HUE-1 on your FM-1

**Read this first.** HUE-1 has run in an FM-1 emulator with both flash chips the FM-1 is sold with. Version 0.2.1 also runs on one real FM-1, installed over the stock V15 firmware. Installing another firmware over HUE-1, and HUE-1 over another firmware, worked there too. Any firmware install can, in the worst case, leave an FM-1 that doesn't start. Install it only if you accept that.

It replaces the FM-1's own firmware. Your sounds and songs from the original firmware may be lost, so save anything you care about first (sending your own songs to HUE-1 also uses flash that another firmware may have used). You can put the original firmware back later (below).

## Before you start

1. Download `hue1-0.2.1.fwsc` from the [releases](https://github.com/ghaliela/hue-1/releases).
2. Download M-VAVE's own firmware, so you have the way back ready: <https://www.m-vave.com/download>
3. Charge the FM-1, or leave it on USB power.
4. Use a USB **data** cable, plugged straight into the computer, not into a hub.
5. Close other music apps and browser tabs that use MIDI.

## Recommended: with M-Flasher

M-Flasher is a free app for the Mac. It saves a full backup and checks every write, so this is safer than the browser page. HUE-1 follows the package format it documents but has not been tried with it yet.

1. Open M-Flasher on the Mac and connect the FM-1 with a USB data cable.
2. Put the FM-1 in download mode:
   - if m-bootloader is on it, hold **REC** while switching it on;
   - if not, switch it on normally and press **DOWNLOAD MODE** in M-Flasher.
3. **Back up the whole flash**, then **Save full backup…**. Keep the `.bin` and `.json` files together. This is your way back, factory sounds included.
4. Choose **Install firmware (.fwsc)** and pick `hue1-0.2.1.fwsc`.
5. Leave the bootloader alone: don't install, replace or put back any bootloader. Read any warning before you accept it. If it says the package is for the wrong model, or wants to write the boot area, stop.
6. When it has finished checking, unplug the FM-1 and switch it off and on.

To go back: download mode again, then **Restore a backup**.

Why leave the bootloader alone: FM-1s sold since autumn 2026 have a newer flash chip (`0xB36014`). m-bootloader's own notes say one such unit didn't start after an early version, while another works with later ones. If yours is already installed and starts normally, keep it as it is.

## Or: with the browser installer

1. In this repository, make the installer page and start it:

   ```bash
   (cd fm1-base && .venv/bin/python tools/make_site.py ../hue1 ../hue1/build/hue1-0.2.1.fwsc 0.2.1 ../installer)
   ```

   ```bash
   python3 -m http.server 8770 --bind 127.0.0.1 --directory installer
   ```

2. Open <http://localhost:8770/install/> in **Chrome or Edge**. Safari can't do it.
3. Connect the FM-1 and switch it on normally.
4. Leave the **m-bootloader** box unticked. It replaces the part that starts the FM-1. It adds a recovery menu, but HUE-1 has not been tested with it.
5. Press **Install** and allow MIDI when the browser asks.
6. **Don't unplug or switch off** until the page says Done. The screen shows UPDATING or stays dark. It can take several minutes.

The FM-1 restarts on the lesson map. Press PLAY.

## First check on the real thing (2 minutes)

- The colours look right and the picture has no noise.
- Lesson 1 makes sound. If not, turn MASTER up.
- In "Loud and soft", a firm press makes a taller wave than a soft one.
- In "The pulse", tapping on the click says "Perfect" most of the time.
- SEQ opens the songs, ARP the mixes. In a mix, all four layers play without gaps or crackle.
- Finish lesson 1, switch off and on: the stars are still there.

If something is off, the installer page has **Report a problem**. Use it before you switch the FM-1 off, because the report is lost when the power goes.

## Testing for a full release

HUE-1 leaves beta once these have been done on a real FM-1:

- [x] installed over the stock V15 firmware (0.2.1, one unit)
- [x] installed over another firmware (0.2.1, one unit)
- [x] another firmware installed over HUE-1 (0.2.1, one unit)
- [ ] an interrupted update started again and finished
- [x] the first check above: screen, sound, keys and knobs, saved stars (0.2.1, one unit)

## Going back to the original firmware

On the same page, use **Back to the stock firmware** and choose the file you downloaded.

## If it doesn't start

1. After two failed starts it opens SAFE MODE: no sound, but USB works. Use the installer page to install again or go back to the original.
2. If safe mode fails too, the last resort is the community's rescue tool for Mac, which writes the original firmware back: <https://github.com/hugelton/felucca-bsp/tree/main/tools>. It downloads and runs code from the internet, so read it first. It has not been tried with HUE-1.
