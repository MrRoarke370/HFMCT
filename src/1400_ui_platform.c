/* ============================================================================
 * FILE: src/1400_ui_platform.c (SECTION 1400 - PART 1 OF 3)
 * Renders the HellForge obsidian/slate panels with capitalized white "HELL"
 * and red "FORGE 0.5.0" sidebar branding on Windows Win32.
 * ============================================================================ */
#include "hfmct.h"

#ifdef _WIN32
static void browse_for_folder(HWND hwnd) {
    BROWSEINFOA bi = {0};
    bi.hwndOwner = hwnd;
    bi.lpszTitle = "Select your HellForge folder or your 'mods' folder:";
    bi.ulFlags   = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE;

    LPITEMIDLIST pidl = SHBrowseForFolderA(&bi);
    if (pidl != NULL) {
        char path[MAX_PATH];
        if (SHGetPathFromIDListA(pidl, path)) SetWindowTextA(hEditPath, path);
        CoTaskMemFree(pidl);
    }
}

static void draw_panel_box(HDC hdc, RECT rc, COLORREF fill_col, COLORREF border_col) {
    HBRUSH hFill = CreateSolidBrush(fill_col);
    HPEN hPen    = CreatePen(PS_SOLID, 1, border_col);
    HGDIOBJ oldB = SelectObject(hdc, hFill);
    HGDIOBJ oldP = SelectObject(hdc, hPen);
    Rectangle(hdc, rc.left, rc.top, rc.right, rc.bottom);
    SelectObject(hdc, oldB);
    SelectObject(hdc, oldP);
    DeleteObject(hFill);
    DeleteObject(hPen);
}

