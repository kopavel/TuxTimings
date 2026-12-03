#include "build_version.h"
#define _GNU_SOURCE
#include <gtk/gtk.h>
#include <gio/gio.h>
#include <sched.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <math.h>
#include <errno.h>
#include <stdlib.h>
#include <sys/types.h>
#include <fcntl.h>
#include <glob.h>
#include "pm_table.h"
#include "pbo_config.h"

#define PM_PATH "/sys/kernel/ryzen_smu_drv/"
typedef struct {
    GtkWidget *win, *status, *button, *overall_progress, *phase_progress;
    guint timer;
    FILE *file;
    char *path;
    uint32_t version;
    int words, ncpu, ngroup, ncore, phase, tick;
    int cpu[CPU_SETSIZE], group[CPU_SETSIZE], core[CPU_SETSIZE];
    int group_id[CPU_SETSIZE], core_id[CPU_SETSIZE];
    GThread *workers[CPU_SETSIZE];
    gint stop, failed, heartbeat, watchdog_failed;
    gint init_stage, init_cancel;
    gboolean initializing, close_pending;
    guint init_timer;
    char tctl_path[640];
    gint64 start, phase_start;
    float baseline;
    char error[160];
} profiler_t;
typedef struct { profiler_t *p; int cpu; } worker_t;

static void report_co(profiler_t *p)
{
    int values[16];
    bool valid[16];
    pm_read_co(p->version, p->ncore, p->ngroup, values, valid, p->file);
    pbo_candidates_t candidates;
    if (p->version == 0x00620205) {
        backend_read_pbo_candidates(&candidates);
        pbo_report_candidates(p->file, &candidates);
    }
}

static int sysint(const char *path)
{
    FILE *f = fopen(path, "r");
    int n = -1;
    if (f) { if (fscanf(f, "%d", &n) != 1) n = -1; fclose(f); }
    return n;
}

/* Use an independent, explicitly labelled CPU control temperature. */
static gboolean find_tctl(profiler_t *p)
{
    glob_t paths = {0};
    gboolean found = FALSE;
    if (glob("/sys/class/hwmon/hwmon*/temp*_label", 0, NULL, &paths) == 0) {
        for (size_t i = 0; i < paths.gl_pathc && !found; i++) {
            const char *labelpath = paths.gl_pathv[i];
            char *dir = g_path_get_dirname(labelpath);
            char *namepath = g_build_filename(dir, "name", NULL);
            char *name = NULL, *label = NULL;
            if (g_file_get_contents(namepath, &name, NULL, NULL) &&
                (!strcmp(g_strstrip(name), "k10temp") || !strcmp(name, "zenpower")) &&
                g_file_get_contents(labelpath, &label, NULL, NULL) &&
                !g_ascii_strcasecmp(g_strstrip(label), "Tctl")) {
                size_t len = strlen(labelpath);
                if (len >= 6 && len + 1 < sizeof(p->tctl_path)) {
                    snprintf(p->tctl_path, sizeof(p->tctl_path), "%.*s_input",
                             (int)(len - 6), labelpath);
                    found = TRUE;
                }
            }
            g_free(name); g_free(label); g_free(namepath); g_free(dir);
        }
    }
    globfree(&paths);
    return found;
}

static float read_tctl(const profiler_t *p)
{
    int milli = sysint(p->tctl_path);
    return milli >= 0 && milli <= 150000 ? milli / 1000.0f : NAN;
}

static int cache_group(int cpu)
{
    char path[256];
    for (int i = 0; i < 16; i++) {
        snprintf(path, sizeof(path), "/sys/devices/system/cpu/cpu%d/cache/index%d/level", cpu, i);
        if (sysint(path) != 3) continue;
        snprintf(path, sizeof(path), "/sys/devices/system/cpu/cpu%d/cache/index%d/shared_cpu_list", cpu, i);
        return sysint(path);
    }
    return -1;
}

static int intern(int *ids, int *n, int id)
{
    for (int i = 0; i < *n; i++) if (ids[i] == id) return i;
    ids[*n] = id;
    return (*n)++;
}

