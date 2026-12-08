#include "ui_field.h"

static gboolean debug_enabled;

void telemetry_field_set_debug(gboolean enabled)
{
    debug_enabled = enabled;
}

void telemetry_field_update(telemetry_field_t field, telemetry_value_t value)
{
    gboolean uncertain = value.available &&
        (value.confidence == PM_CANDIDATE || value.confidence == PM_CONFLICTED);
    const char *plain = value.available && value.text ? value.text :
                        (field.missing ? field.missing : "N/A");
    char *text = uncertain ? g_strdup_printf("%s *", plain) : g_strdup(plain);
    char *tip = (uncertain || debug_enabled) ? g_strdup_printf("%s\nSource: %s\n%s",
        uncertain ? "Unverified — display only." : (value.available ? "Available telemetry" : "Unavailable telemetry"),
        value.source && *value.source ? value.source : "Not documented",
        value.explanation && *value.explanation ? value.explanation :
            (uncertain ? "Interpretation has not been independently validated." : "") ) : NULL;
    gtk_label_set_text(GTK_LABEL(field.label), text);
    gtk_widget_set_tooltip_text(field.label, tip ? tip :
        (gtk_label_get_ellipsize(GTK_LABEL(field.label)) != PANGO_ELLIPSIZE_NONE ? text : NULL));
    g_free(tip);
    g_free(text);
}

void telemetry_field_number(telemetry_field_t field, double number,
                            gboolean available, const char *format,
                            pm_confidence_t confidence,
                            const char *source, const char *explanation)
{
    char *text = available ? g_strdup_printf(format, number) : NULL;
    telemetry_field_update(field, (telemetry_value_t){
        text, available, confidence, source, explanation
    });
    g_free(text);
}

/* List registry alternatives explicitly; do not claim which one supplied
 * the value when the decoder exposes no selected-field provenance. */
char *telemetry_pm_provenance(const pm_layout_t *layout, pm_metric_id_t metric,
                              gboolean slots, gboolean uncertain)
{
    if (!layout) return g_strdup("PM table version unavailable");
    GString *s = g_string_new(NULL);
    g_string_append_printf(s, "Method: sysfs /sys/kernel/ryzen_smu_drv/pm_table\nPM table 0x%08X; registry %s mappings:", layout->version, uncertain ? "candidate" : "trusted");
    for (size_t i = 0; i < layout->field_count; i++) {
        const pm_field_t *f = &layout->fields[i];
        gboolean candidate = f->confidence == PM_CANDIDATE || f->confidence == PM_CONFLICTED;
        if (candidate != uncertain) continue;
        if (slots ? (f->count <= 1 || (f->metric != PM_M_CORE_VOLTAGE &&
                                      f->metric != PM_M_CORE_TEMP)) : f->metric != metric)
            continue;
        g_string_append_printf(s, "\n%s: PM[%u], %s", pm_metric_name(f->metric),
                               (unsigned)f->index, pm_confidence_name(f->confidence));
        if (f->count > 1)
            g_string_append_printf(s, " (%u slots, stride %u)", (unsigned)f->count, (unsigned)f->stride);
        if (f->source) g_string_append_printf(s, "\n%s", f->source);
        if (f->conflict) g_string_append_printf(s, "\n%s", f->conflict);
    }
    return g_string_free(s, FALSE);
}