static void paint_hellforge_backdrop(HWND hwnd, HDC hdc_screen) {
    RECT rc;
    GetClientRect(hwnd, &rc);
    int w = rc.right - rc.left;
    int h = rc.bottom - rc.top;
    if (w <= 0 || h <= 0) return;

    HDC hdc = CreateCompatibleDC(hdc_screen);
    HBITMAP hBmp = CreateCompatibleBitmap(hdc_screen, w, h);
    HGDIOBJ oldBmp = SelectObject(hdc, hBmp);

    HBRUSH hBase = CreateSolidBrush(RGB(12, 13, 16));
    FillRect(hdc, &rc, hBase);
    DeleteObject(hBase);

    RECT rcSide = { 0, 0, 192, h };
    draw_panel_box(hdc, rcSide, RGB(18, 20, 25), RGB(34, 38, 46));

    HFONT hBrand = CreateFontA(19, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
                               ANSI_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                               DEFAULT_QUALITY, DEFAULT_PITCH | FF_SWISS, "Segoe UI");
    HFONT hSub   = CreateFontA(13, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                               ANSI_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                               DEFAULT_QUALITY, DEFAULT_PITCH | FF_SWISS, "Segoe UI");
    SetBkMode(hdc, TRANSPARENT);

    HGDIOBJ oldF = SelectObject(hdc, hBrand);
    SIZE szHell = {0};
    GetTextExtentPoint32A(hdc, "HELL", 4, &szHell);
    SetTextColor(hdc, RGB(255, 255, 255));
    TextOutA(hdc, 20, 18, "HELL", 4);
    SetTextColor(hdc, RGB(232, 76, 61));
    TextOutA(hdc, 20 + szHell.cx, 18, "FORGE 0.5.0", 11);

    SelectObject(hdc, hSub);
    SetTextColor(hdc, RGB(205, 210, 220));
    TextOutA(hdc, 20, 40, "Mod Conflict Tool", 17);

    char ver_line[VER_STR_LEN];
    snprintf(ver_line, sizeof(ver_line), "v%s", APP_VERSION);
    SetTextColor(hdc, RGB(130, 138, 150));
    TextOutA(hdc, 20, 57, ver_line, (int)strlen(ver_line));

    SetTextColor(hdc, RGB(130, 138, 150));
    TextOutA(hdc, 20, h - 46, "ENGINE", 6);
    SetTextColor(hdc, RGB(210, 215, 224));
    TextOutA(hdc, 20, h - 28, "100% Offline", 12);

    RECT rcTop = { 206, 12, w - 14, 82 };
    draw_panel_box(hdc, rcTop, RGB(18, 20, 25), RGB(38, 42, 50));
    SetTextColor(hdc, RGB(165, 173, 188));
    TextOutA(hdc, 220, 20, "HELLFORGE FOLDER (ROOT OR \\MODS SUBFOLDER)", 43);

    int cards_left = 206, cards_w = w - 14 - cards_left, gap = 10;
    int card_w = (cards_w - (gap * (NUM_CARDS - 1))) / NUM_CARDS;
    if (card_w > 80) {
        int total_dups = dup_id_count + dup_lua_count;
        const char *titles[NUM_CARDS] = { "ACTIVE MODS", "DUPLICATES", "PRIORITY NOTES", "LOG WARNINGS" };
        int vals[NUM_CARDS] = { compat_count, total_dups, asset_overlap_count, runtime_warning_count };
        COLORREF accents[NUM_CARDS] = {
            RGB(230, 234, 240),
            total_dups > 0 ? RGB(232, 76, 61) : RGB(46, 204, 113),
            asset_overlap_count > 0 ? RGB(243, 156, 18) : RGB(46, 204, 113),
            runtime_warning_count > 0 ? RGB(232, 76, 61) : RGB(46, 204, 113)
        };

        HFONT hNum = CreateFontA(24, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
                                 ANSI_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                 DEFAULT_QUALITY, DEFAULT_PITCH | FF_SWISS, "Segoe UI");

        for (int i = 0; i < NUM_CARDS; i++) {
            RECT rcCard = { cards_left + i * (card_w + gap), 92,
                            cards_left + i * (card_w + gap) + card_w, 154 };
            draw_panel_box(hdc, rcCard, RGB(18, 20, 25), RGB(38, 42, 50));

            SelectObject(hdc, hSub);
            SetTextColor(hdc, RGB(145, 153, 168));
            TextOutA(hdc, rcCard.left + 12, rcCard.top + 8, titles[i], (int)strlen(titles[i]));

            char num_str[VER_STR_LEN];
            if (!scan_completed) strcpy(num_str, "--");
            else snprintf(num_str, sizeof(num_str), "%d", vals[i]);

            SelectObject(hdc, hNum);
            SetTextColor(hdc, scan_completed ? accents[i] : RGB(130, 138, 150));
            TextOutA(hdc, rcCard.left + 12, rcCard.top + 26, num_str, (int)strlen(num_str));
        }
        DeleteObject(hNum);
    }

    RECT rcOutFrame = { 206, 164, w - 14, h - 14 };
    draw_panel_box(hdc, rcOutFrame, RGB(16, 18, 23), RGB(38, 42, 50));

    SelectObject(hdc, oldF);
    DeleteObject(hBrand);
    DeleteObject(hSub);

    BitBlt(hdc_screen, 0, 0, w, h, hdc, 0, 0, SRCCOPY);
    SelectObject(hdc, oldBmp);
    DeleteObject(hBmp);
    DeleteDC(hdc);
}

