#include "ui.h"
#include "backend.h"
#include "pm_layouts.h"
#include "ui_field.h"
#include <stdlib.h>
#include <math.h>
#include "bench.h"
#include "pi_bench.h"
#include "theme_config.h"
#include <stdio.h>
#include <string.h>
#include <locale.h>
#include <unistd.h>

#include "pbo_config.h"

/* ── GTK theme integration ──────────────────────────────────────────── */

#include "build_version.h"

/* float→double promotion in variadic snprintf calls is harmless here */
#pragma GCC diagnostic ignored "-Wdouble-promotion"

/* Keep application typography and layout, but use the active GTK palette.
 * Do not paint native buttons, tabs, popovers or text views with a separate
 * hard-coded dark background. In particular, GTK's backdrop foreground
 * must not be combined with a background from a different theme. */
static const char *css_data =
    ".header-title { color: @theme_fg_color; font-size: 1.1em; font-weight: bold; }\n"
    ".header-muted { color: @theme_fg_color; font-size: 0.85em; }\n"
    ".footer-muted { color: @theme_fg_color; font-size: 0.8em; }\n"
    ".section-title { color: @theme_text_color; font-size: 0.9em; font-weight: bold; }\n"
    ".label { color: @theme_text_color; font-size: 0.85em; min-height: 1.4em; }\n"
    ".value-highlight { color: @theme_text_color; font-weight: bold; font-size: 0.85em; min-height: 1.4em; }\n"
    ".section-box { background-color: @theme_base_color; border: 1px solid alpha(@theme_fg_color, 0.16); border-radius: 6px; padding: 8px; }\n"
    "notebook > header > tabs > tab { padding: 6px 12px; font-size: 0.9em; }\n"
    "dropdown { font-size: 0.9em; }\n"
    "button { font-size: 0.85em; }\n"
    /* Some GTK themes use negative slider margins, which can produce
     * negative minimum sizes in compact/overlay scrollbars. */
    "scrollbar slider { min-width: 8px; min-height: 8px; margin: 0; }\n"
    /* Keep ordinary controls legible while unfocused, without overriding
     * native disabled, selected or popup-row appearance. */
    "button:backdrop:not(:disabled):not(:checked), "
    "button:backdrop:not(:disabled):not(:checked) label, "
    "dropdown:backdrop:not(:disabled) > button:not(:disabled), "
    "dropdown:backdrop:not(:disabled) > button:not(:disabled) label, "
    "notebook > header > tabs > tab:backdrop:not(:disabled):not(:checked), "
    "notebook > header > tabs > tab:backdrop:not(:disabled):not(:checked) label "
    "{ color: @theme_fg_color; }\n";

/* Original TuxTimings CSS as used before the theme refactor. */
static const char *original_css =
    "window { background-color: #0D1117; }\n"
    ".header-title { color: #E6EDF3; font-size: 1.1em; font-weight: bold; }\n"
    ".header-muted { color: #8B949E; font-size: 0.85em; }\n"
    ".footer-muted { color: #8B949E; font-size: 0.8em; }\n"
    ".section-title { color: #C9D1D9; font-size: 0.9em; font-weight: bold; }\n"
    ".label { color: #8B949E; font-size: 0.85em; min-height: 1.4em; }\n"
    ".value-highlight { color: #3FB950; font-size: 0.85em; min-height: 1.4em; }\n"
    ".section-box { background-color: #161B22; border-radius: 6px; padding: 8px; }\n"
    "notebook { background: transparent; }\n"
    "notebook > header { background: transparent; border-bottom: 1px solid #30363D; }\n"
    "notebook > header > tabs > tab { color: #8B949E; background: transparent; padding: 6px 16px; font-size: 0.9em; }\n"
    "notebook > header > tabs > tab:checked { color: #E6EDF3; border-bottom: 2px solid #3FB950; }\n"
    "notebook > stack { background: transparent; }\n"
    "dropdown { background-color: #161B22; color: #E6EDF3; font-size: 0.9em; }\n"
    "dropdown > button { background-color: #161B22; background-image: none; box-shadow: none; color: #E6EDF3; border: 1px solid #30363D; }\n"
    /* Popover list */
    "popover { background-color: #161B22; background-image: none; color: #E6EDF3; border: 1px solid #30363D; }\n"
    "popover > contents { background-color: #161B22; background-image: none; color: #E6EDF3; box-shadow: none; }\n"
    "popover list, popover list row { background-color: #161B22; background-image: none; color: #E6EDF3; }\n"
    "popover list row:hover { background-color: #21262D; background-image: none; color: #E6EDF3; }\n"
    /* GtkDropDown uses a GtkListView, not a GtkListBox. Keep its popup
     * visually consistent with the collapsed selector, including selected
     * rows, checkmarks and the backdrop state. Only custom dark themes. */
    "dropdown > popover { background: transparent; border: none; box-shadow: none; }\n"
    "dropdown > popover > contents { background: #161B22; border: 1px solid #30363D; border-radius: 6px; padding: 3px; box-shadow: none; }\n"
    "dropdown > popover listview, dropdown > popover listview:backdrop { background: #161B22; color: #E6EDF3; }\n"
    "dropdown > popover listview row, dropdown > popover listview row:backdrop "
    "{ background: #161B22; color: #E6EDF3; border: none; border-radius: 4px; box-shadow: none; margin: 0; padding: 4px 8px; min-height: 0; }\n"
    "dropdown > popover listview row:hover, dropdown > popover listview row:hover:backdrop "
    "{ background: #21262D; color: #E6EDF3; }\n"
    "dropdown > popover listview row:selected, dropdown > popover listview row:selected:backdrop, "
    "dropdown > popover listview row:selected:hover, dropdown > popover listview row:selected:focus "
    "{ background: #30363D; color: #E6EDF3; }\n"
    "dropdown > popover listview row label, dropdown > popover listview row:backdrop label "
    "{ color: #E6EDF3; font-size: 0.85em; font-weight: normal; margin: 0; padding: 0; }\n"
    "dropdown > popover listview row image { color: #3FB950; }\n"
    "popover list row:selected, popover list row:selected:focus, popover list row:selected:hover { background-color: #30363D; background-image: none; color: #E6EDF3; }\n"
    "popover entry, dropdown > popover entry { background-color: #0D1117; background-image: none; color: #E6EDF3; border: 1px solid #30363D; box-shadow: none; }\n"
    "dropdown > button arrow { color: #E6EDF3; }\n"
    "popover > arrow { color: #161B22; background-color: #161B22; background-image: none; border-color: #30363D; }\n"
    "scrolledwindow { background: transparent; }\n"
    "textview, textview text { background-color: #0D1117; background-image: none; color: #E6EDF3; }\n"
    "textview.diagnostic-view, textview.diagnostic-view text, textview.diagnostic-view:backdrop, textview.diagnostic-view:backdrop text "
    "{ background-color: #161B22; color: #E6EDF3; background-image: none; }\n"
    "scrollbar slider { background-color: #30363D; border-radius: 4px; min-width: 6px; min-height: 6px; margin: 0; border-width: 0; }\n"
    "button { background-color: #21262D; background-image: none; box-shadow: none; color: #E6EDF3; border: 1px solid #30363D; border-radius: 6px; padding: 4px 12px; font-size: 0.85em; }\n"
    "button:hover { background-color: #30363D; background-image: none; }\n"
    "button:disabled { opacity: 0.4; }\n"
    /* RAM-tab sizing: original (readable) sizes; vertical fit comes from the
     * Timings/Config sub-tabs, not from shrinking text. */
    ".compact .label { color: #8B949E; font-size: 0.85em; min-height: 1.4em; }\n"
    ".compact .value-highlight { color: #3FB950; font-size: 0.85em; min-height: 1.4em; }\n"
    ".compact .section-title { color: #C9D1D9; font-size: 0.9em; font-weight: bold; }\n"
    ".compact .section-box { background-color: #161B22; border-radius: 6px; padding: 8px; }\n"
    ".compact .footer-muted { font-size: 0.8em; }\n"
    /* Original appearance: fix foregrounds of native child labels without
     * changing the notebook geometry or its normal-state decorations. */
    "notebook > header > tabs > tab label, notebook > header > tabs > tab:backdrop label { color: #8B949E; }\n"
    "notebook > header > tabs > tab:checked label, notebook > header > tabs > tab:checked:backdrop label { color: #E6EDF3; }\n"
    "notebook > header > tabs > tab:backdrop { color: #8B949E; }\n"
    "notebook > header > tabs > tab:checked:backdrop { color: #E6EDF3; }\n"
    "button:not(:disabled) label, button:backdrop:not(:disabled), button:backdrop:not(:disabled) label { color: #E6EDF3; }\n"
    "dropdown > button:not(:disabled) label, dropdown > button:backdrop:not(:disabled) label { color: #E6EDF3; }\n"
    "dropdown > button { font-size: 1em; }\n"
    "dropdown > popover listview row label, dropdown > popover listview row:backdrop label { font-size: 1em; }\n"
    "popover modelbutton, popover modelbutton label, popover modelbutton:backdrop label, "
    "popover list row label, popover list row:backdrop label { color: #E6EDF3; }\n"
    /* The menu's outer node is transparent; only contents draws a frame.
     * Cover initial, keyboard-focused and pressed states, not just hover. */
    "popover.app-menu-popup, popover.app-menu-popup:backdrop { background: transparent; border: none; box-shadow: none; }\n"
    "popover.app-menu-popup > contents, popover.app-menu-popup:backdrop > contents "
    "{ background: #161B22; border: 1px solid #30363D; border-radius: 6px; padding: 4px; box-shadow: none; }\n"
    "popover.app-menu-popup > arrow { background: #161B22; border-color: #30363D; box-shadow: none; }\n"
    "popover.app-menu-popup modelbutton arrow { color: #E6EDF3; }\n"
    "popover.app-menu-popup modelbutton, popover.app-menu-popup modelbutton:backdrop "
    "{ background: transparent; color: #E6EDF3; border: none; box-shadow: none; border-radius: 4px; }\n"
    "popover.app-menu-popup modelbutton:hover, popover.app-menu-popup modelbutton:focus, "
    "popover.app-menu-popup modelbutton:focus-visible, popover.app-menu-popup modelbutton:active, "
    "popover.app-menu-popup modelbutton:selected "
    "{ background: #30363D; color: #E6EDF3; box-shadow: none; }\n"
    "popover.app-menu-popup modelbutton label { color: #E6EDF3; }\n"
    "popover.app-menu-popup modelbutton image, popover.app-menu-popup modelbutton check, "
    "popover.app-menu-popup modelbutton radio { color: #E6EDF3; }\n"
    "popover.app-menu-popup modelbutton:disabled label { color: #8B949E; }\n"
    "menubutton.app-menu-button > button:checked, menubutton.app-menu-button > button:checked:backdrop, "
    "menubutton.app-menu-button > button:active { background: #30363D; color: #E6EDF3; border-color: #30363D; box-shadow: none; }\n"
    "scrollbar slider { min-width: 8px; min-height: 8px; margin: 0; }\n";

/* Green is a deliberate derivative, not the original author's theme.
 * Top-only rounded tabs meet the content surface without a bottom edge. */
static const char *green_css =
    ".section-box, .compact .section-box { border: 1px solid #30363D; }\n"
    "notebook, notebook:backdrop { background: transparent; border: 1px solid #30363D; border-radius: 6px; box-shadow: none; }\n"
    "notebook > header, notebook > header:backdrop { background: #0D1117; border: none; padding: 3px 4px 0; margin: 0; box-shadow: none; }\n"
    "notebook > header > tabs, notebook > header > tabs:backdrop { background: transparent; border: none; margin: 0; padding: 0; box-shadow: none; }\n"
    "notebook > header > tabs > tab, notebook > header > tabs > tab:backdrop "
    "{ color: #AEB8C2; background-color: #161B22; background-image: none; border: 1px solid #30363D; border-bottom: none; "
    "border-radius: 6px 6px 0 0; box-shadow: none; margin: 0 3px 0 0; padding: 2px 10px 1px; min-height: 0; min-width: 0; font-size: 0.9em; }\n"
    "notebook > header > tabs > tab:hover, notebook > header > tabs > tab:hover:backdrop "
    "{ background-color: #21262D; border-color: #586069; box-shadow: none; }\n"
    "notebook > header > tabs > tab:checked, notebook > header > tabs > tab:checked:backdrop, "
    "notebook > header > tabs > tab:checked:hover, notebook > header > tabs > tab:checked:hover:backdrop "
    "{ color: #E6EDF3; background-color: #21262D; background-image: none; border: 1px solid #3FB950; border-bottom: none; "
    "border-radius: 6px 6px 0 0; box-shadow: none; }\n"
    "notebook > header > tabs > tab label, notebook > header > tabs > tab:backdrop label { color: #AEB8C2; margin: 0; padding: 0; min-height: 0; }\n"
    "notebook > header > tabs > tab:checked label, notebook > header > tabs > tab:checked:backdrop label { color: #E6EDF3; }\n"
    "notebook > stack, notebook > stack:backdrop { background: #21262D; border: none; margin: 0; padding: 0; box-shadow: none; }\n";

/* Keep radio semantics (one selected theme), but use the conventional
 * menu checkmark instead of a form-control radio circle. The arrow
 * inside a modelbutton is distinct from the popover's own arrow. */
static const char *menu_indicator_css =
    "popover.app-menu-popup modelbutton arrow "
    "{ background: transparent; border: none; box-shadow: none; }\n"
    "popover.app-menu-popup modelbutton arrow.left "
    "{ -gtk-icon-source: -gtk-icontheme(\"pan-start-symbolic\"); }\n"
    "popover.app-menu-popup modelbutton arrow.right "
    "{ -gtk-icon-source: -gtk-icontheme(\"pan-end-symbolic\"); }\n"
    "popover.app-menu-popup modelbutton radio, popover.app-menu-popup modelbutton radio:checked "
    "{ background: transparent; border: none; box-shadow: none; border-radius: 0; min-width: 16px; min-height: 16px; }\n"
    "popover.app-menu-popup modelbutton radio { -gtk-icon-source: none; }\n"
    "popover.app-menu-popup modelbutton radio:checked "
    "{ -gtk-icon-source: -gtk-icontheme(\"object-select-symbolic\"); }\n";

static GtkCssProvider *theme_provider;

static void apply_theme_css(const char *mode)
{
    if (!theme_provider) {
        theme_provider = gtk_css_provider_new();
        gtk_style_context_add_provider_for_display(gdk_display_get_default(),
            GTK_STYLE_PROVIDER(theme_provider),
            GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
    }
    gboolean green = g_str_equal(mode, "green");
    gboolean original = g_str_equal(mode, "original");
    gchar *css = g_strconcat((green || original) ? original_css : css_data,
                            green ? green_css : "", menu_indicator_css, NULL);
    gtk_css_provider_load_from_string(theme_provider, css);
    g_free(css);
}

static const char *selected_theme = "system";
static gboolean developer_enabled = FALSE;

/* System uses GTK settings; Original preserves the pre-theme-change
 * application's dark preference; Green uses Adwaita as its baseline. */
static gboolean apply_theme(const char *selected)
{
    GtkSettings *settings = gtk_settings_get_default();
    if (!settings) return FALSE;
    if (g_str_equal(selected, "system")) {
        gtk_settings_reset_property(settings, "gtk-theme-name");
        gtk_settings_reset_property(settings, "gtk-application-prefer-dark-theme");
    } else if (g_str_equal(selected, "original")) {
        gtk_settings_reset_property(settings, "gtk-theme-name");
        g_object_set(settings, "gtk-application-prefer-dark-theme", TRUE, NULL);
    } else if (g_str_equal(selected, "light") || g_str_equal(selected, "dark") ||
               g_str_equal(selected, "green")) {
        g_object_set(settings, "gtk-theme-name", "Adwaita",
                     "gtk-application-prefer-dark-theme",
                     !g_str_equal(selected, "light"), NULL);
    } else {
        return FALSE;
    }
    apply_theme_css(selected);
    return TRUE;
}

static void load_css(void)
{
    selected_theme = theme_config_load();
    developer_enabled = developer_config_load();
    telemetry_field_set_debug(developer_enabled);
    apply_theme(selected_theme);
}

static void on_theme_changed(GSimpleAction *action, GVariant *value, gpointer data)
{
    (void)data;
    if (!value) return;
    const char *selected = g_variant_get_string(value, NULL);
    if (!apply_theme(selected)) return;
    g_simple_action_set_state(action, value);
    if (!theme_config_save(selected))
        g_warning("TuxTimings: could not save appearance preferences");
}

/* ── HiDPI fix for running elevated via pkexec ──────────────────────────
 * The app re-execs itself as root (see main.c). As root, GTK cannot read
 * the user's desktop settings — dconf and the settings portal are per-user
 * — so on the Wayland backend it falls back to the X server's *scaled*
 * Xft.dpi (e.g. 192 dpi on a 200% display). But the Wayland compositor
 * ALSO applies the per-output scale factor, so everything ends up rendered
 * at double size. On Wayland HiDPI is conveyed solely through the output
 * scale factor, so the font DPI must be the unscaled default: reset
 * gtk-xft-dpi to -1 to undo the doubling while keeping the crisp 2x scale.
 * Only the Wayland backend is affected — on X11 the scaled Xft.dpi is the
 * legitimate HiDPI mechanism and must be left alone. */
static void fix_elevated_wayland_dpi(void)
{
    if (geteuid() != 0) return;
    GdkDisplay *display = gdk_display_get_default();
    if (display && g_strcmp0(G_OBJECT_TYPE_NAME(display), "GdkWaylandDisplay") == 0)
        g_object_set(gtk_settings_get_default(), "gtk-xft-dpi", -1, NULL);
}

/* ── Helpers ────────────────────────────────────────────────────────── */

static GtkWidget *make_label(const char *text, const char *css_class)
{
    GtkWidget *l = gtk_label_new(text);
    gtk_widget_add_css_class(l, css_class);
    gtk_label_set_xalign(GTK_LABEL(l), 0.0f);
    gtk_widget_set_hexpand(l, FALSE);
    return l;
}

static GtkWidget *make_value(const char *text)
{
    GtkWidget *l = gtk_label_new(text);
    gtk_widget_add_css_class(l, "value-highlight");
    gtk_label_set_xalign(GTK_LABEL(l), 0.0f);
    gtk_widget_set_hexpand(l, TRUE);
    return l;
}

static void grid_row(GtkWidget *grid, int row, const char *label_text, GtkWidget **out_val)
{
    GtkWidget *lbl = make_label(label_text, "label");
    *out_val = make_value("—");
    gtk_widget_set_hexpand(grid, TRUE);
    gtk_grid_attach(GTK_GRID(grid), lbl, 0, row, 1, 1);
    gtk_grid_attach(GTK_GRID(grid), *out_val, 1, row, 1, 1);
}

static void set_label_text(GtkWidget *label, const char *text)
{
    const char *source = g_object_get_data(G_OBJECT(label), "telemetry-source");
    gboolean available = text && *text && strcmp(text, "N/A") && strcmp(text, "—");
    telemetry_field_update((telemetry_field_t){label, text},
        (telemetry_value_t){text, available, PM_CONFIRMED, source, NULL});
}

static void field_source(GtkWidget *label, const char *source)
{
    g_object_set_data_full(G_OBJECT(label), "telemetry-source", g_strdup(source), g_free);
}

static void set_label_fmt(GtkWidget *label, const char *fmt, ...)
{
    char buf[512];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    set_label_text(label, buf);
}

static GtkWidget *make_section_box(void)
{
    GtkWidget *frame = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);
    gtk_widget_add_css_class(frame, "section-box");
    gtk_widget_set_hexpand(frame, TRUE);
    gtk_widget_set_vexpand(frame, TRUE);
    return frame;
}


/* Scalar research fields use the registry, not the normal metrics.
 * Group them next to the corresponding live telemetry. */
enum { RESEARCH_RAM, RESEARCH_CPU, RESEARCH_RAIL, RESEARCH_GROUPS };

static int research_group(const pm_field_t *f)
{
    if (f->metric >= PM_M_SVI3_VDD_VID && f->metric <= PM_M_SVI3_MISC_TEMP)
        return RESEARCH_RAIL;
    if (f->unit == PM_U_V || f->metric == PM_M_FCLK ||
        f->metric == PM_M_UCLK || f->metric == PM_M_MCLK)
        return RESEARCH_RAM;
    return RESEARCH_CPU;
}

static gboolean research_scalar(const pm_field_t *f)
{
    /* VRM temperature candidates now have dedicated SVI3 cells. */
    if (f->metric == PM_M_SVI3_VDD_TEMP ||
        f->metric == PM_M_SVI3_SOC_TEMP ||
        f->metric == PM_M_SVI3_MISC_TEMP)
        return FALSE;
    return f->count == 1 && (f->confidence == PM_CANDIDATE ||
                             f->confidence == PM_CONFLICTED || f->confidence == PM_REJECTED);
}

static void attach_research(app_widgets_t *w, GtkWidget *parent, int group)
{
    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2);
    GtkWidget *grid = gtk_grid_new();
    gtk_grid_set_column_spacing(GTK_GRID(grid), 8);
    gtk_grid_set_row_spacing(GTK_GRID(grid), 2);
    gtk_box_append(GTK_BOX(box), make_label("Unverified PM candidates", "section-title"));
    gtk_box_append(GTK_BOX(box), grid);
    gtk_box_append(GTK_BOX(parent), box);
    w->research_box[group] = box;
    w->research_grid[group] = grid;
    gtk_widget_set_visible(box, FALSE);
}

static void refresh_scalar_research(app_widgets_t *w)
{
    if (!developer_enabled) {
        for (int g = 0; g < RESEARCH_GROUPS; g++)
            gtk_widget_set_visible(w->research_box[g], FALSE);
        return;
    }

    float *table = NULL;
    int count = 0;
    uint32_t version = backend_read_pm_research(&table, &count);
    const pm_layout_t *layout = pm_layout_lookup(version);
    if (!layout) {
        for (int g = 0; g < RESEARCH_GROUPS; g++)
            gtk_widget_set_visible(w->research_box[g], FALSE);
        free(table);
        return;
    }

    gboolean rebuild = w->research_version != version;
    if (rebuild) {
        for (int g = 0; g < RESEARCH_GROUPS; g++) {
            GtkWidget *child;
            while ((child = gtk_widget_get_first_child(w->research_grid[g])))
                gtk_grid_remove(GTK_GRID(w->research_grid[g]), child);
        }
        w->research_version = version;
    }
    int rows[RESEARCH_GROUPS] = {0};
    for (size_t i = 0; i < layout->field_count; i++) {
        const pm_field_t *f = &layout->fields[i];
        if (!research_scalar(f)) continue;
        int g = research_group(f), row = rows[g]++;
        GtkWidget *grid = w->research_grid[g], *value;
        if (rebuild) {
            char name[128];
            snprintf(name, sizeof(name), "%s [%u]?", pm_metric_name(f->metric), f->index);
            grid_row(grid, row, name, &value);
            gtk_label_set_xalign(GTK_LABEL(value), 1.0f);
        } else {
            value = gtk_grid_get_child_at(GTK_GRID(grid), 1, row);
        }
        gboolean valid = table && f->index < (uint32_t)count &&
                         isfinite(table[f->index] * f->scale);
        char *formatted = valid ? g_strdup_printf("%.4g %s",
            (double)(table[f->index] * f->scale), pm_unit_name(f->unit)) : NULL;
        char *source = g_strdup_printf("PM table 0x%08X, PM[%u]; %s",
            version, (unsigned)f->index, f->source ? f->source : "source not documented");
        telemetry_field_update((telemetry_field_t){value, "N/A"},
            (telemetry_value_t){formatted, valid, f->confidence, source, f->conflict});
        g_free(formatted);
        g_free(source);
    }
    for (int g = 0; g < RESEARCH_GROUPS; g++)
        gtk_widget_set_visible(w->research_box[g], rows[g] > 0);
    free(table);
}

