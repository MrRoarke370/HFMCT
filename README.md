# HFMCT — HellForge Mod Conflict Tool v0.2.8

A lightweight, native Windows C utility for detecting mod conflicts, duplicate mod IDs, binary patch overlaps, HellForge 0.5 compatibility risks, runtime collisions, and load-order issues in **Helldivers 2** installations using **HellForge**.

---

## Download (Pre-Built Windows Executable)

Download the latest compiled `.exe` directly from the <strong><a href="https://github.com&#47;MrRoarke370&#47;HFMCT&#47;releases&#47;latest">Releases Page</a></strong> under **Assets** (e.g., `HFMCT-v0.2.8.exe`).

> **Note on Browser / Windows SmartScreen Warnings:** Because `HFMCT` is a free, open-source community utility without a paid commercial code-signing certificate, Chrome, Edge, and Windows Defender SmartScreen may display an *"unrecognized app"* or *"isn't commonly downloaded"* warning on newly released versions.
> * **Browser:** Click **Keep** → **Keep anyway** (or press `Ctrl + J` in Chrome to keep the download).
> * **Windows SmartScreen:** Click **More info** → **Run anyway**.
> * `HFMCT v0.2.8` runs **100% offline** (zero network APIs, zero external processes, and **0/68 VirusTotal clean**) and is compiled transparently from the `.c` source in this repository via GitHub Actions (`.github/workflows/build.yml`), or you can compile it locally yourself using the build instructions below.

---

## Features

* **Native Windows GUI:** Browse for either your root HellForge folder (e.g., `D:\HellForge`) or any mods directory directly (such as `D:\HellForge\mods` or `0.5.0mods`)—the tool resolves paths automatically and skips HellForge's internal `.unpacked` cache folder and built-in system modules (`hell-forge`, `hellforge-editor`, `zz.local.stats`, `vanilla-plus`, `HD2Runtime`).
* **Active-Mod Toggled Filter with Modpack Fallback:** Reads HellForge's profiles, packs, config files, and newest session `result.json` (`mods.loaded`) so disabled mods sitting in `\mods` are skipped automatically—while falling back safely when mods are compiled inside a HellForge Modpack (`pack.<uuid>`).
* **100% Offline Pure-C In-Memory `.zip` & Unpacked Scanning:** Recursively scans unpacked mod folders and reads the binary Central Directory of `.zip` archives, decompressing `hellforge-mod.json` directly in memory via a self-contained RFC-1951 Deflate decompressor with zero network calls, zero `ntdll` imports, and zero child processes (`cmd.exe` / `tar.exe`).
* **Duplicate Mod ID & Version Detection with Full Paths:** Flags multiple mods or multiple versions of the same mod sharing an identical `"id"` in `hellforge-mod.json` and prints the exact directory path of every conflicting file.
* **Smart `.patch_` Overlap Grouping (`[INFO]` vs. `[REAL OVERLAP]`) & Built-In `HD2SDK` Archive Labels:** Separates normal Core Game Manifest (`9ba626afa44a3aa3`) edits from direct asset/gameplay archive collisions, prints exact mod folder locations, and resolves 16-character archive hashes into human-readable asset labels via built-in **HD2SDK-CommunityEdition** mappings (plus optional local `hd2sdk_archives.txt` / `hashlists\*.txt` files).
* **HellForge 0.5 Compatibility & Era Check:** Inspects `hellforge-mod.json` target/SDK fields, compiled `.dll` plugins, and raw `.patch_` footprints to categorize mods into:
  * **Native HellForge 0.5+ Format**
  * **Legacy HellForge 0.3 / 0.4 Format** *(flagging compiled `.dll` plugins at high risk of SDK mismatch)*
  * **Raw Vanilla `.patch_` Mods (Pre/Post-EAC Mixed Risk)** *(distinguishing cosmetic manifest patches from core entity/gameplay archive edits)*
* **Latest Session Runtime Log Parser:** Automatically locates the newest session folder under `<HellForge>\logs\sessions` and scans `modloader.log` for conflict, collision, overwrite, and refusal warnings while ignoring benign `"0 refused"` / `"0 failed"` summaries.
* **Plain-English Summary, Itemized Closing Recap & 5-Tier Modpack Load-Order Guide:** Translates technical hashes, scan totals, and `result.json` session data into an easy-to-read plain-English breakdown—including an itemized recap of every flagged issue at the bottom—and recommends a **Top → Bottom** load order for all scanned active mods (even when grouped inside a HellForge Modpack `pack.<uuid>`):
  0. **In-Game F8 Local Stats** *(Always highest priority automatically)*
  1. **Custom Overrides / F8 Stat Exports / Compatibility Patches** *(Top — Highest Priority)*
  2. **Visuals / HUD+ / Sight & Scope Mods**
  3. **Standalone Gameplay & Stratagem Packs**
  4. **Broad Overhauls & Megapacks** *(e.g., Vanilla Plus Megapack)*
  5. **Shared Loaders & Frameworks** *(Bottom — Loads First)*