static void draw_custom_button(DRAWITEMSTRUCT *dis) {
    HDC hdc = dis->hDC;
    RECT rc = dis->rcItem;
    int id  = (int)dis->CtlID;
    int pressed = (dis->itemState & ODS_SELECTED) != 0;

    int is_tab = (id >= ID_TAB_OVERVIEW && id <= ID_TAB_FULL);
    int tab_idx = id - ID_TAB_OVERVIEW;
    int is_active_tab = (is_tab && tab_idx == active_tab);
    int is_primary = (id == ID_BTN_SCAN);

    if (is_tab) {
        COLORREF bg = is_active_tab ? RGB(30, 24, 27)
                    : (pressed      ? RGB(26, 29, 36) : RGB(18, 20, 25));
        COLORREF fg = is_active_tab ? RGB(255, 255, 255) : RGB(165, 173, 188);

        HBRUSH hFill = CreateSolidBrush(bg);
        FillRect(hdc, &rc, hFill);
        DeleteObject(hFill);

        if (is_active_tab) {
            RECT bar = { rc.left, rc.top + 4, rc.left + 3, rc.bottom - 4 };
            HBRUSH hBar = CreateSolidBrush(RGB(232, 76, 61));
            FillRect(hdc, &bar, hBar);
            DeleteObject(hBar);
        }

        char text[UI_TEXT_BUF];
        GetWindowTextA(dis->hwndItem, text, sizeof(text));
        SetBkMode(hdc, TRANSPARENT);
        SetTextColor(hdc, fg);
        rc.left += 20;
        DrawTextA(hdc, text, -1, &rc, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        return;
    }

    COLORREF bg     = is_primary ? (pressed ? RGB(185, 52, 40) : RGB(232, 76, 61))
                                 : (pressed ? RGB(34, 38, 47)  : RGB(22, 25, 31));
    COLORREF border = is_primary ? RGB(245, 105, 92) : RGB(62, 68, 82);
    COLORREF fg     = is_primary ? RGB(255, 255, 255) : RGB(225, 230, 238);

    draw_panel_box(hdc, rc, bg, border);

    char text[UI_TEXT_BUF];
    GetWindowTextA(dis->hwndItem, text, sizeof(text));
    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, fg);
    DrawTextA(hdc, text, -1, &rc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
}
LRESULT CALLBACK WindowProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam) {
    switch (uMsg) {
        case WM_CREATE: {
            BOOL dark = TRUE;
            DwmSetWindowAttribute(hwnd, 20, &dark, sizeof(dark));

            hBrBgDark = CreateSolidBrush(RGB(12, 13, 16));
            hBrCard   = CreateSolidBrush(RGB(26, 30, 38));
            hBrEdit   = CreateSolidBrush(RGB(16, 18, 23));

            hUiFont   = CreateFontA(15, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
                                    ANSI_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                    DEFAULT_QUALITY, DEFAULT_PITCH | FF_SWISS, "Segoe UI");
            hMonoFont = CreateFontA(15, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                                    ANSI_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                    DEFAULT_QUALITY, FIXED_PITCH | FF_MODERN, "Consolas");

            const char *tab_names[NUM_TABS] = {
                "01 OVERVIEW", "02 OVERLAPS", "03 LOAD ORDER", "04 COMPATIBILITY", "05 FULL REPORT"
            };
            for (int i = 0; i < NUM_TABS; i++) {
                HWND hTab = CreateWindowA("BUTTON", tab_names[i],
                    WS_VISIBLE | WS_CHILD | BS_OWNERDRAW,
                    1, 92 + i * 38, 190, 34, hwnd, (HMENU)(INT_PTR)(ID_TAB_OVERVIEW + i), NULL, NULL);
                SendMessageA(hTab, WM_SETFONT, (WPARAM)hUiFont, TRUE);
            }

            hEditPath = CreateWindowExA(0, "EDIT", "D:\\HellForge\\mods",
                WS_VISIBLE | WS_CHILD | ES_AUTOHSCROLL,
                220, 42, 326, 24, hwnd, (HMENU)ID_EDIT_PATH, NULL, NULL);
            SendMessageA(hEditPath, WM_SETFONT, (WPARAM)hUiFont, TRUE);

            HWND hBtnBrowse = CreateWindowA("BUTTON", "Browse...",
                WS_VISIBLE | WS_CHILD | BS_OWNERDRAW,
                556, 39, 82, 28, hwnd, (HMENU)ID_BTN_BROWSE, NULL, NULL);
            SendMessageA(hBtnBrowse, WM_SETFONT, (WPARAM)hUiFont, TRUE);

            HWND hBtnScan = CreateWindowA("BUTTON", "Scan for Conflicts",
                WS_VISIBLE | WS_CHILD | BS_OWNERDRAW,
                646, 39, 132, 28, hwnd, (HMENU)ID_BTN_SCAN, NULL, NULL);
            SendMessageA(hBtnScan, WM_SETFONT, (WPARAM)hUiFont, TRUE);

            HWND hBtnCopy = CreateWindowA("BUTTON", "Copy",
                WS_VISIBLE | WS_CHILD | BS_OWNERDRAW,
                786, 39, 64, 28, hwnd, (HMENU)ID_BTN_COPY, NULL, NULL);
            SendMessageA(hBtnCopy, WM_SETFONT, (WPARAM)hUiFont, TRUE);

            HWND hBtnSave = CreateWindowA("BUTTON", "Save .txt",
                WS_VISIBLE | WS_CHILD | BS_OWNERDRAW,
                858, 39, 76, 28, hwnd, (HMENU)ID_BTN_SAVE, NULL, NULL);
            SendMessageA(hBtnSave, WM_SETFONT, (WPARAM)hUiFont, TRUE);

            hEditOutput = CreateWindowExA(0, "EDIT",
                "Select your HellForge folder above and click 'Scan for Conflicts'.\r\n"
                "Use the left navigation rail to switch between Overview, Overlaps, Load Order, Compatibility, and Full Report.",
                WS_VISIBLE | WS_CHILD | WS_VSCROLL | WS_HSCROLL |
                ES_MULTILINE | ES_AUTOVSCROLL | ES_AUTOHSCROLL | ES_READONLY,
                214, 172, 724, 355, hwnd, (HMENU)ID_EDIT_OUTPUT, NULL, NULL);
            SendMessageA(hEditOutput, WM_SETFONT, (WPARAM)(hMonoFont ? hMonoFont : hUiFont), TRUE);
            SendMessageA(hEditOutput, EM_SETLIMITTEXT, (WPARAM)OUT_BUF_SIZE, 0);
            return 0;
        }

        case WM_ERASEBKGND:
            return 1;

        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hwnd, &ps);
            paint_hellforge_backdrop(hwnd, hdc);
            EndPaint(hwnd, &ps);
            return 0;
        }

        case WM_DRAWITEM:
            draw_custom_button((DRAWITEMSTRUCT *)lParam);
            return TRUE;

        case WM_CTLCOLOREDIT:
        case WM_CTLCOLORSTATIC: {
            HDC hdcCtrl = (HDC)wParam;
            HWND hCtrl  = (HWND)lParam;
            SetTextColor(hdcCtrl, RGB(230, 234, 240));
            if (hCtrl == hEditPath) {
                SetBkColor(hdcCtrl, RGB(26, 30, 38));
                return (LRESULT)hBrCard;
            }
            SetBkColor(hdcCtrl, RGB(16, 18, 23));
            return (LRESULT)hBrEdit;
        }

        case WM_SIZE: {
            int w = LOWORD(lParam);
            int h = HIWORD(lParam);
            if (w > 520 && h > 260) {
                MoveWindow(hEditPath, 220, 42, w - 632, 24, TRUE);
                MoveWindow(GetDlgItem(hwnd, ID_BTN_BROWSE), w - 404, 39, 82, 28, TRUE);
                MoveWindow(GetDlgItem(hwnd, ID_BTN_SCAN),   w - 314, 39, 132, 28, TRUE);
                MoveWindow(GetDlgItem(hwnd, ID_BTN_COPY),   w - 174, 39, 64, 28, TRUE);
                MoveWindow(GetDlgItem(hwnd, ID_BTN_SAVE),   w - 102, 39, 76, 28, TRUE);
                MoveWindow(hEditOutput, 214, 172, w - 236, h - 194, TRUE);
                InvalidateRect(hwnd, NULL, FALSE);
            }
            return 0;
        }

        case WM_COMMAND: {
            int wmId = LOWORD(wParam);
            if (wmId == ID_BTN_BROWSE) browse_for_folder(hwnd);
            else if (wmId == ID_BTN_SCAN) {
                char path[MAX_PATH];
                GetWindowTextA(hEditPath, path, MAX_PATH);
                run_conflict_scan(hwnd, path);
            } else if (wmId == ID_BTN_COPY) copy_results_to_clipboard(hwnd);
            else if (wmId == ID_BTN_SAVE) save_report_to_file(hwnd);
            else if (wmId >= ID_TAB_OVERVIEW && wmId <= ID_TAB_FULL) {
                switch_active_tab(hwnd, wmId - ID_TAB_OVERVIEW);
            }
            return 0;
        }

        case WM_DESTROY:
            if (hBrBgDark) DeleteObject(hBrBgDark);
            if (hBrCard)   DeleteObject(hBrCard);
            if (hBrEdit)   DeleteObject(hBrEdit);
            if (hUiFont)   DeleteObject(hUiFont);
            if (hMonoFont) DeleteObject(hMonoFont);
            PostQuitMessage(0);
            return 0;
    }
    return DefWindowProcA(hwnd, uMsg, wParam, lParam);
}
#endif
#ifndef _WIN32
static void on_gtk_browse(GtkWidget *w, gpointer data) {
    (void)w; (void)data;
    GtkWidget *dlg = gtk_file_chooser_dialog_new("Select HellForge or mods Folder",
        GTK_WINDOW(gMainWin), GTK_FILE_CHOOSER_ACTION_SELECT_FOLDER,
        "_Cancel", GTK_RESPONSE_CANCEL, "_Select", GTK_RESPONSE_ACCEPT, NULL);
    if (gtk_dialog_run(GTK_DIALOG(dlg)) == GTK_RESPONSE_ACCEPT) {
        char *folder = gtk_file_chooser_get_filename(GTK_FILE_CHOOSER(dlg));
        if (folder) {
            gtk_entry_set_text(GTK_ENTRY(gEntryPath), folder);
            g_free(folder);
        }
    }
    gtk_widget_destroy(dlg);
}

