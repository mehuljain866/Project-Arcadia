# Arcadia OS Store Packages

Packages hosted here are downloaded automatically by the **STORE** tab inside **Project Arcadia Manager.exe** and installed directly onto your mounted SD card or over USB-C OTG MTP (`This PC\Arcadia OS`).

## Native C Ports (`store/native/`)
Compiled straight for the R36S V2.7 clone (`HiChip E3100`, `MIPS 74Kc`, `/dev/fb0`, zero emulator overhead):
- `2048.arc` (`15 KB`) with cover `store/covers/native/2048.png`
- `blocks.arc` (`17 KB`) with cover `store/covers/native/blocks.png`
- `snake.arc` (`15 KB`) with cover `store/covers/native/snake.png`
- `breaker.arc` (`12 KB`) with cover `store/covers/native/breaker.png`
- `skyhop.arc` (`12 KB`) with cover `store/covers/native/skyhop.png`
- `mines.arc` (`12 KB`) with cover `store/covers/native/mines.png`

Controls in all native C ports: D-Pad / Analog Stick to move, `A`/`B`/`X`/`Y` for actions, `SELECT + START` to exit back to HOME.

## Extra Libretro Cores (`store/cores/`)
Loaded directly from `/sdcard/nzeus/games/cores/` so you do not need to reflash `nzroot.img`:
- Atari 7800 (`prosystem_libretro.so`)
- Atari 2600 (`stella2014_libretro.so`)
- WonderSwan / Color (`mednafen_wswan_libretro.so`)
- PC Engine / TurboGrafx-16 (`mednafen_pce_fast_libretro.so`)
- PICO-8 (`fake08_libretro.so`)
- Sega Master System & Game Gear already work out of the box using the built-in Genesis Plus GX core.

## Java ME (J2ME)
The `JAVA` tab inside `arcadia-home` is ready for `.jar`/`.jad` files in `roms\java\`. Standard OpenJDK/FreeJ2ME exceeds the R36S clone's `128 MB` RAM budget, so no JVM runtime is bundled.
