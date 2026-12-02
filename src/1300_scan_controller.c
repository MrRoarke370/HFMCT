/* ============================================================================
 * FILE: src/1300_scan_controller.c (SECTION 1300)
 * Orchestrates the full Windows/Linux scan pass, resets counters, prints
 * skipped inactive mods, and outputs the action-first plain-English recap.
 * ============================================================================ */
#include "hfmct.h"

static int dir_exists(const char *path) {
#ifdef _WIN32
    DWORD attr = GetFileAttributesA(path);
    return (attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY));
#else
    struct stat st;
    return (stat(path, &st) == 0 && S_ISDIR(st.st_mode));
#endif
}

void run_conflict_scan(UI_WINDOW hwnd, const char *selected_path) {
    id_count                = 0;
    patch_count             = 0;
    lua_script_count        = 0;
    compat_count            = 0;
    dup_id_count            = 0;
    dup_lua_count           = 0;
    asset_overlap_count     = 0;
    identical_overlap_count = 0;
    runtime_warning_count   = 0;
    conflict_count          = 0;
    scan_completed          = 0;
    scan_manifest_only      = 0;
    output_len              = 0;
    *output_buffer          = '\0';
    *active_scan_dir        = '\0';

    for (int t = 0; t < NUM_TABS; t++) {
        tab_lens[t] = 0;
        *tab_buffers[t] = '\0';
    }

    if (!selected_path || *selected_path == '\0') {
        switch_active_tab(hwnd, 0);
        return;
    }

    char clean_path[MAX_PATH];
    strncpy(clean_path, selected_path, MAX_PATH - 1);
    clean_path[MAX_PATH - 1] = '\0';
    size_t plen = strlen(clean_path);
    while (plen > 3 && (clean_path[plen - 1] == '\\' || clean_path[plen - 1] == '/')) {
        clean_path[--plen] = '\0';
    }

    char hellforge_root[MAX_PATH], target_mods_dir[MAX_PATH], sub_mods[MAX_PATH];
    snprintf(sub_mods, sizeof(sub_mods), "%s%cmods", clean_path, PATH_SEP);

    if (dir_exists(sub_mods)) {
        strncpy(hellforge_root, clean_path, MAX_PATH - 1);
        strncpy(target_mods_dir, sub_mods, MAX_PATH - 1);
    } else {
        strncpy(target_mods_dir, clean_path, MAX_PATH - 1);
        strncpy(hellforge_root, clean_path, MAX_PATH - 1);
        char check_logs[MAX_PATH];
        snprintf(check_logs, sizeof(check_logs), "%s%clogs", hellforge_root, PATH_SEP);
        if (!dir_exists(check_logs)) {
            char *last_slash = strrchr(hellforge_root, PATH_SEP);
            if (last_slash && (last_slash - hellforge_root) > 2) *last_slash = '\0';
        }
    }
    hellforge_root[MAX_PATH - 1]  = '\0';
    target_mods_dir[MAX_PATH - 1] = '\0';

    strncpy(active_scan_dir, target_mods_dir, MAX_PATH - 1);
    active_scan_dir[MAX_PATH - 1] = '\0';

    init_hd2sdk_hashlists();
    load_active_mod_whitelist(hellforge_root);

    if (!dir_exists(target_mods_dir)) {
        gui_print("Error: Could not open directory:\n%s\n", target_mods_dir);
        switch_active_tab(hwnd, 4);
        return;
    }

    gui_print("=== Scanning Active Mods in: %s ===\n", target_mods_dir);
    if (active_filter_enabled) {
        gui_print("Scanning: Only your active mods (plus checking all files for duplicate IDs).\n\n");
    } else {
        gui_print("Scanning: All non-built-in mods in folder (no prior launch filter found).\n\n");
    }

#ifdef _WIN32
    char search_pattern[MAX_PATH];
    snprintf(search_pattern, sizeof(search_pattern), "%s\\*", target_mods_dir);
    WIN32_FIND_DATAA fd;
    HANDLE hFind = FindFirstFileA(search_pattern, &fd);
    if (hFind != INVALID_HANDLE_VALUE) {
        do {
            if (*fd.cFileName == '.' || is_hellforge_builtin(fd.cFileName)) continue;
            int is_active = is_mod_toggled_active(fd.cFileName, NULL);
            if (!is_active) { track_skipped_mod(fd.cFileName); scan_manifest_only = 1; }
            else scan_manifest_only = 0;

            char item_path[MAX_PATH];
            snprintf(item_path, sizeof(item_path), "%s\\%s", target_mods_dir, fd.cFileName);
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
                scan_directory(item_path, fd.cFileName);
            } else {
                size_t len = strlen(fd.cFileName);
                if (len > 4 && hf_stricmp(fd.cFileName + len - 4, ".zip") == 0) {
                    scan_zip_archive(item_path, fd.cFileName);
                }
            }
        } while (FindNextFileA(hFind, &fd));
        FindClose(hFind);
    }
