#define _GNU_SOURCE
#include "pbo_config.h"
#include <fcntl.h>
#include <unistd.h>
#include <string.h>
#include <math.h>
#include <pthread.h>

#define PM_PATH "/sys/kernel/ryzen_smu_drv/"

/* Exact validated platform gate. Additional source-documented getters
 * are opt-in diagnostics; no user-supplied command IDs or setters. */
typedef struct {
    uint32_t version, command;
    int cores, groups;
} pbo_getter_t;
static const pbo_getter_t co_getter = {0x00620205, 0xd5, 16, 2};
static pthread_mutex_t mailbox_lock = PTHREAD_MUTEX_INITIALIZER;

static bool rsmu_get(int a, int c, uint32_t cmd, uint32_t args[6], uint32_t *status)
{
    switch (cmd) {
    case 0xd5: case 0x6d: case 0x6e: case 0x84:
    case 0xdc: case 0xdb: case 0xd9: break;
    default: return false;
    }
    *status = 0;
    return lseek(a, 0, SEEK_SET) >= 0 &&
           write(a, args, 6 * sizeof(*args)) == 6 * sizeof(*args) &&
           lseek(c, 0, SEEK_SET) >= 0 &&
           write(c, &cmd, sizeof(cmd)) == sizeof(cmd) &&
           lseek(c, 0, SEEK_SET) >= 0 &&
           read(c, status, sizeof(*status)) == sizeof(*status) &&
           *status == 1 && lseek(a, 0, SEEK_SET) >= 0 &&
           read(a, args, 6 * sizeof(*args)) == 6 * sizeof(*args);
}

/* Granite Ridge GET PSM margin (RSMU 0xD5).
 * Protocol and core mask: Death4two/RyzenSMUDebug-LINUX, libsmu and
 * smu_debug_tool.c. No setter or command probing. */
void pm_read_co(uint32_t version, int cores, int groups, int values[16], bool valid[16], FILE *report)
{
    memset(valid, 0, 16 * sizeof(*valid));
    if (version != co_getter.version || cores != co_getter.cores || groups != co_getter.groups) {
        if (report) fprintf(report, "# curve_optimizer=unavailable (unsupported layout/topology)\n");
        return;
    }
    pthread_mutex_lock(&mailbox_lock);
    int a = open(PM_PATH "smu_args", O_RDWR | O_CLOEXEC);
    int c = open(PM_PATH "rsmu_cmd", O_RDWR | O_CLOEXEC);
    if (a < 0 || c < 0) {
        if (report) fprintf(report, "# curve_optimizer=unavailable (mailbox access)\n");
        goto done;
    }
    if (report) fprintf(report, "# curve_optimizer_source=RSMU_GET_0xD5; validated on 9950X\n");
    for (unsigned i = 0; i < 16; i++) {
        uint32_t args[6] = { ((i / 8u << 8) | (i % 8u)) << 20 };
        uint32_t status = 0;
        if (!rsmu_get(a, c, co_getter.command, args, &status)) {
            if (report) fprintf(report, "# curve_optimizer_smu_core_%u=unavailable; status=0x%x\n", i, status);
            break;
        }
        int32_t margin = (int32_t)args[0];
        if (margin >= -60 && margin <= 60) {
            values[i] = margin; valid[i] = true;
            if (report) fprintf(report, "# curve_optimizer_smu_core_%u=%d; raw=0x%08x\n", i, margin, args[0]);
        } else if (report) {
            fprintf(report, "# curve_optimizer_smu_core_%u=unavailable; raw=0x%08x\n", i, args[0]);
        }
    }
done:
    if (a >= 0) close(a);
    if (c >= 0) close(c);
    pthread_mutex_unlock(&mailbox_lock);
}


/* Raw words only: the proposed CCD ceiling interpretation is not yet
 * independently verified. Do not assign a frequency unit or infer PBO
 * mode from them. Exact layout size = 613 float32 words. */
void pbo_decode_candidates(uint32_t version, const float *table, int count,
                           pbo_candidates_t *out)
{
    memset(out, 0, sizeof(*out));
    if (version != 0x00620205 || !table || count != 613) return;
    out->available = true;
    for (int i = 0; i < 5; i++)
        for (int j = 0; j < 2; j++) {
            float v = table[599 + 2*i + j];
            if (isfinite(v)) {
                out->research[i][j] = v;
                out->research_valid[i][j] = true;
            }
        }
    if (isfinite(table[62])) {
        out->misc_temp = table[62];
        out->misc_temp_valid = true;
    }
    for (int i = 0; i < 2; i++) {
        float v = table[609 + i];
        if (isfinite(v)) {
            out->word[i] = v;
            out->valid[i] = true;
        }
    }
}