static gboolean topology(profiler_t *p)
{
    cpu_set_t allowed;
    if (sched_getaffinity(0, sizeof(allowed), &allowed)) return FALSE;
    for (int c = 0; c < CPU_SETSIZE; c++) {
        if (!CPU_ISSET(c, &allowed)) continue;
        char path[256];
        int g = cache_group(c);
        snprintf(path, sizeof(path), "/sys/devices/system/cpu/cpu%d/topology/thread_siblings_list", c);
        int k = sysint(path);
        if (g < 0 || k < 0) return FALSE;
        int i = p->ncpu++;
        p->cpu[i] = c;
        p->group[i] = intern(p->group_id, &p->ngroup, g);
        p->core[i] = intern(p->core_id, &p->ncore, k);
    }
    return p->ncpu > 0;
}

/* UI entry point: use the same discovered topology as the profiler. */
void pm_read_co_current(int values[MAX_CORES], bool valid[MAX_CORES])
{
    memset(valid, 0, MAX_CORES * sizeof(*valid));
    uint32_t version = 0;
    FILE *f = fopen(PM_PATH "pm_table_version", "rb");
    if (!f) return;
    if (fread(&version, sizeof(version), 1, f) != 1) version = 0;
    fclose(f);
    if (version != 0x00620205) return;

    profiler_t *p = g_new0(profiler_t, 1);
    if (topology(p) && p->ncore == 16 && p->ngroup == 2)
        pm_read_co(version, p->ncore, p->ngroup, values, valid, NULL);
    g_free(p);
}

void pbo_read_experimental_current(pbo_experimental_t *out, bool include_curve)
{
    memset(out, 0, sizeof(*out));
    uint32_t version = 0;
    FILE *f = fopen(PM_PATH "pm_table_version", "rb");
    if (!f) return;
    if (fread(&version, sizeof(version), 1, f) != 1) version = 0;
    fclose(f);
    if (version != 0x00620205) return;
    profiler_t *p = g_new0(profiler_t, 1);
    if (topology(p))
        pbo_read_experimental(version, p->ncore, p->ngroup, out, include_curve);
    g_free(p);
}

void pbo_read_fused_current(pbo_fused_t *out)
{
    memset(out, 0, sizeof(*out));
    uint32_t version = 0;
    FILE *f = fopen(PM_PATH "pm_table_version", "rb");
    if (!f) return;
    if (fread(&version, sizeof(version), 1, f) != 1) version = 0;
    fclose(f);
    if (version != 0x00620205) return;
    profiler_t *p = g_new0(profiler_t, 1);
    if (topology(p))
        pbo_read_fused(version, p->ncore, p->ngroup, out);
    g_free(p);
}

/* Use the same physical-core discovery order as the existing PBO view.
 * Read one value per SMT sibling, reject disagreements rather than
 * silently choose a thread. Restrict row mapping to the validated
 * contiguous 16-core / two-CCD topology. */
void pbo_read_cppc_current(pbo_cppc_t *out)
{
    memset(out, 0, sizeof(*out));
    profiler_t *p = g_new0(profiler_t, 1);
    if (!topology(p) || p->ncore != 16 || p->ngroup != 2) goto done;
    for (int k = 0; k < 16; k++)
        if (p->core_id[k] != k) goto done;
    bool rank_conflict[MAX_CORES] = {false};
    bool high_conflict[MAX_CORES] = {false};
    for (int i = 0; i < p->ncpu; i++) {
        int k = p->core[i], cpu = p->cpu[i];
        char path[256];
        snprintf(path, sizeof(path), "/sys/devices/system/cpu/cpu%d/cpufreq/amd_pstate_prefcore_ranking", cpu);
        int rank = sysint(path);
        snprintf(path, sizeof(path), "/sys/devices/system/cpu/cpu%d/cpufreq/amd_pstate_highest_perf", cpu);
        int high = sysint(path);
        if (high < 0) {
            snprintf(path, sizeof(path), "/sys/devices/system/cpu/cpu%d/acpi_cppc/highest_perf", cpu);
            high = sysint(path);
        }
        if (rank > 0) {
            if (out->ranking_valid[k] && out->ranking[k] != rank) rank_conflict[k] = true;
            out->ranking[k] = rank;
            out->ranking_valid[k] = true;
        }
        if (high > 0) {
            if (out->highest_valid[k] && out->highest[k] != high) high_conflict[k] = true;
            out->highest[k] = high;
            out->highest_valid[k] = true;
        }
    }
    for (int k = 0; k < 16; k++) {
        if (rank_conflict[k]) out->ranking_valid[k] = false;
        if (high_conflict[k]) out->highest_valid[k] = false;
    }
done:
    g_free(p);
}