/* ── Build RAM tab ──────────────────────────────────────────────────── */

static GtkWidget *build_spd_content(app_widgets_t *w);  /* fwd (SPD sub-page) */

static GtkWidget *make_scrollable_page(GtkWidget *content)
{
    GtkWidget *scroll = gtk_scrolled_window_new();
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroll),
                                   GTK_POLICY_AUTOMATIC, GTK_POLICY_AUTOMATIC);
    GtkWidget *viewport = gtk_viewport_new(NULL, NULL);
    gtk_scrollable_set_vscroll_policy(GTK_SCROLLABLE(viewport), GTK_SCROLL_NATURAL);
    gtk_viewport_set_child(GTK_VIEWPORT(viewport), content);
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scroll), viewport);
    return scroll;
}

static GtkWidget *build_ram_tab(app_widgets_t *w)
{
    GtkWidget *vbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);
    gtk_widget_add_css_class(vbox, "compact");
    gtk_widget_set_margin_top(vbox, 4);
    gtk_widget_set_margin_start(vbox, 4);
    gtk_widget_set_margin_end(vbox, 4);
    gtk_widget_set_margin_bottom(vbox, 4);
    gtk_widget_set_hexpand(vbox, TRUE);

    /* ── Top row: DIMM | DIMM info | Voltages ── */
    GtkWidget *top = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 3);
    gtk_widget_set_hexpand(top, TRUE);
    gtk_box_set_homogeneous(GTK_BOX(top), TRUE);

    /* DIMM speeds */
    GtkWidget *dimm_box = make_section_box();
    {
        GtkWidget *title = make_label("DIMM", "section-title");
        gtk_box_append(GTK_BOX(dimm_box), title);

        GtkWidget *g = gtk_grid_new();
        gtk_grid_set_row_spacing(GTK_GRID(g), 4);
        gtk_grid_set_column_spacing(GTK_GRID(g), 8);
        int r = 0;
        grid_row(g, r++, "Speed:", &w->lbl_speed);
        grid_row(g, r++, "MCLK:", &w->lbl_mclk);
        grid_row(g, r++, "FCLK:", &w->lbl_fclk);
        grid_row(g, r++, "UCLK:", &w->lbl_uclk);
        grid_row(g, r++, "BCLK:", &w->lbl_bclk);
        gtk_box_append(GTK_BOX(dimm_box), g);

        /* GDM / PowerDown / Temp — horizontal: labels row then values row */
        GtkWidget *g2 = gtk_grid_new();
        gtk_grid_set_row_spacing(GTK_GRID(g2), 2);
        gtk_grid_set_column_spacing(GTK_GRID(g2), 12);
        gtk_widget_set_margin_top(g2, 4);

        GtkWidget *lbl_gdm_h   = make_label("GDM",       "label");
        GtkWidget *lbl_pd_h    = make_label("PowerDown", "label");
        GtkWidget *lbl_temp_h  = make_label("Temp",      "label");
        w->lbl_gdm       = make_value("—");
        w->lbl_powerdown = make_value("—");
        w->lbl_spd_temp  = make_value("—");

        gtk_grid_attach(GTK_GRID(g2), lbl_gdm_h,        0, 0, 1, 1);
        gtk_grid_attach(GTK_GRID(g2), lbl_pd_h,         1, 0, 1, 1);
        gtk_grid_attach(GTK_GRID(g2), lbl_temp_h,       2, 0, 1, 1);
        gtk_grid_attach(GTK_GRID(g2), w->lbl_gdm,       0, 1, 1, 1);
        gtk_grid_attach(GTK_GRID(g2), w->lbl_powerdown, 1, 1, 1, 1);
        gtk_grid_attach(GTK_GRID(g2), w->lbl_spd_temp,  2, 1, 1, 1);
        gtk_box_append(GTK_BOX(dimm_box), g2);
    }
    gtk_box_append(GTK_BOX(top), dimm_box);

    /* DIMM info */
    GtkWidget *info_box = make_section_box();
    {
        GtkWidget *title = make_label("DIMM", "section-title");
        gtk_box_append(GTK_BOX(info_box), title);

        GtkWidget *g = gtk_grid_new();
        gtk_grid_set_row_spacing(GTK_GRID(g), 2);
        gtk_grid_set_column_spacing(GTK_GRID(g), 8);
        int r = 0;
        grid_row(g, r++, "Capacity:", &w->lbl_capacity);
        grid_row(g, r++, "Manufacturer:", &w->lbl_manufacturer);
        grid_row(g, r++, "Part Number:", &w->lbl_part_number);
        grid_row(g, r++, "Serial:", &w->lbl_serial_number);
        grid_row(g, r++, "Rank:", &w->lbl_rank);
        grid_row(g, r++, "Channel:", &w->lbl_dimm_channel);
        grid_row(g, r++, "Cmd2T:", &w->lbl_cmd2t);
        gtk_box_append(GTK_BOX(info_box), g);
    }
    gtk_box_append(GTK_BOX(top), info_box);

    /* Voltages — two columns to halve the vertical footprint */
    GtkWidget *volt_box = make_section_box();
    {
        GtkWidget *title = make_label("Voltages", "section-title");
        gtk_box_append(GTK_BOX(volt_box), title);

        GtkWidget *g = gtk_grid_new();
        gtk_grid_set_row_spacing(GTK_GRID(g), 2);
        gtk_grid_set_column_spacing(GTK_GRID(g), 8);
        struct { const char *label; GtkWidget **val; } vrows[] = {
            { "VSOC",        &w->lbl_vsoc },
            { "CLDO VDDP",   &w->lbl_vddp },
            { "VDDG CCD",    &w->lbl_vddg_ccd },
            { "VDDG IOD",    &w->lbl_vddg_iod },
            { "VDD MISC",    &w->lbl_vdd_misc },
            { "MEM VDD",     &w->lbl_mem_vdd },
            { "MEM VDDQ",    &w->lbl_mem_vddq },
            { "CPU VDDIO",   &w->lbl_cpu_vddio },
            { "MEM VPP",     &w->lbl_mem_vpp },
            { "VCORE",       &w->lbl_vcore },
            { "PPT",         &w->lbl_ppt },
        };
        for (unsigned i = 0; i < sizeof(vrows) / sizeof(vrows[0]); i++) {
            int col = (i % 2) * 2;
            int row = (int)(i / 2);
            GtkWidget *lbl = make_label(vrows[i].label, "label");
            *vrows[i].val = make_value("—");
            gtk_grid_attach(GTK_GRID(g), lbl, col, row, 1, 1);
            gtk_grid_attach(GTK_GRID(g), *vrows[i].val, col + 1, row, 1, 1);
        }
        gtk_box_append(GTK_BOX(volt_box), g);
    }
    attach_research(w, volt_box, RESEARCH_RAM);
    gtk_box_append(GTK_BOX(top), volt_box);
    gtk_box_append(GTK_BOX(vbox), top);

    /* ── Channel indicator (follows the selected module) ── */
    GtkWidget *chan_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    {
        GtkWidget *lbl = make_label("Timings:", "section-title");
        gtk_box_append(GTK_BOX(chan_row), lbl);
        w->lbl_channel_note = make_label("", "footer-muted");
        gtk_widget_set_hexpand(w->lbl_channel_note, TRUE);
        gtk_box_append(GTK_BOX(chan_row), w->lbl_channel_note);
    }
    gtk_box_append(GTK_BOX(vbox), chan_row);

    /* ── Timing columns: Primary | Secondary | Tertiary | Extended ── */
    GtkWidget *mid = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 4);
    gtk_widget_set_hexpand(mid, TRUE);
    gtk_widget_set_vexpand(mid, TRUE);
    gtk_box_set_homogeneous(GTK_BOX(mid), TRUE);

    /* Primary */
    GtkWidget *prim_box = make_section_box();
    {
        gtk_box_append(GTK_BOX(prim_box), make_label("Primary Timings", "section-title"));
        GtkWidget *g = gtk_grid_new();
        gtk_grid_set_row_spacing(GTK_GRID(g), 2);
        gtk_grid_set_column_spacing(GTK_GRID(g), 8);
        int r = 0;
        grid_row(g, r++, "tCL", &w->lbl_tcl);
        grid_row(g, r++, "tRCDRD", &w->lbl_trcd_rd);
        grid_row(g, r++, "tRCDWR", &w->lbl_trcd_wr);
        grid_row(g, r++, "tRP", &w->lbl_trp);
        grid_row(g, r++, "tRAS", &w->lbl_tras);
        grid_row(g, r++, "tRC", &w->lbl_trc);
        grid_row(g, r++, "tRRDS", &w->lbl_trrds);
        grid_row(g, r++, "tRRDL", &w->lbl_trrdl);
        grid_row(g, r++, "tFAW", &w->lbl_tfaw);
        grid_row(g, r++, "tWR", &w->lbl_twr);
        grid_row(g, r++, "tCWL", &w->lbl_tcwl);
        grid_row(g, r++, "tRFC (ns)", &w->lbl_trfc_ns);
        grid_row(g, r++, "tRFC", &w->lbl_rfc);
        grid_row(g, r++, "tRFC2", &w->lbl_rfc2);
        grid_row(g, r++, "tRFCsb", &w->lbl_rfcsb);
        gtk_box_append(GTK_BOX(prim_box), g);
    }
    gtk_box_append(GTK_BOX(mid), prim_box);

    /* Secondary */
    GtkWidget *sec_box = make_section_box();
    {
        gtk_box_append(GTK_BOX(sec_box), make_label("Secondary Timings", "section-title"));
        GtkWidget *g = gtk_grid_new();
        gtk_grid_set_row_spacing(GTK_GRID(g), 2);
        gtk_grid_set_column_spacing(GTK_GRID(g), 8);
        int r = 0;
        grid_row(g, r++, "tRTP", &w->lbl_rtp);
        grid_row(g, r++, "tWTRS", &w->lbl_wtrs);
        grid_row(g, r++, "tWTRL", &w->lbl_wtrl);
        grid_row(g, r++, "tRDWR", &w->lbl_rdwr);
        grid_row(g, r++, "tWRRD", &w->lbl_wrrd);
        grid_row(g, r++, "tRDRDSC", &w->lbl_rdrd_sc);
        grid_row(g, r++, "tRDRDSD", &w->lbl_rdrd_sd);
        grid_row(g, r++, "tRDRDDD", &w->lbl_rdrd_dd);
        grid_row(g, r++, "tWRWRSC", &w->lbl_wrwr_sc);
        grid_row(g, r++, "tWRWRSD", &w->lbl_wrwr_sd);
        grid_row(g, r++, "tWRWRDD", &w->lbl_wrwr_dd);
        grid_row(g, r++, "tREFI", &w->lbl_refi);
        grid_row(g, r++, "tREFI (ns)", &w->lbl_trefi_ns);
        grid_row(g, r++, "tWRPRE", &w->lbl_wrpre);
        grid_row(g, r++, "tRDPRE", &w->lbl_rdpre);
        gtk_box_append(GTK_BOX(sec_box), g);
    }
    gtk_box_append(GTK_BOX(mid), sec_box);

    /* Tertiary */
    GtkWidget *tert_box = make_section_box();
    {
        gtk_box_append(GTK_BOX(tert_box), make_label("Tertiary Timings", "section-title"));
        GtkWidget *g = gtk_grid_new();
        gtk_grid_set_row_spacing(GTK_GRID(g), 2);
        gtk_grid_set_column_spacing(GTK_GRID(g), 8);
        int r = 0;
        grid_row(g, r++, "tRDRDSCL", &w->lbl_rdrd_scl);
        grid_row(g, r++, "tWRWRSCL", &w->lbl_wrwr_scl);
        grid_row(g, r++, "tCKE", &w->lbl_cke);
        grid_row(g, r++, "tXP", &w->lbl_xp);
        grid_row(g, r++, "tTRCPAGE", &w->lbl_trc_page);
        grid_row(g, r++, "tMOD", &w->lbl_mod);
        grid_row(g, r++, "tMODPDA", &w->lbl_mod_pda);
        grid_row(g, r++, "tMRD", &w->lbl_mrd);
        grid_row(g, r++, "tMRDPDA", &w->lbl_mrd_pda);
        grid_row(g, r++, "tSTAG", &w->lbl_stag);
        grid_row(g, r++, "tSTAGsb", &w->lbl_stag_sb);
        grid_row(g, r++, "tPHYWRL", &w->lbl_phy_wrl);
        grid_row(g, r++, "tPHYRDL", &w->lbl_phy_rdl);
        grid_row(g, r++, "tPHYWRD", &w->lbl_phy_wrd);
        gtk_box_append(GTK_BOX(tert_box), g);
    }
    gtk_box_append(GTK_BOX(mid), tert_box);

    /* Extended */
    GtkWidget *ext_box = make_section_box();
    {
        gtk_box_append(GTK_BOX(ext_box), make_label("Extended Timings", "section-title"));
        GtkWidget *g = gtk_grid_new();
        gtk_grid_set_row_spacing(GTK_GRID(g), 2);
        gtk_grid_set_column_spacing(GTK_GRID(g), 8);
        int r = 0;
        grid_row(g, r++, "tRPpb", &w->lbl_rp_pb);
        grid_row(g, r++, "tRCpb", &w->lbl_rc_pb);
        grid_row(g, r++, "tPPD", &w->lbl_ppd);
        grid_row(g, r++, "MW", &w->lbl_mw);
        grid_row(g, r++, "tRDPOST", &w->lbl_rdpost);
        grid_row(g, r++, "tWRPOST", &w->lbl_wrpost);
        grid_row(g, r++, "tRDRDBan", &w->lbl_rdrd_ban);
        grid_row(g, r++, "tWRWRBan", &w->lbl_wrwr_ban);
        grid_row(g, r++, "tDLLK", &w->lbl_dllk);
        grid_row(g, r++, "tXS", &w->lbl_xs);
        grid_row(g, r++, "tMRRI", &w->lbl_mrri);
        grid_row(g, r++, "tMRR", &w->lbl_mrr);
        grid_row(g, r++, "tMRW", &w->lbl_mrw);
        grid_row(g, r++, "CtrlSwitchClks", &w->lbl_ctrl_switch);
        grid_row(g, r++, "tCSH", &w->lbl_csh);
        grid_row(g, r++, "tCACSH", &w->lbl_cacsh);
        grid_row(g, r++, "tSRX2SRX", &w->lbl_srx2srx);
        grid_row(g, r++, "tSTAB", &w->lbl_stab);
        grid_row(g, r++, "tZQCS", &w->lbl_zqcs);
        grid_row(g, r++, "tZQOperCal", &w->lbl_zqoper);
        grid_row(g, r++, "ZQCSInterval", &w->lbl_zqcs_int);
        gtk_box_append(GTK_BOX(ext_box), g);
    }
    gtk_box_append(GTK_BOX(mid), ext_box);

    /* ── Bottom row: Config | Electrical ── */
    GtkWidget *bot = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 4);
    gtk_widget_set_hexpand(bot, TRUE);
    gtk_box_set_homogeneous(GTK_BOX(bot), TRUE);

    GtkWidget *cfg_box = make_section_box();
    {
        gtk_box_append(GTK_BOX(cfg_box), make_label("Controller Config", "section-title"));
        GtkWidget *g = gtk_grid_new();
        gtk_grid_set_row_spacing(GTK_GRID(g), 2);
        gtk_grid_set_column_spacing(GTK_GRID(g), 8);
        int r = 0;
        grid_row(g, r++, "Ranks:", &w->lbl_channel_ranks);
        grid_row(g, r++, "MEMCLK ratio:", &w->lbl_memclk_ratio);
        grid_row(g, r++, "Refresh Mode:", &w->lbl_refresh_mode);
        grid_row(g, r++, "FGR:", &w->lbl_fgr);
        grid_row(g, r++, "BGS:", &w->lbl_bgs);
        grid_row(g, r++, "BGS Alt:", &w->lbl_bgs_alt);
        grid_row(g, r++, "BankGroupEn:", &w->lbl_bank_group_en);
        grid_row(g, r++, "ECC:", &w->lbl_ecc);
        grid_row(g, r++, "Burst Length:", &w->lbl_burst_length);
        grid_row(g, r++, "Burst Ctrl:", &w->lbl_burst_ctrl);
        grid_row(g, r++, "PowerDown Mode:", &w->lbl_pd_mode);
        grid_row(g, r++, "Aggr.PowerDown:", &w->lbl_aggr_pd);
        grid_row(g, r++, "ODTS:", &w->lbl_odts);
        grid_row(g, r++, "ODTS Read Int.:", &w->lbl_odts_int);
        grid_row(g, r++, "UCLK>FCLK:", &w->lbl_uclk_gt_fclk);
        grid_row(g, r++, "WCK:CK:", &w->lbl_wck_ratio);
        grid_row(g, r++, "Nitro r/t/c:", &w->lbl_nitro);
        grid_row(g, r++, "Nitro DlyMode:", &w->lbl_nitro_mode);
        gtk_box_append(GTK_BOX(cfg_box), g);
    }
    gtk_box_append(GTK_BOX(bot), cfg_box);

    GtkWidget *elec_box = make_section_box();
    {
        gtk_box_append(GTK_BOX(elec_box), make_label("Electrical / Termination (AOD)", "section-title"));
        GtkWidget *g = gtk_grid_new();
        gtk_grid_set_row_spacing(GTK_GRID(g), 2);
        gtk_grid_set_column_spacing(GTK_GRID(g), 8);
        int r = 0;
        grid_row(g, r++, "ProcODT:", &w->lbl_proc_odt);
        grid_row(g, r++, "ProcODT PullUp:", &w->lbl_proc_odt_pu);
        grid_row(g, r++, "ProcODT PullDn:", &w->lbl_proc_odt_pd);
        grid_row(g, r++, "RTT Nom WR:", &w->lbl_rtt_nom_wr);
        grid_row(g, r++, "RTT Nom RD:", &w->lbl_rtt_nom_rd);
        grid_row(g, r++, "RTT WR:", &w->lbl_rtt_wr);
        grid_row(g, r++, "RTT Park:", &w->lbl_rtt_park);
        grid_row(g, r++, "RTT Park DQS:", &w->lbl_rtt_park_dqs);
        grid_row(g, r++, "CADBUS DS:", &w->lbl_cadbus_ds);
        grid_row(g, r++, "Proc Data DQ DS:", &w->lbl_proc_dq_ds);
        grid_row(g, r++, "ProcDqDs PullUp:", &w->lbl_proc_dq_ds_pu);
        grid_row(g, r++, "ProcDqDs PullDn:", &w->lbl_proc_dq_ds_pd);
        grid_row(g, r++, "ProcCsDs:", &w->lbl_proc_cs_ds);
        grid_row(g, r++, "ProcCkDs:", &w->lbl_proc_ck_ds);
        grid_row(g, r++, "DRAM Data DS:", &w->lbl_dram_ds);
        grid_row(g, r++, "DramDqDs PullUp:", &w->lbl_dram_dq_ds_pu);
        grid_row(g, r++, "DramDqDs PullDn:", &w->lbl_dram_dq_ds_pd);
        gtk_box_append(GTK_BOX(elec_box), g);
    }
    gtk_box_append(GTK_BOX(bot), elec_box);

    /* Single row: timings and config/electrical as sub-tabs */
    GtkWidget *sub = gtk_notebook_new();
    gtk_widget_set_vexpand(sub, TRUE);
    gtk_widget_set_hexpand(sub, TRUE);
    gtk_notebook_append_page(GTK_NOTEBOOK(sub), mid, gtk_label_new("Timings"));
    gtk_notebook_append_page(GTK_NOTEBOOK(sub), bot, gtk_label_new("Config / Electrical"));
    gtk_notebook_append_page(GTK_NOTEBOOK(sub), build_spd_content(w), gtk_label_new("SPD"));
    gtk_box_append(GTK_BOX(vbox), sub);

    /* Footer */
    GtkWidget *footer = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    GtkWidget *footer_text = make_label("Timings & config: SMN (per UMC). Electrical: AOD ACPI table. Voltages & FCLK: PM table.", "footer-muted");
    gtk_widget_set_hexpand(footer_text, TRUE);
    w->lbl_footer_type = make_label("DDR5", "value-highlight");
    gtk_box_append(GTK_BOX(footer), footer_text);
    gtk_box_append(GTK_BOX(footer), w->lbl_footer_type);
    gtk_widget_set_margin_top(footer, 8);
    gtk_box_append(GTK_BOX(vbox), footer);

    /* Fallback for displays shorter than the content: scroll, don't clip */
    GtkWidget *scroll = gtk_scrolled_window_new();
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroll),
                                   GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scroll), vbox);
    return scroll;
}

/* ── Build CPU tab ──────────────────────────────────────────────────── */

