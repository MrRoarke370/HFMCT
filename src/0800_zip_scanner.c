/* ============================================================================
 * FILE: src/0800_zip_scanner.c (SECTION 800 - PART 1 OF 2)
 * Bitstream helpers and RFC-1951 Deflate inflater for in-memory .zip parsing.
 * ============================================================================ */
#include "hfmct.h"

typedef struct {
    const uint8_t *src;
    size_t src_len;
    size_t byte_pos;
    uint32_t bit_buf;
    int bit_cnt;
} BitStream;

typedef struct {
    uint16_t counts[16];
    uint16_t symbols[288];
} HuffTree;

int is_disabled_subpath(const char *rel_path) {
    if (!rel_path || !*rel_path) return 0;
    const char *p = rel_path;
    while (*p) {
        const char *seg_start = p;
        while (*p && *p != '/' && *p != '\\') p++;
        size_t seg_len = (size_t)(p - seg_start);
        if (seg_len > 0 && seg_len < 64) {
            char seg[64] = {0};
            strncpy(seg, seg_start, seg_len);
            if (hf_stricmp(seg, "disabled") == 0 || hf_stricmp(seg, "inactive") == 0 ||
                hf_stricmp(seg, "optional") == 0 || hf_stricmp(seg, "options") == 0 ||
                hf_stricmp(seg, "backup") == 0   || hf_stricmp(seg, "unused") == 0 ||
                hf_stricmp(seg, "alt") == 0) {
                return 1;
            }
        }
        if (*p == '/' || *p == '\\') p++;
    }
    return 0;
}

static uint32_t bs_read_bits(BitStream *bs, int n) {
    while (bs->bit_cnt < n) {
        if (bs->byte_pos >= bs->src_len) return 0;
        bs->bit_buf |= ((uint32_t)*(bs->src + (bs->byte_pos++))) << bs->bit_cnt;
        bs->bit_cnt += 8;
    }
    uint32_t val = bs->bit_buf & ((1U << n) - 1U);
    bs->bit_buf >>= n;
    bs->bit_cnt -= n;
    return val;
}

static void build_huff_tree(HuffTree *tree, const uint8_t *lengths, int num_syms) {
    uint16_t offs[16] = {0};
    for (int i = 0; i < 16; i++) *(tree->counts + i) = 0;
    for (int i = 0; i < num_syms; i++) {
        uint8_t l = *(lengths + i);
        if (l > 0 && l < 16) (*(tree->counts + l))++;
    }
    uint16_t sum = 0;
    for (int i = 1; i < 16; i++) {
        *(offs + i) = sum;
        sum = (uint16_t)(sum + *(tree->counts + i));
    }
    for (int i = 0; i < num_syms; i++) {
        uint8_t l = *(lengths + i);
        if (l > 0 && l < 16) *(tree->symbols + (*(offs + l))++) = (uint16_t)i;
    }
}

static int decode_huff_sym(BitStream *bs, const HuffTree *tree) {
    int code = 0, first = 0, index = 0;
    for (int len = 1; len < 16; len++) {
        code |= (int)bs_read_bits(bs, 1);
        int count = *(tree->counts + len);
        if (code - count < first) return *(tree->symbols + index + (code - first));
        index += count;
        first = (first + count) << 1;
        code <<= 1;
    }
    return -1;
}

