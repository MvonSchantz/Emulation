# API Emulation Libraries

This repository contains various C/C++ libraries for emulating the APIs of a wide range of old hardware and third party libraries, with focus on APIs used for game development.

Copyright (c) 2026 Mattias von Schantz

...except:

- libpng 1.2.8, which is Copyright (c) 2004 Glenn Randers-Pehrson
- zlib 1.2.3, which is Copyright (c) 1995-2004 Jean-loup Gailly and Mark Adler
- libsmacker 1.2.0, which is Copyright (c) Greg Kennedy 2013-2021

## Libraries

### Base libraries

The following libraries are strictly not emulation libraries and not intended for direct consumption, but instead provide base support for the higher level emulation libraries.

| Name                  | Purpose                                                                        |
|-----------------------|--------------------------------------------------------------------------------|
| Direct3D11            | Direct3D 11 backend for video mode emulation.                                  |
| Direct3D9             | Direct3D 9 backend for video mode emulation (obsolete).                        |
| GameInput             | GameInput backend for generic input emulation services.                        |
| LibPNG                | Just regular libpng 1.2.8 and zlib 1.2.3, unmodified.                          |
| XAudio2               | XAudio2 backend for audio emulation.                                           |

### Emulation libraries

The following libraries emulate hardware or software APIs commonly used by DOS or early Windows era games.

| Name                  | Purpose                                                                        |
|-----------------------|--------------------------------------------------------------------------------|
| Console               | Text mode console emulation.                                                   |
| Dos                   | Generic (not compiler specific) emulation of services provided by BIOS or DOS. |
| GamePort              | Emulation of DOS gameport functionality (joystick) throgh the GameInput API.   |
| GeneralMIDI           | General MIDI emulation (TODO).                                                 |
| Glide2xEmulator       | Emulation of the 3Dfx Glide 2.x API over Direct3D 11.                          |
| Iso9660               | Data and music CD emulation through CD images.                                 |
| KeyboardGameInput     | Emulation of DOS keyboard functionality through the GameInput API.             |
| KeyboardRawInput      | Emulation of DOS keyboard functionality through the Raw Input API.             |
| MCGA                  | Emulation of MCGA/VGA Mode 13h video through the Direct3D 11 backend.          |
| MicrosoftDos          | Emulation of Microsoft C's BIOS and DOS services.                              |
| MilesSound            | Miles Sound System emulation through the XAudio2 API.                          |
| Mouse                 | Emulation of DOS mouse functionality (TODO).                                   |
| Smacker               | Smacker API emulation through libsmacker.                                      |
| SoundBlaster          | Emulation of DOS SoundBlaster audio playback through the XAudio2 API (TODO).   |
| SVGA                  | Emulation of SVGA/VESA BIOS Extensions through the Direct3D 11 backend (TODO). |
| WatcomDos             | Emulation of Watcom C's DPMI, BIOS and DOS services.                           |

### Other projects

| Name                  | Purpose                                                                        |
|-----------------------|--------------------------------------------------------------------------------|
| DirectPlay            | Microsoft DirectPlay header.                                                   |
| Emulation.Test        | Unit tests for the base and emulation libraries.                               |
| Glide2x.Logger        | glide2x.dll wrapper to log Glide API calls made to the real Glide 2.x driver.  |
| Glide2xEmulator.Tests | Glide2xEmulator test applications.                                             |
| Glide2xHardware       | glide2x.dll wrapper library for building against the real Glide 2.x driver.    |
| Glide2xHardware.Tests | Miscellaneous test applications for the Glide2xHardware library.               |
| MemoryModel16Bit      | Helper routines for dealing with 16 bit memory models.                         |
| MilesSound.Tests      | Test applications for the MilesSound emulation library.                        |
| Smacker.Tests         | Test applications for the Smacker emulation library.                           |
| XAudio2.Tests         | Test application for the XAudio2 base library.                                 |