static GtkWidget *build_cpu_tab(app_widgets_t *w)
{
    GtkWidget *vbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
    gtk_widget_set_margin_top(vbox, 8);
    gtk_widget_set_margin_start(vbox, 8);
    gtk_widget_set_margin_end(vbox, 8);
    gtk_widget_set_margin_bottom(vbox, 8);
    gtk_widget_set_hexpand(vbox, TRUE);

    /* Use a grid for the two height-for-width columns. A horizontal
     * GtkBox measures child widths against the allocated height, which
     * can be smaller than the wrapped telemetry column's minimum. */
    GtkWidget *top = gtk_grid_new();
    gtk_grid_set_column_spacing(GTK_GRID(top), 4);
    gtk_grid_set_column_homogeneous(GTK_GRID(top), TRUE);
    gtk_widget_set_hexpand(top, TRUE);

    /* Left: ONE merged per-core table — kernel-side measurements (temp,
     * OS load) plus SMU PM-table metrics (clock, V, W, C0/CC6).
     * Unavailable cells render N/A. */
    GtkWidget *core_box = make_section_box();
    {
        gtk_box_append(GTK_BOX(core_box), make_label("Core Telemetry", "section-title"));
        GtkWidget *g = gtk_grid_new();
        gtk_grid_set_row_spacing(GTK_GRID(g), 2);
        gtk_grid_set_column_spacing(GTK_GRID(g), 8);
        const char *hdr[] = { "Core", "°C", "OS T0/T1", "MHz", "V", "W", "C0%", "CC1%", "CC6%" };
        for (size_t c = 0; c < G_N_ELEMENTS(hdr); c++)
            gtk_grid_attach(GTK_GRID(g), make_label(hdr[c], "label"), c, 0, 1, 1);
        for (int i = 0; i < MAX_CORES; i++) {
            char lbl[8];
            snprintf(lbl, sizeof(lbl), "C%d:", i);
            int rr = 1 + i;
            w->lbl_core_volt_lbl[i] = make_label(lbl, "label");
            gtk_grid_attach(GTK_GRID(g), w->lbl_core_volt_lbl[i], 0, rr, 1, 1);
            gtk_grid_attach(GTK_GRID(g), w->lbl_core_t[i]    = make_value("—"), 1, rr, 1, 1);
            gtk_grid_attach(GTK_GRID(g), w->lbl_core_load[i] = make_value("—"), 2, rr, 1, 1);
            gtk_grid_attach(GTK_GRID(g), w->lbl_core_freq[i] = make_value("—"), 3, rr, 1, 1);
            gtk_grid_attach(GTK_GRID(g), w->lbl_core_volt[i] = make_value("—"), 4, rr, 1, 1);
            gtk_grid_attach(GTK_GRID(g), w->lbl_core_pw[i]   = make_value("—"), 5, rr, 1, 1);
            gtk_grid_attach(GTK_GRID(g), w->lbl_core_c0[i]   = make_value("—"), 6, rr, 1, 1);
            gtk_grid_attach(GTK_GRID(g), w->lbl_core_cc1[i]  = make_value("—"), 7, rr, 1, 1);
            gtk_grid_attach(GTK_GRID(g), w->lbl_core_cc6[i]  = make_value("—"), 8, rr, 1, 1);
            for (int c = 0; c < 8; c++)
                gtk_widget_set_visible(gtk_grid_get_child_at(GTK_GRID(g), c, rr), FALSE);
        }
        w->cpu_core_volt_rows = 0;
        gtk_box_append(GTK_BOX(core_box), g);
        w->lbl_unverified_slots = make_label("", "label");
        gtk_label_set_wrap(GTK_LABEL(w->lbl_unverified_slots), TRUE);
        gtk_widget_set_visible(w->lbl_unverified_slots, FALSE);
        gtk_box_append(GTK_BOX(core_box), w->lbl_unverified_slots);
        /* per-column legend, one bullet per row (not one text block) */
        static const char *bullets[] = {
            "• OS T0/T1 — Linux logical CPU load; MHz — SMU or cpufreq",
            "• V, W — per-core voltage and power from the SMU PM table",
            "• C0% — silicon-measured core-awake share (not OS load)",
            "• CC6% — core deep-sleep share; C0+CC1+CC6 ~= 100%",
        };
        for (size_t b = 0; b < sizeof(bullets) / sizeof(bullets[0]); b++) {
            GtkWidget *l = make_label(bullets[b], "label");
            gtk_label_set_wrap(GTK_LABEL(l), TRUE);
            gtk_box_append(GTK_BOX(core_box), l);
        }
    }
    gtk_grid_attach(GTK_GRID(top), core_box, 0, 0, 1, 1);

    /* Right: package-level — fans, common temps, VID and PBO limits */
    GtkWidget *temp_box = make_section_box();
    {
        gtk_box_append(GTK_BOX(temp_box), make_label("Temp, Fans & PBO", "section-title"));
        GtkWidget *g = gtk_grid_new();
        gtk_grid_set_row_spacing(GTK_GRID(g), 2);
        gtk_grid_set_column_spacing(GTK_GRID(g), 8);
        grid_row(g, 0, "Fans:", &w->lbl_fans);
        gtk_label_set_wrap(GTK_LABEL(w->lbl_fans), TRUE);
        gtk_label_set_wrap_mode(GTK_LABEL(w->lbl_fans), PANGO_WRAP_WORD_CHAR);
        grid_row(g, 1, "Temps:", &w->lbl_tdie);
        gtk_label_set_wrap(GTK_LABEL(w->lbl_tdie), TRUE);
        gtk_label_set_wrap_mode(GTK_LABEL(w->lbl_tdie), PANGO_WRAP_WORD_CHAR);
        int r = 2;
        grid_row(g, r++, "VID:",     &w->lbl_vid);
        gtk_box_append(GTK_BOX(temp_box), g);

        GtkWidget *limits = gtk_grid_new();
        gtk_grid_set_row_spacing(GTK_GRID(limits), 2);
        gtk_grid_set_column_spacing(GTK_GRID(limits), 8);
        gtk_widget_set_hexpand(limits, TRUE);
        const char *headers[] = {"", "Current", "Limit", "Fused Limit"};
        for (int c = 0; c < 4; c++) {
            GtkWidget *label = make_label(headers[c], "label");
            if (c > 0) gtk_label_set_xalign(GTK_LABEL(label), 1.0f);
            gtk_grid_attach(GTK_GRID(limits), label, c, 0, 1, 1);
        }
        const char *names[] = {"PPT:", "VDD TDC:", "EDC:", "Thermal:", "SoC TDC:"};
        GtkWidget **current[] = {&w->lbl_pbo_ppt, &w->lbl_pbo_tdc,
                                &w->lbl_pbo_edc, &w->lbl_pbo_thermal,
                                &w->lbl_soc_tdc_current};
        const int rows[] = {1, 2, 4, 5, 3};
        for (int i = 0; i < 5; i++) {
            int row = rows[i];
            gtk_grid_attach(GTK_GRID(limits), make_label(names[i], "label"), 0, row, 1, 1);
            *current[i] = make_value("N/A");
            w->lbl_cpu_limit[i] = make_value("N/A");
            GtkWidget *fused = make_value("N/A");
            if (i < 2) w->lbl_fused[i] = fused;
            if (i == 4) w->lbl_soc_fused = fused;
            gtk_label_set_xalign(GTK_LABEL(*current[i]), 1.0f);
            gtk_label_set_xalign(GTK_LABEL(w->lbl_cpu_limit[i]), 1.0f);
            gtk_label_set_xalign(GTK_LABEL(fused), 1.0f);
            gtk_grid_attach(GTK_GRID(limits), *current[i], 1, row, 1, 1);
            gtk_grid_attach(GTK_GRID(limits), w->lbl_cpu_limit[i], 2, row, 1, 1);
            gtk_grid_attach(GTK_GRID(limits), fused, 3, row, 1, 1);
        }
        gtk_box_append(GTK_BOX(temp_box), limits);
        attach_research(w, temp_box, RESEARCH_CPU);

        GtkWidget *rails_box = make_section_box();
        gtk_widget_set_vexpand(rails_box, FALSE);
        gtk_widget_set_valign(rails_box, GTK_ALIGN_START);
        gtk_box_append(GTK_BOX(rails_box), make_label("SVI3 Rail Telemetry", "section-title"));
        GtkWidget *rails = gtk_grid_new();
        gtk_grid_set_row_spacing(GTK_GRID(rails), 2);
        gtk_grid_set_column_spacing(GTK_GRID(rails), 8);
        const char *rail_headers[] = {"Rail", "Voltage", "Current", "Power", "VRM Temp"};
        for (int c = 0; c < 5; c++) {
            GtkWidget *label = make_label(rail_headers[c], "label");
            if (c > 0) gtk_label_set_xalign(GTK_LABEL(label), 1.0f);
            gtk_grid_attach(GTK_GRID(rails), label, c, 0, 1, 1);
        }
        const char *rail_names[] = {"VDD", "SoC", "MISC"};
        for (int i = 0; i < 3; i++) {
            gtk_grid_attach(GTK_GRID(rails), make_label(rail_names[i], "label"), 0, i+1, 1, 1);
            for (int j = 0; j < 4; j++) {
                w->lbl_svi3[i][j] = make_value("N/A");
                gtk_label_set_xalign(GTK_LABEL(w->lbl_svi3[i][j]), 1.0f);
                gtk_grid_attach(GTK_GRID(rails), w->lbl_svi3[i][j], j+1, i+1, 1, 1);
            }
            gtk_widget_set_tooltip_text(w->lbl_svi3[i][2], "Native SMU rail power when available; otherwise estimated voltage × current");
        }
        gtk_box_append(GTK_BOX(rails_box), rails);
        attach_research(w, rails_box, RESEARCH_RAIL);
        gtk_box_append(GTK_BOX(temp_box), rails_box);

        w->ccd_telemetry_box = make_section_box();
        gtk_widget_set_vexpand(w->ccd_telemetry_box, FALSE);
        gtk_widget_set_valign(w->ccd_telemetry_box, GTK_ALIGN_START);
        gtk_box_append(GTK_BOX(w->ccd_telemetry_box), make_label("CCD Telemetry", "section-title"));
        GtkWidget *ccd = gtk_grid_new();
        gtk_grid_set_column_spacing(GTK_GRID(ccd), 8);
        gtk_grid_set_row_spacing(GTK_GRID(ccd), 2);
        const char *ccd_headers[] = {"Metric", "CCD0", "CCD1"};
        for (int j = 0; j < 3; j++) {
            GtkWidget *label = make_label(ccd_headers[j], "label");
            if (j) gtk_label_set_xalign(GTK_LABEL(label), 1.0f);
            gtk_grid_attach(GTK_GRID(ccd), label, j, 0, 1, 1);
        }
        const char *ccd_names[] = {"Max Core Clock", "Core Power Sum", "Average C0", "Average CC6", "Local Temperature"};
        for (int i = 0; i < 5; i++) {
            gtk_grid_attach(GTK_GRID(ccd), make_label(ccd_names[i], "label"), 0, i+1, 1, 1);
            for (int j = 0; j < 2; j++) {
                w->lbl_ccd_telemetry[i][j] = make_value("N/A");
                gtk_label_set_xalign(GTK_LABEL(w->lbl_ccd_telemetry[i][j]), 1.0f);
                gtk_grid_attach(GTK_GRID(ccd), w->lbl_ccd_telemetry[i][j], j+1, i+1, 1, 1);
            }
        }
        gtk_box_append(GTK_BOX(w->ccd_telemetry_box), ccd);
        gtk_box_append(GTK_BOX(temp_box), w->ccd_telemetry_box);
        gtk_widget_set_visible(w->ccd_telemetry_box, FALSE);

        w->ccd_research_box = make_section_box();
        gtk_widget_set_vexpand(w->ccd_research_box, FALSE);
        gtk_widget_set_valign(w->ccd_research_box, GTK_ALIGN_START);
        gtk_box_append(GTK_BOX(w->ccd_research_box), make_label("CCD Research (Unverified)", "section-title"));
        GtkWidget *research = gtk_grid_new();
        gtk_grid_set_column_spacing(GTK_GRID(research), 8);
        gtk_grid_set_row_spacing(GTK_GRID(research), 2);
        const char *research_headers[] = {"PM pair", "Lane 0", "Lane 1"};
        for (int j = 0; j < 3; j++) {
            GtkWidget *label = make_label(research_headers[j], "label");
            if (j) gtk_label_set_xalign(GTK_LABEL(label), 1.0f);
            gtk_grid_attach(GTK_GRID(research), label, j, 0, 1, 1);
        }
        for (int i = 0; i < 5; i++) {
            char label[32];
            snprintf(label, sizeof(label), "PM[%d–%d]", 599+2*i, 600+2*i);
            gtk_grid_attach(GTK_GRID(research), make_label(label, "label"), 0, i+1, 1, 1);
            for (int j = 0; j < 2; j++) {
                w->lbl_ccd_research[i][j] = make_value("N/A");
                gtk_label_set_xalign(GTK_LABEL(w->lbl_ccd_research[i][j]), 1.0f);
                gtk_grid_attach(GTK_GRID(research), w->lbl_ccd_research[i][j], j+1, i+1, 1, 1);
            }
        }
        gtk_box_append(GTK_BOX(w->ccd_research_box), research);
        gtk_box_append(GTK_BOX(temp_box), w->ccd_research_box);
        gtk_widget_set_visible(w->ccd_research_box, developer_enabled);
    }
    gtk_grid_attach(GTK_GRID(top), temp_box, 1, 0, 1, 1);
    gtk_box_append(GTK_BOX(vbox), top);

    return vbox;
}

/* ── PBO configuration tab (snapshot, not part of the live CPU timer) ── */

static void refresh_ccd_research(app_widgets_t *w)
{
    gtk_widget_set_visible(w->ccd_research_box, developer_enabled);
    if (!developer_enabled) return;
    pbo_candidates_t x;
    backend_read_pbo_candidates(&x);
    for (int i = 0; i < 5; i++)
        for (int j = 0; j < 2; j++) {
            char *source = g_strdup_printf("PM table 0x620205, PM[%d]; local PM Profiler", 599 + 2*i + j);
            telemetry_field_number((telemetry_field_t){w->lbl_ccd_research[i][j], "N/A"},
                x.research[i][j], x.research_valid[i][j], "%.6g", PM_CANDIDATE, source,
                "Raw research word; meaning and units are unresolved.");
            g_free(source);
        }
}

static void refresh_pbo_candidates(app_widgets_t *w)
{
    if (!w->pbo_candidates_box) return;
    pbo_candidates_t data;
    backend_read_pbo_candidates(&data);
    gboolean any = FALSE;
    for (int i = 0; i < 2; i++) {
        /* Raw research words stay in Developer Mode; only plausible
         * frequency hypotheses are displayed in the normal PBO panel. */
        gboolean valid = data.valid[i] && data.word[i] >= 1.0f && data.word[i] <= 10.0f;
        char *source = g_strdup_printf("PM table 0x620205, PM[%d]; local Granite Ridge PM Profiler", 609 + i);
        telemetry_field_number((telemetry_field_t){w->lbl_pbo_candidate[i], "N/A"},
            1000.0 * data.word[i], valid, "%.0f MHz", PM_CANDIDATE, source,
            "Possible CCD boost ceiling; raw word assumed to represent GHz.");
        g_free(source);
        any |= valid;
    }
    gtk_widget_set_visible(w->pbo_candidates_box, any);
}

/* All three GETs are validated on the exact supported layout.
 * Developer mode only controls raw diagnostics, not the normal snapshot. */
static void refresh_pbo_getters(app_widgets_t *w)
{
    pbo_experimental_t x;
    pbo_read_experimental_current(&x, true);
    if (x.scalar_valid)
        set_label_fmt(w->lbl_pbo_scalar, "%.2fx", (double)x.scalar);
    else set_label_text(w->lbl_pbo_scalar, "N/A");
    if (x.fmax_valid)
        set_label_fmt(w->lbl_pbo_smu_fmax, "%u MHz", x.fmax_mhz);
    else set_label_text(w->lbl_pbo_smu_fmax, "N/A");
    for (int i = 0; i < 5; i++)
        for (int t = 0; t < 3; t++)
            if (x.curve_valid[i])
                set_label_fmt(w->lbl_curve_shaper[i][t], x.curve[i][t] == 0 ? "%d" : "%+d", x.curve[i][t]);
            else set_label_text(w->lbl_curve_shaper[i][t], "N/A");
}

/* Fused limits are static: read at startup or explicit configuration
 * refresh, never from the live CPU telemetry timer. */
static void refresh_cpu_fused(app_widgets_t *w)
{
    pbo_fused_t x;
    pbo_read_fused_current(&x);
    for (int i = 0; i < 2; i++) {
        char raw[128];
        snprintf(raw, sizeof(raw), "Method: RSMU command 0x%02X via ryzen_smu_drv; raw %u (0x%08X)",
                 i == 0 ? 0xDC : 0xDB, x.raw[i][0], x.raw[i][0]);
        telemetry_field_number((telemetry_field_t){w->lbl_fused[i], "N/A"},
            x.raw[i][0] / 1000.0,
            x.received[i] && x.raw[i][0] > 0 && x.raw[i][0] <= 2000000u,
            i == 0 ? "%.3g W" : "%.3g A", PM_CONFIRMED, raw,
            i == 0 ? "Fused PPT; raw milliwatts." : "Fused TDC; raw milliamperes.");
    }
    /* SoC TDC and its mA scaling are unverified; display only. */
    if (x.received[2] && x.raw[2][0] > 0 && x.raw[2][0] <= 2000000u) {
        char raw[96];
        snprintf(raw, sizeof(raw), "RSMU 0xD9 = %u (0x%08X)", x.raw[2][0], x.raw[2][0]);
        telemetry_field_number((telemetry_field_t){w->lbl_soc_fused, "N/A"},
            x.raw[2][0] / 1000.0, TRUE, "%.3g A", PM_CANDIDATE, raw,
            "Possible SoC fused TDC; raw units assumed to be mA.");
    } else {
        telemetry_field_update((telemetry_field_t){w->lbl_soc_fused, "N/A"},
            (telemetry_value_t){.available = FALSE});
    }
}

static void refresh_pbo(app_widgets_t *w)
{
    const smu_metrics_t *m = &w->summary.metrics;
    int values[MAX_CORES] = {0};
    bool valid[MAX_CORES] = {false};
    int cnt = m->core_usage_count;
    if (m->core_clocks_count > cnt) cnt = m->core_clocks_count;
    if (m->core_voltages_count > cnt) cnt = m->core_voltages_count;
    if (m->core_fmax_count > cnt) cnt = m->core_fmax_count;
    if (cnt > MAX_CORES) cnt = MAX_CORES;

    pm_read_co_current(values, valid);
    pbo_cppc_t cppc;
    pbo_read_cppc_current(&cppc);
    float fmax = 0.0f;
    for (int i = 0; i < MAX_CORES; i++) {
        gboolean show = i < cnt || valid[i];
        gtk_widget_set_visible(w->lbl_pbo_core[i], show);
        gtk_widget_set_visible(w->lbl_core_co[i], show);
        gtk_widget_set_visible(w->lbl_core_fmax[i], show);
        gtk_widget_set_visible(w->lbl_core_cppc[i], show);
        gtk_widget_set_visible(w->lbl_core_highest[i], show);
        if (cppc.ranking_valid[i]) set_label_fmt(w->lbl_core_cppc[i], "%d", cppc.ranking[i]);
        else set_label_text(w->lbl_core_cppc[i], "N/A");
        if (cppc.highest_valid[i]) set_label_fmt(w->lbl_core_highest[i], "%d", cppc.highest[i]);
        else set_label_text(w->lbl_core_highest[i], "N/A");
        if (valid[i]) {
            set_label_fmt(w->lbl_core_co[i], values[i] == 0 ? "%d" : "%+d", values[i]);
        } else {
            set_label_text(w->lbl_core_co[i], "N/A");
        }
        if (i < m->core_fmax_count && m->core_fmax_ghz[i] > 0.0f) {
            set_label_fmt(w->lbl_core_fmax[i], "%.0f", 1000.0 * m->core_fmax_ghz[i]);
            if (m->core_fmax_ghz[i] > fmax) fmax = m->core_fmax_ghz[i];
        } else {
            set_label_text(w->lbl_core_fmax[i], "N/A");
        }
    }
    if (fmax > 0.0f)
        set_label_fmt(w->lbl_config_fmax, "%.0f MHz", 1000.0 * fmax);
    else
        set_label_text(w->lbl_config_fmax, "N/A");
    refresh_pbo_candidates(w);
}

static void on_pbo_refresh(GtkButton *button, gpointer data)
{
    (void)button;
    refresh_pbo(data);
    refresh_pbo_getters(data);
    refresh_cpu_fused(data);
}