void pbo_report_candidates(FILE *report, const pbo_candidates_t *data)
{
    if (!report || !data->available) return;
    for (int i = 0; i < 2; i++)
        if (data->valid[i])
            fprintf(report, "# pbo_candidate_pm_%d=%.9g; unverified CCD ceiling hypothesis\n",
                    609 + i, (double)data->word[i]);
}

/* ZenStates-Core Zen5Settings inherits Zen4Settings RSMU definitions.
 * Scalar is float32, not integer. Curve Shaper GET returns five raw
 * frequency-tier words; signed temperature bytes validated on 9950X. */
void pbo_read_experimental(uint32_t version, int cores, int groups,
                           pbo_experimental_t *out, bool include_curve)
{
    memset(out, 0, sizeof(*out));
    if (version != co_getter.version || cores != co_getter.cores ||
        groups != co_getter.groups) return;
    pthread_mutex_lock(&mailbox_lock);
    int a = open(PM_PATH "smu_args", O_RDWR | O_CLOEXEC);
    int c = open(PM_PATH "rsmu_cmd", O_RDWR | O_CLOEXEC);
    if (a >= 0 && c >= 0) {
        static const uint32_t commands[] = {0x6d, 0x6e, 0x84};
        for (unsigned i = 0; i < (include_curve ? 3u : 2u); i++) {
            uint32_t args[6] = {0};
            if (!rsmu_get(a, c, commands[i], args, &out->status[i])) break;
            out->received[i] = true;
            memcpy(out->raw[i], args, sizeof(args));
        }
        if (out->received[0]) {
            memcpy(&out->scalar, &out->raw[0][0], sizeof(float));
            out->scalar_valid = isfinite(out->scalar) &&
                                out->scalar >= 1.0f && out->scalar <= 10.0f;
        }
        if (out->received[1]) {
            out->fmax_mhz = out->raw[1][0];
            out->fmax_valid = out->fmax_mhz >= 1000 && out->fmax_mhz <= 10000;
        }
        if (out->received[2]) {
            for (unsigned i = 0; i < 5; i++) {
                uint32_t word = out->raw[2][i];
                if ((word & 0x7fu) != i) continue;
                bool valid = true;
                for (unsigned t = 0; t < 3; t++) {
                    int margin = (int)((word >> (8 * (t + 1))) & 255u);
                    if (margin >= 128) margin -= 256;
                    out->curve[i][t] = margin;
                    if (margin < -50 || margin > 30) valid = false;
                }
                out->curve_valid[i] = valid;
            }
        }
    }
    if (a >= 0) close(a);
    if (c >= 0) close(c);
    pthread_mutex_unlock(&mailbox_lock);
}

void pbo_report_experimental(FILE *report, const pbo_experimental_t *out)
{
    if (!report) return;
    static const unsigned commands[] = {0x6d, 0x6e, 0x84};
    for (unsigned i = 0; i < 3; i++) {
        fprintf(report, "# pbo_get_0x%02x: received=%d status=0x%x",
                commands[i], out->received[i], out->status[i]);
        if (out->received[i])
            for (unsigned j = 0; j < 6; j++)
                fprintf(report, " arg%u=0x%08x", j, out->raw[i][j]);
        fputc('\n', report);
    }
    if (out->scalar_valid) fprintf(report, "# pbo_scalar_candidate=%.3f\n", (double)out->scalar);
    if (out->fmax_valid) fprintf(report, "# pbo_fmax_candidate_mhz=%u\n", out->fmax_mhz);
}

/* ZenStates-Core Zen4Settings (inherited by Zen5Settings) and
 * GetPboFusedLimits: zero arguments, result in args[0].
 * Do not infer a stock PPT or TDC from an unvalidated result. */
void pbo_read_fused(uint32_t version, int cores, int groups, pbo_fused_t *out)
{
    memset(out, 0, sizeof(*out));
    if (version != co_getter.version || cores != co_getter.cores ||
        groups != co_getter.groups) return;
    pthread_mutex_lock(&mailbox_lock);
    int a = open(PM_PATH "smu_args", O_RDWR | O_CLOEXEC);
    int c = open(PM_PATH "rsmu_cmd", O_RDWR | O_CLOEXEC);
    if (a >= 0 && c >= 0) {
        static const uint32_t commands[PBO_FUSED_COUNT] = {0xdc, 0xdb, 0xd9};
        for (unsigned i = 0; i < PBO_FUSED_COUNT; i++) {
            uint32_t args[6] = {0};
            if (!rsmu_get(a, c, commands[i], args, &out->status[i])) break;
            out->received[i] = true;
            memcpy(out->raw[i], args, sizeof(args));
        }
    }
    if (a >= 0) close(a);
    if (c >= 0) close(c);
    pthread_mutex_unlock(&mailbox_lock);
}
