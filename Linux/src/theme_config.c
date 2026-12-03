#define _GNU_SOURCE
#include "theme_config.h"
#include <glib/gstdio.h>
#include <errno.h>
#include <grp.h>
#include <pwd.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/types.h>
#include <unistd.h>

#define READ_ARG  "--tuxtimings-config-read"
#define WRITE_ARG "--tuxtimings-config-write"

typedef enum {
    CONFIG_THEME, CONFIG_DEVELOPER, CONFIG_REPORT_SYSTEM, CONFIG_REPORT_DRAM,
    CONFIG_REPORT_SPD, CONFIG_REPORT_PBO, CONFIG_REPORT_VOLTAGES, CONFIG_REPORT_LIVE,
    CONFIG_COUNT
} config_field_t;

static const char *const field_names[CONFIG_COUNT] = {
    "theme", "developer", "report-system", "report-dram", "report-spd",
    "report-pbo", "report-voltages", "report-live"
};

static const char *report_key(config_field_t field)
{
    return field_names[field] + sizeof("report-") - 1;
}

static const char *valid_theme(const char *theme)
{
    static const char *names[] = {"system", "light", "dark", "original", "green"};
    for (gsize i = 0; i < G_N_ELEMENTS(names); i++)
        if (g_strcmp0(theme, names[i]) == 0) return names[i];
    return NULL;
}

static gchar *config_path(void)
{
    return g_build_filename(g_get_user_config_dir(), "TuxTimings",
                            "settings.ini", NULL);
}

static const char *default_value(config_field_t field)
{
    if (field == CONFIG_THEME) return "system";
    return field >= CONFIG_REPORT_SYSTEM && field < CONFIG_REPORT_LIVE ? "true" : "false";
}

static const char *valid_value(config_field_t field, const char *value)
{
    if (field == CONFIG_THEME) return valid_theme(value);
    if (g_strcmp0(value, "true") == 0) return "true";
    if (g_strcmp0(value, "false") == 0) return "false";
    return NULL;
}

static const char *read_config(config_field_t field)
{
    gchar *path = config_path();
    GKeyFile *key = g_key_file_new();
    const char *result = default_value(field);
    if (g_key_file_load_from_file(key, path, G_KEY_FILE_NONE, NULL)) {
        if (field == CONFIG_THEME) {
            gchar *value = g_key_file_get_string(key, "Appearance", "theme", NULL);
            const char *theme = valid_theme(value);
            if (theme) result = theme;
            g_free(value);
        } else {
            GError *error = NULL;
            gboolean enabled = g_key_file_get_boolean(key,
                field == CONFIG_DEVELOPER ? "Developer" : "SystemReport",
                field == CONFIG_DEVELOPER ? "enabled" : report_key(field), &error);
            if (!error) result = enabled ? "true" : "false";
            g_clear_error(&error);
        }
    }
    g_key_file_unref(key);
    g_free(path);
    return result;
}

static gboolean write_config(config_field_t field, const char *value)
{
    if (!valid_value(field, value) || geteuid() == 0) return FALSE;
    gchar *path = config_path();
    gchar *dir = g_path_get_dirname(path);
    GKeyFile *key = g_key_file_new();
    gboolean ok = FALSE;
    if (g_mkdir_with_parents(dir, 0700) == 0) {
        /* Updating one preference preserves the other settings. */
        g_key_file_load_from_file(key, path, G_KEY_FILE_KEEP_COMMENTS, NULL);
        if (field == CONFIG_THEME)
            g_key_file_set_string(key, "Appearance", "theme", value);
        else
            g_key_file_set_boolean(key,
                field == CONFIG_DEVELOPER ? "Developer" : "SystemReport",
                field == CONFIG_DEVELOPER ? "enabled" : report_key(field),
                g_str_equal(value, "true"));
        ok = g_key_file_save_to_file(key, path, NULL);
    }
    g_key_file_unref(key);
    g_free(dir);
    g_free(path);
    return ok;
}

int theme_config_helper(int argc, char **argv)
{
    if (argc < 2) return -1;
    gboolean read = g_str_equal(argv[1], READ_ARG);
    gboolean write = g_str_equal(argv[1], WRITE_ARG);
    if (!read && !write) return -1;
    /* Only allow known preferences, with unprivileged file I/O. */
    if (geteuid() == 0 || getuid() == 0) return 1;
    if ((read && argc != 3) || (write && argc != 4)) return 1;
    config_field_t field = CONFIG_COUNT;
    for (int i = 0; i < CONFIG_COUNT; i++)
        if (g_str_equal(argv[2], field_names[i])) { field = (config_field_t)i; break; }
    if (field == CONFIG_COUNT) return 1;
    if (read) {
        puts(read_config(field));
        return 0;
    }
    return write_config(field, argv[3]) ? 0 : 1;
}