static GtkWidget *build_pbo_tab(app_widgets_t *w)
{
    GtkWidget *vbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
    gtk_widget_set_margin_top(vbox, 8);
    gtk_widget_set_margin_start(vbox, 8);
    gtk_widget_set_margin_end(vbox, 8);
    gtk_widget_set_margin_bottom(vbox, 8);

    GtkWidget *top = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 4);
    gtk_box_set_homogeneous(GTK_BOX(top), TRUE);
    gtk_box_append(GTK_BOX(vbox), top);

    GtkWidget *left = make_section_box();
    gtk_box_append(GTK_BOX(left), make_label("Per-core Configuration", "section-title"));
    GtkWidget *g = gtk_grid_new();
    gtk_grid_set_row_spacing(GTK_GRID(g), 2);
    gtk_grid_set_column_spacing(GTK_GRID(g), 8);
    const char *hdr[] = {"Core", "CO", "Fmax (MHz)", "Rank", "Perf"};
    for (int c = 0; c < 5; c++) {
        GtkWidget *header = make_label(hdr[c], "label");
        if (c > 0) gtk_label_set_xalign(GTK_LABEL(header), 1.0f);
        gtk_grid_attach(GTK_GRID(g), header, c, 0, 1, 1);
    }
    for (int i = 0; i < MAX_CORES; i++) {
        char lbl[16];
        snprintf(lbl, sizeof(lbl), "C%d:", i);
        w->lbl_pbo_core[i] = make_label(lbl, "label");
        w->lbl_core_co[i] = make_value("N/A");
        w->lbl_core_fmax[i] = make_value("N/A");
        w->lbl_core_cppc[i] = make_value("N/A");
        w->lbl_core_highest[i] = make_value("N/A");
        gtk_label_set_xalign(GTK_LABEL(w->lbl_core_cppc[i]), 1.0f);
        gtk_label_set_xalign(GTK_LABEL(w->lbl_core_highest[i]), 1.0f);
        gtk_label_set_xalign(GTK_LABEL(w->lbl_core_co[i]), 1.0f);
        gtk_label_set_xalign(GTK_LABEL(w->lbl_core_fmax[i]), 1.0f);
        gtk_grid_attach(GTK_GRID(g), w->lbl_pbo_core[i], 0, i+1, 1, 1);
        gtk_grid_attach(GTK_GRID(g), w->lbl_core_co[i], 1, i+1, 1, 1);
        gtk_grid_attach(GTK_GRID(g), w->lbl_core_fmax[i], 2, i+1, 1, 1);
        gtk_grid_attach(GTK_GRID(g), w->lbl_core_cppc[i], 3, i+1, 1, 1);
        gtk_grid_attach(GTK_GRID(g), w->lbl_core_highest[i], 4, i+1, 1, 1);
    }
    gtk_box_append(GTK_BOX(left), g);
    GtkWidget *legend = make_label("CO — Curve Optimizer. Fmax — configured boost ceiling. Rank / Perf — CPPC priority and highest performance (abstract units).", "label");
    gtk_label_set_wrap(GTK_LABEL(legend), TRUE);
    gtk_box_append(GTK_BOX(left), legend);
    gtk_box_append(GTK_BOX(top), left);

    GtkWidget *right = make_section_box();
    GtkWidget *heading = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 4);
    GtkWidget *heading_label = make_label("PBO Configuration", "section-title");
    gtk_widget_set_hexpand(heading_label, TRUE);
    gtk_widget_set_halign(heading_label, GTK_ALIGN_START);
    gtk_widget_set_valign(heading_label, GTK_ALIGN_CENTER);
    gtk_box_append(GTK_BOX(heading), heading_label);
    GtkWidget *button = gtk_button_new_from_icon_name("view-refresh-symbolic");
    gtk_widget_set_tooltip_text(button, "Refresh configuration");
    gtk_accessible_update_property(GTK_ACCESSIBLE(button),
                                   GTK_ACCESSIBLE_PROPERTY_LABEL,
                                   "Refresh configuration", -1);
    gtk_widget_add_css_class(button, "flat");
    gtk_widget_set_valign(button, GTK_ALIGN_CENTER);
    g_signal_connect(button, "clicked", G_CALLBACK(on_pbo_refresh), w);
    gtk_box_append(GTK_BOX(heading), button);
    gtk_box_append(GTK_BOX(right), heading);
    GtkWidget *config = gtk_grid_new();
    gtk_grid_set_row_spacing(GTK_GRID(config), 2);
    gtk_grid_set_column_spacing(GTK_GRID(config), 8);
    grid_row(config, 0, "PM Fmax (max):", &w->lbl_config_fmax);
    grid_row(config, 1, "PBO Scalar:", &w->lbl_pbo_scalar);
    grid_row(config, 2, "SMU Boost Limit:", &w->lbl_pbo_smu_fmax);
    gtk_label_set_xalign(GTK_LABEL(w->lbl_config_fmax), 1.0f);
    gtk_label_set_xalign(GTK_LABEL(w->lbl_pbo_scalar), 1.0f);
    gtk_label_set_xalign(GTK_LABEL(w->lbl_pbo_smu_fmax), 1.0f);
    gtk_box_append(GTK_BOX(right), config);
    GtkWidget *note = make_label("Read-only snapshot at startup or on request. Live PPT, TDC, EDC and thermal limits remain in CPU.", "label");
    gtk_label_set_wrap(GTK_LABEL(note), TRUE);
    gtk_box_append(GTK_BOX(right), note);
    GtkWidget *curve_box = make_section_box();
    gtk_widget_set_vexpand(curve_box, FALSE);
    gtk_widget_set_valign(curve_box, GTK_ALIGN_START);
    gtk_box_append(GTK_BOX(curve_box), make_label("Curve Shaper", "section-title"));
    GtkWidget *curve_grid = gtk_grid_new();
    gtk_grid_set_column_spacing(GTK_GRID(curve_grid), 8);
    gtk_grid_set_row_spacing(GTK_GRID(curve_grid), 2);
    const char *curve_headers[] = {"Frequency", "Low Temp", "Med Temp", "High Temp"};
    for (int j = 0; j < 4; j++) {
        GtkWidget *header = make_label(curve_headers[j], "label");
        if (j > 0) gtk_label_set_xalign(GTK_LABEL(header), 1.0f);
        gtk_grid_attach(GTK_GRID(curve_grid), header, j, 0, 1, 1);
    }
    const char *tiers[] = {"Minimum", "Low", "Medium", "High", "Maximum"};
    for (int i = 0; i < 5; i++) {
        gtk_grid_attach(GTK_GRID(curve_grid), make_label(tiers[i], "label"), 0, i+1, 1, 1);
        for (int t = 0; t < 3; t++) {
            w->lbl_curve_shaper[i][t] = make_value("N/A");
            gtk_label_set_xalign(GTK_LABEL(w->lbl_curve_shaper[i][t]), 1.0f);
            gtk_grid_attach(GTK_GRID(curve_grid), w->lbl_curve_shaper[i][t], t+1, i+1, 1, 1);
        }
    }
    gtk_box_append(GTK_BOX(curve_box), curve_grid);
    gtk_box_append(GTK_BOX(right), curve_box);
    w->pbo_candidates_box = make_section_box();
    gtk_widget_set_vexpand(w->pbo_candidates_box, FALSE);
    gtk_widget_set_valign(w->pbo_candidates_box, GTK_ALIGN_START);
    gtk_box_append(GTK_BOX(w->pbo_candidates_box), make_label("PBO Candidates (Unverified)", "section-title"));
    GtkWidget *candidate_grid = gtk_grid_new();
    gtk_grid_set_column_spacing(GTK_GRID(candidate_grid), 8);
    grid_row(candidate_grid, 0, "CCD0 ceiling (609):", &w->lbl_pbo_candidate[0]);
    grid_row(candidate_grid, 1, "CCD1 ceiling (610):", &w->lbl_pbo_candidate[1]);
    for (int i = 0; i < 2; i++)
        gtk_label_set_xalign(GTK_LABEL(w->lbl_pbo_candidate[i]), 1.0f);
    gtk_box_append(GTK_BOX(w->pbo_candidates_box), candidate_grid);
    GtkWidget *candidate_note = make_label("PM words: possible CCD boost ceilings. Exact meaning remains under investigation.", "label");
    gtk_label_set_wrap(GTK_LABEL(candidate_note), TRUE);
    gtk_box_append(GTK_BOX(w->pbo_candidates_box), candidate_note);
    gtk_box_append(GTK_BOX(right), w->pbo_candidates_box);
    gtk_widget_set_visible(w->pbo_candidates_box, FALSE);
    gtk_box_append(GTK_BOX(top), right);

    return make_scrollable_page(vbox);
}

/* The channel whose UMC registers are shown: the one hosting the selected
 * module; falls back to the first populated channel (e.g. before SMBIOS
 * data arrives, or when module->channel mapping is unknown). */
static const dram_channel_t *cur_channel(const app_widgets_t *w)
{
    const system_summary_t *s = &w->summary;
    int mi = w->selected_module;
    if (mi >= 0 && mi < s->module_count) {
        int16_t ci = s->modules[mi].channel_idx;
        if (ci >= 0 && ci < s->channel_count && s->channels[ci].present)
            return &s->channels[ci];
    }
    for (int i = 0; i < s->channel_count; i++)
        if (s->channels[i].present)
            return &s->channels[i];
    return NULL;
}

/* N/A-safe setters: unavailable values never render as 0 or empty. */
static void set_u(GtkWidget *l, const dram_channel_t *d, uint32_t v)
{
    char source[160];
    snprintf(source, sizeof(source), "Method: SMN via /sys/kernel/ryzen_smu_drv/smn; UMC offset 0x%08X; dram decoder", d ? (unsigned)d->smn_offset : 0u);
    field_source(l, source);
    if (d) set_label_fmt(l, "%u", v);
    else   set_label_text(l, "N/A");
}
static void set_f(GtkWidget *l, const dram_channel_t *d, float v)
{
    char source[160];
    snprintf(source, sizeof(source), "Method: SMN via /sys/kernel/ryzen_smu_drv/smn; UMC offset 0x%08X; dram decoder", d ? (unsigned)d->smn_offset : 0u);
    field_source(l, source);
    if (d) set_label_fmt(l, "%.0f", v);
    else   set_label_text(l, "N/A");
}
static void set_b(GtkWidget *l, const dram_channel_t *d, bool v)
{
    char source[160];
    snprintf(source, sizeof(source), "Method: SMN via /sys/kernel/ryzen_smu_drv/smn; UMC offset 0x%08X; dram decoder", d ? (unsigned)d->smn_offset : 0u);
    field_source(l, source);
    if (d) set_label_text(l, v ? "Enabled" : "Disabled");
    else   set_label_text(l, "N/A");
}
static void set_s(GtkWidget *l, const dram_channel_t *d, const char *s)
{
    char source[160];
    snprintf(source, sizeof(source), "Method: SMN via /sys/kernel/ryzen_smu_drv/smn; UMC offset 0x%08X; dram decoder", d ? (unsigned)d->smn_offset : 0u);
    field_source(l, source);
    if (d && s && s[0]) set_label_text(l, s);
    else                set_label_text(l, "N/A");
}
static void set_e(GtkWidget *l, bool has, const char *text)
{
    if (has && text && text[0]) set_label_text(l, text);
    else                        set_label_text(l, "N/A");
}

/* ── SPD sub-page (RAM tab second row: Timings | Config/Electrical | SPD) ─
 * Shows the DDR5 SPD of the DIMM selected in the header dropdown, read
 * from the kernel-exposed SPD5118 EEPROMs: static module info on the left,
 * a profile selector (JEDEC base / XMP 3.0 / EXPO) on the right whose grid
 * fully decodes the chosen profile (ps values + nCK at that profile's tCK).
 * Decoding lives in spd_decode.c (provenance: spdr + DDR5SPDEditor — see
 * that file's header). Every unavailable value renders as N/A.          */

static const backend_spd_entry_t *s_spd_cur;  /* entry shown right now    */

static void spd_fill_profile_grid(app_widgets_t *w);

static void grid_clear(GtkWidget *g)
{
    GtkWidget *ch = gtk_widget_get_first_child(g);
    while (ch) {
        GtkWidget *next = gtk_widget_get_next_sibling(ch);
        gtk_grid_remove(GTK_GRID(g), ch);
        ch = next;
    }
}

/* Keep SPD labels single-line: height-for-width wrapping in the nested
 * notebook/scroller can request very tall boxes at narrow measurement widths.
 * The full unabridged value remains available in the tooltip. */
static void spd_compact_label(GtkWidget *label, int min_chars, int natural_chars)
{
    gtk_label_set_wrap(GTK_LABEL(label), FALSE);
    gtk_label_set_single_line_mode(GTK_LABEL(label), TRUE);
    gtk_label_set_ellipsize(GTK_LABEL(label), PANGO_ELLIPSIZE_END);
    gtk_label_set_width_chars(GTK_LABEL(label), min_chars);
    gtk_label_set_max_width_chars(GTK_LABEL(label), natural_chars);
    gtk_widget_set_tooltip_text(label, gtk_label_get_text(GTK_LABEL(label)));
}

static void grid_row_txt(GtkWidget *g, int *r, const char *label, const char *value)
{
    GtkWidget *l = make_label(label, "label");
    GtkWidget *v = make_value(value);
    field_source(v, s_spd_cur ? s_spd_cur->source : "SPD EEPROM via spd5118 sysfs");
    spd_compact_label(l, 15, 15);
    spd_compact_label(v, 1, 28);
    set_label_text(v, value[0] ? value : "N/A");
    gtk_grid_attach(GTK_GRID(g), l, 0, *r, 1, 1);
    gtk_grid_attach(GTK_GRID(g), v, 1, *r, 1, 1);
    (*r)++;
}

/* "16.640 ns (40 nCK)" — nCK via the JESD400-5B-corrected conversion     */
static void fmt_ps(char *o, size_t n, uint32_t ps, uint32_t tck_ps)
{
    if (!ps) { snprintf(o, n, "N/A"); return; }
    if (tck_ps)
        snprintf(o, n, "%u.%03u ns  (%u nCK)", ps / 1000u, ps % 1000u,
                 spd_ps_to_nck(ps, tck_ps));
    else
        snprintf(o, n, "%u.%03u ns", ps / 1000u, ps % 1000u);
}

/* inline-friendly wrapper: fmt_ps(o,...) then o */
static const char *PS(char *o, size_t n, uint32_t ps, uint32_t tck)
{
    fmt_ps(o, n, ps, tck);
    return o;
}

static void fmt_mv(char *o, size_t n, uint16_t mv)
{
    if (!mv) { snprintf(o, n, "N/A"); return; }
    snprintf(o, n, "%u.%03u V", mv / 1000u, mv % 1000u);
}

/* profile code: 0 = JEDEC base, 1..5 = XMP P1..P3/User1..User2,
 * 6..7 = EXPO P1..P2 */
static void spd_profile_slot_label(int code, char *out, size_t n)
{
    if (code >= 6) snprintf(out, n, "EXPO P%d", code - 5);
    else if (code <= 3) snprintf(out, n, "XMP P%d", code);
    else snprintf(out, n, "XMP User %d", code - 3);
}

static void spd_profile_item_name(int code, const spd_info_t *s,
                                  char *out, size_t n)
{
    if (code == 0) {
        snprintf(out, n, "JEDEC base%s",
                 s->timings.has && s->timings.base_data_rate_mt_s
                 ? " timings" : "");
        return;
    }
    const spd_profile_t *p = (code >= 6)
        ? &s->expo.profile[code - 6] : &s->xmp.profile[code - 1];
    char slot[24];
    spd_profile_slot_label(code, slot, sizeof(slot));
    if (p->has_name && p->data_rate_mt_s)
        snprintf(out, n, "%s — %s (%u MT/s)", slot, p->name,
                 p->data_rate_mt_s);
    else if (p->data_rate_mt_s)
        snprintf(out, n, "%s — %u MT/s", slot, p->data_rate_mt_s);
    else
        snprintf(out, n, "%s", slot);
}

static void spd_populate_profiles(app_widgets_t *w, const spd_info_t *s)
{
    int prev_code = (w->spd_prof_sel >= 0 && w->spd_prof_sel < w->spd_prof_n)
                  ? w->spd_prof_map[w->spd_prof_sel] : 0;
    w->spd_prof_n = 0;
    int map[8];
    if (s->timings.has) map[w->spd_prof_n++] = 0;
    for (int i = 0; i < 5; i++)
        if (s->xmp.present && s->xmp.profile[i].present && w->spd_prof_n < 8)
            map[w->spd_prof_n++] = 1 + i;
    for (int i = 0; i < 2; i++)
        if (s->expo.present && s->expo.profile[i].present && w->spd_prof_n < 8)
            map[w->spd_prof_n++] = 6 + i;

    GtkStringList *model = GTK_STRING_LIST(
        gtk_drop_down_get_model(GTK_DROP_DOWN(w->combo_spd_profile)));
    guint old = g_list_model_get_n_items(G_LIST_MODEL(model));
    for (guint i = old; i > 0; i--) gtk_string_list_remove(model, i - 1);

    int keep = 0;
    char item[96];
    for (int i = 0; i < w->spd_prof_n; i++) {
        w->spd_prof_map[i] = map[i];
        spd_profile_item_name(map[i], s, item, sizeof(item));
        gtk_string_list_append(model, item);
        if (map[i] == prev_code) keep = i;
    }
    w->spd_prof_sel = keep;
    gtk_drop_down_set_selected(GTK_DROP_DOWN(w->combo_spd_profile),
                               (guint)keep);
}

static void spd_fill_profile_grid(app_widgets_t *w)
{
    GtkWidget *g = w->grid_spd_prof;
    grid_clear(g);
    int r = 0;
    if (!s_spd_cur || !s_spd_cur->decode_ok ||
        w->spd_prof_sel < 0 || w->spd_prof_sel >= w->spd_prof_n) {
        grid_row_txt(g, &r, "Profile", "");
        return;
    }
    const spd_info_t *s = &s_spd_cur->info;
    char buf[256], buf2[96];
    int code = w->spd_prof_map[w->spd_prof_sel];

    if (code == 0) {
        const spd_base_timings_t *t = &s->timings;
        uint32_t tck = t->tckavg_min_ps;
        grid_row_txt(g, &r, "Base speed",
                     t->base_data_rate_mt_s
                     ? (snprintf(buf, sizeof(buf), "%u MT/s (tCKmin %u ps)",
                                 t->base_data_rate_mt_s, t->tckavg_min_ps), buf)
                     : "N/A");
        snprintf(buf, sizeof(buf), "%u – %u ps", t->tckavg_min_ps, t->tckavg_max_ps);
        grid_row_txt(g, &r, "tCK range", buf);
        grid_row_txt(g, &r, "CL set",
                     t->cl_min ? (snprintf(buf, sizeof(buf), "%u – %u (even)",
                                           t->cl_min, t->cl_max), buf) : "N/A");
        grid_row_txt(g, &r, "tAA", PS(buf,  sizeof(buf),  t->taa_ps,  tck));
        grid_row_txt(g, &r, "tRCD", PS(buf,  sizeof(buf),  t->trcd_ps, tck));
        grid_row_txt(g, &r, "tRP", PS(buf,  sizeof(buf),  t->trp_ps,  tck));
        grid_row_txt(g, &r, "tRAS", PS(buf,  sizeof(buf),  t->tras_ps, tck));
        grid_row_txt(g, &r, "tRC", PS(buf,  sizeof(buf),  t->trc_ps,  tck));
        grid_row_txt(g, &r, "tWR", PS(buf,  sizeof(buf),  t->twr_ps,  tck));
        grid_row_txt(g, &r, "tRFC1", PS(buf, sizeof(buf),  t->trfc1_ps, tck));
        grid_row_txt(g, &r, "tRFC2", PS(buf, sizeof(buf),  t->trfc2_ps, tck));
        grid_row_txt(g, &r, "tRFCsb", PS(buf,sizeof(buf),  t->trfcsb_ps, tck));
        if (t->trfc1_dlr_ps) {
            snprintf(buf, sizeof(buf), "%u / %u / %u ns",
                     t->trfc1_dlr_ps / 1000u, t->trfc2_dlr_ps / 1000u,
                     t->trfcsb_dlr_ps / 1000u);
            grid_row_txt(g, &r, "tRFC dLR", buf);
        }
        return;
    }

    int is_expo = code >= 6;
    const spd_profile_t *p = is_expo ? &s->expo.profile[code - 6]
                                     : &s->xmp.profile[code - 1];
    uint32_t tck = p->tck_ps;

    if (p->has_name) grid_row_txt(g, &r, "Name", p->name);
    snprintf(buf, sizeof(buf), "%u%s (tCK %u ps)", p->data_rate_mt_s,
             p->data_rate_mt_s ? " MT/s" : "", p->tck_ps);
    grid_row_txt(g, &r, "Speed", p->data_rate_mt_s ? buf : "");
    if (p->has_cl) {
        snprintf(buf, sizeof(buf), "%u%s", p->cl,
                 p->cl_mask ? (p->cl_in_mask ? "  (in CL set)" : "  (not in CL set!)")
                            : "  (derived from tAA/tCK)");
        grid_row_txt(g, &r, "CAS latency", buf);
    } else {
        grid_row_txt(g, &r, "CAS latency", "");
    }
    grid_row_txt(g, &r, "tAA", PS(buf, sizeof(buf), p->taa_ps,  tck));
    grid_row_txt(g, &r, "tRCD", PS(buf, sizeof(buf), p->trcd_ps, tck));
    grid_row_txt(g, &r, "tRP", PS(buf, sizeof(buf), p->trp_ps,  tck));
    grid_row_txt(g, &r, "tRAS", PS(buf, sizeof(buf), p->tras_ps, tck));
    grid_row_txt(g, &r, "tRC", PS(buf, sizeof(buf), p->trc_ps,  tck));
    grid_row_txt(g, &r, "tWR", PS(buf, sizeof(buf), p->twr_ps,  tck));
    {
        const char *rfc_lbl[3] = { "tRFC1", "tRFC2", "tRFCsb" };
        const uint32_t rfc_val[3] = { p->trfc1_ns, p->trfc2_ns, p->trfcsb_ns };
        for (int i = 0; i < 3; i++) {
            if (!rfc_val[i]) continue;
            snprintf(buf, sizeof(buf), "%u ns  (%u nCK)", rfc_val[i],
                     spd_ps_to_nck(rfc_val[i] * 1000u, tck));
            grid_row_txt(g, &r, rfc_lbl[i], buf);
        }
    }
    if (p->cl_mask) {
        snprintf(buf, sizeof(buf), "%u – %u (even)", p->cl_min, p->cl_max);
        grid_row_txt(g, &r, "CL set", buf);
    }
    fmt_mv(buf,  sizeof(buf),  p->vdd_mv);
    fmt_mv(buf2, sizeof(buf2), p->vddq_mv);
    snprintf(buf + strlen(buf), sizeof(buf) - strlen(buf), " / %s", buf2);
    {
        char b3[96]; fmt_mv(b3, sizeof(b3), p->vpp_mv);
        snprintf(buf + strlen(buf), sizeof(buf) - strlen(buf), " / %s", b3);
    }
    grid_row_txt(g, &r, "VDD/VDDQ/VPP", buf);
    if (p->has_vmemctrl) { fmt_mv(buf, sizeof(buf), p->vmemctrl_mv);
                           grid_row_txt(g, &r, "VMemCtrl", buf); }
    if (!is_expo) {
        grid_row_txt(g, &r, "Command rate",
                     p->has_command_rate ? p->command_rate : "");
        snprintf(buf, sizeof(buf), "%s / %s",
                 p->has_dm_boost ? (p->dm_boost ? "on" : "off") : "N/A",
                 p->has_rtmc     ? (p->rtmc     ? "on" : "off") : "N/A");
        grid_row_txt(g, &r, "DM Boost/RTMC", buf);
        if (p->has_lower_limits &&
            (p->trrd_l_ll | p->tccd_l_ll | p->tccd_l_wr_ll | p->tccd_l_wr2_ll |
             p->tccd_l_wtr_ll | p->tccd_s_wtr_ll | p->trtp_ll | p->tfaw_ll)) {
            snprintf(buf, sizeof(buf), "%u/%u/%u/%u/%u/%u/%u/%u nCK",
                     p->trrd_l_ll, p->tccd_l_ll, p->tccd_l_wr_ll,
                     p->tccd_l_wr2_ll, p->tccd_l_wtr_ll, p->tccd_s_wtr_ll,
                     p->trtp_ll, p->tfaw_ll);
            grid_row_txt(g, &r, "LCLK min RRD_L/CCD_L/CCD_L_WR/CCD_L_WR2/"
                               "CCD_L_WTR/CCD_S_WTR/RTP/FAW", buf);
        }
        grid_row_txt(g, &r, "Profile CRC", p->crc_valid ? "OK" : "BAD");
    } else if (s->expo.block_crc.has) {
        grid_row_txt(g, &r, "EXPO block CRC",
                     s->expo.block_crc.matches ? "OK" : "BAD");
    }
}

static void spd_on_profile_changed(GtkDropDown *dd, GParamSpec *pspec,
                                   gpointer user_data)
{
    (void)pspec;
    app_widgets_t *w = user_data;
    int sel = (int)gtk_drop_down_get_selected(dd);
    if (sel == w->spd_prof_sel) return;
    w->spd_prof_sel = sel;
    spd_fill_profile_grid(w);
}