static size_t inflate_raw_deflate(const uint8_t *comp, size_t comp_len, uint8_t *out, size_t out_cap) {
    static const uint16_t len_base[29] = {
        3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31,
        35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258
    };
    static const uint8_t len_extra[29] = {
        0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2,
        3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0
    };
    static const uint16_t dist_base[30] = {
        1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193,
        257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577
    };
    static const uint8_t dist_extra[30] = {
        0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6,
        7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13
    };
    static const uint8_t cl_order[19] = {
        16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15
    };

    BitStream bs = { comp, comp_len, 0, 0, 0 };
    size_t out_pos = 0;
    int bfinal = 0;

    while (!bfinal) {
        bfinal = (int)bs_read_bits(&bs, 1);
        int btype = (int)bs_read_bits(&bs, 2);

        if (btype == 0) {
            bs.bit_buf = 0; bs.bit_cnt = 0;
            if (bs.byte_pos + 4 > bs.src_len) return 0;
            uint16_t len = (uint16_t)(*(bs.src + bs.byte_pos) | (*(bs.src + bs.byte_pos + 1) << 8));
            bs.byte_pos += 4;
            if (bs.byte_pos + len > bs.src_len || out_pos + len > out_cap) return 0;
            memcpy(out + out_pos, bs.src + bs.byte_pos, len);
            bs.byte_pos += len; out_pos += len;
        } else if (btype == 1 || btype == 2) {
            uint8_t lit_lens[288] = {0}, dist_lens[32] = {0};
            int nlit = 288, ndist = 32;

            if (btype == 1) {
                for (int i = 0; i <= 143; i++) *(lit_lens + i) = 8;
                for (int i = 144; i <= 255; i++) *(lit_lens + i) = 9;
                for (int i = 256; i <= 279; i++) *(lit_lens + i) = 7;
                for (int i = 280; i <= 287; i++) *(lit_lens + i) = 8;
                for (int i = 0; i < 32; i++) *(dist_lens + i) = 5;
            } else {
                nlit = (int)bs_read_bits(&bs, 5) + 257;
                ndist = (int)bs_read_bits(&bs, 5) + 1;
                int nclen = (int)bs_read_bits(&bs, 4) + 4;
                uint8_t cl_lens[19] = {0};
                for (int i = 0; i < nclen; i++) *(cl_lens + *(cl_order + i)) = (uint8_t)bs_read_bits(&bs, 3);
                HuffTree cl_tree;
                build_huff_tree(&cl_tree, cl_lens, 19);

                uint8_t all_lens[320] = {0};
                int idx = 0, total = nlit + ndist;
                while (idx < total) {
                    int sym = decode_huff_sym(&bs, &cl_tree);
                    if (sym < 0) return 0;
                    if (sym < 16) *(all_lens + (idx++)) = (uint8_t)sym;
                    else if (sym == 16) {
                        int rep = (int)bs_read_bits(&bs, 2) + 3;
                        uint8_t prev = (idx > 0) ? *(all_lens + idx - 1) : 0;
                        while (rep-- > 0 && idx < total) *(all_lens + (idx++)) = prev;
                    } else if (sym == 17) {
                        int rep = (int)bs_read_bits(&bs, 3) + 3;
                        while (rep-- > 0 && idx < total) *(all_lens + (idx++)) = 0;
                    } else if (sym == 18) {
                        int rep = (int)bs_read_bits(&bs, 7) + 11;
                        while (rep-- > 0 && idx < total) *(all_lens + (idx++)) = 0;
                    }
                }
                memcpy(lit_lens, all_lens, (size_t)nlit);
                memcpy(dist_lens, all_lens + nlit, (size_t)ndist);
            }

            HuffTree lit_tree, dist_tree;
            build_huff_tree(&lit_tree, lit_lens, nlit);
            build_huff_tree(&dist_tree, dist_lens, ndist);

            for (;;) {
                int sym = decode_huff_sym(&bs, &lit_tree);
                if (sym < 0) return 0;
                if (sym < 256) {
                    if (out_pos >= out_cap) return 0;
                    *(out + (out_pos++)) = (uint8_t)sym;
                } else if (sym == 256) break;
                else {
                    int lidx = sym - 257;
                    if (lidx < 0 || lidx >= 29) return 0;
                    size_t length = *(len_base + lidx) + bs_read_bits(&bs, *(len_extra + lidx));
                    int dsym = decode_huff_sym(&bs, &dist_tree);
                    if (dsym < 0 || dsym >= 30) return 0;
                    size_t dist = *(dist_base + dsym) + bs_read_bits(&bs, *(dist_extra + dsym));
                    if (dist > out_pos || out_pos + length > out_cap) return 0;
                    for (size_t k = 0; k < length; k++) {
                        *(out + out_pos) = *(out + out_pos - dist);
                        out_pos++;
                    }
                }
            }
        } else return 0;
    }
    return out_pos;
}
static void parse_json_buffer(const char *json_text, size_t json_len, const char *mod_source) {
    if (!json_text || json_len == 0) return;

    char found_id[MAX_STR] = {0}, found_hf[64] = {0}, line[LINE_BUF];
    size_t pos = 0;

    while (pos < json_len) {
        size_t lpos = 0;
        while (pos < json_len && *(json_text + pos) != '\n' && lpos < LINE_BUF - 1) {
            *(line + (lpos++)) = *(json_text + (pos++));
        }
        if (pos < json_len && *(json_text + pos) == '\n') pos++;
        *(line + lpos) = '\0';

        if (*found_id == '\0') extract_json_string_val(line, "\"id\"", found_id, sizeof(found_id));
        if (*found_hf == '\0') extract_json_string_val(line, "\"hellforge\"", found_hf, sizeof(found_hf));
        if (*found_hf == '\0') extract_json_string_val(line, "\"sdk\"", found_hf, sizeof(found_hf));
        if (*found_hf == '\0') extract_json_string_val(line, "\"api\"", found_hf, sizeof(found_hf));
    }

    if (*found_id != '\0') register_mod_id(found_id, mod_source);
    else if (!scan_manifest_only) {
        ModCompatInfo *info = get_or_add_compat(mod_source);
        if (info) info->has_manifest = 1;
    }

    if (!scan_manifest_only && *found_hf != '\0') {
        ModCompatInfo *info = get_or_add_compat(mod_source);
        if (info) {
            strncpy(info->hf_target, found_hf, sizeof(info->hf_target) - 1);
            *(info->hf_target + sizeof(info->hf_target) - 1) = '\0';
        }
    }
}