typedef struct { uid_t uid; gid_t gid; } config_identity_t;

static void drop_identity(gpointer data)
{
    const config_identity_t *id = data;
    /* This runs in the spawned child before exec: no GTK/GLib calls. */
    if (setgroups(0, NULL) != 0 || setgid(id->gid) != 0 ||
        setuid(id->uid) != 0 || geteuid() == 0 || getuid() == 0)
        _exit(126);
}

/* Root UI is launched by pkexec (or sudo). Use only a nonzero invoking
 * UID and its passwd entry, never a root-owned config in the user's home. */
static gboolean run_user_helper(config_field_t field, const char *value, gchar **output)
{
    const char *uid_text = g_getenv("PKEXEC_UID");
    if (!uid_text || !*uid_text) uid_text = g_getenv("SUDO_UID");
    if (!uid_text || !*uid_text) return FALSE;
    for (const char *p = uid_text; *p; p++)
        if (*p < '0' || *p > '9') return FALSE;
    char *end;
    errno = 0;
    unsigned long long n = strtoull(uid_text, &end, 10);
    if (errno || *end || n == 0 || (unsigned long long)(uid_t)n != n ||
        (uid_t)n == (uid_t)-1) return FALSE;
    struct passwd *pw = getpwuid((uid_t)n);
    if (!pw || !pw->pw_dir || !g_path_is_absolute(pw->pw_dir)) return FALSE;

    config_identity_t id = {pw->pw_uid, pw->pw_gid};
    gchar *home = g_strdup_printf("HOME=%s", pw->pw_dir);
    gchar *xdg = NULL;
    const char *config = g_getenv("XDG_CONFIG_HOME");
    if (config && g_path_is_absolute(config))
        xdg = g_strdup_printf("XDG_CONFIG_HOME=%s", config);
    gchar *env[] = {home, xdg, NULL};
    gchar *args[] = {"/proc/self/exe", (gchar *)(value ? WRITE_ARG : READ_ARG),
                     (gchar *)field_names[field],
                     (gchar *)value, NULL};
    gint status = 0;
    gboolean ok = g_spawn_sync(NULL, args, env, G_SPAWN_STDERR_TO_DEV_NULL,
                               drop_identity, &id, output, NULL, &status, NULL);
    g_free(home);
    g_free(xdg);
    return ok && g_spawn_check_wait_status(status, NULL);
}

static const char *load_value(config_field_t field)
{
    if (geteuid() != 0) return read_config(field);
    gchar *output = NULL;
    const char *value = NULL;
    if (run_user_helper(field, NULL, &output) && output)
        value = valid_value(field, g_strstrip(output));
    g_free(output);
    return value ? value : default_value(field);
}

static gboolean save_value(config_field_t field, const char *value)
{
    if (!valid_value(field, value)) return FALSE;
    if (geteuid() != 0) return write_config(field, value);
    gchar *output = NULL;
    gboolean ok = run_user_helper(field, value, &output);
    g_free(output);
    return ok;
}

const char *theme_config_load(void)
{
    return load_value(CONFIG_THEME);
}

gboolean theme_config_save(const char *theme)
{
    return save_value(CONFIG_THEME, theme);
}

gboolean developer_config_load(void)
{
    return g_str_equal(load_value(CONFIG_DEVELOPER), "true");
}

gboolean developer_config_save(gboolean enabled)
{
    return save_value(CONFIG_DEVELOPER, enabled ? "true" : "false");
}

static config_field_t report_field(const char *action)
{
    for (int i = CONFIG_REPORT_SYSTEM; i < CONFIG_COUNT; i++)
        if (g_strcmp0(action, field_names[i]) == 0) return (config_field_t)i;
    return CONFIG_COUNT;
}

gboolean report_config_load(const char *action)
{
    config_field_t field = report_field(action);
    return field != CONFIG_COUNT && g_str_equal(load_value(field), "true");
}

gboolean report_config_save(const char *action, gboolean enabled)
{
    config_field_t field = report_field(action);
    return field != CONFIG_COUNT && save_value(field, enabled ? "true" : "false");
}