static GtkWidget *build_spd_content(app_widgets_t *w)
{
    GtkWidget *vbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);
    gtk_widget_add_css_class(vbox, "compact");
    gtk_widget_set_margin_top(vbox, 4);
    gtk_widget_set_margin_start(vbox, 4);
    gtk_widget_set_margin_end(vbox, 4);
    gtk_widget_set_margin_bottom(vbox, 4);
    gtk_widget_set_hexpand(vbox, TRUE);

    w->lbl_spd_note = make_label("", "footer-muted");
    gtk_widget_set_hexpand(w->lbl_spd_note, TRUE);
    spd_compact_label(w->lbl_spd_note, 1, 70);
    gtk_box_append(GTK_BOX(vbox), w->lbl_spd_note);

    GtkWidget *top = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 3);
    gtk_widget_set_hexpand(top, TRUE);

    /* Keep the split independent of the selected profile. */
    gtk_box_set_homogeneous(GTK_BOX(top), TRUE);

    /* Left: static module info */
    GtkWidget *mod_box = make_section_box();
    gtk_widget_set_hexpand(mod_box, TRUE);
    {
        gtk_box_append(GTK_BOX(mod_box), make_label("Module", "section-title"));
        GtkWidget *g = gtk_grid_new();
        gtk_grid_set_row_spacing(GTK_GRID(g), 2);
        gtk_grid_set_column_spacing(GTK_GRID(g), 8);
        int r = 0;
        grid_row(g, r++, "Manufacturer:", &w->lbl_spd_man);
        grid_row(g, r++, "DRAM:",          &w->lbl_spd_dram);
        grid_row(g, r++, "Part:",          &w->lbl_spd_part);
        grid_row(g, r++, "Serial:",        &w->lbl_spd_serial);
        grid_row(g, r++, "Date:",          &w->lbl_spd_date);
        grid_row(g, r++, "Rev / step:",    &w->lbl_spd_rev);
        grid_row(g, r++, "Geometry:",      &w->lbl_spd_geom);
        grid_row(g, r++, "Organization:",  &w->lbl_spd_org);
        grid_row(g, r++, "Capacity:",      &w->lbl_spd_caps);
        grid_row(g, r++, "Base voltages:", &w->lbl_spd_volt);
        grid_row(g, r++, "Physical:",      &w->lbl_spd_phys);
        grid_row(g, r++, "Rank1 mirror:",  &w->lbl_spd_mirror);
        grid_row(g, r++, "Base CRC:",      &w->lbl_spd_crc);
        /* Long SPD descriptions must not force either pane wider. */
        for (int i = 0; i < r; i++) {
            GtkWidget *value = gtk_grid_get_child_at(GTK_GRID(g), 1, i);
            spd_compact_label(value, 1, 28);
        }
        gtk_box_append(GTK_BOX(mod_box), g);
    }
    gtk_box_append(GTK_BOX(top), mod_box);

    /* Right: profile selector + full decode of the selected profile */
    GtkWidget *prof_box = make_section_box();
    gtk_widget_set_hexpand(prof_box, TRUE);
    {
        gtk_box_append(GTK_BOX(prof_box),
                       make_label("Profiles (JEDEC / XMP 3.0 / EXPO)",
                                  "section-title"));
        w->combo_spd_profile = gtk_drop_down_new(
            G_LIST_MODEL(gtk_string_list_new(NULL)), NULL);
        gtk_widget_set_hexpand(w->combo_spd_profile, TRUE);
        g_signal_connect(w->combo_spd_profile, "notify::selected",
                         G_CALLBACK(spd_on_profile_changed), w);
        gtk_box_append(GTK_BOX(prof_box), w->combo_spd_profile);

        GtkWidget *g = gtk_grid_new();
        gtk_grid_set_row_spacing(GTK_GRID(g), 2);
        gtk_grid_set_column_spacing(GTK_GRID(g), 8);
        gtk_widget_set_margin_top(g, 4);
        w->grid_spd_prof = g;
        gtk_box_append(GTK_BOX(prof_box), g);
    }
    gtk_box_append(GTK_BOX(top), prof_box);
    gtk_box_append(GTK_BOX(vbox), top);

    return vbox;
}

/* Fill the static module-info labels (entry NULL → N/A). */
static void spd_update_labels(app_widgets_t *w, const backend_spd_entry_t *e)
{
    char buf[600];

    static int prev_module = -1;
    static gboolean prev_debug;
    if (e == s_spd_cur && w->selected_module == prev_module && prev_debug == developer_enabled)
        return;                     /* static data — nothing to redo */
    s_spd_cur = e;
    prev_module = w->selected_module;
    prev_debug = developer_enabled;

    if (!e || !e->decode_ok) {
        const char *err = (e && e->info.error[0])
                        ? e->info.error
                        : "No SPD for this DIMM — no readable SPD EEPROM (spd5118) found for it";
        set_label_text(w->lbl_spd_note, err);
        GtkWidget *labels[] = {
            w->lbl_spd_crc, w->lbl_spd_man, w->lbl_spd_dram, w->lbl_spd_part,
            w->lbl_spd_serial, w->lbl_spd_date, w->lbl_spd_rev,
            w->lbl_spd_geom, w->lbl_spd_org, w->lbl_spd_caps, w->lbl_spd_volt,
            w->lbl_spd_phys, w->lbl_spd_mirror,
        };
        for (size_t i = 0; i < sizeof(labels)/sizeof(labels[0]); i++)
            set_label_text(labels[i], "N/A");
        w->spd_prof_n = 0;
        GtkStringList *model = GTK_STRING_LIST(
            gtk_drop_down_get_model(GTK_DROP_DOWN(w->combo_spd_profile)));
        guint old = g_list_model_get_n_items(G_LIST_MODEL(model));
        for (guint i = old; i > 0; i--) gtk_string_list_remove(model, i - 1);
        spd_fill_profile_grid(w);
        return;
    }
    const spd_info_t *s = &e->info;
    GtkWidget *spd_labels[] = {w->lbl_spd_note, w->lbl_spd_crc, w->lbl_spd_man, w->lbl_spd_dram, w->lbl_spd_part, w->lbl_spd_serial, w->lbl_spd_date, w->lbl_spd_rev, w->lbl_spd_geom, w->lbl_spd_org, w->lbl_spd_caps, w->lbl_spd_volt, w->lbl_spd_phys, w->lbl_spd_mirror};
    for (size_t i = 0; i < G_N_ELEMENTS(spd_labels); i++) field_source(spd_labels[i], e->source);

    /* Use the same physical slot label as the DIMM selector. */
    const char *slot = e->slot_label;
    int mi = w->selected_module;
    if (mi >= 0 && mi < w->summary.module_count &&
        w->summary.modules[mi].slot_label[0])
        slot = w->summary.modules[mi].slot_label;
    snprintf(buf, sizeof(buf), "SPD of module %s — %s (%d bytes)",
             slot[0] ? slot : "?", e->source, e->image_len);
    set_label_text(w->lbl_spd_note, buf);

    if (s->base_crc.has)
        set_label_fmt(w->lbl_spd_crc, "%s (0x%04X / 0x%04X)",
                      s->base_crc.matches ? "OK" : "BAD",
                      s->base_crc.computed, s->base_crc.stored);
    else
        set_label_text(w->lbl_spd_crc, "N/A");

    if (s->manufacturing.has) {
        if (s->manufacturing.module_mfr[0])
            set_label_text(w->lbl_spd_man, s->manufacturing.module_mfr);
        else
            set_label_fmt(w->lbl_spd_man, "JEP-106 bank %u code 0x%02X",
                          s->manufacturing.module_mfr_bank,
                          s->manufacturing.module_mfr_code);
        if (s->manufacturing.dram_mfr[0])
            set_label_fmt(w->lbl_spd_dram, "%s (step 0x%02X)",
                          s->manufacturing.dram_mfr, s->manufacturing.dram_stepping);
        else
            set_label_fmt(w->lbl_spd_dram, "JEP-106 bank %u code 0x%02X",
                          s->manufacturing.dram_mfr_bank,
                          s->manufacturing.dram_mfr_code);
        set_e(w->lbl_spd_part, s->manufacturing.part_number[0] != '\0',
              s->manufacturing.part_number);
        set_label_fmt(w->lbl_spd_serial, "%08X", s->manufacturing.serial);
        set_label_fmt(w->lbl_spd_date, "week %u of %u",
                      s->manufacturing.week, s->manufacturing.year);
        set_label_fmt(w->lbl_spd_rev, "0x%02X / 0x%02X",
                      s->manufacturing.revision_code,
                      s->manufacturing.dram_stepping);
    } else {
        set_label_text(w->lbl_spd_man, "N/A");
        set_label_text(w->lbl_spd_dram, "N/A");
        set_label_text(w->lbl_spd_part, "N/A");
        set_label_text(w->lbl_spd_serial, "N/A");
        set_label_text(w->lbl_spd_date, "N/A");
        set_label_text(w->lbl_spd_rev, "N/A");
    }

    if (s->identity.has) {
        const spd_identity_t *id = &s->identity;
        set_label_fmt(w->lbl_spd_geom, "x%u, %u Gb/die %s, %uR x %u ch, %u+%u bit bus",
                      id->io_width_bits, id->density_per_die_gb,
                      id->package_type_str, id->package_ranks_per_channel,
                      id->channels_per_dimm, id->primary_bus_width_bits,
                      id->ecc_width_bits);
        set_label_fmt(w->lbl_spd_org, "%s%s, R%u C%u, %u BG x %u banks, SPD rev %X.%X",
                      id->module_type_str, id->hybrid ? " (hybrid)" : "",
                      id->row_address_bits, id->column_address_bits,
                      id->bank_groups, id->banks_per_bank_group,
                      id->spd_rev_major, id->spd_rev_minor);
        if (id->has_capacity)
            set_label_fmt(w->lbl_spd_caps, "%.0f GB",
                          (double)id->capacity_bytes / 1e9);
        else
            set_label_text(w->lbl_spd_caps, "N/A");
        if (id->has_voltages)
            set_label_fmt(w->lbl_spd_volt, "%u.%03u / %u.%03u / %u.%03u V",
                          id->vdd_nominal_mv / 1000,  id->vdd_nominal_mv % 1000,
                          id->vddq_nominal_mv / 1000, id->vddq_nominal_mv % 1000,
                          id->vpp_nominal_mv / 1000,  id->vpp_nominal_mv % 1000);
        else
            set_label_text(w->lbl_spd_volt, "N/A");
    } else {
        set_label_text(w->lbl_spd_geom, "N/A");
        set_label_text(w->lbl_spd_org, "N/A");
        set_label_text(w->lbl_spd_caps, "N/A");
        set_label_text(w->lbl_spd_volt, "N/A");
    }

    if (s->module.has) {
        set_label_fmt(w->lbl_spd_phys, "%u mm, card %s",
                      s->module.nominal_height_mm, s->module.raw_card);
        set_label_text(w->lbl_spd_mirror,
                       s->module.rank1_address_mirrored ? "Yes" : "No");
    } else if (s->module.not_decoded_reason[0]) {
        set_label_text(w->lbl_spd_phys, s->module.not_decoded_reason);
        set_label_text(w->lbl_spd_mirror, "N/A");
    } else {
        set_label_text(w->lbl_spd_phys, "N/A");
        set_label_text(w->lbl_spd_mirror, "N/A");
    }

    spd_populate_profiles(w, s);
    spd_fill_profile_grid(w);
}

/* Compare ignoring surrounding whitespace and case. */
static bool part_eq(const char *a, const char *b)
{
    char ta[STR_LEN], tb[STR_LEN];
    size_t la = strlen(a), lb = strlen(b);
    while (la && (a[la-1] == ' ' || a[la-1] == '\t')) la--;
    while (lb && (b[lb-1] == ' ' || b[lb-1] == '\t')) lb--;
    if (la >= sizeof(ta) || lb >= sizeof(tb)) return false;
    memcpy(ta, a, la); ta[la] = '\0';
    memcpy(tb, b, lb); tb[lb] = '\0';
    return la && lb && strcasecmp(ta, tb) == 0;
}

/* Show the SPD of the currently selected DIMM. Pairing: serial (backend,
 * decimal or hex) first; otherwise same-kit entries are matched by order —
 * SPD hub addresses follow physical DIMM order, modules by slot label. */
static void spd_update_for_module(app_widgets_t *w)
{
    int n = backend_spd_load();
    int mi = w->selected_module;
    if (mi < 0 || mi >= w->summary.module_count) {
        spd_update_labels(w, NULL);
        return;
    }
    const memory_module_t *m = &w->summary.modules[mi];

    for (int i = 0; i < n; i++) {
        const backend_spd_entry_t *e = backend_spd_get(i);
        if (e && e->module_idx == mi) { spd_update_labels(w, e); return; }
    }

    int spd_idx[MAX_MODULES], spd_n = 0;
    int mod_idx[MAX_MODULES], mod_n = 0;
    for (int i = 0; i < n; i++) {
        const backend_spd_entry_t *e = backend_spd_get(i);
        if (e && e->decode_ok && e->module_idx < 0 &&
            part_eq(m->part_number, e->info.manufacturing.part_number))
            spd_idx[spd_n++] = i;
    }
    for (int i = 0; i < w->summary.module_count; i++) {
        const memory_module_t *mm = &w->summary.modules[i];
        bool taken = false;
        for (int k = 0; k < n; k++) {
            const backend_spd_entry_t *e = backend_spd_get(k);
            if (e && e->module_idx == i) { taken = true; break; }
        }
        if (!taken && part_eq(m->part_number, mm->part_number))
            mod_idx[mod_n++] = i;
    }
    if (spd_n == 0 || spd_n != mod_n) {
        spd_update_labels(w, NULL);
        return;
    }
    for (int i = 0; i < mod_n; i++)            /* modules by slot label */
        for (int j = i + 1; j < mod_n; j++)
            if (strcmp(w->summary.modules[mod_idx[j]].slot_label,
                       w->summary.modules[mod_idx[i]].slot_label) < 0) {
                int t = mod_idx[i]; mod_idx[i] = mod_idx[j]; mod_idx[j] = t;
            }
    for (int i = 0; i < spd_n; i++)            /* SPD by bus+address */
        for (int j = i + 1; j < spd_n; j++) {
            int bi, ai, bj, aj;
            sscanf(backend_spd_get(spd_idx[i])->source,
                   "/sys/bus/i2c/devices/%d-%x", &bi, &ai);
            sscanf(backend_spd_get(spd_idx[j])->source,
                   "/sys/bus/i2c/devices/%d-%x", &bj, &aj);
            if (bj < bi || (bj == bi && aj < ai)) {
                int t = spd_idx[i]; spd_idx[i] = spd_idx[j]; spd_idx[j] = t;
            }
        }
    for (int i = 0; i < mod_n; i++)
        if (mod_idx[i] == mi) {
            spd_update_labels(w, backend_spd_get(spd_idx[i]));
            return;
        }
    spd_update_labels(w, NULL);
}

/* ── Refresh data → UI ──────────────────────────────────────────────── */

/* Adapter for the existing decoder's trusted/unverified metric pair. */
static void set_legacy_value(GtkWidget *label, float value, float legacy,
                             int precision, const char *unit, const char *missing,
                             const pm_layout_t *layout, pm_metric_id_t metric)
{
    gboolean uncertain = value <= 0 && legacy > 0;
    char *source = (uncertain || developer_enabled) ? telemetry_pm_provenance(layout, metric, FALSE, uncertain) : NULL;
    char *formatted = g_strdup_printf("%.*f%s", precision,
                                       (double)(uncertain ? legacy : value), unit);
    telemetry_field_update((telemetry_field_t){label, missing},
        (telemetry_value_t){formatted, value > 0 || uncertain,
            uncertain ? PM_CANDIDATE : PM_CONFIRMED, source,
            uncertain ? "Legacy or candidate interpretation; not independently verified." : "Decoder-selected trusted value."});
    g_free(formatted);
    g_free(source);
}

static void pm_number(GtkWidget *label, double value, gboolean valid,
                      const char *format, const pm_layout_t *layout, pm_metric_id_t metric)
{
    char *source = developer_enabled && valid ?
        telemetry_pm_provenance(layout, metric, FALSE, FALSE) : NULL;
    telemetry_field_number((telemetry_field_t){label, "N/A"}, value, valid,
                           format, PM_CONFIRMED, source, NULL);
    g_free(source);
}

