/* ============================================================================
 * FILE: src/1000_log_parser.c (SECTION 1000)
 * Locates the newest session folder inside <HellForge>/logs/sessions and
 * scans modloader.log for conflict, collision, overwrite, or refusal warnings,
 * ignores benign "0 refused" lines, and explains deferred table-wait notes.
 * ============================================================================ */
#include "hfmct.h"

void scan_latest_session_log(const char *hellforge_root) {
    char newest_folder[MAX_PATH] = {0};
    if (!find_newest_session_dir(hellforge_root, newest_folder, sizeof(newest_folder))) return;

    char log_path[MAX_PATH];
    snprintf(log_path, sizeof(log_path), "%s%clogs%csessions%c%s%cmodloader.log",
             hellforge_root, PATH_SEP, PATH_SEP, PATH_SEP, newest_folder, PATH_SEP);

    FILE *lf = fopen(log_path, "r");
    if (!lf) return;

    gui_print("\n--- Latest Session Runtime Log (%s) ---\n", newest_folder);
    char line[LINE_BUF];
    int log_hits = 0;
    int noted_waiting_tables = 0;

    while (fgets(line, sizeof(line), lf)) {
        if (!noted_waiting_tables && stristr_contains(line, "waiting for their tables")) {
            gui_print("[INFO] %s"
                      "       -> Plain-English Note: Completely normal (not an error). Deferred stat/data\n"
                      "          edits are queued until Helldivers 2 loads those tables into memory\n"
                      "          (entering the Super Destroyer, opening the Armory, or loading a mission).\n",
                      line);
            noted_waiting_tables = 1;
        }

        if (stristr_contains(line, "0 refused") ||
            stristr_contains(line, "0 failed") ||
            stristr_contains(line, "0 error")) {
            continue;
        }

        if (stristr_contains(line, "conflict") ||
            stristr_contains(line, "collision") ||
            stristr_contains(line, "overwrite") ||
            stristr_contains(line, "refused") ||
            stristr_contains(line, "duplicate")) {
            gui_print("%s", line);
            tab_print(1, "[RUNTIME LOG] %s", line);
            log_hits++;
            runtime_warning_count++;
            conflict_count++;
        }
    }

    if (log_hits == 0) {
        gui_print("No runtime conflict warnings found in modloader.log.\n");
    }

    fclose(lf);
}
