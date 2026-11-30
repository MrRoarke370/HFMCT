# HFMCT — HellForge Mod Conflict Tool

A lightweight, native Windows C utility with a built-in GUI for detecting mod conflicts, duplicate mod IDs, binary patch overlaps, HellForge 0.5 compatibility risks, runtime collisions, and load-order issues in **Helldivers 2** installations using **HellForge**.

---

## Download (Pre-Built Windows Executable)

Download the latest compiled `.exe` directly from the **[Releases Page](https://github.com)** under **Assets** (e.g., `HFMCT-v0.2.0.exe`).

> **Note on Browser / Windows SmartScreen Warnings:** Because `HFMCT` is a free, open-source community utility without a paid commercial code-signing certificate, Chrome, Edge, and Windows Defender SmartScreen may display an *"unrecognized app"* or *"isn't commonly downloaded"* warning on newly released versions.
> * **Browser:** Click **Keep** → **Keep anyway** (or press `Ctrl + J` in Chrome to keep the download).
> * **Windows SmartScreen:** Click **More info** → **Run anyway**.
> * Every release `.exe` is compiled transparently from the `.c` source in this repository via GitHub Actions (`.github/workflows/build.yml`), or you can compile it locally yourself using the build instructions below.

---

## Features

* **Native Windows GUI:** Browse for either your root HellForge folder (e.g., `D:\HellForge`) or any mods directory directly (such as `D:\HellForge\mods` or `0.5.0mods`)—the tool resolves paths automatically and skips HellForge's internal `.unpacked` cache folder.
* **Unpacked & `.zip` Archive Scanning:** Recursively scans unpacked mod folders and reads the binary Central Directory of `.zip` archives (using Windows' built-in `tar.exe` to inspect `hellforge-mod.json` without extracting files).
* **Duplicate Mod ID & Version Detection:** Flags multiple mods or multiple versions of the same mod sharing an identical `"id"` in `hellforge-mod.json` (which causes HellForge to refuse loading either mod).
* **Smart `.patch_` Overlap Grouping (`[INFO]` vs. `[REAL OVERLAP]`):** Separates normal Core Game Manifest (`9ba626afa44a3aa3`) edits from direct asset/gameplay archive collisions so large 100+ mod setups stay readable and never truncate.
* **HellForge 0.5 Compatibility & Era Check:** Inspects `hellforge-mod.json` target/SDK fields, compiled `.dll` plugins, and raw `.patch_` footprints to categorize mods into:
  * **Native HellForge 0.5+ Format**
  * **Legacy HellForge 0.3 / 0.4 Format** *(flagging compiled `.dll` plugins at high risk of SDK mismatch)*
  * **Raw Vanilla `.patch_` Mods (Pre/Post-EAC Mixed Risk)** *(distinguishing cosmetic manifest patches from core entity/gameplay archive edits)*
* **Latest Session Runtime Log Parser:** Automatically locates the newest session folder under `<HellForge>\logs\sessions` and scans `modloader.log` for conflict, collision, overwrite, and refusal warnings.
* **Plain-English Summary & 5-Tier Modpack Load-Order Guide:** Translates technical hashes and `result.json` session data into an easy-to-read summary and recommends a **Top → Bottom** load order for all scanned mods—even when grouped inside a HellForge Modpack (`pack.<uuid>`):
  0. **In-Game F8 Local Stats** *(Always highest priority automatically)*
  1. **Custom Overrides / F8 Stat Exports / Compatibility Patches** *(Top — Highest Priority)*
  2. **Visuals / HUD+ / Sight & Scope Mods**
  3. **Standalone Gameplay & Stratagem Packs**
  4. **Broad Overhauls & Megapacks** *(e.g., Vanilla Plus Megapack)*
  5. **Shared Loaders & Frameworks** *(Bottom — Loads First)*
* **Zero External Dependencies:** Uses only standard C headers, the Windows SDK (`windows.h`, `shlobj.h`), and Windows' built-in `tar.exe`.

---

## How to Use

1. Launch **`HFMCT-v0.2.0.exe`**.
2. Click **Browse...** and select your HellForge folder (e.g., `D:\HellForge`) or your `mods` subfolder (`D:\HellForge\mods`).
3. Click **Scan for Conflicts**.
4. Review the technical findings and the **Plain-English Summary** directly inside the window, or click **Copy Results** to copy the full report to your clipboard.

> **Load Order Tip:** In HellForge's **Mods** tab, **top wins** and **bottom loads first**. If your mods are grouped into a Modpack, open that Modpack and arrange them from top to bottom following the recommended order.

---

## Building from Source

### Option 1: Microsoft Visual Studio (MSVC)
1. Open **x64 Native Tools Command Prompt for VS**.
2. Navigate to the folder containing the `.c` file and run:
   ```cmd
   cl /O2 /W3 *.c /Fe:HFMCT.exe /link /SUBSYSTEM:WINDOWS
   ```

### Option 2: MinGW-w64 (GCC)
1. Open **Command Prompt** in the folder containing the `.c` file and run:
   ```cmd
   gcc -O2 -mwindows *.c -lole32 -o HFMCT.exe
   ```

---

## License

This project is licensed under the **GNU General Public License v3.0 (GPL-3.0)** — see the [LICENSE](LICENSE) file for details.