static void refresh_ui(app_widgets_t *w)
{
    backend_read_summary(&w->summary);
    const system_summary_t *s = &w->summary;
    const smu_metrics_t *m = &s->metrics;
    const smu_metrics_t *uv = &s->unverified;
    const char *pm_hex = strstr(s->cpu.pm_table_version, "0x");
    const pm_layout_t *layout = pm_hex ? pm_layout_lookup((uint32_t)strtoul(pm_hex, NULL, 16)) : NULL;

    const dram_channel_t *d = cur_channel(w);
    if (d) {
        int mi = w->selected_module;
        if (mi >= 0 && mi < s->module_count && s->modules[mi].channel_idx >= 0)
            set_label_fmt(w->lbl_channel_note, "%s — UMC registers of the channel holding module %s",
                          d->label, s->modules[mi].slot_label);
        else
            set_label_fmt(w->lbl_channel_note, "%s — SMN offset 0x%06X",
                          d->label, d->smn_offset);
    } else {
        set_label_text(w->lbl_channel_note, "No populated memory channel detected");
    }

    /* Header */
    set_label_text(w->lbl_cpu_name, s->cpu.processor_name[0] ? s->cpu.processor_name : s->cpu.name);
    unsigned int pm_version = 0;
    bool pm_known = sscanf(s->cpu.pm_table_version, "PM table 0x%x", &pm_version) == 1;
    set_label_fmt(w->lbl_codename, "%s  ·  SMU %s  ·  %s%s",
                  s->cpu.codename, s->cpu.smu_version, s->cpu.pm_table_version,
                  pm_known ? (pm_layout_lookup(pm_version) ? "" : " (unsupported table)") :
                             " (PM table unavailable)");
    set_label_text(w->lbl_board_info, s->board.display_line);

    /* Module dropdown — populate once */
    if (s->module_count > 0 && !w->modules_populated) {
        GtkStringList *model = GTK_STRING_LIST(gtk_drop_down_get_model(GTK_DROP_DOWN(w->combo_modules)));
        /* Remove placeholder */
        guint n = g_list_model_get_n_items(G_LIST_MODEL(model));
        for (guint i = n; i > 0; i--)
            gtk_string_list_remove(model, i - 1);
        for (int i = 0; i < s->module_count; i++)
            gtk_string_list_append(model, s->modules[i].slot_display);
        gtk_drop_down_set_selected(GTK_DROP_DOWN(w->combo_modules), 0);
        w->selected_module = 0;
        w->modules_populated = 1;
    }

    int mi = w->selected_module;

    /* DIMM speeds */
    if (s->memory.frequency > 0.0f)
        set_label_fmt(w->lbl_speed, "%.0f MT/s", s->memory.frequency);
    else
        set_label_text(w->lbl_speed, "—");
    set_legacy_value(w->lbl_mclk, m->mclk_mhz, uv->mclk_mhz, 0, " MHz", "N/A", layout, PM_M_MCLK);
    pm_number(w->lbl_fclk, m->fclk_mhz, m->fclk_mhz > 0, "%.0f MHz", layout, PM_M_FCLK);
    set_legacy_value(w->lbl_uclk, m->uclk_mhz, uv->uclk_mhz, 0, " MHz", "N/A", layout, PM_M_UCLK);
    set_label_fmt(w->lbl_bclk, "%.1f MHz", m->bclk_mhz);
    const dram_channel_t *timing = d && d->has_timings ? d : NULL;
    set_label_text(w->lbl_gdm, timing ? (d->t.gdm_enabled ? "True" : "False") : "N/A");
    set_label_text(w->lbl_powerdown, timing ? (d->t.power_down_enabled ? "True" : "False") : "N/A");

    /* SPD temp */
    if (mi >= 0 && mi < m->spd_temps_count)
        set_label_fmt(w->lbl_spd_temp, "%.1f °C", m->spd_temps_c[mi]);
    else
        set_label_text(w->lbl_spd_temp, "—");

    /* DIMM info */
    if (mi >= 0 && mi < s->module_count) {
        const memory_module_t *mod = &s->modules[mi];
        set_label_text(w->lbl_capacity, mod->capacity_display);
        set_label_text(w->lbl_manufacturer, mod->manufacturer[0] ? mod->manufacturer : "—");
        set_label_text(w->lbl_part_number, mod->part_number[0] ? mod->part_number : "—");
        set_label_text(w->lbl_serial_number, mod->serial_number[0] ? mod->serial_number : "—");
        const char *rank_str = mod->rank == RANK_QR ? "QR" : mod->rank == RANK_DR ? "DR" : "SR";
        set_label_text(w->lbl_rank, rank_str);
        if (mod->channel_idx >= 0 && mod->channel_idx < s->channel_count &&
            s->channels[mod->channel_idx].present)
            set_label_text(w->lbl_dimm_channel, s->channels[mod->channel_idx].label);
        else
            set_label_text(w->lbl_dimm_channel, "N/A");
    }
    set_s(w->lbl_cmd2t, timing, d ? d->t.cmd2t : NULL);

/* Helper: show voltage or "—" if unavailable (0) */
#define SET_VOLT(lbl, val) \
    ((val) > 0 ? set_label_fmt((lbl), "%.4fV", (val)) : set_label_text((lbl), "—"))

    /* Voltages */
    set_legacy_value(w->lbl_vsoc, m->vsoc, uv->vsoc, 4, "V", "—", layout, PM_M_VSOC);
    set_legacy_value(w->lbl_vddp, m->vddp, uv->vddp, 4, "V", "—", layout, PM_M_VDDP);
    set_legacy_value(w->lbl_vddg_ccd, m->vddg_ccd, uv->vddg_ccd, 4, "V", "—", layout, PM_M_VDDG_CCD);
    set_legacy_value(w->lbl_vddg_iod, m->vddg_iod, uv->vddg_iod, 4, "V", "—", layout, PM_M_VDDG_IOD);
    set_legacy_value(w->lbl_vdd_misc, m->vdd_misc, 0, 4, "V", "—", layout, PM_M_VDD_MISC);
    telemetry_field_number((telemetry_field_t){w->lbl_mem_vdd, "—"}, m->mem_vdd, m->mem_vdd > 0, "%.4fV", PM_CONFIRMED, "Method: sysfs /sys/kernel/aod_voltages/mem_vddio", "Millivolts converted to volts.");
    telemetry_field_number((telemetry_field_t){w->lbl_mem_vddq, "—"}, m->mem_vddq, m->mem_vddq > 0, "%.4fV", PM_CONFIRMED, "Method: sysfs /sys/kernel/aod_voltages/mem_vddq", "Millivolts converted to volts.");
    telemetry_field_number((telemetry_field_t){w->lbl_cpu_vddio, "—"}, m->cpu_vddio, m->cpu_vddio > 0, "%.4fV", PM_CONFIRMED, "Method: sysfs /sys/kernel/aod_voltages/cpu_vddio", "Millivolts converted to volts.");
    telemetry_field_number((telemetry_field_t){w->lbl_mem_vpp, "—"}, m->mem_vpp, m->mem_vpp > 0, "%.4fV", PM_CONFIRMED, "Method: sysfs /sys/kernel/aod_voltages/mem_vpp", "Millivolts converted to volts.");
    set_legacy_value(w->lbl_vcore, m->vcore, uv->vcore, 4, "V", "—", layout, PM_M_VCORE);
    set_legacy_value(w->lbl_ppt, m->ppt_w, uv->ppt_w, 1, "W", "N/A", layout, PM_M_PPT_CURRENT);

    /* Primary timings (selected UMC channel) */
    set_u(w->lbl_tcl, timing, d ? d->t.tcl : 0);
    set_u(w->lbl_trcd_rd, timing, d ? d->t.trcd_rd : 0);
    set_u(w->lbl_trcd_wr, timing, d ? d->t.trcd_wr : 0);
    set_u(w->lbl_trp, timing, d ? d->t.trp : 0);
    set_u(w->lbl_tras, timing, d ? d->t.tras : 0);
    set_u(w->lbl_trc, timing, d ? d->t.trc : 0);
    set_u(w->lbl_trrds, timing, d ? d->t.trrds : 0);
    set_u(w->lbl_trrdl, timing, d ? d->t.trrdl : 0);
    set_u(w->lbl_tfaw, timing, d ? d->t.tfaw : 0);
    set_u(w->lbl_twr, timing, d ? d->t.twr : 0);
    set_u(w->lbl_tcwl, timing, d ? d->t.tcwl : 0);
    if (timing && d->is_ddr5 && d->has_config && d->t.rfc2 && d->refresh_mode[0] &&
        strcmp(d->refresh_mode, "NORMAL") != 0)
        set_label_fmt(w->lbl_trfc_ns, "%.0f  (tRFC2: %.0f)",
                      (double)d->t.trfc_ns, (double)d->t.trfc2_ns);
    else
        set_f(w->lbl_trfc_ns, timing, d ? d->t.trfc_ns : 0);
    set_u(w->lbl_rfc, timing, d ? d->t.rfc : 0);
    set_u(w->lbl_rfc2, timing, d ? d->t.rfc2 : 0);
    set_u(w->lbl_rfcsb, (timing && d->is_ddr5) ? timing : NULL, d ? d->t.rfcsb : 0);

    /* Secondary timings */
    set_u(w->lbl_rtp, timing, d ? d->t.rtp : 0);
    set_u(w->lbl_wtrs, timing, d ? d->t.wtrs : 0);
    set_u(w->lbl_wtrl, timing, d ? d->t.wtrl : 0);
    set_u(w->lbl_rdwr, timing, d ? d->t.rdwr : 0);
    set_u(w->lbl_wrrd, timing, d ? d->t.wrrd : 0);
    set_u(w->lbl_rdrd_sc, timing, d ? d->t.rdrd_sc : 0);
    set_u(w->lbl_rdrd_sd, timing, d ? d->t.rdrd_sd : 0);
    set_u(w->lbl_rdrd_dd, timing, d ? d->t.rdrd_dd : 0);
    set_u(w->lbl_wrwr_sc, timing, d ? d->t.wrwr_sc : 0);
    set_u(w->lbl_wrwr_sd, timing, d ? d->t.wrwr_sd : 0);
    set_u(w->lbl_wrwr_dd, timing, d ? d->t.wrwr_dd : 0);
    set_u(w->lbl_refi, timing, d ? d->t.refi : 0);
    set_f(w->lbl_trefi_ns, timing, d ? d->t.trefi_ns : 0);
    set_u(w->lbl_wrpre, timing, d ? d->t.wrpre : 0);
    set_u(w->lbl_rdpre, timing, d ? d->t.rdpre : 0);

    /* Tertiary timings */
    set_u(w->lbl_rdrd_scl, timing, d ? d->t.rdrd_scl : 0);
    set_u(w->lbl_wrwr_scl, timing, d ? d->t.wrwr_scl : 0);
    set_u(w->lbl_cke, timing, d ? d->t.cke : 0);
    set_u(w->lbl_xp, timing, d ? d->t.xp : 0);
    set_u(w->lbl_trc_page, timing, d ? d->t.trc_page : 0);
    set_u(w->lbl_mod, timing, d ? d->t.mod : 0);
    set_u(w->lbl_mod_pda, timing, d ? d->t.mod_pda : 0);
    set_u(w->lbl_mrd, timing, d ? d->t.mrd : 0);
    set_u(w->lbl_mrd_pda, timing, d ? d->t.mrd_pda : 0);
    set_u(w->lbl_stag, timing, d ? d->t.stag : 0);
    set_u(w->lbl_stag_sb, timing, d ? d->t.stag_sb : 0);
    set_u(w->lbl_phy_wrl, timing, d ? d->t.phy_wrl : 0);
    set_u(w->lbl_phy_rdl, timing, d ? d->t.phy_rdl : 0);
    set_u(w->lbl_phy_wrd, timing, d ? d->t.phy_wrd : 0);

    /* Extended timings */
    set_u(w->lbl_rp_pb, (d && d->is_ddr5 && d->has_config) ? d : NULL, d ? d->rp_pb : 0);
    set_u(w->lbl_rc_pb, (d && d->is_ddr5 && d->has_config) ? d : NULL, d ? d->rc_pb : 0);
    set_u(w->lbl_ppd, (d && d->is_ddr5 && d->has_config) ? d : NULL, d ? d->ppd : 0);
    set_u(w->lbl_mw, (d && d->is_ddr5 && d->has_config) ? d : NULL, d ? d->mw : 0);
    set_u(w->lbl_rdpost, (d && d->is_ddr5 && d->has_config) ? d : NULL, d ? d->rdpost : 0);
    set_u(w->lbl_wrpost, (d && d->is_ddr5 && d->has_config) ? d : NULL, d ? d->wrpost : 0);
    set_u(w->lbl_rdrd_ban, (d && d->is_ddr5 && d->has_config) ? d : NULL, d ? d->rdrd_ban : 0);
    set_u(w->lbl_wrwr_ban, (d && d->is_ddr5 && d->has_config) ? d : NULL, d ? d->wrwr_ban : 0);
    set_u(w->lbl_dllk, (d && d->is_ddr5 && d->has_config) ? d : NULL, d ? d->dllk : 0);
    set_u(w->lbl_xs, (d && d->is_ddr5 && d->has_config) ? d : NULL, d ? d->xs : 0);
    set_u(w->lbl_mrri, (d && d->is_ddr5 && d->has_config) ? d : NULL, d ? d->mrri : 0);
    set_u(w->lbl_mrr, (d && d->is_ddr5 && d->has_config) ? d : NULL, d ? d->mrr : 0);
    set_u(w->lbl_mrw, (d && d->is_ddr5 && d->has_config) ? d : NULL, d ? d->mrw : 0);
    set_u(w->lbl_ctrl_switch, (d && d->is_ddr5 && d->has_config) ? d : NULL, d ? d->ctrl_switch_clks : 0);
    set_u(w->lbl_csh, (d && d->is_ddr5 && d->has_config) ? d : NULL, d ? d->csh : 0);
    set_u(w->lbl_cacsh, (d && d->is_ddr5 && d->has_config) ? d : NULL, d ? d->cacsh : 0);
    set_u(w->lbl_srx2srx, (d && d->is_ddr5 && d->has_config) ? d : NULL, d ? d->srx2srx : 0);
    set_u(w->lbl_stab, (d && d->is_ddr5 && d->has_config) ? d : NULL, d ? d->tstab : 0);
    set_u(w->lbl_zqcs, (d && d->is_ddr5 && d->has_config) ? d : NULL, d ? d->tzqcs : 0);
    set_u(w->lbl_zqoper, (d && d->is_ddr5 && d->has_config) ? d : NULL, d ? d->tzq_oper_cal : 0);
    set_u(w->lbl_zqcs_int, (d && d->is_ddr5 && d->has_config) ? d : NULL, d ? d->zqcs_interval : 0);

    /* Controller config */
    if (d && d->has_ranks) {
        char rb[96];
        const char *r0 = d->ranks[0] == 2 ? "DR" : d->ranks[0] == 1 ? "SR" : "-";
        const char *r1 = d->ranks[1] == 2 ? "DR" : d->ranks[1] == 1 ? "SR" : "-";

        /* Label the two UMC DIMM slots (CS0/CS2) with physical slot names.
         * No numbering convention is assumed: when the number of modules
         * SMBIOS reports on this channel equals the number of populated
         * chip-select presence bits, the names are paired in slot order
         * (SMBIOS order -> populated CS positions, lowest first). The empty
         * slot's name is extrapolated from its neighbour's digit so 0-based
         * (A0/A1) and 1-based (A1/A2) silkscreens both work. On any count
         * mismatch keep generic DIMM0/DIMM1 rather than guess. */
        int ci = (int)(d - s->channels);
        char slot_name[2][32] = { { 0 }, { 0 } };
        int slot_digit[2] = { -1, -1 };
        char pop_label[2][32]; int pop_digit[2]; int npop_lbl = 0;
        for (int i = 0; i < s->module_count; i++) {
            const memory_module_t *m = &s->modules[i];
            if (m->channel_idx != ci || !m->slot_label[0])
                continue;
            if (npop_lbl >= 2) {
                npop_lbl = 3;   /* >2 modules on a channel: force mismatch */
                continue;
            }
            char sl = 0;
            int num = -1;
            if (sscanf(m->slot_label, "%c%d", &sl, &num) != 2 || num < 0)
                continue;
            /* keep list sorted by slot digit */
            int at = npop_lbl;
            while (at > 0 && pop_digit[at - 1] > num) {
                snprintf(pop_label[at], sizeof(pop_label[at]), "%.31s", pop_label[at - 1]);
                pop_digit[at] = pop_digit[at - 1];
                at--;
            }
            snprintf(pop_label[at], sizeof(pop_label[at]), "%.31s", m->slot_label);
            pop_digit[at] = num;
            if (npop_lbl < 2)
                npop_lbl++;
        }
        int npop_cs = (d->has_dimm[0] ? 1 : 0) + (d->has_dimm[1] ? 1 : 0);
        if (npop_lbl == npop_cs && npop_lbl > 0) {
            int li = 0;
            for (int p = 0; p < 2; p++) {
                if (!d->has_dimm[p])
                    continue;
                snprintf(slot_name[p], sizeof(slot_name[p]), "%s", pop_label[li]);
                slot_digit[p] = pop_digit[li];
                li++;
            }
            /* extrapolate the unpopulated slot's name from its neighbour */
            for (int p = 0; p < 2; p++) {
                if (slot_name[p][0] || !slot_name[1 - p][0])
                    continue;
                int ex = slot_digit[1 - p] + (p - (1 - p));
                if (ex < 0)
                    continue;
                snprintf(slot_name[p], 32, "%c%d", slot_name[1 - p][0], ex);
            }
        }

        if (slot_name[0][0] && slot_name[1][0])
            snprintf(rb, sizeof(rb), "%s %s / %s %s",
                     slot_name[0], d->has_dimm[0] ? r0 : "empty",
                     slot_name[1], d->has_dimm[1] ? r1 : "empty");
        else
            snprintf(rb, sizeof(rb), "DIMM0 %s / DIMM1 %s",
                     d->has_dimm[0] ? r0 : "empty", d->has_dimm[1] ? r1 : "empty");
        set_label_text(w->lbl_channel_ranks, rb);
    } else {
        set_label_text(w->lbl_channel_ranks, "N/A");
    }
    const dram_channel_t *config = d && d->has_config ? d : NULL;
    if (timing && d->ratio > 0.0f)
        set_label_fmt(w->lbl_memclk_ratio, "%.2f (%.0f MT/s)",
                      (double)d->ratio, (double)d->t.frequency_hint_mhz);
    else
        set_label_text(w->lbl_memclk_ratio, "N/A");
    set_s(w->lbl_refresh_mode, config, d ? d->refresh_mode : NULL);
    set_u(w->lbl_fgr, (config && d->is_ddr5) ? config : NULL, d ? d->fgr : 0);
    set_b(w->lbl_bgs, config, d ? d->bgs : false);
    set_b(w->lbl_bgs_alt, config, d ? d->bgs_alt : false);
    set_b(w->lbl_bank_group_en, config, d ? d->bank_group_en : false);
    set_b(w->lbl_ecc, (config && d->is_ddr5) ? config : NULL, d ? d->ecc_enabled : false);
    set_s(w->lbl_burst_length, config, d ? d->burst_length : NULL);
    set_s(w->lbl_burst_ctrl, config, d ? d->burst_ctrl : NULL);
    set_s(w->lbl_pd_mode, config, d ? d->power_down_mode : NULL);
    set_b(w->lbl_aggr_pd, config, d ? d->aggressive_power_down : false);
    set_b(w->lbl_odts, (config && d->is_ddr5) ? config : NULL, d ? d->odts_en : false);
    set_u(w->lbl_odts_int, (config && d->is_ddr5) ? config : NULL, d ? d->odts_read_interval : 0);
    set_b(w->lbl_uclk_gt_fclk, config, d ? d->uclk_gt_fclk != 0 : false);
    set_s(w->lbl_wck_ratio, (config && d->is_ddr5) ? config : NULL, d ? d->wck_ck_ratio : NULL);
    set_s(w->lbl_nitro, (config && d->is_ddr5) ? config : NULL, d ? d->nitro_rx_tx_ctrl : NULL);
    set_s(w->lbl_nitro_mode, (config && d->is_ddr5) ? config : NULL, d ? d->nitro_dly_mode : NULL);

    /* Electrical (AOD) — raw codes decoded to impedances in dram_decode.c */
    {
        const aod_mem_info_t *a = &s->aod;
        char source[256];
        snprintf(source, sizeof(source), "Method: sysfs /sys/kernel/aod_voltages/full_raw; AOD layout: %s", a->layout);
        field_source(w->lbl_proc_odt, source);
        field_source(w->lbl_proc_odt_pu, source);
        field_source(w->lbl_proc_odt_pd, source);
        field_source(w->lbl_rtt_nom_wr, source);
        field_source(w->lbl_rtt_nom_rd, source);
        field_source(w->lbl_rtt_wr, source);
        field_source(w->lbl_rtt_park, source);
        field_source(w->lbl_rtt_park_dqs, source);
        field_source(w->lbl_cadbus_ds, source);
        field_source(w->lbl_proc_dq_ds, source);
        field_source(w->lbl_proc_dq_ds_pu, source);
        field_source(w->lbl_proc_dq_ds_pd, source);
        field_source(w->lbl_proc_cs_ds, source);
        field_source(w->lbl_proc_ck_ds, source);
        field_source(w->lbl_dram_ds, source);
        field_source(w->lbl_dram_dq_ds_pu, source);
        field_source(w->lbl_dram_dq_ds_pd, source);
        char tmp[48];
        bool pu_pd = a->has_proc_odt_pu && a->has_proc_odt_pd &&
                     (a->proc_odt_pu_raw != a->proc_odt_pd_raw);
        if (a->has_proc_odt && !pu_pd) {
            set_e(w->lbl_proc_odt, true, proc_odt_decode(a->proc_odt_raw));
            set_label_text(w->lbl_proc_odt_pu, "");
            set_label_text(w->lbl_proc_odt_pd, "");
        } else {
            set_label_text(w->lbl_proc_odt, a->available ? "→" : "N/A");
            set_e(w->lbl_proc_odt_pu, a->has_proc_odt_pu, proc_odt_decode(a->proc_odt_pu_raw));
            set_e(w->lbl_proc_odt_pd, a->has_proc_odt_pd, proc_odt_decode(a->proc_odt_pd_raw));
        }
        rtt_decode(a->rtt_nom_wr_raw, tmp, sizeof(tmp));
        set_e(w->lbl_rtt_nom_wr, a->has_rtt_nom_wr, tmp);
        rtt_decode(a->rtt_nom_rd_raw, tmp, sizeof(tmp));
        set_e(w->lbl_rtt_nom_rd, a->has_rtt_nom_rd, tmp);
        rtt_decode(a->rtt_wr_raw, tmp, sizeof(tmp));
        set_e(w->lbl_rtt_wr, a->has_rtt_wr, tmp);
        rtt_decode(a->rtt_park_raw, tmp, sizeof(tmp));
        set_e(w->lbl_rtt_park, a->has_rtt_park, tmp);
        rtt_decode(a->rtt_park_dqs_raw, tmp, sizeof(tmp));
        set_e(w->lbl_rtt_park_dqs, a->has_rtt_park_dqs, tmp);
        set_e(w->lbl_cadbus_ds, a->has_cad_bus_ds, cad_bus_ds_decode(a->cad_bus_ds_raw));
        set_e(w->lbl_proc_dq_ds, a->has_proc_data_ds && !a->has_proc_dq_ds_pu,
              proc_data_ds_decode(a->proc_data_ds_raw));
        if (a->has_proc_dq_ds_pu) {
            set_label_text(w->lbl_proc_dq_ds, "");
            set_e(w->lbl_proc_dq_ds_pu, true, proc_data_ds_decode(a->proc_dq_ds_pu_raw));
            set_e(w->lbl_proc_dq_ds_pd, a->has_proc_dq_ds_pd, proc_data_ds_decode(a->proc_dq_ds_pd_raw));
        } else {
            set_label_text(w->lbl_proc_dq_ds_pu, "");
            set_label_text(w->lbl_proc_dq_ds_pd, "");
        }
        set_e(w->lbl_proc_cs_ds, a->has_proc_cs_ds, proc_impedance_decode(a->proc_cs_ds_raw));
        set_e(w->lbl_proc_ck_ds, a->has_proc_ck_ds, proc_impedance_decode(a->proc_ck_ds_raw));
        set_e(w->lbl_dram_ds, a->has_dram_data_ds && !a->has_dram_dq_ds_pu,
              dram_data_ds_decode(a->dram_data_ds_raw));
        if (a->has_dram_dq_ds_pu) {
            set_label_text(w->lbl_dram_ds, "");
            set_e(w->lbl_dram_dq_ds_pu, true, dram_data_ds_decode(a->dram_dq_ds_pu_raw));
            set_e(w->lbl_dram_dq_ds_pd, a->has_dram_dq_ds_pd, dram_data_ds_decode(a->dram_dq_ds_pd_raw));
        } else {
            set_label_text(w->lbl_dram_dq_ds_pu, "");
            set_label_text(w->lbl_dram_dq_ds_pd, "");
        }
    }

    /* Footer mem type */
    const char *mem_str = s->memory.type == MEM_DDR5 ? "DDR5" :
                          s->memory.type == MEM_DDR4 ? "DDR4" : "—";
    set_label_text(w->lbl_footer_type, mem_str);

    /* CPU tab — VID + ONE merged per-core table (all cells N/A-safe) */
    set_legacy_value(w->lbl_vid, m->vid, uv->vid, 4, "V", "—", layout, PM_M_VID_AGG);
    {
        int cnt = m->core_temps_count;
        if (m->core_usage_count    > cnt) cnt = m->core_usage_count;
        if (m->core_freq_count     > cnt) cnt = m->core_freq_count;
        if (m->core_voltages_count > cnt) cnt = m->core_voltages_count;
        if (m->core_power_count    > cnt) cnt = m->core_power_count;
        if (m->core_res_count      > cnt) cnt = m->core_res_count;
        if (cnt > MAX_CORES) cnt = MAX_CORES;
        for (int i = 0; i < MAX_CORES; i++) {
            gboolean row = (i < cnt);
            GtkWidget *cells[] = { w->lbl_core_volt_lbl[i], w->lbl_core_t[i],
                                    w->lbl_core_load[i],     w->lbl_core_freq[i],
                                    w->lbl_core_volt[i],     w->lbl_core_pw[i],
                                    w->lbl_core_c0[i],       w->lbl_core_cc1[i], w->lbl_core_cc6[i] };
            for (size_t c = 0; c < G_N_ELEMENTS(cells); c++) gtk_widget_set_visible(cells[c], row);
            if (!row) continue;
            if (i < m->core_temps_count && m->core_temps_c[i] > 0.0f)
                set_label_fmt(w->lbl_core_t[i], "%.1f\xC2\xB0""C",
                              (double)m->core_temps_c[i]);
            else
                set_label_text(w->lbl_core_t[i], "N/A");
            if (i < m->core_usage_count && m->core_usage_thread_count[i] == 2)
                set_label_fmt(w->lbl_core_load[i], "%.0f/%.0f%%",
                              (double)m->core_usage_threads[i][0],
                              (double)m->core_usage_threads[i][1]);
            else if (i < m->core_usage_count && m->core_usage_thread_count[i] == 1)
                set_label_fmt(w->lbl_core_load[i], "%.0f%%",
                              (double)m->core_usage_threads[i][0]);
            else
                set_label_text(w->lbl_core_load[i], "N/A");
            if (i < m->core_clocks_count && m->core_clocks_ghz[i] > 0.0f)
                pm_number(w->lbl_core_freq[i], 1000.0 * m->core_clocks_ghz[i], TRUE, "%.0f", layout, PM_M_CORE_CLK);
            else
                telemetry_field_number((telemetry_field_t){w->lbl_core_freq[i], "N/A"},
                    m->core_freq_mhz[i], i < m->core_freq_count && m->core_freq_mhz[i] > 0,
                    "%.0f", PM_CONFIRMED, "Method: sysfs cpufreq scaling_cur_freq", "OS fallback aggregated by physical core.");
            pm_number(w->lbl_core_volt[i], m->core_voltages[i], i < m->core_voltages_count && m->core_voltages[i] > 0, "%.4fV", layout, PM_M_CORE_VOLTAGE);
            pm_number(w->lbl_core_pw[i], m->core_power_w[i], i < m->core_power_count && m->core_power_w[i] > 0, "%.2fW", layout, PM_M_CORE_POWER);
            pm_number(w->lbl_core_c0[i], m->core_c0_pct[i], i < m->core_c0_count && isfinite(m->core_c0_pct[i]), "%.0f%%", layout, PM_M_CORE_C0);
            pm_number(w->lbl_core_cc1[i], m->core_cc1_pct[i], i < m->core_cc1_count && isfinite(m->core_cc1_pct[i]), "%.0f%%", layout, PM_M_CORE_CC1);
            pm_number(w->lbl_core_cc6[i], m->core_cc6_pct[i], i < m->core_cc6_count && isfinite(m->core_cc6_pct[i]), "%.0f%%", layout, PM_M_CORE_CC6);
        }
    }

    /* CPU tab — Temperatures (package blob row; per-core temps live in the
     * merged Core Telemetry table) */
    {
        char tbuf[256];
        int  toff = 0;
        /* Tdie is the same sensor as Tctl on Zen 4/5 — show it only when
         * it actually differs (older parts apply a Tdie offset) */
        bool show_tdie = m->has_tdie &&
                         (!m->has_tctl ||
                          (m->tdie_c - m->tctl_c > 0.5f) ||
                          (m->tctl_c - m->tdie_c > 0.5f));
        if (show_tdie)        toff += snprintf(tbuf+toff, sizeof(tbuf)-toff, "Tdie: %.1f\xC2\xB0""C  ", m->tdie_c);
        if (m->has_tctl)        toff += snprintf(tbuf+toff, sizeof(tbuf)-toff, "Tctl: %.1f\xC2\xB0""C  ", m->tctl_c);
        if (m->has_tccd1)       toff += snprintf(tbuf+toff, sizeof(tbuf)-toff, "Tccd1: %.1f\xC2\xB0""C  ", m->tccd1_c);
        if (m->has_tccd2)       toff += snprintf(tbuf+toff, sizeof(tbuf)-toff, "Tccd2: %.1f\xC2\xB0""C  ", m->tccd2_c);
        if (m->has_iod_hotspot) toff += snprintf(tbuf+toff, sizeof(tbuf)-toff, "IOD: %.1f\xC2\xB0""C  ", m->iod_hotspot_c);
        for (int c = 0; c < 2; c++)
            if (m->has_ccd_local[c])
                toff += snprintf(tbuf+toff, sizeof(tbuf)-toff, "CCD%d Local: %.1f\xC2\xB0""C  ", c+1, m->ccd_local_c[c]);
        if (toff == 0) snprintf(tbuf, sizeof(tbuf), "—");
        gboolean uncertain = !m->has_iod_hotspot && uv->has_iod_hotspot;
        if (uncertain) {
            /* Place IOD last so the renderer's marker refers to it. */
            if (toff == 0) tbuf[0] = '\0';
            size_t used = strlen(tbuf);
            snprintf(tbuf + used, sizeof(tbuf) - used, "IOD: %.1f°C", (double)uv->iod_hotspot_c);
        }
        char *source = uncertain ? telemetry_pm_provenance(layout, PM_M_IOD_HOTSPOT, FALSE, TRUE) : g_strdup("Method: PM table temperature fields and Linux hwmon (k10temp) overlay");
        telemetry_field_update((telemetry_field_t){w->lbl_tdie, "—"},
            (telemetry_value_t){tbuf, TRUE, uncertain ? PM_CANDIDATE : PM_CONFIRMED,
                source, uncertain ? "The IOD temperature sensor identity is unresolved." : NULL});
        g_free(source);
    }

    /* CPU tab — PBO / power limits. */
    set_legacy_value(w->lbl_pbo_ppt, m->ppt_w, uv->ppt_w, 1, "W", "N/A", layout, PM_M_PPT_CURRENT);
    pm_number(w->lbl_cpu_limit[0], m->ppt_limit_w, m->has_ppt_limit, "%.0fW", layout, PM_M_PPT_LIMIT);
    pm_number(w->lbl_pbo_tdc, m->tdc_current_a, m->has_tdc_current, "%.2fA", layout, PM_M_TDC_CURRENT);
    pm_number(w->lbl_cpu_limit[1], m->tdc_limit_a, m->has_tdc_limit, "%.0fA", layout, PM_M_TDC_LIMIT);
    pm_number(w->lbl_pbo_edc, m->edc_current_a, m->has_edc_current, "%.2fA", layout, PM_M_EDC_CURRENT);
    pm_number(w->lbl_cpu_limit[2], m->edc_limit_a, m->has_edc_limit, "%.0fA", layout, PM_M_EDC_LIMIT);
    float now = m->has_tctl ? m->tctl_c : m->cpu_temp_c;
    telemetry_field_number((telemetry_field_t){w->lbl_pbo_thermal, "N/A"}, now, now > 0,
        "%.1f°C", PM_CONFIRMED, "Method: PM table Tctl or hwmon overlay", NULL);
    pm_number(w->lbl_cpu_limit[3], m->thermal_limit_c, m->has_thermal_limit, "%.0f°C", layout, PM_M_THM_LIMIT);

    /* Aggregate only the exact 16-core Granite Ridge PM layout with
     * established contiguous eight-core CCD slots. Do not extrapolate
     * this grouping to other SKUs or fused layouts. */
    gboolean ccd_supported =
        strcmp(s->cpu.pm_table_version, "PM table 0x00620205") == 0 ||
        strcmp(s->cpu.pm_table_version, "0x00620205") == 0 ||
        strcmp(s->cpu.pm_table_version, "PM table 0x620205") == 0 ||
        strcmp(s->cpu.pm_table_version, "0x620205") == 0;
    ccd_supported = ccd_supported && m->core_clocks_count == 16;
    gtk_widget_set_visible(w->ccd_telemetry_box, ccd_supported);
    if (ccd_supported) {
        for (int c = 0; c < 2; c++) {
            double max_clock = 0, power = 0, c0 = 0, cc6 = 0;
            gboolean clock_valid = TRUE, power_valid = m->core_power_count == 16;
            gboolean res_valid = m->core_c0_count == 16 && m->core_cc6_count == 16;
            for (int k = c*8; k < (c+1)*8; k++) {
                double f = m->core_clocks_ghz[k];
                if (!(f > 0 && f <= 10)) clock_valid = FALSE;
                if (f > max_clock) max_clock = f;
                if (power_valid) {
                    double v = m->core_power_w[k];
                    if (!(v >= 0 && v <= 500)) power_valid = FALSE;
                    else power += v;
                }
                if (res_valid) {
                    double a = m->core_c0_pct[k], b = m->core_cc6_pct[k];
                    if (!(a >= 0 && a <= 100 && b >= 0 && b <= 100)) res_valid = FALSE;
                    else { c0 += a; cc6 += b; }
                }
            }
            if (clock_valid) set_label_fmt(w->lbl_ccd_telemetry[0][c], "%.0f MHz", max_clock * 1000.0);
            else set_label_text(w->lbl_ccd_telemetry[0][c], "N/A");
            if (power_valid) set_label_fmt(w->lbl_ccd_telemetry[1][c], "%.1f W", power);
            else set_label_text(w->lbl_ccd_telemetry[1][c], "N/A");
            if (res_valid) {
                set_label_fmt(w->lbl_ccd_telemetry[2][c], "%.1f%%", c0 / 8.0);
                set_label_fmt(w->lbl_ccd_telemetry[3][c], "%.1f%%", cc6 / 8.0);
            } else {
                set_label_text(w->lbl_ccd_telemetry[2][c], "N/A");
                set_label_text(w->lbl_ccd_telemetry[3][c], "N/A");
            }
            if (m->has_ccd_local[c])
                set_label_fmt(w->lbl_ccd_telemetry[4][c], "%.1f°C", (double)m->ccd_local_c[c]);
            else set_label_text(w->lbl_ccd_telemetry[4][c], "N/A");
        }
    }

    /* Documented SVI3 rail telemetry, independent of TDC accounting. */
    for (int i = 0; i < 3; i++) {
        const pm_metric_id_t voltage_metric[] = {PM_M_SVI3_VDD_VOLT, PM_M_SVI3_SOC_VOLT, PM_M_SVI3_MISC_VOLT};
        pm_number(w->lbl_svi3[i][0], m->svi3_voltage[i], m->has_svi3_voltage[i],
                  "%.3f V", layout, voltage_metric[i]);
        const pm_metric_id_t current_metric[] = {PM_M_SVI3_VDD_CURR, PM_M_SVI3_SOC_CURR, PM_M_SVI3_MISC_CURR};
        pm_number(w->lbl_svi3[i][1], m->svi3_current[i], m->has_svi3_current[i],
                  "%.2f A", layout, current_metric[i]);
        if (m->has_svi3_power[i]) {
            const pm_metric_id_t power_metric[] = {PM_M_SVI3_VDD_POWER, PM_M_SVI3_SOC_POWER, PM_M_SVI3_MISC_POWER};
            pm_number(w->lbl_svi3[i][2], m->svi3_power[i], TRUE, "%.1f W", layout, power_metric[i]);
        } else if (m->has_svi3_voltage[i] && m->has_svi3_current[i]) {
            telemetry_field_number((telemetry_field_t){w->lbl_svi3[i][2], "N/A"},
                (double)m->svi3_voltage[i] * m->svi3_current[i], TRUE, "%.1f W",
                PM_CONFIRMED, "Method: calculation from PM table SVI3 voltage and current",
                "Estimated power = voltage × current; not a native power measurement.");
        } else {
            set_label_text(w->lbl_svi3[i][2], "N/A");
            gtk_widget_set_tooltip_text(w->lbl_svi3[i][2], NULL);
        }
        const pm_metric_id_t temp_metric[] = {
            PM_M_SVI3_VDD_TEMP, PM_M_SVI3_SOC_TEMP, PM_M_SVI3_MISC_TEMP
        };
        set_legacy_value(w->lbl_svi3[i][3],
                         m->has_svi3_temp[i] ? m->svi3_temp[i] : 0,
                         uv->has_svi3_temp[i] ? uv->svi3_temp[i] : 0,
                         0, "°C", "N/A", layout, temp_metric[i]);
    }

    /* Fans */
    {
        char buf[1024];
        int off = 0;
        for (int i = 0; i < s->fan_count; i++)
            off += snprintf(buf + off, sizeof(buf) - off, "%s: %d RPM  ", s->fans[i].label, s->fans[i].rpm);
        if (off == 0)
            snprintf(buf, sizeof(buf),
                     "N/A — no kernel interface for this board's fan controller (EC-only)");
        GString *source = g_string_new("Method: hwmon sysfs RPM readings");
        for (int i = 0; i < s->fan_count; i++)
            g_string_append_printf(source, "\n%s: %s", s->fans[i].label, s->fans[i].source);
        telemetry_field_update((telemetry_field_t){w->lbl_fans, buf},
            (telemetry_value_t){buf, s->fan_count > 0, PM_CONFIRMED, source->str, NULL});
        g_string_free(source, TRUE);
    }

    /* Show legacy arrays separately: slot order is not physical core order. */
    {
        GString *slots = g_string_new("PM slots (not Linux core IDs):");
        int n = MAX(uv->core_voltages_count, uv->core_temps_count);
        for (int i = 0; i < n; i++) {
            if (uv->core_voltages[i] <= 0 && uv->core_temps_c[i] <= 0) continue;
            g_string_append_printf(slots, "\nSlot %d:", i);
            if (uv->core_voltages[i] > 0)
                g_string_append_printf(slots, " %.4f V", uv->core_voltages[i]);
            if (uv->core_temps_c[i] > 0)
                g_string_append_printf(slots, " %.1f C", uv->core_temps_c[i]);
        }
        char *source = n > 0 ? telemetry_pm_provenance(layout, PM_M_CORE_TEMP, TRUE, TRUE) : NULL;
        telemetry_field_update((telemetry_field_t){w->lbl_unverified_slots, "N/A"},
            (telemetry_value_t){slots->str, n > 0, PM_CANDIDATE, source,
                "Raw slot order is not verified against Linux physical core IDs."});
        g_free(source);
        gtk_widget_set_visible(w->lbl_unverified_slots, n > 0);
        g_string_free(slots, TRUE);
    }

    /* SPD page (static data — updates only when pairing changes) */
    spd_update_for_module(w);
}

