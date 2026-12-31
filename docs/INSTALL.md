# Project Arcadia Install Guide

> [!TIP]
> Back to [Main README](../README.md) | [Hardware Ports](../ports/README.md) | [Website](https://mehuljain866.github.io/Project-Arcadia/) | [Latest Release (`v2.2.3`)](https://github.com/mehuljain866/Project-Arcadia/releases/latest)

---

## Choose your console / processor

Pick the chip inside your handheld. **Never mix files across processors.**

| Console / Board | Processor & RAM | Install type | Status | Jump to steps |
| :--- | :--- | :--- | :--- | :--- |
| **R36S V2.7 clone** (`HC16E3100V20`) | **HiChip E3100** (`mipsel`, 128 MB) | Full OS image on SD card | **Latest `v2.2.3`** (`v2.1.5` HW-tested base pinned) | [Install on HiChip E3100 →](#hichip-e3100) |
| **R36S `GA36-MB` clone** | **Allwinner A33** (`armv7hf`, 512 MB) | Non-destructive overlay | VM-verified, hardware test pending | [Install on Allwinner A33 →](#allwinner-a33) |
| **R36S / R36H** (`R36S-V12`, Panels 0–5) | **Rockchip RK3326** (`aarch64`, 1 GB) | Non-destructive overlay | Experimental, hardware test pending | [Install on Rockchip RK3326 →](#rockchip-rk3326) |
| **Not sure which chip you have?** | Check your board or stock SD card | Quick ID guide | — | [How to check →](#how-to-check) |

> [!WARNING]
> **HiChip E3100, Allwinner A33, and Rockchip RK3326 are not interchangeable.** Never run HiChip boot-sector tools (`Fix Card`, `Open Card`, `Close Card`, `Restore Stock OS`) on non-HiChip SD cards. **Data Frog SF3000 / GB350 owners:** your handheld shares the same HiChip `HC16xx` / `E3100` (`C3100`) MIPS kernel family (`linux-hichip`), **but** SF3000 uses an `854×480` 16:9 display and a different bootloader/board config — do **not** flash R36S V2.7's `advapi32.dll` or scramble sector 0 on an SF3000 or GB350 card. `Project.Arcadia.Manager.exe` disables incompatible actions automatically once you select your chip.

---

## HiChip E3100

**Applies to:** R36S V2.7 clone (`HC16E3100V20`), single-core MIPS 74Kc, 128 MB RAM.  
**OS base:** `nzeus-deck` (Siarhei Volkau's `linux-hichip` `hc16xx-7.2` kernel) + Debian 12 (Bookworm) `mipsel`. Boots entirely from the SD card (`cubegm/advapi32.dll`) without modifying internal NOR flash.

### Already running Project Arcadia? (One-click update)

1. Download **[`Project.Arcadia.Manager.exe` (`v2.2.3`)](https://github.com/mehuljain866/Project-Arcadia/releases/latest/download/Project.Arcadia.Manager.exe)** (or run **`update.bat`**).
2. Plug in your Arcadia SD card and click **Update OS (Keep Data)**.
3. It downloads `nzroot.img.gz` from [`v2.2` (Latest, `v2.2.3`)](https://github.com/mehuljain866/Project-Arcadia/releases/latest), verifies SHA-256 (`6a440aa232f5db3d3571df26b0ba4a4df777097da73b05a8facf961476df3ce7`), shows live progress bars across download/extract/copy/verify, updates only `nzroot.img`, and keeps all ROMs, covers, saves, music, and photos intact.

### First-time install (stock card or blank spare SD card)

1. **Easiest (one-click inside Manager):** Open **[`Project.Arcadia.Manager.exe` (`v2.2.3`)](https://github.com/mehuljain866/Project-Arcadia/releases/latest/download/Project.Arcadia.Manager.exe)**, select **HiChip E3100**, and click **Install / Reinstall OS** (or **New Blank SD Card**). It offers a full read-only `.img` SD backup first, then automatically downloads `Arcadia-OS.zip`, `nzroot.img.gz` (`v2.2.3`, SHA-256 verified), and `nzdata.img` (`v2.0`) straight from GitHub.
2. **Manual alternative:** Download these 3 files:
   - **[`Arcadia-OS.zip`](https://github.com/mehuljain866/Project-Arcadia/releases/latest/download/Arcadia-OS.zip)** from `v2.2` *(includes `Project.Arcadia.Manager.exe` `v2.2.3`, all 10 `.bat` scripts, `more\installer\*`, `card\cubegm\*`, `Arcadia-OS-Guide.pdf`)*
   - **[`nzroot.img.gz`](https://github.com/mehuljain866/Project-Arcadia/releases/latest/download/nzroot.img.gz)** from `v2.2` *(extract to `nzroot.img`; pinned HW-tested [`v2.1.5`](https://github.com/mehuljain866/Project-Arcadia/releases/tag/v2.1.5) also stays available)*
   - **[`nzdata.img`](https://github.com/mehuljain866/Project-Arcadia/releases/download/v2.0/nzdata.img)** from `v2.0` *(needed once for first-time installs)*
2. Extract `Arcadia-OS.zip` to a folder on Windows 10/11.
3. Place both extracted files (**`nzroot.img`** and **`nzdata.img`**) inside **`card\nzeus\`** in that extracted folder.
4. Pick your install method:
   - **Recommended (spare blank SD card, 8 GB+):** Double-click **`install-new-card.bat`**.
     - *Have your original stock card?* Choose option **1**. Your stock card is only read once to copy `cubegm\Bubbles.scr` and stays completely untouched.
     - *Lost your original stock card (V2.7 only)?* Choose option **2**. Arcadia uses the built-in `more\installer\rescue-board.scr` (verified by SHA-256) to create an Arcadia-only card.
   - **R36SX V2.6 (unlocked bootloader — experimental, awaiting first hardware test):** V2.6 uses **plain unencrypted `uImage` files** and an **open (unscrambled) FAT32 MBR**. Use a **spare blank FAT32 SD card** and run **`ports\r36s-hichip\install-v26.bat`** (downloads plain `vmlinux.uImage` + `avp.uImage` from [`boot-v2.6-v2.1.5`](https://github.com/mehuljain866/Project-Arcadia/releases/tag/boot-v2.6-v2.1.5), copies your stock V2.6 card's `cubegm\Bubbles.scr` read-only, downloads `nzroot.img`/`nzdata.img`, verifies SHA-256, and leaves MBR open). Never use V2.7's `advapi32.dll` or scramble sector 0 on V2.6.
   - **Install over your existing R36S stock card:** Double-click **`install.bat`**. Your stock boot files are backed up to `nzeus\backup\` so `uninstall.bat` can restore them.
   - **GUI alternative:** Open **`Project.Arcadia.Manager.exe`** inside the same extracted folder, pick **HiChip E3100**, and click **New Blank SD Card** or **Install OS**.
5. Wait for the SHA-256 verification to finish, eject the SD card, insert it into your console, and power on. First boot takes about 30 seconds.

### Managing your HiChip card later

- **Copy ROMs / videos / music / photos on Windows:** Run **`OPEN-CARD.bat`** (unscrambles sector 0 and opens Explorer). When done, close Explorer and run **`CLOSE-CARD.bat`** (fetches missing box art and safely restores sector 0 before unplugging).
- **Or use USB-C MTP:** Power on the console, plug the bottom OTG port into Windows, and drag files in directly.
- **Need logs for a bug report?** Run **`collect-logs.bat`**.
- **Repair a read-only / glitched card:** Run **`FIX-CARD.bat`**. (Checks for `nzroot.img` and `nzdata.img` *before* asking to erase anything.)

---

## Allwinner A33

**Applies to:** R36S `GA36-MB` clones (ARMv7 Cortex-A7, Mali-400 MP2, 512 MB RAM).  
**Status:** Verified in a 512 MB Cortex-A7 ARMv7 Linux VM; physical `GA36-MB` hardware testing is pending.

This is a **non-destructive overlay** that runs on top of your existing EmuELEC SD card. It never touches your kernel, bootloader, or `script.bin`.

### One-click Windows install (no SSH required)

1. Keep your working stock EmuELEC SD card (for a blank card, clone your stock backup `.img` first).
2. Download **[`Project-Arcadia-A33-Overlay-v2.2.zip`](https://github.com/mehuljain866/Project-Arcadia/releases/download/v2.2/Project-Arcadia-A33-Overlay-v2.2.zip)** and extract it.
   - *Or* open **`Project.Arcadia.Manager.exe`**, select **Allwinner A33 · 512 MB**, and click **Install Arcadia Port**.
3. Plug your EmuELEC SD card into your Windows PC and double-click **`install-a33.bat`**.
   - Lists **removable drives only** so you cannot accidentally target your Windows drive.
   - Copies static zero-dependency ARMv7 binaries (`arcadia-home`, `arcadia-taskmgr`, `arcadia-xinput`, `arcadia-usbhid`, `arcadia-screen`), `nano_j2me_libretro.so`, 10 native `.arc` games, and portable USB/Deck/update scripts.
   - Drops **`Project Arcadia.sh`** into your `ports\` folder. On read-only squashfs rootfs (stock EmuELEC 4.7), it falls back cleanly to `/storage/arcadia`.
4. Eject safely, boot your handheld, and open **Ports → Project Arcadia**.

### Manual shell install (optional)

Copy `r36s-a33/` onto the handheld and run `sh install-overlay.sh`.

### Stock card unreadable on Windows? (`TFGPT001` / `RD36_V1.2`)

Many Allwinner A33 (`RD36_V1.2`) stock cards hide their real GPT partition table behind **`TF`** (`54 46` at sector 0) and **`TFGPT001`** (instead of `EFI PART`), so Windows shows the card as unreadable/RAW (**never click Format**).

1. Make a raw `.img` backup of the stock card and clone it onto a **spare 16 GB+ SD card** (keep your original stock card safe).
2. *(Optional diagnostics)* Run **[`inspect-a33-img.bat`](../ports/r36s-a33/inspect-a33-img.bat)** (100% read-only) to generate `a33-report.txt` on your Desktop with every partition's size, filesystem, and label.
3. Open **[`Project.Arcadia.Manager.exe` (`v2.2.3`)](https://github.com/mehuljain866/Project-Arcadia/releases/latest/download/Project.Arcadia.Manager.exe)**, select **Allwinner A33**, and click **`Open Card (TFGPT001)`** (or run [`tfgpt-card.bat`](../ports/r36s-a33/tfgpt-card.bat) + [`TfgptCard.psm1`](../ports/r36s-a33/TfgptCard.psm1)). It unlocks the `FAT32` partitions losslessly (preserving original CRC32 mode) and writes `a33-folders.txt` to your Desktop.
4. Click **`Close Card (TFGPT001)`** before unplugging so `TF` + `TFGPT001` are restored cleanly for booting.

See [ports/r36s-a33/PORT.md](../ports/r36s-a33/PORT.md) and [A33-COMPAT.md](../ports/r36s-a33/A33-COMPAT.md) for full details.

---

## Rockchip RK3326

**Applies to:** R36S / R36H (`R36S-V12`, Panels 0–5, ARM64 Cortex-A35, Mali-G31 MP2, 1 GB RAM).  
**Status:** Experimental (cross-compiled ARM64 binaries); physical hardware testing is pending.

This is a **non-destructive overlay** for an existing ArkOS, dArkOS, AmberELEC, ROCKNIX, or Zenith SD card. It never touches your bootloader, kernel, or panel `.dtb` file.

1. Keep your existing working SD card intact.
2. Download **[`Project-Arcadia-RK3326-Overlay-v2.2.zip`](https://github.com/mehuljain866/Project-Arcadia/releases/download/v2.2/Project-Arcadia-RK3326-Overlay-v2.2.zip)** and extract it.
   - *Or* open **`Project.Arcadia.Manager.exe`**, select **Rockchip RK3326 · 1024 MB**, and click **Install Arcadia Port**.
3. Copy the extracted `r36s-rk3326/` folder onto the console (via SD card or SSH).
4. On the console, run:
   ```sh
   cd r36s-rk3326
   sudo sh install-overlay.sh
   ```
   Installs `arcadia-home`, `arcadia-taskmgr` (hold `FN` 3 s anywhere, or run `arcadia-taskmgr --daemon`), `arcadia-xinput`, `arcadia-usbhid`, `arcadia-screen`, `nano_j2me_libretro.so` (ARM64 JIT), 10 native `.arc` games, and portable USB/Deck/update scripts.

See [ports/r36s-rk3326/PORT.md](../ports/r36s-rk3326/PORT.md) for panel notes.

---

## How to check

Not sure which chip is in your handheld?

| Clue | HiChip E3100 | Allwinner A33 | Rockchip RK3326 |
| :--- | :--- | :--- | :--- |
| **Stock SD card in Windows** | Appears unreadable / asks to format (scrambled sector 0) | Shows `EMUELEC` / `script.bin` | Shows `BOOT` with `.dtb` files (e.g. `rk3326-r36s-linux.dtb`) |
| **Board marking** | `HC16E3100V20` (R36S V2.7 clone) | `GA36-MB` V1.0 / V1.2 | `R36S-V12` / `R36H` |
| **RAM** | 128 MB | 512 MB | 1 GB |
| **CPU** | Single-core MIPS 74Kc | Quad-core ARMv7 Cortex-A7 | Quad-core ARM64 Cortex-A35 |

> [!TIP]
> If Windows asks to **format** your stock R36S SD card when you plug it in, **click Cancel**. That usually means it is a HiChip E3100 card with a factory-scrambled boot sector. Use `OPEN-CARD.bat` instead.

---

## Troubleshooting

- **Windows Defender / SmartScreen warning on `Project.Arcadia.Manager.exe`:** Unsigned open-source hobby binary. Verify SHA-256 against the [`v2.2` release notes](https://github.com/mehuljain866/Project-Arcadia/releases/tag/v2.2) (`2f4621c4640e45c10b1da7b2552862ac1016267a2bdc7c307390f7fd4b7e5cc8`).
- **HiChip card stuck unreadable after unplugging:** Plug it back in, close any Explorer windows, and run `CLOSE-CARD.bat` (or `FIX-CARD.bat` if Windows reports read-only/corrupt).
- **A33/RK3326 USB controller / PC 2nd screen modes:** Require `CONFIG_USB_CONFIGFS_F_FS` and a UDC controller in your base OS kernel; MTP requires `umtprd`.
- **Full printable button diagram:** [Arcadia-OS-Guide.pdf](../Arcadia-OS-Guide.pdf).
