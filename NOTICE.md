# What HUE-1 is made of

HUE-1 is under the Mozilla Public License 2.0 ([LICENSE](LICENSE)).

| Part | From | Licence |
| --- | --- | --- |
| Drivers, update loader, build tools, simulator, `web/device.js` and the drawn FM-1 (both adapted) | [fm1-base](https://github.com/charlesvestal/fm1-base), a submodule here | MPL-2.0; its `LICENSING.md` lists every part |
| FM-1 hardware support | felucca-bsp, a submodule of fm1-base | its own `LICENSE` |
| Fonts on the device | Barlow and Terminus | SIL OFL 1.1 |
| Fonts on the page | M PLUS Rounded 1c, Mochiy Pop One, Barlow Semi Condensed, loaded from Google Fonts | SIL OFL 1.1 |

All sounds are made in code; there are no samples. The tunes in `songs/songs.txt` and `hue1/mixes.h` are traditional or
old enough to be in the public domain, in simple arrangements made for this project. "Night Bus" is an original tune.

M-VAVE and FM-1 are names of their owner. HUE-1 is an independent project, not made or approved by M-VAVE.