static gpointer burn(gpointer data)
{
    worker_t *w = data;
    profiler_t *p = w->p;
    cpu_set_t set;
    CPU_ZERO(&set);
    CPU_SET(w->cpu, &set);
    g_free(w);
    if (sched_setaffinity(0, sizeof(set), &set)) {
        g_atomic_int_set(&p->failed, 1);
        return NULL;
    }
    volatile uint64_t x = 123456789;
    while (!g_atomic_int_get(&p->stop)) {
        for (int i = 0; i < 4096; i++) x = x * UINT64_C(6364136223846793005) + 1;
        /* Stop load even if the GTK thread or a kernel read stalls. */
        gint now = (gint)(g_get_monotonic_time() / G_USEC_PER_SEC);
        if ((guint)now - (guint)g_atomic_int_get(&p->heartbeat) >= 5u) {
            g_atomic_int_set(&p->watchdog_failed, 1);
            g_atomic_int_set(&p->stop, 1);
            break;
        }
    }
    return NULL;
}

static void stop_workers(profiler_t *p)
{
    g_atomic_int_set(&p->stop, 1);
    for (int i = 0; i < p->ncpu; i++) {
        if (p->workers[i]) g_thread_join(p->workers[i]);
        p->workers[i] = NULL;
    }
}

static int group_tests(const profiler_t *p) { return p->ngroup > 1 ? p->ngroup : 0; }

static int load_group(profiler_t *p)
{
    if (p->phase > 0 && p->phase <= 2*group_tests(p) && p->phase % 2)
        return (p->phase-1)/2;
    return -1;
}
static gboolean all_load(profiler_t *p) { return p->phase == 2*group_tests(p)+1; }
static int core_load(profiler_t *p)
{
    int k = p->phase - (2*group_tests(p)+3);
    return k >= 0 && k < 2*p->ncore && !(k%2) ? k/2 : -1;
}

static void start_workers(profiler_t *p)
{
    int g = load_group(p), k = core_load(p);
    g_atomic_int_set(&p->heartbeat, (gint)(g_get_monotonic_time() / G_USEC_PER_SEC));
    g_atomic_int_set(&p->stop, 0);
    for (int i = 0; i < p->ncpu; i++) {
        if (!(all_load(p) || (g >= 0 && p->group[i] == g) ||
              (k >= 0 && p->core[i] == k))) continue;
        worker_t *w = g_new(worker_t, 1);
        w->p = p; w->cpu = p->cpu[i];
        p->workers[i] = g_thread_try_new("pm-load", burn, w, NULL);
        if (!p->workers[i]) { g_free(w); g_atomic_int_set(&p->failed, 1); break; }
        if (k >= 0) break; /* one logical thread per physical core */
    }
}

static void phase_name(profiler_t *p, char *name, size_t size)
{
    int g = load_group(p), k = core_load(p);
    if (p->phase == 0) snprintf(name, size, "IDLE");
    else if (g >= 0) snprintf(name, size, "CCD%d_LOAD", g+1);
    else if (all_load(p)) snprintf(name, size, "ALL_CCD_LOAD");
    else if (k >= 0) snprintf(name, size, "CORE_%d_LOAD", p->core_id[k]);
    else if (p->phase <= 2*group_tests(p))
        snprintf(name, size, "CCD%d_COOLDOWN", p->phase/2);
    else if (p->phase == 2*group_tests(p)+2)
        snprintf(name, size, "ALL_CCD_COOLDOWN");
    else {
        int previous = (p->phase - (2*group_tests(p)+4))/2;
        if (previous >= 0 && previous < p->ncore)
            snprintf(name, size, "CORE_%d_COOLDOWN", p->core_id[previous]);
        else snprintf(name, size, "COOLDOWN");
    }
}