static void on_gtk_scan(GtkWidget *w, gpointer data) {
    (void)w; (void)data;
    const char *path = gtk_entry_get_text(GTK_ENTRY(gEntryPath));
    run_conflict_scan(gMainWin, path);
}

static void on_gtk_copy(GtkWidget *w, gpointer data) { (void)w; (void)data; copy_results_to_clipboard(gMainWin); }
static void on_gtk_save(GtkWidget *w, gpointer data) { (void)w; (void)data; save_report_to_file(gMainWin); }

static void on_gtk_tab(GtkWidget *w, gpointer data) {
    (void)w;
    switch_active_tab(gMainWin, GPOINTER_TO_INT(data));
}

void build_gtk_ui(void) {
    GtkCssProvider *css = gtk_css_provider_new();
    gtk_css_provider_load_from_data(css,
        "window { background-color: #0c0d10; color: #e6eaf0; }"
        ".hf-sidebar { background-color: #121419; border-right: 1px solid #22262e; }"
        ".hf-card { background-color: #121419; border: 1px solid #262a32; padding: 8px; }"
        ".hf-tab { background: transparent; color: #a5adbc; border: none; padding: 8px 16px; font-weight: bold; }"
        ".hf-tab-active { background-color: #1e181b; color: #ffffff; border-left: 3px solid #e84c3d; }"
        ".hf-btn { background-color: #16191f; color: #e1e6ee; border: 1px solid #3e4452; padding: 6px 12px; }"
        ".hf-btn-scan { background-color: #e84c3d; color: #ffffff; border: 1px solid #f5695c; padding: 6px 14px; font-weight: bold; }"
        "entry { background-color: #1a1e26; color: #e6eaf0; border: 1px solid #3e4452; }"
        "textview, textview text { background-color: #101217; color: #e6eaf0; font-family: monospace; }",
        -1, NULL);
    gtk_style_context_add_provider_for_screen(gdk_screen_get_default(),
        GTK_STYLE_PROVIDER(css), GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);

    gMainWin = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    gtk_window_set_title(GTK_WINDOW(gMainWin), "HellForge Mod Conflict Tool v" APP_VERSION);
    gtk_window_set_default_size(GTK_WINDOW(gMainWin), 980, 620);
    g_signal_connect(gMainWin, "destroy", G_CALLBACK(gtk_main_quit), NULL);

    GtkWidget *hbox = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    gtk_container_add(GTK_CONTAINER(gMainWin), hbox);

    GtkWidget *sidebar = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);
    gtk_widget_set_size_request(sidebar, 192, -1);
    gtk_style_context_add_class(gtk_widget_get_style_context(sidebar), "hf-sidebar");
    gtk_box_pack_start(GTK_BOX(hbox), sidebar, FALSE, FALSE, 0);

    GtkWidget *lblBrand = gtk_label_new(NULL);
    gtk_label_set_markup(GTK_LABEL(lblBrand),
        "<span foreground='#ffffff' weight='bold' size='large'>HELL</span>"
        "<span foreground='#e84c3d' weight='bold' size='large'>FORGE 0.5.0</span>");
    gtk_widget_set_halign(lblBrand, GTK_ALIGN_START);
    gtk_widget_set_margin_start(lblBrand, 16);
    gtk_widget_set_margin_top(lblBrand, 16);
    gtk_box_pack_start(GTK_BOX(sidebar), lblBrand, FALSE, FALSE, 0);

    GtkWidget *lblSub = gtk_label_new("Mod Conflict Tool\nv" APP_VERSION);
    gtk_widget_set_halign(lblSub, GTK_ALIGN_START);
    gtk_widget_set_margin_start(lblSub, 16);
    gtk_widget_set_margin_bottom(lblSub, 12);
    gtk_box_pack_start(GTK_BOX(sidebar), lblSub, FALSE, FALSE, 0);

    const char *tab_names[NUM_TABS] = {
        "01 OVERVIEW", "02 OVERLAPS", "03 LOAD ORDER", "04 COMPATIBILITY", "05 FULL REPORT"
    };
    for (int i = 0; i < NUM_TABS; i++) {
        gTabBtns[i] = gtk_button_new_with_label(tab_names[i]);
        gtk_button_set_relief(GTK_BUTTON(gTabBtns[i]), GTK_RELIEF_NONE);
        gtk_widget_set_halign(gTabBtns[i], GTK_ALIGN_FILL);
        gtk_style_context_add_class(gtk_widget_get_style_context(gTabBtns[i]), "hf-tab");
        if (i == 0) gtk_style_context_add_class(gtk_widget_get_style_context(gTabBtns[i]), "hf-tab-active");
        g_signal_connect(gTabBtns[i], "clicked", G_CALLBACK(on_gtk_tab), GINT_TO_POINTER(i));
        gtk_box_pack_start(GTK_BOX(sidebar), gTabBtns[i], FALSE, FALSE, 0);
    }

    GtkWidget *lblEng = gtk_label_new("ENGINE\n100% Offline");
    gtk_widget_set_halign(lblEng, GTK_ALIGN_START);
    gtk_widget_set_margin_start(lblEng, 16);
    gtk_widget_set_margin_bottom(lblEng, 14);
    gtk_box_pack_end(GTK_BOX(sidebar), lblEng, FALSE, FALSE, 0);

    GtkWidget *mainCol = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
    gtk_container_set_border_width(GTK_CONTAINER(mainCol), 12);
    gtk_box_pack_start(GTK_BOX(hbox), mainCol, TRUE, TRUE, 0);

    GtkWidget *topCard = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_style_context_add_class(gtk_widget_get_style_context(topCard), "hf-card");
    gtk_box_pack_start(GTK_BOX(mainCol), topCard, FALSE, FALSE, 0);

    char def_path[MAX_PATH];
    const char *home = getenv("HOME");
    snprintf(def_path, sizeof(def_path), "%s/.local/share/Steam/steamapps/common/Helldivers 2/mods",
             home ? home : "/home");
    gEntryPath = gtk_entry_new();
    gtk_entry_set_text(GTK_ENTRY(gEntryPath), def_path);
    gtk_box_pack_start(GTK_BOX(topCard), gEntryPath, TRUE, TRUE, 0);

    GtkWidget *btnBrowse = gtk_button_new_with_label("Browse...");
    gtk_style_context_add_class(gtk_widget_get_style_context(btnBrowse), "hf-btn");
    g_signal_connect(btnBrowse, "clicked", G_CALLBACK(on_gtk_browse), NULL);
    gtk_box_pack_start(GTK_BOX(topCard), btnBrowse, FALSE, FALSE, 0);

    GtkWidget *btnScan = gtk_button_new_with_label("Scan for Conflicts");
    gtk_style_context_add_class(gtk_widget_get_style_context(btnScan), "hf-btn-scan");
    g_signal_connect(btnScan, "clicked", G_CALLBACK(on_gtk_scan), NULL);
    gtk_box_pack_start(GTK_BOX(topCard), btnScan, FALSE, FALSE, 0);

    GtkWidget *btnCopy = gtk_button_new_with_label("Copy");
    gtk_style_context_add_class(gtk_widget_get_style_context(btnCopy), "hf-btn");
    g_signal_connect(btnCopy, "clicked", G_CALLBACK(on_gtk_copy), NULL);
    gtk_box_pack_start(GTK_BOX(topCard), btnCopy, FALSE, FALSE, 0);

    GtkWidget *btnSave = gtk_button_new_with_label("Save .txt");
    gtk_style_context_add_class(gtk_widget_get_style_context(btnSave), "hf-btn");
    g_signal_connect(btnSave, "clicked", G_CALLBACK(on_gtk_save), NULL);
    gtk_box_pack_start(GTK_BOX(topCard), btnSave, FALSE, FALSE, 0);

    GtkWidget *cardsRow = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
    gtk_box_pack_start(GTK_BOX(mainCol), cardsRow, FALSE, FALSE, 0);
    const char *card_titles[NUM_CARDS] = { "ACTIVE MODS", "DUPLICATES", "PRIORITY NOTES", "LOG WARNINGS" };
    for (int i = 0; i < NUM_CARDS; i++) {
        GtkWidget *cBox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);
        gtk_style_context_add_class(gtk_widget_get_style_context(cBox), "hf-card");
        GtkWidget *tLbl = gtk_label_new(card_titles[i]);
        gtk_widget_set_halign(tLbl, GTK_ALIGN_START);
        gCardVals[i] = gtk_label_new("--");
        gtk_widget_set_halign(gCardVals[i], GTK_ALIGN_START);
        gtk_box_pack_start(GTK_BOX(cBox), tLbl, FALSE, FALSE, 0);
        gtk_box_pack_start(GTK_BOX(cBox), gCardVals[i], FALSE, FALSE, 0);
        gtk_box_pack_start(GTK_BOX(cardsRow), cBox, TRUE, TRUE, 0);
    }

    GtkWidget *scroll = gtk_scrolled_window_new(NULL, NULL);
    gtk_box_pack_start(GTK_BOX(mainCol), scroll, TRUE, TRUE, 0);
    gTextView = gtk_text_view_new();
    gtk_text_view_set_editable(GTK_TEXT_VIEW(gTextView), FALSE);
    gtk_text_view_set_cursor_visible(GTK_TEXT_VIEW(gTextView), FALSE);
    gtk_text_buffer_set_text(gtk_text_view_get_buffer(GTK_TEXT_VIEW(gTextView)),
        "Select your HellForge folder above and click 'Scan for Conflicts'.\n"
        "Use the left navigation rail to switch between Overview, Overlaps, Load Order, Compatibility, and Full Report.", -1);
    gtk_container_add(GTK_CONTAINER(scroll), gTextView);

    gtk_widget_show_all(gMainWin);
}
#endif
