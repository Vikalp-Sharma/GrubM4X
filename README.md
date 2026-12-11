<div align="center">

# GrubM4X

*Pure full-screen `1920×1080` UEFI Dual-Boot Selector with Left/Right Porsche headlight switching — zero menu box, zero black console flash.*

[![Firmware](https://img.shields.io/badge/UEFI-GOP%20x86__64%20EFI-3776AB?style=for-the-badge&logo=linux&logoColor=white)](#how-it-works)
[![Resolution](https://img.shields.io/badge/Display-1920x1080%20Full%20Screen-00B4D8?style=for-the-badge)](#controls)
[![OS%20Support](https://img.shields.io/badge/Dual--Boot-Windows%20%7C%20Fedora-294172?style=for-the-badge&logo=fedora&logoColor=white)](#controls)
[![License](https://img.shields.io/badge/License-All%20Rights%20Reserved-red?style=for-the-badge)](LICENSE)

[Controls](#controls) • [How It Works](#how-it-works) • [Quickstart](#quickstart) • [Configuration](#configuration) • [Uninstalling](#uninstalling) • [License](#license)

</div>

---

## Controls

Only the 2 full-screen Porsche images appear on screen — **no menu box, no OS names, no terminal overlay**:

| Key | Image Shown | Target OS |
| :--- | :--- | :--- |
| **`←` Left Arrow** | **`Car-1.png`** (Left headlight lit) | **Windows** (`\EFI\Microsoft\Boot\bootmgfw.efi`) |
| **`→` Right Arrow** | **`Car-2.png`** (Right headlight lit) | **Fedora Linux** *(Default)* (`\EFI\fedora\grubx64.efi`) |
| **`Enter`** | *(gradual `260ms` fade to black)* | **Dims smoothly to black and boots selected OS** without any terminal box |

- Defaults to **Right (`Car-2.png` / Fedora Linux)** and silently auto-boots after `timeout` seconds (`5s` default) if untouched.
- Pressing `←` or `→` cancels the auto-boot timer and performs a subtle `~110ms` GOP smoothstep crossfade between the headlights.

---

## How It Works

```mermaid
flowchart LR
    UEFI["UEFI Firmware Boot0003: GrubM4X"] --> Init["grubm4x.efi (GOP 1920x1080)"]
    Init --> Right["Car-2.png — Right / Fedora (Default)"]
    Right -->|"Left Arrow (smoothstep crossfade)"| Left["Car-1.png — Left / Windows"]
    Left -->|"Right Arrow (smoothstep crossfade)"| Right
    Left -->|"Enter"| Win["LoadImage + StartImage: bootmgfw.efi"]
    Right -->|"Enter or Timeout"| Fed["LoadImage + StartImage: grubx64.efi (hidden timeout=0)"]
```

- Built directly as a standalone freestanding 64-bit UEFI application ([`src/grubm4x.c`](src/grubm4x.c), [`src/png_decode.h`](src/png_decode.h)) using `x86_64-w64-mingw32-gcc` with zero external libraries.
- Decodes `Car-1.png` and `Car-2.png` straight into UEFI Graphics Output Protocol (`GOP`) pixel buffers, computing the dirty region for fast, tear-free headlight crossfades.
- Hands Fedora off cleanly via `GRUB_TIMEOUT=0` + `GRUB_TIMEOUT_STYLE="hidden"` + `GRUB_TERMINAL_OUTPUT="console"`, and chainloads Windows directly — eliminating GRUB's menu box and black console window completely.

---

## Quickstart

```bash
git clone https://github.com/Vikalp-Sharma/GrubM4X.git
cd GrubM4X
chmod +x install.sh uninstall.sh
sudo ./install.sh
```

What [`install.sh`](install.sh) does:
1. Rebuilds `grubm4x.efi` cleanly if `x86_64-w64-mingw32-gcc` is present.
2. Installs `grubm4x.efi`, `Car-1.png`, `Car-2.png`, and `grubm4x.cfg` into `/boot/efi/EFI/GrubM4X/`.
3. Installs [`sync.sh`](sync.sh) to `/usr/local/sbin/grubm4x-sync`, kernel hook [`99z-grubm4x-sync.install`](hooks/99z-grubm4x-sync.install) to `/etc/kernel/install.d/`, and systemd units [`grubm4x-sync.path`](hooks/grubm4x-sync.path) + [`grubm4x-sync.service`](hooks/grubm4x-sync.service).
4. Runs initial sync (`grubm4x-sync --force`): preserves `/etc/default/grub` and `/boot/efi/EFI/fedora/shim.efi`, generates lossless `.gm4x` caches, sets the latest Fedora kernel as default (`BLS` + `grubenv` + `grub.cfg`), configures silent zero-flash GRUB handoff, and places `grubm4x.efi` at `\EFI\fedora\shim.efi` so HP/Insyde firmware cannot skip it.

---

## Automatic Kernel & Shim Sync

[`sync.sh`](sync.sh) (`/usr/local/sbin/grubm4x-sync`) keeps **GrubM4X** automatically synchronized across Fedora kernel upgrades and `shim-x64` package updates:

- **Kernel install / remove hook (`/etc/kernel/install.d/99z-grubm4x-sync.install`)**: Automatically updates `/boot/loader/entries/*.conf` titles, switches `grubby --set-default` and `grubenv` (`saved_entry`) to the newest installed kernel, and regenerates `/boot/grub2/grub.cfg` when needed.
- **Systemd path & boot watcher (`grubm4x-sync.path` / `grubm4x-sync.service`)**: Watches `/boot/efi/EFI/fedora/shim.efi`, `/boot/loader/entries`, and `/etc/default/grub`. If a Fedora `shim-x64` update overwrites `shim.efi`, it backs up the new upstream shim to `/boot/efi/EFI/GrubM4X/shim.efi.orig` and immediately restores `grubm4x.efi`.

Run manually at any time with:

```bash
sudo grubm4x-sync --force
```

---

## Configuration

Edit `/boot/efi/EFI/GrubM4X/grubm4x.cfg` (or [`grubm4x.cfg`](grubm4x.cfg) before installing):

```ini
default=right
timeout=5
fade_ms=110
fade_out_ms=260
```

Set `timeout=0` to disable automatic default boot and always wait for `Enter`.

---

## Repository Structure

```text
GrubM4X/
├── Car-1.png          # 1920x1080 Left headlight ON (Windows)
├── Car-2.png          # 1920x1080 Right headlight ON (Fedora, Default)
├── src/
│   ├── grubm4x.c      # Standalone UEFI GOP boot selector & crossfade engine
│   └── png_decode.h   # Freestanding RFC-1951 inflate + PNG decoder
├── hooks/
│   ├── 99z-grubm4x-sync.install # Kernel add/remove auto-sync hook
│   ├── grubm4x-sync.path        # Watches shim.efi, BLS entries & grub config
│   └── grubm4x-sync.service     # Oneshot sync unit
├── grubm4x.efi        # Precompiled x86_64 UEFI application
├── grubm4x.cfg        # Default side, silent timeout & transition duration
├── install.sh         # Automated ESP, UEFI BootOrder & hook installer
├── sync.sh            # Idempotent kernel, grub.cfg, cache & shim syncer
├── uninstall.sh       # Cleanly removes UEFI entry, hooks & restores GRUB
├── README.md          # Documentation
└── LICENSE            # Proprietary All-Rights-Reserved license
```

---

## Uninstalling

```bash
sudo ./uninstall.sh
```

Removes the `GrubM4X` UEFI boot entry, deletes `/boot/efi/EFI/GrubM4X`, restores your original `/etc/default/grub`, and regenerates `/boot/grub2/grub.cfg`.

---

## License

Copyright (c) 2026 Vikalp Sharma. **All Rights Reserved.**  
Strict No-Copy Proprietary License — copying, redistribution, modification, or derivative use is strictly prohibited without prior written permission. See [`LICENSE`](LICENSE).