static gboolean snapshot(profiler_t *p, float *temp)
{
    FILE *f = fopen(PM_PATH "pm_table", "rb");
    if (!f) { snprintf(p->error, sizeof(p->error), "PM table open: %s", strerror(errno)); return FALSE; }
    float *v = g_new(float, p->words);
    size_t n = fread(v, sizeof(float), p->words, f);
    int read_error = ferror(f);
    fclose(f);
    if (read_error || n == 0) { snprintf(p->error, sizeof(p->error), "PM table read: %zu words, error=%d", n, read_error); g_free(v); return FALSE; }
    if (n != (size_t)p->words) { snprintf(p->error, sizeof(p->error), "PM table size changed: %zu vs %d words", n, p->words); g_free(v); return FALSE; }
    smu_metrics_t m;
    pm_table_read(p->version, v, p->words, p->ncore, &m);
    *temp = p->tctl_path[0] ? read_tctl(p) : (m.has_tctl ? m.tctl_c : NAN);
    if (!isfinite(*temp)) {
        if (p->tctl_path[0])
            snprintf(p->error, sizeof(p->error), "Tctl unavailable from hwmon sensor");
        else
            snprintf(p->error, sizeof(p->error),
                     "Tctl unavailable: no hwmon Tctl or decoded mapping (0x%08x)",
                     (unsigned)p->version);
        g_free(v);
        return FALSE;
    }
    if (p->tick++ == 0) {
        if (m.has_ppt_limit) fprintf(p->file, "# ppt_limit_w=%.3f\n", m.ppt_limit_w);
        if (m.has_tdc_limit) fprintf(p->file, "# tdc_limit_a=%.3f\n", m.tdc_limit_a);
        if (m.has_edc_limit) fprintf(p->file, "# edc_limit_a=%.3f\n", m.edc_limit_a);
        if (m.has_thermal_limit) fprintf(p->file, "# thermal_limit_c=%.3f\n", m.thermal_limit_c);
        if (m.fclk_mhz > 0) fprintf(p->file, "# fclk_mhz=%.3f\n", m.fclk_mhz);
        if (m.uclk_mhz > 0) fprintf(p->file, "# uclk_mhz=%.3f\n", m.uclk_mhz);
        if (m.mclk_mhz > 0) fprintf(p->file, "# mclk_mhz=%.3f\n", m.mclk_mhz);
        fprintf(p->file, "# profiler_abort_tctl_c=95\n");
        fprintf(p->file, "# tctl_source=%s\n", p->tctl_path[0] ? p->tctl_path : "decoded PM table");
        fprintf(p->file, "seconds,phase,phase_name,phase_seconds,tctl_c");
        for (int i = 0; i < p->words; i++) fprintf(p->file, ",word_%d_hex", i);
        fputc('\n', p->file);
    }
    char phase[64];
    phase_name(p, phase, sizeof(phase));
    fprintf(p->file, "%.3f,%d,%s,%.3f,%.3f", (g_get_monotonic_time()-p->start)/1e6,
            p->phase, phase, (g_get_monotonic_time()-p->phase_start)/1e6, (double)*temp);
    for (int i = 0; i < p->words; i++) {
        uint32_t bits;
        memcpy(&bits, &v[i], 4);
        fprintf(p->file, ",%08x", (unsigned)bits);
    }
    fputc('\n', p->file);
    g_free(v);
    if (fflush(p->file) || ferror(p->file)) { snprintf(p->error, sizeof(p->error), "Report write failed"); return FALSE; }
    return TRUE;
}

static void set_status(profiler_t *p, const char *message)
{
    char *markup = g_markup_printf_escaped("<span foreground=\"#E6EDF3\">%s</span>", message);
    gtk_label_set_markup(GTK_LABEL(p->status), markup);
    g_free(markup);
}

static void finish(profiler_t *p, const char *reason)
{
    stop_workers(p);
    if (p->timer) { g_source_remove(p->timer); p->timer = 0; }
    if (p->file) {
        fprintf(p->file, "# result=%s\n", reason);
        fclose(p->file); p->file = NULL;
    }
    char *msg = g_strdup_printf("%s\nReport: %s", reason, p->path ? p->path : "(none)");
    set_status(p, msg);
    g_free(msg);
    if (strcmp(reason, "Completed") == 0) {
        gtk_progress_bar_set_fraction(GTK_PROGRESS_BAR(p->overall_progress), 1.0);
        gtk_progress_bar_set_fraction(GTK_PROGRESS_BAR(p->phase_progress), 1.0);
    }
    gtk_button_set_label(GTK_BUTTON(p->button), "Close");
}

