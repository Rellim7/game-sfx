# Installing GAME SFX on the FM-1

File: `game-sfx.fwsc` (616,895 bytes, version 1.2, identity FM-1_478010200, build CCB77E4F)
SHA-256: `e14d203cd7e564b12cc9c4c123aca1bd8ba5627f2549473a54ad29fbaa21fa6b`

This is version 1.2. Version 1.1 was tested on a real FM-1; 1.2 not yet. It replaces the firmware on the FM-1, and what that firmware saved
may be lost.

## From the browser

1. Close M-Flasher and anything else that uses MIDI. If the FM-1 is in download mode (Windows shows an empty disk, "WL82 UBOOT1.00"),
   unplug it and switch it off and on: the web installer needs its normal firmware running. Don't let Windows format that disk.
2. Connect it straight to the PC with a USB **data** cable. Open `dist/install.html` in Chrome or Edge.
3. Press **Install**, tick the backup box, press **Install** again and allow MIDI.
4. Don't unplug or switch off until the page says **Done**. If it stops part-way, replug and press Install again: it carries on.

If the page says the FM-1 runs M-VAVE's Open firmware, put the stock firmware back first (lower on the same page).

## A full backup first (optional, M-Flasher)

The browser can't copy the whole flash. [M-Flasher](https://github.com/jvitkauskas/m-flasher/releases) can: click **DOWNLOAD MODE**,
**Back up the whole flash**, then **Save full backup**, and keep the `.bin` and `.json` together. It also offers
**m-bootloader**, a replacement bootloader. That is optional: answer No. Neither the backup nor GAME SFX needs it.

## First checks

- Turn MASTER down first, then play a few white keys.
- Hold many keys at once in the busiest banks. Crackling means the processor isn't keeping up: note the bank.
- Keep a sound (EDIT, then SAVE twice), switch off and on, and see that it is still there.

## Going back

- **While GAME SFX runs (or its SAFE MODE):** use your groovebox firmware's own web installer, or "Back to the stock firmware"
  on `install.html`.
- **To a full backup, or if it won't start:** hold **REC** while switching on for download mode, then **Restore a backup** in M-Flasher.
  If GAME SFX fails to start twice it shows SAFE MODE; REC works there too. If safe mode also fails twice, the FM-1 enters
  download mode by itself.