#else
    DIR *d = opendir(target_mods_dir);
    if (d) {
        struct dirent *ent;
        while ((ent = readdir(d)) != NULL) {
            if (ent->d_name[0] == '.' || is_hellforge_builtin(ent->d_name)) continue;
            int is_active = is_mod_toggled_active(ent->d_name, NULL);
            if (!is_active) { track_skipped_mod(ent->d_name); scan_manifest_only = 1; }
            else scan_manifest_only = 0;

            char item_path[MAX_PATH];
            snprintf(item_path, sizeof(item_path), "%s/%s", target_mods_dir, ent->d_name);
            struct stat st;
            if (stat(item_path, &st) == 0 && S_ISDIR(st.st_mode)) {
                scan_directory(item_path, ent->d_name);
            } else {
                size_t len = strlen(ent->d_name);
                if (len > 4 && hf_stricmp(ent->d_name + len - 4, ".zip") == 0) {
                    scan_zip_archive(item_path, ent->d_name);
                }
            }
        }
        closedir(d);
    }
#endif
    scan_manifest_only = 0;

    if (skipped_inactive_count > 0) {
        gui_print("Skipped %d inactive/unlaunched mod(s) in %s:\n",
                  skipped_inactive_count, target_mods_dir);
        tab_print(0, "=== SKIPPED INACTIVE / UNLAUNCHED MODS (%d) ===\n", skipped_inactive_count);
        for (int s = 0; s < skipped_inactive_count; s++) {
            gui_print("   - %s\n     Location: %s%c%s\n",
                      skipped_mods[s], target_mods_dir, PATH_SEP, skipped_mods[s]);
            tab_print(0, "  - %s\n    Location: %s%c%s\n",
                      skipped_mods[s], target_mods_dir, PATH_SEP, skipped_mods[s]);
        }
        gui_print("   (Note: Mods switched ON after your last game launch appear once you launch Helldivers 2.)\n\n");
        tab_print(0, "\n");
    }
    if (conflict_count == 0) {
        gui_print("No duplicate mod IDs or shared archive overlaps detected among active mods.\n");
    }

    scan_latest_session_log(hellforge_root);
    analyze_load_order(hellforge_root);

    int active_manifest_mods = 0, raw_patch_only_mods = 0;
    for (int i = 0; i < compat_count; i++) {
        if ((compat_list + i)->has_manifest) active_manifest_mods++;
        else if ((compat_list + i)->has_patch) raw_patch_only_mods++;
    }
    int other_mods = compat_count - active_manifest_mods - raw_patch_only_mods;
    if (other_mods < 0) other_mods = 0;

    int total_dups = dup_id_count + dup_lua_count;
    int hard_errors = total_dups + runtime_warning_count;

    gui_print("\n====================================================================\n");
    gui_print("  SCAN COMPLETE (PLAIN-ENGLISH RECAP)\n");
    gui_print("====================================================================\n");

    tab_print(0, "=== DIAGNOSTIC OVERVIEW (%s) ===\n\n", target_mods_dir);

    for (int pass = 0; pass < 2; pass++) {
        if (pass == 0) {
            gui_print("   * Checked %d game data file(s) and %d Lua script(s) across %d active mod(s):\n",
                      patch_count, lua_script_count, compat_count);
            gui_print("       - %d HellForge 0.5+ compatible mod(s)\n", active_manifest_mods);
            if (raw_patch_only_mods > 0) gui_print("       - %d old pre-HellForge .patch_ mod(s)\n", raw_patch_only_mods);
            if (other_mods > 0) gui_print("       - %d script/data folder(s)\n", other_mods);
        } else {
            tab_print(0, "* Checked %d game data file(s) and %d Lua script(s) across %d active mod(s):\n",
                      patch_count, lua_script_count, compat_count);
            tab_print(0, "    - %d HellForge 0.5+ compatible mod(s)\n", active_manifest_mods);
            if (raw_patch_only_mods > 0) tab_print(0, "    - %d old pre-HellForge .patch_ mod(s)\n", raw_patch_only_mods);
            if (other_mods > 0) tab_print(0, "    - %d script/data folder(s)\n", other_mods);
            tab_print(0, "\n");
        }
    }

    if (hard_errors == 0 && asset_overlap_count == 0) {
        gui_print("   * Status: Ready to play - 0 errors or overlaps found.\n");
        tab_print(0, "* Status: Ready to play - 0 errors or overlaps found.\n");
    } else if (hard_errors == 0) {
        gui_print("   * Status: Ready to play - 0 errors found (%d load-order priority note(s); follow Section 3).\n",
                  asset_overlap_count);
        tab_print(0, "* Status: Ready to play - 0 errors found (%d load-order priority note(s); click '03 LOAD ORDER').\n",
                  asset_overlap_count);
    } else {
        gui_print("   * Status: Action needed - %d blocking error(s)/warning(s) and %d priority note(s) found.\n",
                  hard_errors, asset_overlap_count);
        tab_print(0, "* Status: Action needed - %d blocking error(s)/warning(s) and %d priority note(s) found.\n",
                  hard_errors, asset_overlap_count);
    }

#ifndef _WIN32
    if (gCardVals[0]) {
        char b0[32], b1[32], b2[32], b3[32];
        snprintf(b0, sizeof(b0), "%d", compat_count);
        snprintf(b1, sizeof(b1), "%d", total_dups);
        snprintf(b2, sizeof(b2), "%d", asset_overlap_count);
        snprintf(b3, sizeof(b3), "%d", runtime_warning_count);
        gtk_label_set_text(GTK_LABEL(gCardVals[0]), b0);
        gtk_label_set_text(GTK_LABEL(gCardVals[1]), b1);
        gtk_label_set_text(GTK_LABEL(gCardVals[2]), b2);
        gtk_label_set_text(GTK_LABEL(gCardVals[3]), b3);
    }
#endif

    scan_completed = 1;
    switch_active_tab(hwnd, 0);
}