static gboolean tick(gpointer data)
{
    profiler_t *p = data;
    float t;
    if (g_atomic_int_get(&p->watchdog_failed)) {
        finish(p, "Aborted: sampling watchdog expired"); return G_SOURCE_REMOVE;
    }
    if (g_atomic_int_get(&p->failed) || !snapshot(p, &t)) {
        finish(p, g_atomic_int_get(&p->failed) ? "Aborted: worker affinity/start failed" : p->error); return G_SOURCE_REMOVE;
    }
    if (g_atomic_int_get(&p->watchdog_failed)) {
        finish(p, "Aborted: sampling watchdog expired"); return G_SOURCE_REMOVE;
    }
    g_atomic_int_set(&p->heartbeat, (gint)(g_get_monotonic_time() / G_USEC_PER_SEC));
    if (t >= 95.0f) {
        finish(p, "Aborted: Tctl reached 95 C"); return G_SOURCE_REMOVE;
    }
    if (p->phase == 0) p->baseline = t;
    int g = load_group(p), k = core_load(p);
    gboolean load = g >= 0 || k >= 0 || all_load(p);
    double elapsed = (g_get_monotonic_time()-p->phase_start)/1e6;
    char *name = g >= 0 ? g_strdup_printf("L3 group %d load", g+1) :
                 k >= 0 ? g_strdup_printf("Core %d load", k+1) :
                 all_load(p) ? g_strdup("All CPUs load") :
                 g_strdup(p->phase == 0 ? "Idle baseline" : "Cooldown");
    char *msg = g_strdup_printf("%s | %.0f s | Tctl %.1f C\nReport: %s", name, elapsed, (double)t, p->path);
    set_status(p, msg);
    g_free(msg); g_free(name);
    int total = 2*group_tests(p)+3+2*p->ncore;
    gboolean core_cooldown = !load && p->phase > 2*group_tests(p)+2;
    double duration = p->phase == 0 ? 30 : load ? (k >= 0 ? 10 : 60) : core_cooldown ? 5 : 60;
    double fraction = CLAMP(elapsed/duration, 0.0, 1.0);
    gtk_progress_bar_set_fraction(GTK_PROGRESS_BAR(p->overall_progress),
        (p->phase + fraction)/total);
    gtk_progress_bar_set_fraction(GTK_PROGRESS_BAR(p->phase_progress), fraction);
    char progress[128];
    snprintf(progress, sizeof(progress), "Phase %d / %d | Total elapsed %.0f s",
        p->phase+1, total, (g_get_monotonic_time()-p->start)/1e6);
    gtk_progress_bar_set_text(GTK_PROGRESS_BAR(p->overall_progress), progress);
    if (p->phase != 0 && !load && !core_cooldown)
        snprintf(progress, sizeof(progress), "Cooldown %.0f / 60 s | Target <= %.1f C",
            elapsed, (double)p->baseline+5);
    else
        snprintf(progress, sizeof(progress), "%.0f / %.0f s", elapsed, duration);
    gtk_progress_bar_set_text(GTK_PROGRESS_BAR(p->phase_progress), progress);
    gboolean advance = p->phase == 0 ? elapsed >= 30 :
        load ? elapsed >= (k >= 0 ? 10 : 60) :
        core_cooldown ? elapsed >= 5 :
        elapsed >= 10 && (t <= p->baseline+5 || elapsed >= 60);
    if (!advance) return G_SOURCE_CONTINUE;
    stop_workers(p);
    if (!load && p->phase != 0 && !core_cooldown && t > p->baseline+5) {
        finish(p, "Aborted: cooldown did not reach baseline +5 C"); return G_SOURCE_REMOVE;
    }
    if (++p->phase > 2*group_tests(p)+2+2*p->ncore) {
        finish(p, "Completed"); return G_SOURCE_REMOVE;
    }
    p->phase_start = g_get_monotonic_time();
    start_workers(p);
    return G_SOURCE_CONTINUE;
}