* **Zero External Dependencies:** Uses only standard C headers and core Win32 SDK libraries (`windows.h`, `shlobj.h`).

---

## How to Use

1. Launch **`HFMCT-v0.2.8.exe`**.
2. Click **Browse...** and select your HellForge folder (e.g., `D:\HellForge`) or your `mods` subfolder (`D:\HellForge\mods`).
3. Click **Scan for Conflicts**.
4. Review the technical findings, the **Plain-English Summary**, and the **Plain-English Scan Recap** directly inside the window, or click **Copy Results** to copy the full report to your clipboard.

> **Load Order Tip:** In HellForge's **Mods** tab, **top wins** and **bottom loads first**. If your mods are grouped into a Modpack, open that Modpack and arrange them from top to bottom following the recommended order.

---
## Release History & Changelog

### `v0.2.8` — Pure-C RFC-1951 Deflate `.zip` Manifest Decompressor
* **Self-Contained RFC-1951 Deflate Reader:** Replaced `ntdll.lib` `RtlDecompressBuffer` with a pure-C RFC-1951 Deflate decompressor inside `SECTION 800`, reliably extracting `hellforge-mod.json` from all `.zip` archives across every Windows version while removing `ntdll.lib` imports and maintaining a clean **0/68 VirusTotal** scan.

### `v0.2.7` — 100% Offline Architecture & 0/68 VirusTotal Clean Build
* **100% Offline Operation (Zero Network APIs):** Embedded core **HD2SDK-CommunityEdition** archive ID labels directly in the executable (while retaining support for local `hd2sdk_archives.txt` / `hashlists\*.txt` files) and removed `wininet.dll` network calls.
* **Embedded Application Manifest (`version.rc`):** Added an `asInvoker` XML application manifest inside `version.rc`, clearing all 68 antivirus engines on VirusTotal.

### `v0.2.6` — In-Memory `.zip` Decompression & Itemized Plain-English Recap
* **In-Memory `.zip` Manifest Decompression:** Eliminated `_popen("tar -xOf ...")` child processes (`cmd.exe` / `tar.exe`) when scanning `.zip` archives.
* **Itemized Plain-English Closing Recap:** Categorized flagged issues into duplicate mod IDs, direct asset archive overlaps, and runtime/load warnings, listing each overlapping archive by name directly inside the `SCAN COMPLETE` recap.

### `v0.2.5` — Complete Active Mod Accounting in Closing Recap
* **100% Mod Count Breakdown:** Added accounting for standalone script/data folders alongside `hellforge-mod.json` mods and raw `.patch_` mods so sub-bullet totals always match the total active mods scanned.

### `v0.2.4` — Plain-English Closing Recap, Accurate Issue Counts & `hellforge-editor` Filter
* **Plain-English Scan Complete Recap:** Replaced the terse closing status line with a plain-English breakdown explaining total active mods scanned (`hellforge-mod.json` vs. raw `.patch_` mods), total binary game archive targets inspected, and exact flagged issue counts.
* **Accurate Flagged Issue Counter:** Excluded normal Core Game Manifest (`9ba626afa44a3aa3`) sharing from `conflict_count` so flagged issue totals match `[REAL OVERLAP]`, `[ID CONFLICT]`, and runtime warnings 1-for-1.
* **Built-In `hellforge-editor` Exclusion:** Added hyphenated `hellforge-editor` detection to `is_hellforge_builtin()` so HellForge's built-in editor folder no longer appears in the Recommended Mod Order list.

### `v0.2.2` – `v0.2.3` — Modpack Active-Filter Fallback & PE Version Metadata
* **Modpack Active-Filter Safety Fallback:** Updated `load_active_mod_whitelist()` to search HellForge profile/pack folders and fall back safely when a session is bundled into a single `pack.<uuid>` modpack so active pack mods are never falsely skipped.
* **PE Version Resource Metadata (`version.rc`):** Embedded Win32 `VERSIONINFO` metadata into the compiled executable.

