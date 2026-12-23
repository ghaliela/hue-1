# What HUE-1 is made of

HUE-1 is under the Mozilla Public License 2.0 ([LICENSE](LICENSE)).

| Part | From | Licence |
| --- | --- | --- |
| Drivers, update loader, build tools, simulator, `web/device.js` and the drawn FM-1 (both adapted) | [fm1-base](https://github.com/charlesvestal/fm1-base), a submodule here | MPL-2.0; its `LICENSING.md` lists every part |
| FM-1 hardware support | felucca-bsp, a submodule of fm1-base | its own `LICENSE` |
| Bluetooth: Optimist's own stack by Henri David, as fm1-base carries it (`fm1-base/bt/`) | [Optimist](https://github.com/w0ts/optimist) | GPL-3.0-only or MPL-2.0; used here under MPL-2.0 |
| Bluetooth sound: Android's SBC encoder, Copyright 1999-2012 Broadcom Corporation | AOSP, `fm1-base/bt/br/sbc/` | Apache-2.0 (`fm1-base/LICENSES/`) |
| Bluetooth pairing keys: micro-ecc, Copyright 2014-2015 Kenneth MacKay | `fm1-base/bt/br/uECC.c` | BSD-2-Clause (`fm1-base/LICENSES/`) |
| Bluetooth radio tables and calibration, from JieLi's SDK and M-VAVE's V15, changed | felucca-bsp, `fm1-base/bsp/chip/` | Apache-2.0 |
| Fonts on the device | Barlow and Terminus | SIL OFL 1.1 |
| Fonts on the page | M PLUS Rounded 1c, Mochiy Pop One, Barlow Semi Condensed, loaded from Google Fonts | SIL OFL 1.1 |

All sounds are made in code; there are no samples. The tunes in `songs/songs.txt` and `hue1/mixes.h` are traditional or
old enough to be in the public domain, in simple arrangements made for this project. "Night Bus" is an original tune.

M-VAVE and FM-1 are names of their owner. HUE-1 is an independent project, not made or approved by M-VAVE.