/* Optional live developer view; never feeds unverified values into normal metrics. */
static GtkWidget *developer_page;
static GtkWidget *developer_scroll;
static GtkTextBuffer *developer_buffer;

static void refresh_developer(void)
{
    if (!developer_page || !gtk_widget_get_visible(developer_page)) return;
    char *dump = backend_read_pm_debug();
    GtkAdjustment *v = gtk_scrolled_window_get_vadjustment(GTK_SCROLLED_WINDOW(developer_scroll));
    GtkAdjustment *h = gtk_scrolled_window_get_hadjustment(GTK_SCROLLED_WINDOW(developer_scroll));
    double y = gtk_adjustment_get_value(v), x = gtk_adjustment_get_value(h);
    /* Update changed lines in place; replacing the whole buffer resets
     * GtkTextView's scroll anchor during deferred layout. */
    const char *next = dump ? dump : "PM table unavailable";
    gchar **lines = g_strsplit(next, "\n", -1);
    int n = (int)g_strv_length(lines);
    if (gtk_text_buffer_get_line_count(developer_buffer) != n) {
        gtk_text_buffer_set_text(developer_buffer, next, -1);
    } else {
        for (int i = 0; i < n; i++) {
            GtkTextIter start, end;
            gtk_text_buffer_get_iter_at_line(developer_buffer, &start, i);
            end = start;
            if (!gtk_text_iter_ends_line(&end))
                gtk_text_iter_forward_to_line_end(&end);
            gchar *previous = gtk_text_buffer_get_text(developer_buffer, &start, &end, FALSE);
            if (g_strcmp0(previous, lines[i]) != 0) {
                gtk_text_buffer_delete(developer_buffer, &start, &end);
                gtk_text_buffer_insert(developer_buffer, &start, lines[i], -1);
            }
            g_free(previous);
        }
    }
    g_strfreev(lines);
    gtk_adjustment_set_value(v, y);
    gtk_adjustment_set_value(h, x);
    free(dump);
}

static void on_developer_toggled(GSimpleAction *action, GVariant *value, gpointer data)
{
    app_widgets_t *w = g_object_get_data(G_OBJECT(data), "app-widgets");
    if (!value || !developer_page) return;
    developer_enabled = g_variant_get_boolean(value);
    telemetry_field_set_debug(developer_enabled);
    gtk_widget_set_visible(developer_page, developer_enabled);
    g_simple_action_set_state(action, value);
    if (!developer_config_save(developer_enabled))
        g_warning("TuxTimings: could not save developer mode preference");
    if (w) {
        refresh_pbo_candidates(w);
        refresh_ccd_research(w);
        refresh_scalar_research(w);
        refresh_cpu_fused(w);
        refresh_pbo_getters(w);
        refresh_ui(w);
        refresh_pbo(w);
        GtkWidget *bench_labels[] = {w->lbl_bench_lat_l1, w->lbl_bench_lat_l2, w->lbl_bench_lat_l3, w->lbl_bench_lat_dram, w->lbl_bench_bw_read, w->lbl_bench_bw_write, w->lbl_bench_status, w->lbl_pi_time, w->lbl_pi_status};
        for (size_t i = 0; i < G_N_ELEMENTS(bench_labels); i++) {
            char *value_text = g_strdup(gtk_label_get_text(GTK_LABEL(bench_labels[i])));
            set_label_text(bench_labels[i], value_text);
            g_free(value_text);
        }
    }
    refresh_developer();
}

/* Timer callback */
static gboolean on_refresh(gpointer user_data)
{
    setlocale(LC_NUMERIC, "C");
    app_widgets_t *w = (app_widgets_t *)user_data;
    refresh_ui(w);
    refresh_ccd_research(w);
    refresh_scalar_research(w);
    refresh_developer();
    return G_SOURCE_CONTINUE;
}

void on_pm_profiler(GSimpleAction *action, gpointer parent);

/* Debug dump button clicked */
/* Share the same section/card geometry between the live developer tab
 * and the standalone debug dump. Keep scroll adjustments on the inner
 * scroller, not on the notebook page. */
static GtkWidget *build_diagnostic_panel(GtkWidget **out_scroll, GtkTextBuffer **out_buffer)
{
    GtkWidget *panel = make_section_box();
    gtk_widget_set_margin_start(panel, 4);
    gtk_widget_set_margin_end(panel, 4);
    gtk_widget_set_margin_top(panel, 4);
    gtk_widget_set_margin_bottom(panel, 4);
    gtk_widget_set_overflow(panel, GTK_OVERFLOW_HIDDEN);

    GtkWidget *scroll = gtk_scrolled_window_new();
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroll),
                                   GTK_POLICY_AUTOMATIC, GTK_POLICY_AUTOMATIC);
    gtk_widget_set_hexpand(scroll, TRUE);
    gtk_widget_set_vexpand(scroll, TRUE);

    GtkWidget *tv = gtk_text_view_new();
    gtk_widget_add_css_class(tv, "diagnostic-view");
    gtk_text_view_set_editable(GTK_TEXT_VIEW(tv), FALSE);
    gtk_text_view_set_monospace(GTK_TEXT_VIEW(tv), TRUE);
    gtk_text_view_set_wrap_mode(GTK_TEXT_VIEW(tv), GTK_WRAP_NONE);
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scroll), tv);
    gtk_box_append(GTK_BOX(panel), scroll);

    if (out_scroll) *out_scroll = scroll;
    *out_buffer = gtk_text_view_get_buffer(GTK_TEXT_VIEW(tv));
    return panel;
}

static void show_report(GtkWidget *parent, gboolean decoded, unsigned sections)
{
    char *text = decoded ? backend_read_system_report(sections) : backend_read_debug_dump();
    if (!text) {
        text = strdup("(failed to read debug data)");
        if (!text) return;
    }

    GtkWidget *win = gtk_window_new();
    gtk_window_set_title(GTK_WINDOW(win), decoded ? "System Report" : "Debug Dump");
    gtk_window_set_default_size(GTK_WINDOW(win), 700, 600);
    gtk_window_set_transient_for(GTK_WINDOW(win), GTK_WINDOW(gtk_widget_get_root(parent)));
    gtk_window_set_modal(GTK_WINDOW(win), FALSE);

    GtkTextBuffer *tbuf;
    GtkWidget *panel = build_diagnostic_panel(NULL, &tbuf);
    gtk_text_buffer_set_text(tbuf, text, -1);
    free(text);
    gtk_window_set_child(GTK_WINDOW(win), panel);
    gtk_window_present(GTK_WINDOW(win));
}

/* Window actions: native menu items, including radio and check states. */
static void on_debug_action(GSimpleAction *action, GVariant *parameter, gpointer data)
{
    (void)action;
    (void)parameter;
    show_report(GTK_WIDGET(data), FALSE, 0);
}

static void on_report_option_changed(GSimpleAction *action, GVariant *state, gpointer data)
{
    (void)data;
    g_simple_action_set_state(action, state);
    if (!report_config_save(g_action_get_name(G_ACTION(action)), g_variant_get_boolean(state)))
        g_warning("TuxTimings: could not save System Report preferences");
}

static void on_report_action(GSimpleAction *action, GVariant *parameter, gpointer data)
{
    (void)action;
    (void)parameter;
    GtkWidget *window = GTK_WIDGET(data);
    static const struct { const char *name; unsigned bit; } options[] = {
        {"report-system", REPORT_SYSTEM}, {"report-dram", REPORT_DRAM},
        {"report-spd", REPORT_SPD}, {"report-pbo", REPORT_PBO},
        {"report-voltages", REPORT_VOLTAGES}, {"report-live", REPORT_LIVE}
    };
    unsigned sections = 0;
    for (size_t i = 0; i < G_N_ELEMENTS(options); i++) {
        GAction *a = g_action_map_lookup_action(G_ACTION_MAP(window), options[i].name);
        GVariant *state = g_action_get_state(a);
        if (g_variant_get_boolean(state)) sections |= options[i].bit;
        g_variant_unref(state);
    }
    show_report(window, TRUE, sections);
}

static void on_profiler_action(GSimpleAction *action, GVariant *parameter, gpointer data)
{
    (void)parameter;
    on_pm_profiler(action, data);
}

static GtkWidget *build_app_menu(GtkWidget *window)
{
    static const GActionEntry entries[] = {
        { .name = "theme", .parameter_type = "s", .state = "'system'",
          .change_state = on_theme_changed },
        { .name = "debug", .activate = on_debug_action },
        { .name = "report", .activate = on_report_action },
        { .name = "report-system", .state = "true", .change_state = on_report_option_changed },
        { .name = "report-dram", .state = "true", .change_state = on_report_option_changed },
        { .name = "report-spd", .state = "true", .change_state = on_report_option_changed },
        { .name = "report-pbo", .state = "true", .change_state = on_report_option_changed },
        { .name = "report-voltages", .state = "true", .change_state = on_report_option_changed },
        { .name = "report-live", .state = "false", .change_state = on_report_option_changed },
        { .name = "profiler", .activate = on_profiler_action },
        { .name = "developer", .state = "false",
          .change_state = on_developer_toggled },
    };
    g_action_map_add_action_entries(G_ACTION_MAP(window), entries,
                                    G_N_ELEMENTS(entries), window);
    for (size_t i = 0; i < G_N_ELEMENTS(entries); i++) {
        if (!g_str_has_prefix(entries[i].name, "report-")) continue;
        GAction *option = g_action_map_lookup_action(G_ACTION_MAP(window), entries[i].name);
        g_simple_action_set_state(G_SIMPLE_ACTION(option),
            g_variant_new_boolean(report_config_load(entries[i].name)));
    }
    GAction *theme_action = g_action_map_lookup_action(G_ACTION_MAP(window), "theme");
    g_simple_action_set_state(G_SIMPLE_ACTION(theme_action),
                              g_variant_new_string(selected_theme));
    GAction *developer_action = g_action_map_lookup_action(G_ACTION_MAP(window), "developer");
    g_simple_action_set_state(G_SIMPLE_ACTION(developer_action),
                              g_variant_new_boolean(developer_enabled));

    GMenu *menu = g_menu_new();
    GMenu *appearance = g_menu_new();
    GMenuItem *theme_item = g_menu_item_new(NULL, NULL);
    g_menu_item_set_attribute(theme_item, "custom", "s", "theme-options");
    g_menu_append_item(appearance, theme_item);
    g_object_unref(theme_item);
    g_menu_append_submenu(menu, "Appearance", G_MENU_MODEL(appearance));
    g_object_unref(appearance);

    GMenu *diagnostics = g_menu_new();
    GMenu *report = g_menu_new();
    GMenu *report_options = g_menu_new();
    /* A custom widget inside the native submenu avoids the automatic
     * popdown performed by GtkPopoverMenu on ordinary action rows. */
    GMenuItem *options_item = g_menu_item_new(NULL, NULL);
    g_menu_item_set_attribute(options_item, "custom", "s", "report-options");
    g_menu_append_item(report_options, options_item);
    g_object_unref(options_item);
    g_menu_append_section(report, NULL, G_MENU_MODEL(report_options));
    g_object_unref(report_options);
    GMenu *generate = g_menu_new();
    g_menu_append(generate, "Generate Report", "win.report");
    g_menu_append_section(report, NULL, G_MENU_MODEL(generate));
    g_object_unref(generate);
    g_menu_append_submenu(diagnostics, "System Report", G_MENU_MODEL(report));
    g_object_unref(report);
    g_menu_append(diagnostics, "Debug Info", "win.debug");
    g_menu_append(diagnostics, "PM Profiler", "win.profiler");
    g_menu_append(diagnostics, "Developer Mode", "win.developer");
    g_menu_append_section(menu, NULL, G_MENU_MODEL(diagnostics));
    g_object_unref(diagnostics);

    GtkWidget *button = gtk_menu_button_new();
    gtk_menu_button_set_icon_name(GTK_MENU_BUTTON(button), "open-menu-symbolic");
    gtk_menu_button_set_menu_model(GTK_MENU_BUTTON(button), G_MENU_MODEL(menu));
    gtk_widget_add_css_class(button, "app-menu-button");
    GtkPopover *popover = gtk_menu_button_get_popover(GTK_MENU_BUTTON(button));
    if (popover) gtk_widget_add_css_class(GTK_WIDGET(popover), "app-menu-popup");
    if (GTK_IS_POPOVER_MENU(popover)) {
        static const struct { const char *label; const char *target; } themes[] = {
            {"System", "system"}, {"Light", "light"}, {"Dark", "dark"},
            {"TuxTimings (Original)", "original"}, {"TuxTimings Green", "green"}
        };
        GtkWidget *theme_checks = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2);
        gtk_widget_set_margin_start(theme_checks, 8);
        gtk_widget_set_margin_end(theme_checks, 8);
        GtkCheckButton *first_theme = NULL;
        for (size_t i = 0; i < G_N_ELEMENTS(themes); i++) {
            GtkWidget *check = gtk_check_button_new_with_label(themes[i].label);
            if (first_theme)
                gtk_check_button_set_group(GTK_CHECK_BUTTON(check), first_theme);
            else
                first_theme = GTK_CHECK_BUTTON(check);
            gtk_actionable_set_action_target_value(GTK_ACTIONABLE(check),
                                                   g_variant_new_string(themes[i].target));
            gtk_actionable_set_action_name(GTK_ACTIONABLE(check), "win.theme");
            gtk_box_append(GTK_BOX(theme_checks), check);
        }
        if (!gtk_popover_menu_add_child(GTK_POPOVER_MENU(popover), theme_checks, "theme-options")) {
            g_warning("Could not install Appearance menu options");
            g_object_ref_sink(theme_checks);
            g_object_unref(theme_checks);
        }
        static const struct { const char *label; const char *action; } options[] = {
            {"System Configuration", "win.report-system"},
            {"DRAM Timings & Electrical", "win.report-dram"},
            {"SPD Modules & Profiles", "win.report-spd"},
            {"CPU / PBO", "win.report-pbo"},
            {"Operating Voltages", "win.report-voltages"},
            {"Live Telemetry", "win.report-live"}
        };
        GtkWidget *checks = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2);
        gtk_widget_set_margin_start(checks, 8);
        gtk_widget_set_margin_end(checks, 8);
        for (size_t i = 0; i < G_N_ELEMENTS(options); i++) {
            GtkWidget *check = gtk_check_button_new_with_label(options[i].label);
            gtk_actionable_set_action_name(GTK_ACTIONABLE(check), options[i].action);
            gtk_box_append(GTK_BOX(checks), check);
        }
        if (!gtk_popover_menu_add_child(GTK_POPOVER_MENU(popover), checks, "report-options")) {
            g_warning("Could not install System Report menu options");
            g_object_ref_sink(checks);
            g_object_unref(checks);
        }
    }
    gtk_widget_set_tooltip_text(button, "Application menu");
    g_object_unref(menu);
    return button;
}

