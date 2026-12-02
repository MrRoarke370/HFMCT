# HellForge Mod Conflict Tool (HFMCT)

A lightweight, **100% offline** conflict scanner, Lua 5.1 script inspector, load-order advisor, and compatibility checker built for **HellForge 0.5+** on **Windows** and **Linux / Steam Deck**.

---

## What's New in v0.5.0

* **Lua 5.1 vs. LuaJIT Compatibility Scanner:** Inspects `.lua` scripts inside `.zip` archives and folders for legacy LuaJIT syntax (`ffi`, `bit`, `jit`, `goto`, and `ULL` literals) that fails on Helldivers 2's Lua 5.1 engine.
* **Duplicate Lua Script Path (`mods/.../*.lua`) Collision Detection:** Flags when two active mods ship the exact same relative Lua script path so one doesn't silently shadow the other.
* **Loader Requirement, 4 MB Size & Translation Pack Checks:** Detects `-- HD2-Requires: chef-shared-loader` headers, flags `.lua` scripts exceeding Chef Shared Loader's 4 MB cap, and identifies translation packs so they stay placed directly below their base mod.
* **Byte-for-Byte Identical Shared Asset Filtering (CRC32):** Compares CRC32 checksums and file sizes on shared `.patch_` archives—downgrading byte-for-byte identical files to `[INFO]` instead of false `[PRIORITY NOTE]` warnings.
* **Cleaner Plain-English Reports:** Strips Nexus upload timestamps and 5-digit Nexus mod IDs from mod display names (while preserving full file paths under `Location:`) and delivers an action-first **Ready to play** / **Action needed** status verdict.
* **Modular `src/` Architecture (`0100`–`1500`):** Organized into 15 modular C source files plus `src/hfmct.h` for clean cross-platform maintenance.

---

## Quick Start — Windows

1. Download **`HFMCT-v0.5.0.exe`** from the [Releases](https://github.com) page.
2. Double-click **`HFMCT-v0.5.0.exe`** (no installation or runtime dependencies required).
3. Click **Browse...** and select your HellForge root folder (e.g., `D:\HellForge`) or your `mods` subfolder (`D:\HellForge\mods`).
4. Click **Scan for Conflicts**.
5. Use the left sidebar (`01 OVERVIEW`, `02 OVERLAPS`, `03 LOAD ORDER`, `04 COMPATIBILITY`, `05 FULL REPORT`) to review results, or click **Copy** / **Save .txt** to export **`HFMCT_v0.5.0_Scan_Report.txt`**.

---

## Quick Start — Linux & Steam Deck (Desktop Mode)

1. Download **`HFMCT-v0.5.0-Linux`** from the [Releases](https://github.com) page.
2. Make the binary executable (right-click -> **Properties -> Permissions -> Allow executing file as program**, or run in terminal):
   ```bash
   chmod +x HFMCT-v0.5.0-Linux
   ```
3. Launch **`./HFMCT-v0.5.0-Linux`** (uses GTK3, pre-installed on SteamOS, Ubuntu, Fedora, Arch, and most Linux desktops).
4. Click **Browse...** and select your HellForge folder or Helldivers 2 `mods` directory (typically `~/.local/share/Steam/steamapps/common/Helldivers 2/mods`), then click **Scan for Conflicts**.

---

## Optional Custom Archive Hashlists

HFMCT includes built-in labels for common Helldivers 2 archives. To add custom archive descriptions offline:
* Place an `hd2sdk_archives.txt` file or a `hashlists/` folder containing `.txt` files next to the HFMCT binary using the format:
  ```text
  007e093ca718ca1a Weapons, Optics & Ballistics Archive
  ```

---

## Building from Source (`src/*.c`)

### Windows (MinGW-w64 GCC)
```bash
windres version.rc -O coff -o version.res
gcc -O2 -Wall -Wextra -DAPP_VERSION='"0.5.0"' src/*.c version.res -o HFMCT-v0.5.0.exe -mwindows -lcomdlg32 -lshell32 -lole32 -ldwmapi -lgdi32 -luser32
```

### Linux (GCC + GTK3)
```bash
sudo apt-get install -y gcc libgtk-3-dev pkg-config
gcc -O2 -Wall -Wextra -DAPP_VERSION='"0.5.0"' src/*.c -o HFMCT-v0.5.0-Linux \$(pkg-config --cflags --libs gtk+-3.0)
```
