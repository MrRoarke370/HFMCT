/* ============================================================================
 * FILE: src/1100_load_order.c (SECTION 1100 - PART 1 OF 3)
 * Evaluates session load order, trims Nexus timestamps and 5-digit Nexus IDs,
 * separates CRC32-identical shared assets from priority overlaps, checks
 * Lua 5.1 vs LuaJIT syntax, >4 MB Chef limits, and translation pairing.
 * ============================================================================ */
#include "hfmct.h"

typedef struct {
    char id[MAX_STR];
    int priority_tier;
    int patch_hits;
} LoadOrderItem;

static void print_layman_summary(int using_modpack);

void format_clean_mod_display(const char *raw_name, char *out_buf, size_t out_size) {
    if (!out_buf || out_size == 0) return;
    strncpy(out_buf, raw_name ? raw_name : "", out_size - 1);
    out_buf[out_size - 1] = '\0';

    /* 1. Trim Nexus ISO timestamp + hash suffix */
    for (size_t i = 0; out_buf[i] != '\0'; i++) {
        if (out_buf[i] == ' ' &&
            out_buf[i + 1] == '2' && out_buf[i + 2] == '0' &&
            out_buf[i + 3] >= '0' && out_buf[i + 3] <= '9' &&
            out_buf[i + 4] >= '0' && out_buf[i + 4] <= '9' &&
            out_buf[i + 5] == '-') {
            size_t len = strlen(out_buf);
            int is_zip = (len >= 4 && hf_stricmp(out_buf + len - 4, ".zip") == 0);
            out_buf[i] = '\0';
            if (is_zip && strlen(out_buf) + 5 < out_size) strcat(out_buf, ".zip");
            break;
        }
    }

    /* 2. Strip standalone 5-to-7 digit Nexus Mod IDs */
    char temp[MAX_STR] = {0};
    size_t ti = 0;
    for (size_t i = 0; out_buf[i] != '\0' && ti < MAX_STR - 1; ) {
        if (out_buf[i] == ' ') {
            size_t d = 1;
            while (out_buf[i + d] >= '0' && out_buf[i + d] <= '9') d++;
            if (d >= 5 && d <= 7 && (out_buf[i + d] == ' ' || out_buf[i + d] == '\0' || out_buf[i + d] == '.')) {
                i += d;
                continue;
            }
        }
        temp[ti++] = out_buf[i++];
    }
    temp[ti] = '\0';
    strncpy(out_buf, temp, out_size - 1);
    out_buf[out_size - 1] = '\0';
}

static int classify_mod_tier(const char *mod_name, int patch_count_for_mod) {
    if (stristr_contains(mod_name, "shared loader") || stristr_contains(mod_name, "shared-loader") ||
        stristr_contains(mod_name, "framework") || stristr_contains(mod_name, "library")) return 5;
    if (stristr_contains(mod_name, "f8") || stristr_contains(mod_name, "local") ||
        stristr_contains(mod_name, "custom") || stristr_contains(mod_name, "tweak") ||
        stristr_contains(mod_name, "override") || stristr_contains(mod_name, "patch") ||
        stristr_contains(mod_name, "fix")) return 1;
    if (stristr_contains(mod_name, "hud") || stristr_contains(mod_name, "sight") ||
        stristr_contains(mod_name, "scope") || stristr_contains(mod_name, "ui") ||
        stristr_contains(mod_name, "color") || stristr_contains(mod_name, "visual") ||
        stristr_contains(mod_name, "icon") || stristr_contains(mod_name, "audio") ||
        stristr_contains(mod_name, "sound")) return 2;
    if (stristr_contains(mod_name, "vanilla-plus") || stristr_contains(mod_name, "vanilla plus") ||
        stristr_contains(mod_name, "vanillaplus") || stristr_contains(mod_name, "megapack") ||
        stristr_contains(mod_name, "aio") || stristr_contains(mod_name, "overhaul") ||
        patch_count_for_mod >= 5) return 4;
    return 3;
}

