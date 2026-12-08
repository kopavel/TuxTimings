#ifndef UI_FIELD_H
#define UI_FIELD_H
#include <gtk/gtk.h>
#include "pm_layouts.h"

/* A presentation value carries its confidence and provenance, not markup.
 * The renderer owns the marker and tooltip for every unverified value. */
typedef struct {
    const char *text;
    gboolean available;
    pm_confidence_t confidence;
    const char *source;
    const char *explanation;
} telemetry_value_t;

typedef struct {
    GtkWidget *label;
    const char *missing;
} telemetry_field_t;

void telemetry_field_set_debug(gboolean enabled);
void telemetry_field_update(telemetry_field_t field, telemetry_value_t value);
void telemetry_field_number(telemetry_field_t field, double number,
                            gboolean available, const char *format,
                            pm_confidence_t confidence,
                            const char *source, const char *explanation);
char *telemetry_pm_provenance(const pm_layout_t *layout, pm_metric_id_t metric,
                              gboolean slots, gboolean uncertain);
#endif