static void extract_and_parse_zip_entry(FILE *f, uint32_t local_hdr_offset,
                                        uint16_t method, uint32_t comp_size,
                                        uint32_t uncomp_size, const char *zip_name, int is_lua) {
    if (uncomp_size == 0 || uncomp_size > 262144 || comp_size > 262144) return;

    int64_t saved_pos = (int64_t)hf_ftell64(f);
    hf_fseek64(f, local_hdr_offset, SEEK_SET);

    uint8_t lhdr[30];
    if (fread(lhdr, 1, 30, f) != 30 ||
        *(lhdr + 0) != 0x50 || *(lhdr + 1) != 0x4b ||
        *(lhdr + 2) != 0x03 || *(lhdr + 3) != 0x04) {
        hf_fseek64(f, saved_pos, SEEK_SET);
        return;
    }

    uint16_t lname_len  = *(uint16_t *)(lhdr + 26);
    uint16_t lextra_len = *(uint16_t *)(lhdr + 28);
    hf_fseek64(f, (int64_t)(lname_len + lextra_len), SEEK_CUR);

    if (method == 0) {
        char *raw = (char *)calloc(uncomp_size + 1, 1);
        if (raw) {
            if (fread(raw, 1, uncomp_size, f) == uncomp_size) {
                if (is_lua) inspect_lua_buffer(raw, uncomp_size, zip_name);
                else parse_json_buffer(raw, uncomp_size, zip_name);
            }
            free(raw);
        }
    } else if (method == 8) {
        uint8_t *cbuf = (uint8_t *)malloc(comp_size);
        uint8_t *ubuf = (uint8_t *)calloc(uncomp_size + 1, 1);
        if (cbuf && ubuf) {
            if (fread(cbuf, 1, comp_size, f) == comp_size) {
                size_t final_size = inflate_raw_deflate(cbuf, comp_size, ubuf, uncomp_size);
                if (final_size > 0) {
                    if (is_lua) inspect_lua_buffer((const char *)ubuf, final_size, zip_name);
                    else parse_json_buffer((const char *)ubuf, final_size, zip_name);
                }
            }
        }
        if (cbuf) free(cbuf);
        if (ubuf) free(ubuf);
    }

    hf_fseek64(f, saved_pos, SEEK_SET);
}