static const char *get_tier_plain_reason(int tier) {
    switch (tier) {
        case 1: return "Top Priority - Your custom tweaks & fixes always win";
        case 2: return "Visuals / HUD / Sight - Kept above overhauls so visuals aren't overwritten";
        case 3: return "Gameplay, Stratagem & Translation Packs - Sits above base overhauls";
        case 4: return "Broad Overhaul / Megapack - Loads early so specific mods above can override it";
        case 5: return "Shared Loader / Framework - Loads first at the bottom so other mods can use it";
        default: return "Standard Mod";
    }
}
static void print_compat_summary(void) {
    gui_print("\n4. HELLFORGE 0.5+ & LUA 5.1 COMPATIBILITY CHECK\n");
    tab_print(3, "=== HELLFORGE 0.5+ & LUA 5.1 COMPATIBILITY CHECK ===\n\n");

    int hf05_count = 0, legacy_hf_count = 0, raw_vanilla_count = 0, lua_warn_count = 0;

    for (int i = 0; i < compat_count; i++) {
        ModCompatInfo *m = compat_list + i;
        if (m->has_manifest) {
            int is_legacy = (stristr_contains(m->hf_target, "0.3") || stristr_contains(m->hf_target, "0.4") ||
                             stristr_contains(m->mod_source, " 0.3") || stristr_contains(m->mod_source, " 0.4") ||
                             stristr_contains(m->mod_source, "hf0.3") || stristr_contains(m->mod_source, "hf0.4"));
            if (is_legacy) legacy_hf_count++;
            else hf05_count++;
        } else if (m->has_patch) raw_vanilla_count++;

        if (m->has_luajit_syntax || m->has_oversized_lua || m->requires_chef_loader || m->is_translation_pack) {
            lua_warn_count++;
        }
    }

    gui_print("   * HellForge 0.5+ Compatible Mods: %d of %d%s\n",
              hf05_count, compat_count,
              (hf05_count == compat_count && compat_count > 0) ? " (All up to date)" : "");
    tab_print(3, "* HellForge 0.5+ Compatible Mods: %d of %d%s\n\n",
              hf05_count, compat_count,
              (hf05_count == compat_count && compat_count > 0) ? " (All up to date)" : "");

    if (lua_warn_count > 0) {
        gui_print("   * Lua Script & Loader Notes:\n");
        tab_print(3, "* Lua Script & Loader Notes:\n");
        for (int i = 0; i < compat_count; i++) {
            ModCompatInfo *m = compat_list + i;
            char clean_disp[MAX_STR];
            format_clean_mod_display(m->mod_source, clean_disp, sizeof(clean_disp));
            if (m->has_luajit_syntax) {
                gui_print("       - %s [LUA 5.1 WARNING: %s - may fail on current HD2 Lua 5.1]\n",
                          clean_disp, m->luajit_reason);
                tab_print(3, "    - %s [LUA 5.1 WARNING: %s - may fail on current HD2 Lua 5.1]\n",
                          clean_disp, m->luajit_reason);
            }
            if (m->has_oversized_lua) {
                gui_print("       - %s [SIZE NOTE: Contains .lua script > 4 MB (Chef Shared Loader limit)]\n", clean_disp);
                tab_print(3, "    - %s [SIZE NOTE: Contains .lua script > 4 MB (Chef Shared Loader limit)]\n", clean_disp);
            }
            if (m->requires_chef_loader) {
                gui_print("       - %s [LOADER NOTE: Requires Chef Shared Loader (-- HD2-Requires)]\n", clean_disp);
                tab_print(3, "    - %s [LOADER NOTE: Requires Chef Shared Loader (-- HD2-Requires)]\n", clean_disp);
            }
            if (m->is_translation_pack) {
                gui_print("       - %s [TRANSLATION PACK: Keep placed directly below the base mod it translates]\n", clean_disp);
                tab_print(3, "    - %s [TRANSLATION PACK: Keep placed directly below the base mod it translates]\n", clean_disp);
            }
        }
        tab_print(3, "\n");
    }

    if (legacy_hf_count > 0) {
        gui_print("   * Older HellForge 0.3 / 0.4 Mods: %d mod(s) (Moderate-High Risk):\n", legacy_hf_count);
        tab_print(3, "* Older HellForge 0.3 / 0.4 Mods: %d mod(s) (Moderate-High Risk):\n", legacy_hf_count);
        for (int i = 0; i < compat_count; i++) {
            ModCompatInfo *m = compat_list + i;
            if (m->has_manifest &&
                (stristr_contains(m->hf_target, "0.3") || stristr_contains(m->hf_target, "0.4") ||
                 stristr_contains(m->mod_source, " 0.3") || stristr_contains(m->mod_source, " 0.4") ||
                 stristr_contains(m->mod_source, "hf0.3") || stristr_contains(m->mod_source, "hf0.4"))) {
                const char *note = m->has_dll
                    ? "[WARNING: Contains compiled .dll - likely incompatible with HF 0.5+]"
                    : "[JSON/Data mod - may still work, verify in-game]";
                gui_print("       - %s %s\n", m->mod_source, note);
                tab_print(3, "    - %s %s\n", m->mod_source, note);
            }
        }
        tab_print(3, "\n");
    }

    if (raw_vanilla_count > 0) {
        gui_print("   * Old Pre-HellForge Mods (Raw .patch_ files): %d mod(s) (Mixed Risk):\n", raw_vanilla_count);
        tab_print(3, "* Old Pre-HellForge Mods (Raw .patch_ files): %d mod(s) (Mixed Risk):\n", raw_vanilla_count);
        for (int i = 0; i < compat_count; i++) {
            ModCompatInfo *m = compat_list + i;
            if (!m->has_manifest && m->has_patch) {
                const char *risk_note = m->non_manifest_patches
                    ? "[Edits core gameplay files - high crash risk if built for post-EAC retail]"
                    : "[Cosmetic/index patch only - usually works in HF 0.5+]";
                gui_print("       - %s %s\n", m->mod_source, risk_note);
                tab_print(3, "    - %s %s\n", m->mod_source, risk_note);
            }
        }
    } else {
        gui_print("   * Old Pre-HellForge Mods: 0 found (All %d active mods are built for HellForge 0.5+).\n", compat_count);
        tab_print(3, "* Old Pre-HellForge Mods: 0 found (All %d active mods are built for HellForge 0.5+).\n", compat_count);
    }
}

