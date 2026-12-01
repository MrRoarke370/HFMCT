# HellForge Mod Conflict Tool (HFMCT)

A lightweight, **100% offline** conflict scanner, load-order advisor, and compatibility checker built for **HellForge 0.5+** on **Windows** and **Linux / Steam Deck**.

---

## Features

* **Active-Mod Aware Scanning:** Automatically reads your newest HellForge session (`result.json`) so disabled or unlaunched mods don't trigger false overlap warnings—while still checking **every** `.zip` and folder for duplicate or blocked IDs (such as `pack.pack`).
* **Plain-English Overlap & Priority Notes:** Identifies which mods share game archives (using built-in **HD2SDK-CommunityEdition** labels) and explains whether an overlap is a safe load-order priority rule or a blocking duplicate ID.
* **Recommended Mod Order (Top = Wins):** Ranks your active mods into 5 clear tiers—from custom F8 tweaks and HUD/sight mods down to broad overhauls and shared loaders—even when grouped inside HellForge Modpacks.
* **HellForge 0.5+ Compatibility Check:** Flags older HellForge 0.3/0.4 mods and pre-HellForge `.patch_` archives before they cause crashes.
* **Session Log Diagnostics:** Scans `modloader.log` for real load errors while filtering out benign messages and explaining deferred table-wait notes in plain English.
* **Zero Dependencies & 100% Offline:** Single standalone executable with no Python, .NET, Java, or internet connection required.

---

## Quick Start — Windows

1. Download **`HFMCT-v0.4.2.exe`** from the [Releases](https://github.com) page.
2. Double-click **`HFMCT-v0.4.2.exe`** (no installation required).
3. Click **Browse...** and select your HellForge root folder (e.g., `D:\HellForge`) or your `mods` subfolder (`D:\HellForge\mods`).
4. Click **Scan for Conflicts**.
5. Use the left sidebar (`01 OVERVIEW`, `02 OVERLAPS`, `03 LOAD ORDER`, `04 COMPATIBILITY`, `05 FULL REPORT`) to review results, or click **Copy** / **Save .txt** to share your report.

---

## Quick Start — Linux & Steam Deck (Desktop Mode)

1. Download **`HFMCT-v0.4.2-Linux`** from the [Releases](https://github.com) page.
2. Make the binary executable (either right-click -> **Properties -> Permissions -> Allow executing file as program**, or run in terminal):
   ```bash
   chmod +x HFMCT-v0.4.2-Linux
   ```
3. Launch **`./HFMCT-v0.4.2-Linux`** (requires GTK3, which is pre-installed on SteamOS, Ubuntu, Fedora, Arch, and most Linux desktops).
4. Click **Browse...** and point HFMCT to your HellForge folder or Helldivers 2 `mods` directory (typically `~/.local/share/Steam/steamapps/common/Helldivers 2/mods`), then click **Scan for Conflicts**.

---

## Optional Custom Archive Hashlists

HFMCT includes built-in labels for common Helldivers 2 archives. To expand archive descriptions offline:
* Place an `hd2sdk_archives.txt` file or a `hashlists/` folder containing `.txt` files next to the HFMCT binary using the format:
  ```text
  007e093ca718ca1a Weapons, Optics & Ballistics Archive
  ```

---

## Building from Source

### Windows (MinGW-w64 GCC)
```bash
windres version.rc -O coff -o version.res
gcc -O2 -Wall -Wextra -DAPP_VERSION='"0.4.2"' HellForge_Mod_Conflict_Tool_0.4.2.c version.res -o HFMCT-v0.4.2.exe -mwindows -lcomdlg32 -lshell32 -lole32 -ldwmapi -lgdi32 -luser32
```

### Linux (GCC + GTK3)
```bash
sudo apt-get install -y gcc libgtk-3-dev pkg-config
gcc -O2 -Wall -Wextra -DAPP_VERSION='"0.4.2"' HellForge_Mod_Conflict_Tool_0.4.2.c -o HFMCT-v0.4.2-Linux \$(pkg-config --cflags --libs gtk+-3.0)
```