void scan_zip_archive(const char *zip_path, const char *zip_name) {
    FILE *f = fopen(zip_path, "rb");
    if (!f) return;

    if (hf_fseek64(f, 0, SEEK_END) != 0) { fclose(f); return; }
    int64_t file_size = (int64_t)hf_ftell64(f);
    if (file_size < 22) { fclose(f); return; }

    int64_t search_len = (file_size < 65557) ? file_size : 65557;
    int64_t search_start = file_size - search_len;
    uint8_t *buf = (uint8_t *)malloc((size_t)search_len);
    if (!buf) { fclose(f); return; }

    hf_fseek64(f, search_start, SEEK_SET);
    fread(buf, 1, (size_t)search_len, f);

    int64_t eocd_offset = -1;
    for (int64_t i = search_len - 22; i >= 0; i--) {
        if (*(buf + i) == 0x50 && *(buf + i + 1) == 0x4b &&
            *(buf + i + 2) == 0x05 && *(buf + i + 3) == 0x06) {
            eocd_offset = search_start + i;
            break;
        }
    }
    free(buf);
    if (eocd_offset == -1) { fclose(f); return; }

    uint16_t total_entries = 0;
    uint32_t cd_offset = 0;
    hf_fseek64(f, eocd_offset + 10, SEEK_SET);
    fread(&total_entries, sizeof(uint16_t), 1, f);
    hf_fseek64(f, eocd_offset + 16, SEEK_SET);
    fread(&cd_offset, sizeof(uint32_t), 1, f);

    hf_fseek64(f, (int64_t)cd_offset, SEEK_SET);
    for (uint16_t i = 0; i < total_entries; i++) {
        uint8_t hdr[46];
        if (fread(hdr, 1, 46, f) != 46) break;
        if (*(hdr + 0) != 0x50 || *(hdr + 1) != 0x4b || *(hdr + 2) != 0x01 || *(hdr + 3) != 0x02) break;

        uint16_t method      = *(uint16_t *)(hdr + 10);
        uint32_t comp_size   = *(uint32_t *)(hdr + 20);
        uint32_t uncomp_size = *(uint32_t *)(hdr + 24);
        uint16_t name_len    = *(uint16_t *)(hdr + 28);
        uint16_t extra_len   = *(uint16_t *)(hdr + 30);
        uint16_t comment_len = *(uint16_t *)(hdr + 32);
        uint32_t local_off   = *(uint32_t *)(hdr + 42);

        char entry_name[MAX_PATH] = {0};
        uint16_t read_len = (name_len < MAX_PATH - 1) ? name_len : (MAX_PATH - 1);
        fread(entry_name, 1, read_len, f);
        if (name_len > read_len) hf_fseek64(f, name_len - read_len, SEEK_CUR);
        hf_fseek64(f, extra_len + comment_len, SEEK_CUR);

        if (is_disabled_subpath(entry_name)) continue;

        size_t elen = strlen(entry_name);
        if (elen >= 18 && hf_stricmp(entry_name + elen - 18, "hellforge-mod.json") == 0) {
            extract_and_parse_zip_entry(f, local_off, method, comp_size, uncomp_size, zip_name, 0);
        }
    }

    hf_fseek64(f, (int64_t)cd_offset, SEEK_SET);
    for (uint16_t i = 0; i < total_entries; i++) {
        uint8_t hdr[46];
        if (fread(hdr, 1, 46, f) != 46) break;
        if (*(hdr + 0) != 0x50 || *(hdr + 1) != 0x4b || *(hdr + 2) != 0x01 || *(hdr + 3) != 0x02) break;

        uint16_t method      = *(uint16_t *)(hdr + 10);
        uint16_t dos_date    = *(uint16_t *)(hdr + 14);
        int entry_year       = ((dos_date >> 9) & 0x7F) + 1980;
        uint32_t crc32       = *(uint32_t *)(hdr + 16);
        uint32_t comp_size   = *(uint32_t *)(hdr + 20);
        uint32_t uncomp_size = *(uint32_t *)(hdr + 24);
        uint16_t name_len    = *(uint16_t *)(hdr + 28);
        uint16_t extra_len   = *(uint16_t *)(hdr + 30);
        uint16_t comment_len = *(uint16_t *)(hdr + 32);
        uint32_t local_off   = *(uint32_t *)(hdr + 42);

        char entry_name[MAX_PATH] = {0};
        uint16_t read_len = (name_len < MAX_PATH - 1) ? name_len : (MAX_PATH - 1);
        fread(entry_name, 1, read_len, f);
        if (name_len > read_len) hf_fseek64(f, name_len - read_len, SEEK_CUR);
        hf_fseek64(f, extra_len + comment_len, SEEK_CUR);

        if (is_disabled_subpath(entry_name)) continue;

        register_mod_file_feature(zip_name, entry_name, entry_year, uncomp_size);
        if (!scan_manifest_only) {
            size_t elen = strlen(entry_name);
            if (strstr(entry_name, ".patch_") != NULL) {
                register_patch_file(entry_name, zip_name, crc32, uncomp_size);
            } else if (elen >= 4 && hf_stricmp(entry_name + elen - 4, ".lua") == 0) {
                register_lua_script(entry_name, zip_name, uncomp_size);
                extract_and_parse_zip_entry(f, local_off, method, comp_size, uncomp_size, zip_name, 1);
            }
        }
    }
    fclose(f);
}