static gboolean close_profiler(GtkWindow *win, gpointer data)
{
    (void)win;
    profiler_t *p = data;
    if (p->initializing) {
        p->close_pending = TRUE;
        g_atomic_int_set(&p->init_cancel, 1);
        set_status(p, "Cancelling initialization; waiting for current I/O...");
        return TRUE;
    }
    if (p->file) finish(p, "Cancelled");
    GSimpleAction *launch = g_object_get_data(G_OBJECT(p->win), "launch");
    if (launch) g_simple_action_set_enabled(launch, TRUE);
    g_free(p->path);
    g_free(p);
    return FALSE;
}

static void cancel_profiler(GtkButton *button, gpointer data)
{
    (void)button;
    profiler_t *p = data;
    if (p->initializing) {
        g_atomic_int_set(&p->init_cancel, 1);
        set_status(p, "Cancelling initialization; waiting for current I/O...");
        return;
    }
    if (p->file) finish(p, "Cancelled");
    else gtk_window_close(GTK_WINDOW(p->win));
}

static const char *const init_messages[] = {
    "Starting initialization...", "Reading SMU PM table version...",
    "Reading raw PM table...", "Discovering CPU topology...",
    "Locating CPU temperature sensor...", "Creating report...",
    "Collecting optional PBO metadata...", "Starting idle baseline..."
};

static gboolean show_init_stage(gpointer data)
{
    profiler_t *p = data;
    if (!g_atomic_int_get(&p->init_cancel))
        set_status(p, init_messages[g_atomic_int_get(&p->init_stage)]);
    return G_SOURCE_CONTINUE;
}

static void initialize_worker(GTask *task, gpointer source, gpointer data,
                              GCancellable *cancellable)
{
    (void)source; (void)cancellable;
    profiler_t *p = data;
#define INIT_FAIL(message) do { g_task_return_new_error(task, G_IO_ERROR, G_IO_ERROR_FAILED, "%s", message); return; } while (0)
#define INIT_STAGE(n) do { if (g_atomic_int_get(&p->init_cancel)) INIT_FAIL("Cancelled"); g_atomic_int_set(&p->init_stage, n); } while (0)
    INIT_STAGE(1);
    FILE *f = fopen(PM_PATH "pm_table_version", "rb");
    if (f) { if (fread(&p->version, 4, 1, f) != 1) p->version = 0; fclose(f); }
    if (!p->version) INIT_FAIL("Cannot read PM table version");
    INIT_STAGE(2);
    f = fopen(PM_PATH "pm_table", "rb");
    if (!f) INIT_FAIL("Cannot open PM table");
    /* sysfs file sizes are not reliable; read bounded actual bytes. */
    unsigned char *raw = g_malloc(1048577);
    size_t actual = fread(raw, 1, 1048577, f);
    int read_error = ferror(f);
    fclose(f);
    g_free(raw);
    if (read_error || !actual || actual > 1048576 || actual % 4)
        INIT_FAIL("Cannot read valid PM table size");
    p->words = (int)(actual / 4);
    INIT_STAGE(3);
    if (!topology(p)) INIT_FAIL("Unsupported CPU topology");
    INIT_STAGE(4);
    find_tctl(p);
    if (p->tctl_path[0] && !isfinite(read_tctl(p)))
        INIT_FAIL("Cannot read hwmon Tctl");
    INIT_STAGE(5);
    int fd = g_file_open_tmp("tuxtimings-pm-profile-XXXXXX", &p->path, NULL);
    if (fd < 0) INIT_FAIL("Cannot create report");
    if (geteuid() == 0) {
        const char *uid_text = g_getenv("SUDO_UID");
        const char *gid_text = g_getenv("SUDO_GID");
        if (uid_text && gid_text && *uid_text && *gid_text) {
            char *ue, *ge;
            errno = 0;
            unsigned long uid = strtoul(uid_text, &ue, 10);
            unsigned long gid = strtoul(gid_text, &ge, 10);
            if (!errno && !*ue && !*ge && uid > 0 &&
                uid < (uid_t)-1 && gid < (gid_t)-1) {
                if (fchown(fd, (uid_t)uid, (gid_t)gid))
                    g_warning("Cannot change profiler report owner: %s", strerror(errno));
            }
        }
    }
    p->file = fdopen(fd, "w");
    if (!p->file) { close(fd); INIT_FAIL("Cannot open report"); }
    fprintf(p->file, "# TuxTimings Build: %s\n", APP_VERSION);
    fprintf(p->file, "# PM profiler v6; version=0x%08x; words=%d; groups=%d; cores=%d\n",
            (unsigned)p->version, p->words, p->ngroup, p->ncore);
    for (int i = 0; i < p->ncpu; i++)
        fprintf(p->file, "# cpu=%d group=%d core=%d\n", p->cpu[i], p->group[i], p->core[i]);
    fprintf(p->file, "# phases: 0 idle; odd 1..%d group loads, even cooldown; %d all load; %d cooldown; from %d alternating core load/cooldown\n",
            2*group_tests(p), 2*group_tests(p)+1, 2*group_tests(p)+2, 2*group_tests(p)+3);
    if (fflush(p->file) || ferror(p->file)) INIT_FAIL("Cannot write report header");
    INIT_STAGE(6);
    report_co(p);
    if (fflush(p->file) || ferror(p->file)) INIT_FAIL("Cannot write report header");
    INIT_STAGE(7);

    g_task_return_boolean(task, TRUE);
#undef INIT_STAGE
#undef INIT_FAIL
}

