/* SPDX-License-Identifier: MIT */
/* Sounds over USB-MIDI SysEx, between the FM-1 and the studio: F0 7D 47 46 58 cmd slot [record, pack7] F7.
 * From the computer: WHO; GET a slot; PUT a slot (kept in RAM); PLAY a record without keeping it; COMMIT the slots to
 * flash. The FM-1 answers each with cmd | 40h, the slot and, for WHO its slot count, for GET the record, else 1 = done,
 * 0 = refused. */
#pragma once
#define LK_ID0 0x7Du
#define LK_ID1 0x47u
#define LK_ID2 0x46u
#define LK_ID3 0x58u
#define LK_HEAD 6u                       /* the four id bytes, cmd, slot */
#define LK_REPLY 0x40u
enum { LK_WHO = 1, LK_GET, LK_PUT, LK_PLAY, LK_COMMIT };
