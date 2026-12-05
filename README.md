<div align="center">

# GrubM4X

*Dual-headlight Porsche `1920×1080` **GRUB2 Bootloader Theme** switching seamlessly between **Fedora Linux (`Car-1.png`)** and **Windows (`Car-2.png`)** with a 4-frame optical crossfade.*

[![Bootloader](https://img.shields.io/badge/GRUB-2.12%20UEFI%20gfxmenu-3776AB?style=for-the-badge&logo=linux&logoColor=white)](#technical-architecture)
[![Resolution](https://img.shields.io/badge/Resolution-1920x1080%20Full%20HD-00B4D8?style=for-the-badge)](#features)
[![OS%20Support](https://img.shields.io/badge/Dual--Boot-Fedora%20%7C%20Windows-294172?style=for-the-badge&logo=fedora&logoColor=white)](#quickstart)
[![License](https://img.shields.io/badge/License-All%20Rights%20Reserved-red?style=for-the-badge)](LICENSE)

[TL;DR](#tldr) • [Features](#features) • [Architecture](#technical-architecture) • [Quickstart](#quickstart) • [Files](#repository-structure) • [Uninstalling](#uninstalling) • [License](#license)

</div>

---

## TL;DR

**GrubM4X** is a minimal, Porsche-themed `1920×1080` GRUB2 bootloader theme crafted for dual-boot **Fedora Linux + Windows** systems, keeping the car silhouette, `PORSCHE` wordmark, and both headlights completely clear behind a bottom-docked frosted glass menu.

- **Side-linked headlight modes**: Defaults to **`Car-1.png`** (left headlight lit → **Fedora Linux** default) and switches cleanly to **`Car-2.png`** (right headlight lit → **Windows Boot Manager**) via `/etc/grub.d/30_s_grubm4x`.
- **Subtle 4-frame micro-crossfade**: Steps smoothly through `20% → 40% → 60% → 80%` (`trans-1.png`–`trans-4.png`) flushed immediately with `clear` so frames never coalesce silently before transitioning or booting Windows.
- **One-command install & validation**: Run `sudo ./install.sh` to deploy `/boot/grub2/themes/GrubM4X`, enforce `1920x1080x32` GOP resolution, align `--class efi`, rebuild `/boot/grub2/grub.cfg`, and validate both `grub.cfg` and `grub_win.cfg` with `grub2-script-check`.

---

## Features

- **Unobstructed Frosted-Glass Bottom Dock**: Positioned cleanly inside the glossy floor reflection (`top = 85%`, `height = 12%`, `left = 32%`, `width = 36%`) below the front splitter.
- **Dual-Theme Interactive Switching**:
  - Default [`theme.txt`](theme.txt) loads **`Car-1.png`** with **Fedora Linux** first (`saved_entry`) and an optional **`Headlight View: Car-2 (Windows)`** toggle.
  - Companion [`theme_win.txt`](theme_win.txt) + generated `grub_win.cfg` loads **`Car-2.png`** with **Windows Boot Manager** highlighted first (`default=0`) and **`Headlight View: Car-1 (Fedora)`** to return.
- **Direct Windows Boot Transition**: Launching **Windows Boot Manager** straight from the default `Car-1.png` screen plays the `trans-1..4.png -> Car-2.png` headlight shift before chainloading `\EFI\Microsoft\Boot\bootmgfw.efi`.
- **Custom Vector Icons & Typography**: Crisp supersampled `22×22` icons (`fedora.png`, `windows.png`, `switch_win.png`, `switch_fed.png`, `efi.png`, `gnu-linux.png`) paired with converted Montserrat (`13/18px`) and Adwaita Mono (`14px`) `.pf2` fonts.
- **Animated Countdown HUD**: Razor-thin ice-cyan `+ progress_bar` (`bar_*.png` / `bar_hl_*.png`) + centered `@TIMEOUT_NOTIFICATION_SHORT@` indicator below the dock.

---

## Technical Architecture

```mermaid
flowchart LR
    Boot["GRUB 2.12 Boot (Car-1.png Default)"] --> Fed["Fedora Linux (blscfg)"]
    Boot --> WinDirect["Windows Boot Manager"]
    Boot --> SwitchWin["Headlight View: Car-2 (Windows)"]

    WinDirect -->|"trans-1..4 + clear -> Car-2.png"| Chain["chainloader bootmgfw.efi"]
    SwitchWin -->|"trans-1..4 + clear"| Mode2["grub_win.cfg + theme_win.txt (Car-2.png)"]
    Mode2 -->|"Headlight View: Car-1 (Fedora)"| Rev["trans-4..1 + clear -> grub.cfg"]
```

---

## Quickstart

```bash
git clone https://github.com/Vikalp-Sharma/GrubM4X.git
cd GrubM4X
chmod +x install.sh uninstall.sh
sudo ./install.sh
```

What [`install.sh`](install.sh) configures cleanly:
1. Installs all images, `.pf2` fonts, 9-slice UI panels, icons, and `.txt` themes into `/boot/grub2/themes/GrubM4X`.
2. Installs `/etc/grub.d/30_s_grubm4x` (dynamically probing live `/boot`, `/`, and EFI UUIDs to build `grub_win.cfg` and the main view-switch entry).
3. Patches `/etc/grub.d/30_os-prober` (4-frame `trans-1..4.png` transition before Windows chainload) and `/etc/grub.d/30_uefi-firmware` (`--class efi` icon alignment).
4. Updates `/etc/default/grub` (`GRUB_GFXMODE="1920x1080x32,1920x1080,auto"`, `GRUB_GFXPAYLOAD_LINUX="keep"`, `GRUB_THEME="/boot/grub2/themes/GrubM4X/theme.txt"`).
5. Regenerates `/boot/grub2/grub.cfg` and validates both `grub.cfg` and `grub_win.cfg` via `grub2-script-check`.

---

## Repository Structure

```text
GrubM4X/
├── Car-1.png                   # 1920x1080 default background (Left headlight ON — Fedora)
├── Car-2.png                   # 1920x1080 alternate background (Right headlight ON — Windows)
├── trans-1.png .. trans-4.png  # 20% / 40% / 60% / 80% optical crossfade transition frames
├── theme.txt                   # Primary Car-1.png GRUB2 theme definition
├── theme_win.txt               # Secondary Car-2.png GRUB2 theme definition
├── menu_*.png                  # Frosted obsidian-cyan 9-slice menu frame
├── select_*.png                # Ice-cyan selection highlight 9-slice pill
├── bar_*.png / bar_hl_*.png    # Animated countdown progress bar 9-slice textures
├── terminal_box_*.png          # Dark frosted terminal overlay box
├── *.pf2                       # Montserrat (13/18px) & Adwaita Mono (14px) GRUB fonts
├── icons/                      # fedora, windows, gnu-linux, switch_win, switch_fed, efi
├── install.sh                  # Automated theme installer & config validator
├── uninstall.sh                # Restores original GRUB configuration cleanly
├── README.md                   # Documentation
└── LICENSE                     # Proprietary All-Rights-Reserved license
```

---

## Uninstalling

```bash
sudo ./uninstall.sh
```

Removes `/boot/grub2/themes/GrubM4X` and `/etc/grub.d/30_s_grubm4x`, reverts the patches in `30_os-prober` and `30_uefi-firmware`, restores `/etc/default/grub`, and rebuilds `/boot/grub2/grub.cfg`.

---

## License

Copyright (c) 2026 Vikalp Sharma. **All Rights Reserved.**  
Strict No-Copy Proprietary License — copying, redistribution, modification, or derivative use is strictly prohibited without prior written permission. See [`LICENSE`](LICENSE). *(Embedded `.pf2` font bitmaps derive from Montserrat [OFL 1.1] and Adwaita Mono system fonts.)*
