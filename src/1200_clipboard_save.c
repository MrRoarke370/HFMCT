/* ============================================================================
 * FILE: src/1200_clipboard_save.c (SECTION 1200)
 * Copies the full plain-English report to the Windows or Linux GTK clipboard,
 * or saves a version-tagged .txt report using the native OS file dialog.
 * ============================================================================ */
#include "hfmct.h"

#ifdef _WIN32
void copy_results_to_clipboard(UI_WINDOW hwnd) {
    if (output_len == 0) return;
    if (!OpenClipboard(hwnd)) return;
    EmptyClipboard();

    HGLOBAL hMem = GlobalAlloc(GMEM_MOVEABLE, output_len + 1);
    if (hMem) {
        char *dst = (char *)GlobalLock(hMem);
        if (dst) {
            memcpy(dst, output_buffer, output_len + 1);
            GlobalUnlock(hMem);
            SetClipboardData(CF_TEXT, hMem);
        } else GlobalFree(hMem);
    }
    CloseClipboard();
    MessageBoxA(hwnd, "Full scan report copied to clipboard.",
                "HellForge Mod Conflict Tool", MB_OK | MB_ICONINFORMATION);
}

void save_report_to_file(UI_WINDOW hwnd) {
    if (output_len == 0) {
        MessageBoxA(hwnd, "Run a scan first before saving a report.",
                    "HellForge Mod Conflict Tool", MB_OK | MB_ICONINFORMATION);
        return;
    }

    char file_path[MAX_PATH];
    snprintf(file_path, sizeof(file_path), "HFMCT_v%s_Scan_Report.txt", APP_VERSION);

    OPENFILENAMEA ofn = {0};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner   = hwnd;
    ofn.lpstrFilter = "Text Files (*.txt)\0*.txt\0All Files (*.*)\0*.*\0";
    ofn.lpstrFile   = file_path;
    ofn.nMaxFile    = MAX_PATH;
    ofn.Flags       = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST;
    ofn.lpstrDefExt = "txt";

    if (GetSaveFileNameA(&ofn)) {
        FILE *f = fopen(file_path, "wb");
        if (f) {
            fwrite(output_buffer, 1, output_len, f);
            fclose(f);
            MessageBoxA(hwnd, "Scan report saved successfully.",
                        "HellForge Mod Conflict Tool", MB_OK | MB_ICONINFORMATION);
        }
    }
}
#else
static void show_gtk_info(GtkWidget *parent, const char *msg) {
    GtkWidget *dlg = gtk_message_dialog_new(GTK_WINDOW(parent),
        GTK_DIALOG_DESTROY_WITH_PARENT, GTK_MESSAGE_INFO, GTK_BUTTONS_OK, "%s", msg);
    gtk_window_set_title(GTK_WINDOW(dlg), "HellForge Mod Conflict Tool");
    gtk_dialog_run(GTK_DIALOG(dlg));
    gtk_widget_destroy(dlg);
}

void copy_results_to_clipboard(UI_WINDOW hwnd) {
    if (output_len == 0) return;
    GtkClipboard *cb = gtk_clipboard_get(GDK_SELECTION_CLIPBOARD);
    gtk_clipboard_set_text(cb, output_buffer, (gint)output_len);
    show_gtk_info(hwnd, "Full scan report copied to clipboard.");
}

void save_report_to_file(UI_WINDOW hwnd) {
    if (output_len == 0) {
        show_gtk_info(hwnd, "Run a scan first before saving a report.");
        return;
    }

    char default_name[MAX_PATH];
    snprintf(default_name, sizeof(default_name), "HFMCT_v%s_Scan_Report.txt", APP_VERSION);

    GtkWidget *dlg = gtk_file_chooser_dialog_new("Save Scan Report",
        GTK_WINDOW(hwnd), GTK_FILE_CHOOSER_ACTION_SAVE,
        "_Cancel", GTK_RESPONSE_CANCEL, "_Save", GTK_RESPONSE_ACCEPT, NULL);
    gtk_file_chooser_set_do_overwrite_confirmation(GTK_FILE_CHOOSER(dlg), TRUE);
    gtk_file_chooser_set_current_name(GTK_FILE_CHOOSER(dlg), default_name);

    if (gtk_dialog_run(GTK_DIALOG(dlg)) == GTK_RESPONSE_ACCEPT) {
        char *filename = gtk_file_chooser_get_filename(GTK_FILE_CHOOSER(dlg));
        if (filename) {
            FILE *f = fopen(filename, "wb");
            if (f) {
                fwrite(output_buffer, 1, output_len, f);
                fclose(f);
                show_gtk_info(hwnd, "Scan report saved successfully.");
            }
            g_free(filename);
        }
    }
    gtk_widget_destroy(dlg);
}
#endif
