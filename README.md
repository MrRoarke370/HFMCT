
HellForge Mod Conflict Tool (HFMCT)

A lightweight, 100% offline conflict scanner, Lua 5.1 script inspector, load-order advisor, and compatibility checker built for HellForge 0.5+ on Windows and Linux / Steam Deck.

What's New in v0.5.1

• Security & Metadata: Adds Windows PE manifest (app.manifest), linker flags (--nxcompat, --dynamicbase, --high-entropy-va), and strips debug data to prevent false positives.
• Compatibility & Detection: Scans for Lua 5.1 vs. LuaJIT conflicts, duplicate relative paths (mods/.../*.lua), Chef Shared Loader requirements, 4 MB size limits, translation pack order, and CRC32 CRC matching for shared .patch_ archives.
• Reporting & Structure: Cleans display names from Nexus metadata and uses a modular 15-file src/ architecture (0100–1500) plus src/hfmct.h.

Quick Start — Windows

1. Download HFMCT-v0.5.1.exe from the Releases page.
2. Run the executable directly (no installation needed), click Browse... to select your HellForge or mods folder, click Scan for Conflicts, and use the sidebar or export button to save HFMCT_v0.5.1_Scan_Report.txt.

Quick Start & Source Information

For Linux and Steam Deck instructions, load order priority tiers (Tiers 1–5), custom hashlists, building from source, and final testing instructions, please refer to the project repository on GitHub.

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
