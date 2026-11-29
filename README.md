# HFMCT
Mod Conflict Tool for HellForge
# HFMCT — HellForge Mod Conflict Tool

A lightweight, native Windows C utility with a built-in GUI for detecting mod conflicts, duplicate mod IDs, binary patch overlaps, runtime collisions, and load-order issues in **Helldivers 2** installations using **HellForge**.

---

## Features

* **Native Windows GUI:** Browse for either your root HellForge folder (e.g., `D:\HellForge`) or your `\mods` directory directly—the tool resolves both automatically.
* **Unpacked & `.zip` Archive Scanning:** Recursively scans unpacked mod folders and reads the binary Central Directory of `.zip` archives (using Windows' built-in `tar.exe` to inspect `hellforge-mod.json` without extracting files).
* **Duplicate Mod ID & Version Detection:** Flags multiple mods or multiple versions of the same mod sharing an identical `"id"` in `hellforge-mod.json` (which causes HellForge to refuse loading either mod).
* **Binary `.patch_` Overlap Check:** Detects when multiple mods modify the same 16-character game archive hash, alerting you to load-order overwrites.
* **Latest Session Runtime Log Parser:** Automatically locates the newest session folder under `<HellForge>\logs\sessions` and scans `modloader.log` for conflict, collision, overwrite, and refusal warnings.
* **4-Tier Load Order Analyzer & Recommender:** Reads `mods.loaded` and `mods.problems` from your latest session's `result.json`, warns if both bundled `vanilla-plus` and a `Vanilla Plus Megapack` are enabled simultaneously, and suggests a top-to-bottom load order:
  1. **Custom Overrides / F8 Stat Exports / Compatibility Patches** *(Top — Highest Priority)*
  2. **HUD+ / UI / Visual & Audio Mods**
  3. **Standalone Gameplay / Weapon / AI Mods**
  4. **Broad Overhauls & Megapacks** *(Bottom — Loads First)*
* **Zero External Dependencies:** Uses only standard C headers, the Windows SDK (`windows.h`, `shlobj.h`), and Windows' built-in `tar.exe`.

---

## How to Use

1. Launch **`hf_conflict_gui.exe`** (or **`HFMCT.exe`**).
2. Click **Browse...** and select your HellForge folder (e.g., `D:\HellForge`) or your `mods` subfolder (`D:\HellForge\mods`).
3. Click **Scan for Conflicts**.
4. Review all flagged ID conflicts, `.patch_` overlaps, runtime log warnings, and load-order recommendations directly inside the window, or click **Copy Results** to copy the report to your clipboard.

> **Tip:** To arrange your mods in HellForge's **Mods** page, remember that **top wins** and **bottom loads first**—and any changes saved in the in-game **F8 Editor (`Local Stats`)** always apply on top of every mod automatically.

---

## Building from Source

### Option 1: Microsoft Visual Studio (MSVC)
1. Open **x64 Native Tools Command Prompt for VS**.
2. Navigate to the folder containing `hf_conflict_gui.c` and run:
   ```cmd
   cl /O2 hf_conflict_gui.c /link /SUBSYSTEM:WINDOWS
   ```

### Option 2: MinGW-w64 (GCC)
1. Open **Command Prompt** in the folder containing `hf_conflict_gui.c` and run:
   ```cmd
   gcc -O2 -mwindows hf_conflict_gui.c -lole32 -o hf_conflict_gui.exe
   ```

---

## License

This project is licensed under the **GNU General Public License v3.0 (GPL-3.0)** — see the [LICENSE](LICENSE) file for details.