void analyze_load_order(const char *hellforge_root) {
    char newest_folder[MAX_PATH] = {0};
    if (!find_newest_session_dir(hellforge_root, newest_folder, sizeof(newest_folder))) {
        print_layman_summary(0);
        return;
    }

    char result_path[MAX_PATH];
    snprintf(result_path, sizeof(result_path), "%s%clogs%csessions%c%s%cresult.json",
             hellforge_root, PATH_SEP, PATH_SEP, PATH_SEP, newest_folder, PATH_SEP);

    FILE *f = fopen(result_path, "r");
    if (!f) {
        gui_print("\n--- Last Launched Game Session ---\nNo result.json found yet. Launch Helldivers 2 via HellForge once to generate a session list.\n");
        print_layman_summary(0);
        return;
    }

    int in_loaded_array = 0, in_problems_array = 0;
    int has_bundled_vp = 0, has_megapack_vp = 0, using_modpack = 0;
    int pack_group_count = 0, individual_mod_count = 0;
    char line[LINE_BUF];

    while (fgets(line, sizeof(line), f)) {
        if (strstr(line, "\"loaded\""))   { in_loaded_array = 1; in_problems_array = 0; continue; }
        if (strstr(line, "\"problems\"")) { in_loaded_array = 0; in_problems_array = (strchr(line, ']') == NULL) ? 1 : 0; continue; }
        if (strchr(line, ']'))            { in_loaded_array = 0; in_problems_array = 0; }

        if (in_loaded_array) {
            char *pos = strstr(line, "\"id\"");
            char *q1 = pos ? strchr(pos + 4, '"') : strchr(line, '"');
            if (q1) {
                char *q2 = strchr(q1 + 1, '"');
                if (q2 && (q2 - q1 - 1) > 0 && (q2 - q1 - 1) < MAX_STR) {
                    char parsed_id[MAX_STR] = {0};
                    strncpy(parsed_id, q1 + 1, (size_t)(q2 - q1 - 1));
                    if (is_hellforge_builtin(parsed_id)) continue;
                    if (hf_strnicmp(parsed_id, "pack.", 5) == 0) {
                        using_modpack = 1;
                        pack_group_count++;
                    } else {
                        if (hf_stricmp(parsed_id, "vanilla-plus") == 0) has_bundled_vp = 1;
                        if (stristr_contains(parsed_id, "megapack")) has_megapack_vp = 1;
                        individual_mod_count++;
                    }
                }
            }
        } else if (in_problems_array) {
            if (strstr(line, "\"id\"") || strstr(line, "\"reason\"") || strstr(line, "\"error\"")) {
                gui_print("  [LOAD PROBLEM] %s", line);
                tab_print(1, "[LOAD PROBLEM] %s", line);
                runtime_warning_count++;
                conflict_count++;
            }
        }
    }
    fclose(f);

    gui_print("\n--- Last Launched Game Session: %d Modpack Group(s) + %d Individual Mod(s) ---\n",
              pack_group_count, individual_mod_count);

    if (has_bundled_vp && has_megapack_vp) {
        gui_print("  [PACK OVERLAP] Both bundled 'vanilla-plus' and a Vanilla Plus Megapack are active.\n"
                  "                 Disable the bundled 'vanilla-plus' mod to avoid duplicate stat/feature conflicts.\n");
        tab_print(1, "[PACK OVERLAP] Both bundled 'vanilla-plus' and a Vanilla Plus Megapack are active.\n\n");
        runtime_warning_count++;
        conflict_count++;
    }

    print_layman_summary(using_modpack);
}
static void print_layman_summary(int using_modpack) {
    gui_print("\n====================================================================\n");
    gui_print("  WHAT YOUR SCAN RESULTS TELL YOU (PLAIN-ENGLISH SUMMARY)\n");
    gui_print("====================================================================\n\n");

    tab_print(1, "=== SHARED GAME FILE OVERLAPS & CONFLICTS ===\n\n");

    gui_print("1. DUPLICATE MOD & SCRIPT CHECK (WILL HELLFORGE BLOCK ANY MODS?)\n");
    if (dup_id_count == 0 && dup_lua_count == 0) {
        gui_print("   * Good news: 0 duplicate mod IDs or colliding Lua paths found across %d mod(s).\n", id_count);
        gui_print("   * HellForge will not refuse or block any of your mods.\n\n");
    } else {
        if (dup_id_count > 0) {
            gui_print("   * Action needed: %d duplicate mod ID(s) found (see [ID CONFLICT] paths above).\n", dup_id_count);
        }
        if (dup_lua_count > 0) {
            gui_print("   * Action needed: %d duplicate Lua script path(s) found (see [LUA COLLISION] above).\n", dup_lua_count);
        }
        gui_print("\n");
    }

    gui_print("2. SHARED GAME FILE OVERLAPS (WHO OVERWRITES WHOM & WHERE?)\n");
    char *unique_hashes = (char *)calloc((size_t)MAX_ENTRIES, MAX_STR);
    int unique_hash_count = 0, real_overlap_count = 0, manifest_mod_count = 0;

    if (unique_hashes) {
        for (int i = 0; i < patch_count; i++) {
            int seen = 0;
            for (int u = 0; u < unique_hash_count; u++) {
                if (hf_stricmp(unique_hashes + (u * MAX_STR), (patch_files + i)->key) == 0) { seen = 1; break; }
            }
            if (!seen && unique_hash_count < MAX_ENTRIES) {
                char *dst = unique_hashes + (unique_hash_count * MAX_STR);
                strncpy(dst, (patch_files + i)->key, MAX_STR - 1);
                *(dst + MAX_STR - 1) = '\0';
                unique_hash_count++;
            }
        }

        for (int u = 0; u < unique_hash_count; u++) {
            char *cur_hash = unique_hashes + (u * MAX_STR);
            int touching_mods = 0, all_identical = 1;
            uint32_t first_crc = 0, first_sz = 0;
            for (int i = 0; i < patch_count; i++) {
                if (hf_stricmp((patch_files + i)->key, cur_hash) == 0) {
                    if (touching_mods == 0) {
                        first_crc = (patch_files + i)->crc32;
                        first_sz  = (patch_files + i)->size_bytes;
                    } else if (first_crc == 0 || (patch_files + i)->crc32 != first_crc ||
                               (patch_files + i)->size_bytes != first_sz) {
                        all_identical = 0;
                    }
                    touching_mods++;
                }
            }
            if (touching_mods >= 2) {
                if (hf_stricmp(cur_hash, "9ba626afa44a3aa3") == 0) {
                    manifest_mod_count = touching_mods;
                } else if (all_identical) {
                    const char *friendly_name = lookup_archive_label(cur_hash);
                    gui_print("   * [INFO] Identical shared file '%s'%s%s%s is included in %d mods (byte-for-byte identical; no conflict).\n",
                              cur_hash,
                              friendly_name ? " [" : "", friendly_name ? friendly_name : "", friendly_name ? "]" : "",
                              touching_mods);
                } else {
                    real_overlap_count++;
                    const char *friendly_name = lookup_archive_label(cur_hash);
                    if (friendly_name) {
                        gui_print("   * [PRIORITY NOTE] %s (%s) is shared by %d mods:\n",
                                  friendly_name, cur_hash, touching_mods);
                        tab_print(1, "* [PRIORITY NOTE] %s (%s) is shared by %d mods:\n",
                                  friendly_name, cur_hash, touching_mods);
                    } else {
                        gui_print("   * [PRIORITY NOTE] Game Archive '%s' is shared by %d mods:\n",
                                  cur_hash, touching_mods);
                        tab_print(1, "* [PRIORITY NOTE] Game Archive '%s' is shared by %d mods:\n",
                                  cur_hash, touching_mods);
                    }
                    for (int i = 0; i < patch_count; i++) {
                        if (hf_stricmp((patch_files + i)->key, cur_hash) == 0) {
                            char clean_disp[MAX_STR];
                            format_clean_mod_display((patch_files + i)->mod_source, clean_disp, sizeof(clean_disp));
                            gui_print("       - %s\n         Location: %s%c%s\n",
                                      clean_disp, (patch_files + i)->source_dir,
                                      PATH_SEP, (patch_files + i)->mod_source);
                            tab_print(1, "    - %s\n      Location: %s%c%s\n",
                                      clean_disp, (patch_files + i)->source_dir,
                                      PATH_SEP, (patch_files + i)->mod_source);
                        }
                    }
                    gui_print("     -> Plain-English Note: Usually NOT a crash. If these mods edit separate items\n"
                              "        inside this archive, both work. If both edit the exact same item/stat,\n"
                              "        whichever mod sits HIGHER in HellForge wins and overwrites the lower one.\n");
                    tab_print(1, "  -> Plain-English Note: Usually NOT a crash. If these mods edit separate items\n"
                                 "     inside this archive, both work. If both edit the exact same item/stat,\n"
                                 "     whichever mod sits HIGHER in HellForge wins and overwrites the lower one.\n\n");
                }
            }
        }
        free(unique_hashes);
    }

    if (manifest_mod_count >= 2) {
        gui_print("   * [INFO] %d active mods share the main game index - completely normal;\n"
                  "     HellForge merges independent entries automatically.\n",
                  manifest_mod_count);
        tab_print(1, "* [INFO] %d active mods share the main game index - completely normal;\n"
                     "  HellForge merges independent entries automatically.\n",
                  manifest_mod_count);
    }

    if (real_overlap_count == 0) {
        gui_print("   * Good news: 0 shared gameplay/asset archive overlaps were found.\n\n");
        if (dup_id_count == 0 && dup_lua_count == 0 && runtime_warning_count == 0) {
            tab_print(1, "Good news: 0 shared asset archive overlaps or duplicate IDs were found.\n");
        }
    } else {
        gui_print("\n");
    }

    gui_print("3. RECOMMENDED MOD ORDER (TOP = WINS, BOTTOM = LOADS FIRST)\n");
    tab_print(2, "=== RECOMMENDED MOD ORDER (TOP = WINS, BOTTOM = LOADS FIRST) ===\n\n");
    if (using_modpack) {
        gui_print("   * Note: Your mods are currently grouped inside a HellForge Modpack.\n");
        gui_print("     Open that Modpack in HellForge's Mods tab and arrange them in this order:\n\n");
        tab_print(2, "* Note: Your mods are currently grouped inside a HellForge Modpack.\n"
                     "  Open that Modpack in HellForge's Mods tab and arrange them in this order:\n\n");
    } else {
        gui_print("   * Arrange your mods in HellForge's Mods tab from Top to Bottom:\n\n");
        tab_print(2, "* Arrange your mods in HellForge's Mods tab from Top to Bottom:\n\n");
    }

    LoadOrderItem *all_mods = (LoadOrderItem *)calloc((size_t)MAX_ENTRIES, sizeof(LoadOrderItem));
    int all_mod_count = 0;

    if (all_mods) {
        for (int i = 0; i < compat_count; i++) {
            const char *src = (compat_list + i)->mod_source;
            if (is_hellforge_builtin(src)) continue;
            int exists = 0;
            for (int k = 0; k < all_mod_count; k++) {
                if (hf_stricmp((all_mods + k)->id, src) == 0) { exists = 1; break; }
            }
            if (!exists && all_mod_count < MAX_ENTRIES) {
                LoadOrderItem *dst = all_mods + all_mod_count;
                strncpy(dst->id, src, MAX_STR - 1);
                *(dst->id + MAX_STR - 1) = '\0';
                all_mod_count++;
            }
        }

        for (int k = 0; k < all_mod_count; k++) {
            LoadOrderItem *item = all_mods + k;
            int p_hits = 0;
            for (int p = 0; p < patch_count; p++) {
                if (hf_stricmp((patch_files + p)->mod_source, item->id) == 0) p_hits++;
            }
            item->patch_hits = p_hits;
            item->priority_tier = classify_mod_tier(item->id, p_hits);
        }

        gui_print("   0. [In-Game F8 Local Stats] -> Always sits at the very top automatically\n");
        tab_print(2, "0. [In-Game F8 Local Stats] -> Always sits at the very top automatically\n");
        int rank = 1;
        for (int tier = 1; tier <= 5; tier++) {
            int tier_has_items = 0;
            for (int k = 0; k < all_mod_count; k++) {
                LoadOrderItem *item = all_mods + k;
                if (item->priority_tier == tier) {
                    if (!tier_has_items) {
                        gui_print("\n   -- Tier %d: %s --\n", tier, get_tier_plain_reason(tier));
                        tab_print(2, "\n-- Tier %d: %s --\n", tier, get_tier_plain_reason(tier));
                        tier_has_items = 1;
                    }
                    char clean_disp[MAX_STR];
                    format_clean_mod_display(item->id, clean_disp, sizeof(clean_disp));
                    gui_print("   %2d. %s\n", rank, clean_disp);
                    tab_print(2, "%2d. %s\n", rank, clean_disp);
                    rank++;
                }
            }
        }
        free(all_mods);
    }

    print_compat_summary();
}
