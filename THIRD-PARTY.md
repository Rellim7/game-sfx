# What GAME SFX is made of

GAME SFX's own code is MIT (`LICENSE`). The package and the pages in `dist/` also contain:

| Part | By | Licence |
| --- | --- | --- |
| The sound engine, 14 of the banks, the sequencer: [BIG SCREEN SFX](https://github.com/pfkellogg/fm1-sfx) | Patrick Kellogg | MIT (`LICENSE`) |
| The platform, installer, browser FM-1 and update loader: [fm1-base](https://github.com/charlesvestal/fm1-base), at the commit `base/` links | Charles Vestal and contributors (its `LICENSING.md`) | MPL-2.0 (`LICENSES/MPL-2.0.txt`) |
| The chip drivers: [felucca-bsp](https://github.com/hugelton/felucca-bsp), in fm1-base | Leo Kuroshita and contributors | MPL-2.0 |
| Three boot and settings files in the package, from JieLi's [AC79 SDK](https://gitee.com/Jieli-Tech/fw-AC79_AIoT_SDK) | Zhuhai Jieli Technology | Apache-2.0 (`LICENSES/Apache-2.0.txt`) |
| The Barlow typeface | The Barlow Project Authors | OFL-1.1 (`LICENSES/OFL-1.1.txt`) |

The sounds are synthesised by the code. There are no recordings.
