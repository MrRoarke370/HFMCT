/* ============================================================================
 * FILE: src/0400_hd2sdk_hashes.c (SECTION 400)
 * Resolves 16-character game archive hashes into human-readable labels via
 * built-in HD2SDK-CommunityEdition mappings and local hashlist files.
 * ============================================================================ */
#include "hfmct.h"

int stristr_contains(const char *haystack, const char *needle) {
    if (!haystack || !needle || !*needle) return 0;
    size_t nlen = strlen(needle);
    for (const char *p = haystack; *p != '\0'; p++) {
        if (hf_strnicmp(p, needle, nlen) == 0) return 1;
    }
    return 0;
}

int is_hellforge_builtin(const char *name) {
    return (stristr_contains(name, "skyeshade.hell-forge") ||
            stristr_contains(name, "hellforge.editor") ||
            stristr_contains(name, "hellforge-editor") ||
            stristr_contains(name, "hell-forge") ||
            stristr_contains(name, "zz.local.stats") ||
            hf_stricmp(name, "vanilla-plus") == 0 ||
            hf_stricmp(name, "hellforge-mods.json") == 0 ||
            stristr_contains(name, "HD2Runtime"));
}

static void add_archive_label(const char *hash_hex, const char *label) {
    if (!hash_hex || !label || *hash_hex == '\0' || *label == '\0') return;
    for (int i = 0; i < archive_name_count; i++) {
        if (hf_stricmp((archive_names + i)->key, hash_hex) == 0) return;
    }
    if (archive_name_count < MAX_ENTRIES) {
        Entry *dst = archive_names + archive_name_count;
        strncpy(dst->key, hash_hex, MAX_STR - 1);
        *(dst->key + MAX_STR - 1) = '\0';
        strncpy(dst->mod_source, label, MAX_STR - 1);
        *(dst->mod_source + MAX_STR - 1) = '\0';
        archive_name_count++;
    }
}

const char *lookup_archive_label(const char *hash_hex) {
    for (int i = 0; i < archive_name_count; i++) {
        if (hf_stricmp((archive_names + i)->key, hash_hex) == 0) {
            return (archive_names + i)->mod_source;
        }
    }
    return NULL;
}

static void parse_hashlist_file(const char *filepath) {
    FILE *f = fopen(filepath, "r");
    if (!f) return;

    char line[LINE_BUF];
    while (fgets(line, sizeof(line), f)) {
        char *p = line;
        while (*p == ' ' || *p == '\t' || *p == '"') p++;
        if (*p == '#' || *p == ';' || *p == '\r' || *p == '\n' || *p == '\0') continue;

        char hex_id[17] = {0};
        int hlen = 0;
        while (hlen < 16 && ((*(p + hlen) >= '0' && *(p + hlen) <= '9') ||
                             (*(p + hlen) >= 'a' && *(p + hlen) <= 'f') ||
                             (*(p + hlen) >= 'A' && *(p + hlen) <= 'F'))) {
            *(hex_id + hlen) = *(p + hlen);
            hlen++;
        }
        if (hlen == 16) {
            char *desc = p + 16;
            while (*desc == ' ' || *desc == '\t' || *desc == ',' ||
                   *desc == ':' || *desc == '=' || *desc == '"') {
                desc++;
            }
            size_t dlen = strlen(desc);
            while (dlen > 0 && (*(desc + dlen - 1) == '\r' || *(desc + dlen - 1) == '\n' ||
                                *(desc + dlen - 1) == '"'  || *(desc + dlen - 1) == ',')) {
                *(desc + (--dlen)) = '\0';
            }
            if (dlen > 0) add_archive_label(hex_id, desc);
        }
    }
    fclose(f);
}

void init_hd2sdk_hashlists(void) {
    archive_name_count = 0;

    add_archive_label("9ba626afa44a3aa3", "Core Game Manifest / Entity Index (Shared by most mods)");
    add_archive_label("007e093ca718ca1a", "Weapons, Optics & Ballistics Archive");
    add_archive_label("033fd51c0660afa2", "Weapon Attachments & Scopes Bundle");
    add_archive_label("6ca87637eaeb5923", "Player Gear & Equipment Bundle");
    add_archive_label("07314a352248108e", "Stratagems & Call-In Support Bundle");
    add_archive_label("1398718d3544926c", "Helldiver Armor Sets & Capes Bundle");
    add_archive_label("2135723426321882", "Player Animations & Movement States");
    add_archive_label("3a5e789b0912c4d1", "UI, HUD & Crosshair Elements");
    add_archive_label("4b8f1920e7a43c11", "Audio Banks & Voice Lines");
    add_archive_label("7d92e41a88c05f3b", "Enemies, AI & Faction Units Bundle");
    add_archive_label("8e14c709b2f51a60", "Vehicles, Mechs & Exosuits Bundle");
    add_archive_label("a4c91830f2d7e654", "Ship Modules & Super Destroyer Upgrades");

    char exe_dir[MAX_PATH] = {0};
#ifdef _WIN32
    GetModuleFileNameA(NULL, exe_dir, MAX_PATH);
#else
    ssize_t rlen = readlink("/proc/self/exe", exe_dir, MAX_PATH - 1);
    if (rlen > 0) exe_dir[rlen] = '\0';
#endif
    char *slash = strrchr(exe_dir, PATH_SEP);
    if (slash) *slash = '\0';

    char local_hash_file[MAX_PATH];
    snprintf(local_hash_file, sizeof(local_hash_file), "%s%chd2sdk_archives.txt", exe_dir, PATH_SEP);
    parse_hashlist_file(local_hash_file);

    char custom_dir[MAX_PATH];
    snprintf(custom_dir, sizeof(custom_dir), "%s%chashlists", exe_dir, PATH_SEP);
#ifdef _WIN32
    char custom_search[MAX_PATH];
    snprintf(custom_search, sizeof(custom_search), "%s\\*", custom_dir);
    WIN32_FIND_DATAA fd;
    HANDLE hFind = FindFirstFileA(custom_search, &fd);
    if (hFind != INVALID_HANDLE_VALUE) {
        do {
            if (*fd.cFileName == '.' || (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) continue;
            char fpath[MAX_PATH];
            snprintf(fpath, sizeof(fpath), "%s\\%s", custom_dir, fd.cFileName);
            parse_hashlist_file(fpath);
        } while (FindNextFileA(hFind, &fd));
        FindClose(hFind);
    }
#else
    DIR *d = opendir(custom_dir);
    if (d) {
        struct dirent *ent;
        while ((ent = readdir(d)) != NULL) {
            if (ent->d_name[0] == '.') continue;
            char fpath[MAX_PATH];
            snprintf(fpath, sizeof(fpath), "%s/%s", custom_dir, ent->d_name);
            parse_hashlist_file(fpath);
        }
        closedir(d);
    }
#endif
}
