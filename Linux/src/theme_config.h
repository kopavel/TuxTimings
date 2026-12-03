#ifndef THEME_CONFIG_H
#define THEME_CONFIG_H

#include <glib.h>

/* The returned theme is a static, validated identifier. */
const char *theme_config_load(void);
gboolean theme_config_save(const char *theme);
gboolean developer_config_load(void);
gboolean developer_config_save(gboolean enabled);
gboolean report_config_load(const char *action);
gboolean report_config_save(const char *action, gboolean enabled);
/* Internal nonprivileged helper. -1 means normal application startup. */
int theme_config_helper(int argc, char **argv);

#endif