static void initialized(GObject *source, GAsyncResult *result, gpointer data)
{
    (void)source;
    profiler_t *p = data;
    GError *error = NULL;
    gboolean ok = g_task_propagate_boolean(G_TASK(result), &error);
    g_source_remove(p->init_timer);
    p->init_timer = 0;
    p->initializing = FALSE;
    if (g_atomic_int_get(&p->init_cancel) || !ok) {
        finish(p, g_atomic_int_get(&p->init_cancel) ? "Cancelled" :
               (error ? error->message : "Initialization failed"));
        g_clear_error(&error);
        if (p->close_pending) gtk_window_close(GTK_WINDOW(p->win));
        return;
    }
    g_clear_error(&error);
    set_status(p, "Starting idle baseline...");
    p->start = p->phase_start = g_get_monotonic_time();
    p->timer = g_timeout_add(1000, tick, p);
}

void on_pm_profiler(GSimpleAction *action, gpointer parent)
{
    profiler_t *p = g_new0(profiler_t, 1);
    p->win = gtk_window_new();
    gtk_window_set_title(GTK_WINDOW(p->win), "SMU PM Profiler");
    gtk_window_set_transient_for(GTK_WINDOW(p->win), GTK_WINDOW(parent));
    gtk_window_set_modal(GTK_WINDOW(p->win), TRUE);
    gtk_window_set_default_size(GTK_WINDOW(p->win), 560, 240);
    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 12);
    p->status = gtk_label_new(NULL);
    set_status(p, "Starting initialization...");
    gtk_label_set_wrap(GTK_LABEL(p->status), TRUE);
    gtk_label_set_selectable(GTK_LABEL(p->status), TRUE);
    p->button = gtk_button_new_with_label("Stop");
    gtk_box_append(GTK_BOX(box), p->status);
    p->overall_progress = gtk_progress_bar_new();
    p->phase_progress = gtk_progress_bar_new();
    gtk_progress_bar_set_show_text(GTK_PROGRESS_BAR(p->overall_progress), TRUE);
    gtk_progress_bar_set_show_text(GTK_PROGRESS_BAR(p->phase_progress), TRUE);
    gtk_box_append(GTK_BOX(box), p->overall_progress);
    gtk_box_append(GTK_BOX(box), p->phase_progress);
    gtk_box_append(GTK_BOX(box), p->button);
    gtk_window_set_child(GTK_WINDOW(p->win), box);
    g_object_set_data_full(G_OBJECT(p->win), "launch", g_object_ref(action), g_object_unref);
    g_simple_action_set_enabled(action, FALSE);
    g_signal_connect(p->win, "close-request", G_CALLBACK(close_profiler), p);
    g_signal_connect(p->button, "clicked", G_CALLBACK(cancel_profiler), p);
    gtk_window_present(GTK_WINDOW(p->win));
    p->initializing = TRUE;
    p->init_timer = g_timeout_add(100, show_init_stage, p);
    GTask *task = g_task_new(NULL, NULL, initialized, p);
    g_task_set_task_data(task, p, NULL);
    g_task_run_in_thread(task, initialize_worker);
    g_object_unref(task);
}