### `v0.2.1` — Active-Mod Filter, Conflict Directory Paths & `HD2SDK` Archive Labels
* **Active-Mod Toggled Filter:** Reads `result.json` (`mods.loaded`) and HellForge configuration files to scan only mods toggled active in HellForge while skipping disabled mods and built-in HellForge system folders.
* **Full Conflict Directory Paths:** Records and displays the exact parent directory path (`Location: <path>\<mod>`) for every `[ID CONFLICT]` and `[REAL OVERLAP]` warning.
* **`HD2SDK-CommunityEdition` Archive Hash Lookup:** Resolves 16-character binary archive hashes into human-readable asset labels using **HD2SDK-CommunityEdition** hashlists.
* **Log & UI Polish:** Filters out benign `"0 refused"` / `"0 failed"` lines in `modloader.log` and increases the Windows `EDIT` control text limit (`EM_SETLIMITTEXT`) to 512 KB.

### `v0.2.0` — HellForge 0.5 Compatibility Check & `[INFO]` vs. `[REAL OVERLAP]` Grouping
* **HellForge 0.5 Compatibility & Era Check:** Inspects `hellforge-mod.json` target/SDK fields (`"hellforge"`, `"sdk"`, `"api"`), compiled `.dll` plugins, and raw `.patch_` footprints to flag legacy HellForge `0.3`/`0.4` mods and pre/post-EAC raw `.patch_` risks.
* **Eliminated `N²` Pairwise Output Flood:** Replaced repetitive pairwise `[PATCH OVERLAP]` lines with grouped per-archive summaries, separating normal Core Game Manifest (`9ba626afa44a3aa3`) edits (`[INFO]`) from direct asset/gameplay archive collisions (`[REAL OVERLAP]`).
* **Large Mod List Scaling:** Increased `MAX_ENTRIES` to `16,384` and `OUT_BUF_SIZE` to `512 KB` so 150+ mod setups never truncate mid-report.

### `v0.1.7` – `v0.1.8` — Plain-English Summary & 5-Tier Modpack Load-Order Guide
* **Plain-English Summary Report:** Added a dedicated non-technical breakdown explaining duplicate mod checks, shared game file overwrites, and recommended load order in everyday language.
* **Offline Modpack Load-Order Guide:** Ranks all scanned individual mods across 5 priority tiers—including placing shared loaders/frameworks (such as *Bingus Shared Loader*) at Tier 5 (Bottom) and HUD/Sight/Scope mods at Tier 2—even when HellForge bundles them under a `pack.<uuid>` modpack in `result.json`.

### `v0.1.6` — `.unpacked` Cache Exclusion & Custom Mods Folder Resolution
* **Skipped `.unpacked` Staging Folder:** Ignored dot-prefixed directories (`.unpacked`) inside `\mods` to eliminate false-positive duplicate ID and archive overlap warnings between `.zip` mods and HellForge's extracted runtime cache.
* **Built-In Module Filtering:** Filtered HellForge's internal runtime IDs (`skyeshade.hell-forge`, `hellforge.editor`, `zz.local.stats`) out of session load-order warnings.
* **Parent Directory Fallback:** Automatically resolves `<HellForge>\logs\sessions` even when the user selects a custom-named mods directory (such as `0.5.0mods`).

### `v0.1.4` – `v0.1.5` — Patch Deduplication & Dynamic Title Bar Versioning
* **Deduplicated `.patch_` Registrations:** Collapsed multi-slot `.patch_0` / `.patch_1` entries within the same mod into a single `(base_hash, mod_source)` entry.
* **Dynamic Title Bar & Release Asset Versioning:** Added `APP_VERSION` macro injection into the Win32 window title bar and updated GitHub Actions to produce versioned release executables (`HFMCT-v<version>.exe`).

### `v0.1.3` — Initial Native Windows GUI Release
* **Core Scanner & Native Win32 GUI:** Launched the zero-dependency C/Win32 graphical interface featuring native `.zip` Central Directory parsing, `hellforge-mod.json` extraction, duplicate mod ID detection, `modloader.log` runtime log scanning, and one-click clipboard export.

---

## Building from Source

### Option 1: Microsoft Visual Studio (MSVC)
1. Open **x64 Native Tools Command Prompt for VS**.
2. Navigate to the folder containing the `.c` and `.rc` files and run:
   ```cmd
   rc version.rc
   cl /O2 /W3 *.c version.res /Fe:HFMCT.exe /link /SUBSYSTEM:WINDOWS
   ```

### Option 2: MinGW-w64 (GCC)
1. Open **Command Prompt** in the folder containing the `.c` file and run:
   ```cmd
   gcc -O2 -mwindows *.c -lole32 -o HFMCT.exe
   ```

---

## License

This project is licensed under the **GNU General Public License v3.0 (GPL-3.0)** — see the [LICENSE](LICENSE) file for details.
