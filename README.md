# HellForge Mod Conflict Tool (HFMCT) — v0.3.3

A fast, **100% offline**, zero-dependency Windows diagnostic utility designed specifically for **Helldivers 2** and **HellForge 0.5.0+**. HFMCT scans your active mods, detects duplicate mod IDs and binary `.patch_` archive collisions, resolves game archive hashes into plain English, checks HellForge 0.5 compatibility, and recommends an optimal load order.

---

## What's New in v0.3.3

* **Native HellForge 0.5.0 Dark UI:** Redesigned from the ground up with an obsidian/slate dark theme, a `HellForge 0.5.0` navigation sidebar, and four live color-coded metric cards (**Active Mods**, **Duplicate IDs**, **Real Overlaps**, and **Log Warnings**).
* **5-Tab Diagnostic Dashboard:** Switch instantly between **01 OVERVIEW**, **02 OVERLAPS**, **03 LOAD ORDER**, **04 COMPATIBILITY**, and **05 FULL REPORT** without scrolling through walls of text.
* **Built-In HD2SDK Archive Hash Lookup:** Translates cryptic 16-character `.patch_` archive IDs (such as `007e093ca718ca1a` → *Weapons, Optics & Ballistics Archive*) into human-readable descriptions offline, with support for optional local `hd2sdk_archives.txt` or `hashlists\*.txt` files.
* **Pure-C In-Memory `.zip` & Deflate Scanner:** Reads `.zip` central directories and decompresses `hellforge-mod.json` manifests directly in memory without spawning external child processes.
* **Active Session Filtering:** Prioritizes the newest session's `result.json` so inactive profiles or disabled mods don't clutter your scan, while excluding built-in HellForge components (`hellforge-editor`, `skyeshade.hell-forge`, `zz.local.stats`, etc.).
* **Version-Tagged Report Exports:** Click **Save .txt** to export a timestamp-ready report (`HFMCT_v0.3.3_Scan_Report.txt`) or **Copy** to place the full plain-English report on your clipboard.

---

## Core Features

1. **Duplicate Mod ID Detection:** Flags duplicate `"id"` values inside `hellforge-mod.json` across both `.zip` archives and unpacked folders before HellForge blocks them from loading.
2. **Smart `.patch_` Overlap Analysis:** Groups binary `.patch_` modifications by base 16-character archive hash, separates harmless shared Core Game Manifest (`9ba626afa44a3aa3`) edits into an `[INFO]` note, and pinpoints exact file paths when two or more mods edit the same asset archive.
3. **5-Tier Recommended Load Order:** Automatically classifies active mods from top-priority tweaks and HUD/sight mods down to gameplay packs, megapacks, and shared loaders—including Modpack-aware instructions when mods are grouped inside a HellForge Modpack.
4. **HellForge 0.5.0 Compatibility & Era Check:** Distinguishes native HellForge 0.5+ manifest mods from legacy HellForge 0.3/0.4 mods (flagging compiled `.dll` files) and raw vanilla `.patch_` mods.
5. **Session Runtime Log Inspector:** Scans the latest `<HellForge>\logs\sessions\*\modloader.log` for conflict, collision, overwrite, or refusal warnings.

---

## Quick Start

1. Download **`HFMCT-v0.3.3.exe`** from the [Releases](../../releases) page.
2. Launch `HFMCT-v0.3.3.exe` (no installation or runtime dependencies required).
3. Click **Browse...** and select either your **HellForge root folder** (e.g., `D:\HellForge`) or your **`mods` subfolder** (e.g., `D:\HellForge\mods`).
4. Click **Scan for Conflicts** and explore the 5 diagnostic tabs on the left.

---

## Building from Source (Windows / MinGW-w64)

```bash
windres version.rc -O coff -o version.res
gcc -O2 -Wall -Wextra -mwindows -DAPP_VERSION=\"0.3.3\" *.c version.res -o HFMCT-v0.3.3.exe -luser32 -lgdi32 -lshell32 -lole32 -lcomdlg32 -ldwmapi -s
```