/* ── Benchmark tab ──────────────────────────────────────────────────── */

typedef struct {
    app_widgets_t  *w;
    bench_results_t results;
} bench_job_t;

static gboolean bench_done(gpointer data)
{
    bench_job_t *job = data;
    app_widgets_t *w = job->w;
    bench_results_t *r = &job->results;

    set_label_fmt(w->lbl_bench_lat_l1,   "%.1f ns",  r->lat_l1_ns);
    set_label_fmt(w->lbl_bench_lat_l2,   "%.1f ns",  r->lat_l2_ns);
    set_label_fmt(w->lbl_bench_lat_l3,   "%.1f ns",  r->lat_l3_ns);
    set_label_fmt(w->lbl_bench_lat_dram, "%.1f ns",  r->lat_dram_ns);
    set_label_fmt(w->lbl_bench_bw_read,  "%.0f MB/s", r->bw_read_mbs);
    set_label_fmt(w->lbl_bench_bw_write, "%.0f MB/s", r->bw_write_mbs);
    set_label_fmt(w->lbl_bench_bw_copy,  "%.0f MB/s", r->bw_copy_mbs);

    set_label_text(w->lbl_bench_status, "Done");
    gtk_widget_set_sensitive(w->btn_bench_run, TRUE);
    free(job);
    return G_SOURCE_REMOVE;
}

static gpointer bench_thread(gpointer data)
{
    bench_job_t *job = data;
    bench_run(&job->results);
    g_idle_add(bench_done, job);
    return NULL;
}

static void on_bench_run(GtkButton *btn, gpointer user_data)
{
    app_widgets_t *w = user_data;
    gtk_widget_set_sensitive(GTK_WIDGET(btn), FALSE);
    set_label_text(w->lbl_bench_status, "Running…");

    bench_job_t *job = malloc(sizeof(*job));
    if (!job) {
        set_label_text(w->lbl_bench_status, "Out of memory");
        gtk_widget_set_sensitive(GTK_WIDGET(btn), TRUE);
        return;
    }
    job->w = w;
    memset(&job->results, 0, sizeof(job->results));
    g_thread_unref(g_thread_new("bench", bench_thread, job));
}

/* ── Pi benchmark tab ───────────────────────────────────────────────── */

typedef struct {
    app_widgets_t *w;
    pi_results_t   results;
    int            n_digits;
} pi_job_t;

static gboolean pi_done(gpointer data)
{
    pi_job_t *job = data;
    app_widgets_t *w = job->w;
    pi_results_t *r = &job->results;

    if (r->time_sec < 1.0)
        set_label_fmt(w->lbl_pi_time, "%.1f ms", r->time_sec * 1000.0);
    else
        set_label_fmt(w->lbl_pi_time, "%.3f s", r->time_sec);

    set_label_text(w->lbl_pi_status, "Done");
    gtk_widget_set_sensitive(w->btn_pi_run, TRUE);
    gtk_widget_set_sensitive(w->combo_pi_digits, TRUE);
    free(job);
    return G_SOURCE_REMOVE;
}

static gpointer pi_thread(gpointer data)
{
    pi_job_t *job = data;
    pi_bench_run(job->n_digits, &job->results);
    g_idle_add(pi_done, job);
    return NULL;
}

static void on_pi_run(GtkButton *btn, gpointer user_data)
{
    app_widgets_t *w = user_data;
    gtk_widget_set_sensitive(GTK_WIDGET(btn), FALSE);
    gtk_widget_set_sensitive(w->combo_pi_digits, FALSE);
    set_label_text(w->lbl_pi_status, "Running…");

    static const int digit_counts[] = { 1000000, 10000000, 100000000, 200000000 };
    guint sel = gtk_drop_down_get_selected(GTK_DROP_DOWN(w->combo_pi_digits));
    if (sel >= G_N_ELEMENTS(digit_counts)) sel = 0;

    pi_job_t *job = malloc(sizeof(*job));
    if (!job) {
        set_label_text(w->lbl_pi_status, "Out of memory");
        gtk_widget_set_sensitive(GTK_WIDGET(btn), TRUE);
        gtk_widget_set_sensitive(w->combo_pi_digits, TRUE);
        return;
    }
    job->w        = w;
    job->n_digits = digit_counts[sel];
    memset(&job->results, 0, sizeof(job->results));
    g_thread_unref(g_thread_new("pi", pi_thread, job));
}

static GtkWidget *build_bench_tab(app_widgets_t *w)
{
    GtkWidget *vbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
    gtk_widget_set_margin_top(vbox, 8);
    gtk_widget_set_margin_start(vbox, 8);
    gtk_widget_set_margin_end(vbox, 8);
    gtk_widget_set_margin_bottom(vbox, 8);

    /* Run button row */
    GtkWidget *btn_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    w->btn_bench_run = gtk_button_new_with_label("Run Benchmark");
    g_signal_connect(w->btn_bench_run, "clicked", G_CALLBACK(on_bench_run), w);
    w->lbl_bench_status = make_label("Ready", "header-muted");
    gtk_widget_set_valign(w->lbl_bench_status, GTK_ALIGN_CENTER);
    gtk_box_append(GTK_BOX(btn_row), w->btn_bench_run);
    gtk_box_append(GTK_BOX(btn_row), w->lbl_bench_status);
    gtk_box_append(GTK_BOX(vbox), btn_row);

    /* Two-column row: Latency | Bandwidth */
    GtkWidget *cols = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 4);
    gtk_widget_set_hexpand(cols, TRUE);
    gtk_box_set_homogeneous(GTK_BOX(cols), TRUE);

    /* Latency section */
    GtkWidget *lat_box = make_section_box();
    {
        GtkWidget *title = make_label("Cache & DRAM Latency", "section-title");
        gtk_box_append(GTK_BOX(lat_box), title);

        GtkWidget *g = gtk_grid_new();
        gtk_grid_set_row_spacing(GTK_GRID(g), 4);
        gtk_grid_set_column_spacing(GTK_GRID(g), 8);
        int r = 0;
        grid_row(g, r++, "L1 Cache:",  &w->lbl_bench_lat_l1);
        grid_row(g, r++, "L2 Cache:",  &w->lbl_bench_lat_l2);
        grid_row(g, r++, "L3 Cache:",  &w->lbl_bench_lat_l3);
        grid_row(g, r++, "DRAM:",       &w->lbl_bench_lat_dram);
        gtk_box_append(GTK_BOX(lat_box), g);
    }

    /* Bandwidth section */
    GtkWidget *bw_box = make_section_box();
    {
        GtkWidget *title = make_label("DRAM Bandwidth", "section-title");
        gtk_box_append(GTK_BOX(bw_box), title);

        GtkWidget *g = gtk_grid_new();
        gtk_grid_set_row_spacing(GTK_GRID(g), 4);
        gtk_grid_set_column_spacing(GTK_GRID(g), 8);
        int r = 0;
        grid_row(g, r++, "Read:",  &w->lbl_bench_bw_read);
        grid_row(g, r++, "Write:", &w->lbl_bench_bw_write);
        grid_row(g, r++, "Copy:",  &w->lbl_bench_bw_copy);
        gtk_box_append(GTK_BOX(bw_box), g);
    }

    gtk_box_append(GTK_BOX(cols), lat_box);
    gtk_box_append(GTK_BOX(cols), bw_box);
    gtk_box_append(GTK_BOX(vbox), cols);

    /* ── Pi benchmark section ─────────────────────────────────────────── */
    GtkWidget *pi_box = make_section_box();
    gtk_widget_set_hexpand(pi_box, TRUE);

    GtkWidget *pi_title = make_label("Pi Computation", "section-title");
    gtk_box_append(GTK_BOX(pi_box), pi_title);

    /* Controls: [digit dropdown] [Run Pi button] [status] */
    GtkWidget *pi_ctrl = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_widget_set_margin_top(pi_ctrl, 4);

    static const char *digit_opts[] = { "1 M digits", "10 M digits", "100 M digits", "200 M digits", NULL };
    w->combo_pi_digits = gtk_drop_down_new_from_strings(digit_opts);
    gtk_drop_down_set_selected(GTK_DROP_DOWN(w->combo_pi_digits), 0); /* default: 1 M */

    w->btn_pi_run = gtk_button_new_with_label("Run Pi");
    g_signal_connect(w->btn_pi_run, "clicked", G_CALLBACK(on_pi_run), w);

    w->lbl_pi_status = make_label("Ready", "header-muted");
    gtk_widget_set_valign(w->lbl_pi_status, GTK_ALIGN_CENTER);

    gtk_box_append(GTK_BOX(pi_ctrl), w->combo_pi_digits);
    gtk_box_append(GTK_BOX(pi_ctrl), w->btn_pi_run);
    gtk_box_append(GTK_BOX(pi_ctrl), w->lbl_pi_status);
    gtk_box_append(GTK_BOX(pi_box), pi_ctrl);

    /* Results grid */
    GtkWidget *pi_grid = gtk_grid_new();
    gtk_grid_set_row_spacing(GTK_GRID(pi_grid), 4);
    gtk_grid_set_column_spacing(GTK_GRID(pi_grid), 8);
    gtk_widget_set_margin_top(pi_grid, 4);
    {
        int pr = 0;
        grid_row(pi_grid, pr++, "Time:", &w->lbl_pi_time);
    }
    gtk_box_append(GTK_BOX(pi_box), pi_grid);

    gtk_box_append(GTK_BOX(vbox), pi_box);

    return vbox;
}

/* Module dropdown selection changed */
static void on_module_changed(GtkDropDown *dropdown, GParamSpec *pspec, gpointer user_data)
{
    (void)pspec;
    app_widgets_t *w = (app_widgets_t *)user_data;
    w->selected_module = (int)gtk_drop_down_get_selected(dropdown);
    spd_update_for_module(w);   /* SPD page follows the selected DIMM */
}

/* ── App activate ───────────────────────────────────────────────────── */

static app_widgets_t s_widgets;
static guint s_refresh_id;

static void on_window_destroy(GtkWidget *win, gpointer data)
{
    (void)win; (void)data;
    if (s_refresh_id) {
        g_source_remove(s_refresh_id);
        s_refresh_id = 0;
    }
    s_widgets.window = NULL;
}

static void on_activate(GtkApplication *app, gpointer user_data)
{
    (void)user_data;
    app_widgets_t *w = &s_widgets;
    if (w->window) {
        gtk_window_present(GTK_WINDOW(w->window));
        return;
    }
    memset(w, 0, sizeof(*w));
    w->selected_module = 0;

    /* GTK resets LC_NUMERIC; force C locale for dot decimal separators */
    setlocale(LC_NUMERIC, "C");

    load_css();

    /* Undo the font-DPI doubling that occurs when elevated on Wayland */
    fix_elevated_wayland_dpi();

    /* Window */
    w->window = gtk_application_window_new(app);
    gtk_window_set_title(GTK_WINDOW(w->window), "TuxTimings");
    gtk_window_set_default_size(GTK_WINDOW(w->window), 800, 830);
    gtk_window_set_resizable(GTK_WINDOW(w->window), TRUE);
    gtk_widget_set_size_request(GTK_WIDGET(w->window), 640, 640);

    /* Window icon: use icon theme name (works when installed to hicolor) */
    gtk_window_set_icon_name(GTK_WINDOW(w->window), "tuxtimings");

    /* Main layout */
    GtkWidget *main_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);
    gtk_widget_set_margin_start(main_box, 8);
    gtk_widget_set_margin_end(main_box, 8);
    gtk_widget_set_margin_top(main_box, 4);
    gtk_widget_set_margin_bottom(main_box, 6);
    gtk_window_set_child(GTK_WINDOW(w->window), main_box);

    /* Header */
    GtkWidget *header = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2);
    GtkWidget *header_top = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    w->lbl_cpu_name = make_label("TuxTimings", "header-title");
    gtk_widget_set_hexpand(w->lbl_cpu_name, TRUE);
    gtk_box_append(GTK_BOX(header_top), w->lbl_cpu_name);

    /* Module dropdown */
    const char *placeholder[] = {"(detecting...)", NULL};
    GtkStringList *module_model = gtk_string_list_new(placeholder);
    w->combo_modules = gtk_drop_down_new(G_LIST_MODEL(module_model), NULL);
    gtk_widget_set_size_request(w->combo_modules, 200, -1);
    g_signal_connect(w->combo_modules, "notify::selected", G_CALLBACK(on_module_changed), w);
    gtk_box_append(GTK_BOX(header_top), w->combo_modules);

    g_object_set_data(G_OBJECT(w->window), "app-widgets", w);
    gtk_box_append(GTK_BOX(header_top), build_app_menu(w->window));
    gtk_box_append(GTK_BOX(header), header_top);

    w->lbl_codename = make_label("", "header-muted");
    gtk_box_append(GTK_BOX(header), w->lbl_codename);

    /* Board info row: board string left, version right */
    GtkWidget *board_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    w->lbl_board_info = make_label("", "footer-muted");
    gtk_widget_set_hexpand(w->lbl_board_info, TRUE);
    gtk_label_set_ellipsize(GTK_LABEL(w->lbl_board_info), PANGO_ELLIPSIZE_END);
    GtkWidget *lbl_version = make_label(APP_VERSION_SHORT, "footer-muted");
    gtk_widget_set_tooltip_text(lbl_version, APP_VERSION);
    gtk_widget_set_hexpand(lbl_version, FALSE);
    gtk_widget_set_margin_start(lbl_version, 8);
    gtk_label_set_xalign(GTK_LABEL(lbl_version), 1.0f);
    gtk_box_append(GTK_BOX(board_row), w->lbl_board_info);
    gtk_box_append(GTK_BOX(board_row), lbl_version);
    gtk_box_append(GTK_BOX(header), board_row);
    gtk_box_append(GTK_BOX(main_box), header);

    /* Notebook (tabs) */
    GtkWidget *notebook = gtk_notebook_new();
    gtk_widget_set_vexpand(notebook, TRUE);
    GtkWidget *ram_tab = build_ram_tab(w);
    gtk_notebook_append_page(GTK_NOTEBOOK(notebook), ram_tab, gtk_label_new("RAM"));

    GtkWidget *cpu_scroll = make_scrollable_page(build_cpu_tab(w));
    gtk_notebook_append_page(GTK_NOTEBOOK(notebook), cpu_scroll, gtk_label_new("CPU"));
    gtk_notebook_append_page(GTK_NOTEBOOK(notebook), build_pbo_tab(w), gtk_label_new("PBO"));

    GtkWidget *bench_scroll = make_scrollable_page(build_bench_tab(w));
    gtk_notebook_append_page(GTK_NOTEBOOK(notebook), bench_scroll, gtk_label_new("Benchmark"));

    /* SPD lives in the RAM tab's second row (Timings | Config/Electrical | SPD) */

    developer_page = build_diagnostic_panel(&developer_scroll, &developer_buffer);
    gtk_notebook_append_page(GTK_NOTEBOOK(notebook), developer_page, gtk_label_new("PM Table (Developer)"));
    gtk_widget_set_visible(developer_page, developer_enabled);

    gtk_box_append(GTK_BOX(main_box), notebook);
    GtkWidget *legend = make_label("* Unverified SMU mapping or candidate.", "footer-muted");
    gtk_label_set_wrap(GTK_LABEL(legend), TRUE);
    gtk_box_append(GTK_BOX(main_box), legend);

    /* Acquisition metadata for fields using the ordinary text setters. */
    field_source(w->lbl_cpu_name, "Method: CPU identification (backend CPU info)");
    field_source(w->lbl_codename, "Method: sysfs /sys/kernel/ryzen_smu_drv/{codename,version,pm_table_version}");
    field_source(w->lbl_board_info, "Method: SMBIOS/DMI board and BIOS metadata; AGESA detection");
    field_source(w->lbl_speed, "Method: UMC timing-derived memory speed; fallback PM MCLK or SMBIOS configured speed");
    field_source(w->lbl_bclk, "Method: SMBIOS BIOS BCLK; fallback /dev/cpu/0/msr");
    field_source(w->lbl_spd_temp, "Method: sysfs /sys/class/hwmon/*/temp1_input (spd5118)");
    field_source(w->lbl_capacity, "Method: SMBIOS/DMI memory device metadata");
    field_source(w->lbl_manufacturer, "Method: SMBIOS/DMI memory device metadata");
    field_source(w->lbl_part_number, "Method: SMBIOS/DMI memory device metadata");
    field_source(w->lbl_serial_number, "Method: SMBIOS/DMI memory device metadata");
    field_source(w->lbl_rank, "Method: SMBIOS/DMI memory device metadata");
    field_source(w->lbl_footer_type, "Method: CPU codename to memory type mapping");
    field_source(w->lbl_gdm, "Method: SMN UMC register decoding; slot labels resolved against SMBIOS");
    field_source(w->lbl_powerdown, "Method: SMN UMC register decoding; slot labels resolved against SMBIOS");
    field_source(w->lbl_channel_note, "Method: SMN UMC register decoding; slot labels resolved against SMBIOS");
    field_source(w->lbl_dimm_channel, "Method: SMN UMC register decoding; slot labels resolved against SMBIOS");
    field_source(w->lbl_channel_ranks, "Method: SMN UMC register decoding; slot labels resolved against SMBIOS");
    field_source(w->lbl_memclk_ratio, "Method: SMN UMC register decoding; slot labels resolved against SMBIOS");
    field_source(w->lbl_trfc_ns, "Method: SMN UMC register decoding; slot labels resolved against SMBIOS");
    field_source(w->lbl_pbo_thermal, "Method: PM table Tctl or hwmon CPU temperature overlay");
    field_source(w->lbl_pbo_scalar, "Method: RSMU GET 0x6D via ryzen_smu_drv");
    field_source(w->lbl_pbo_smu_fmax, "Method: RSMU GET 0x6E via ryzen_smu_drv");
    field_source(w->lbl_config_fmax, "Method: maximum of decoded PM table per-core boost limits");
    field_source(w->lbl_bench_lat_l1, "Method: local memory benchmark (bench.c / tuxbench)");
    field_source(w->lbl_bench_lat_l2, "Method: local memory benchmark (bench.c / tuxbench)");
    field_source(w->lbl_bench_lat_l3, "Method: local memory benchmark (bench.c / tuxbench)");
    field_source(w->lbl_bench_lat_dram, "Method: local memory benchmark (bench.c / tuxbench)");
    field_source(w->lbl_bench_bw_read, "Method: local memory benchmark (bench.c / tuxbench)");
    field_source(w->lbl_bench_bw_write, "Method: local memory benchmark (bench.c / tuxbench)");
    field_source(w->lbl_bench_status, "Method: local benchmark job state");
    field_source(w->lbl_pi_status, "Method: local benchmark job state");
    field_source(w->lbl_pi_time, "Method: local GMP pi benchmark elapsed time");
    for (int i = 0; i < MAX_CORES; i++) {
        field_source(w->lbl_core_load[i], "Method: /proc/stat deltas; per-logical-CPU utilization");
        field_source(w->lbl_core_t[i], "Method: PM table core temperature or sysfs hwmon Core N temperature overlay");
        field_source(w->lbl_core_co[i], "Method: RSMU GET 0xD5, per-core PSM margin");
        field_source(w->lbl_core_cppc[i], "Method: Linux CPPC sysfs ranking");
        field_source(w->lbl_core_highest[i], "Method: Linux CPPC sysfs highest performance");
        field_source(w->lbl_core_fmax[i], "Method: PM table per-core boost limit");
    }
    for (int i = 0; i < 5; i++) for (int j = 0; j < 3; j++)
        field_source(w->lbl_curve_shaper[i][j], "Method: RSMU GET 0x84, decoded frequency and temperature tier");
    for (int c = 0; c < 2; c++) {
        field_source(w->lbl_ccd_telemetry[0][c], "Method: maximum of PM table core clocks in CCD");
        field_source(w->lbl_ccd_telemetry[1][c], "Method: sum of PM table core power in CCD");
        field_source(w->lbl_ccd_telemetry[2][c], "Method: mean of PM table core C0 residency in CCD");
        field_source(w->lbl_ccd_telemetry[3][c], "Method: mean of PM table core CC6 residency in CCD");
        field_source(w->lbl_ccd_telemetry[4][c], "Method: PM table CCD-local temperature lanes");
    }

    /* Initial data load */
    refresh_ui(w);
    refresh_pbo(w);
    refresh_pbo_getters(w);
    refresh_cpu_fused(w);
    refresh_ccd_research(w);
    refresh_scalar_research(w);
    refresh_developer();

    /* 1-second refresh timer */
    g_signal_connect(w->window, "destroy", G_CALLBACK(on_window_destroy), NULL);
    s_refresh_id = g_timeout_add(1000, on_refresh, w);



    gtk_window_present(GTK_WINDOW(w->window));
}

/* ── Public API ─────────────────────────────────────────────────────── */

GtkApplication *ui_create(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    GtkApplication *app = gtk_application_new("com.tuxtimings.app", G_APPLICATION_DEFAULT_FLAGS);
    g_signal_connect(app, "activate", G_CALLBACK(on_activate), NULL);
    return app;
}
