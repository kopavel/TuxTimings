#ifndef PBO_CONFIG_H
#define PBO_CONFIG_H

#include "types.h"
#include <stdio.h>

/* Only the exact validated RSMU command/layout is enabled. */
void pm_read_co(uint32_t version, int cores, int groups,
                int values[16], bool valid[16], FILE *report);
void pm_read_co_current(int values[MAX_CORES], bool valid[MAX_CORES]);

/* Candidate PM-table words are diagnostic only; never execute a new
 * mailbox command to discover configuration. */
typedef struct {
    bool available;
    float word[2];
    bool valid[2];
} pbo_candidates_t;

void pbo_decode_candidates(uint32_t version, const float *table, int count,
                           pbo_candidates_t *out);
void backend_read_pbo_candidates(pbo_candidates_t *out);
void pbo_report_candidates(FILE *report, const pbo_candidates_t *data);

typedef struct {
    bool received[3], scalar_valid, fmax_valid;
    uint32_t status[3], raw[3][6], fmax_mhz;
    float scalar;
    int curve[5][3];
    bool curve_valid[5];
} pbo_experimental_t;
void pbo_read_experimental(uint32_t version, int cores, int groups,
                           pbo_experimental_t *out, bool include_curve);
void pbo_read_experimental_current(pbo_experimental_t *out, bool include_curve);
void pbo_report_experimental(FILE *report, const pbo_experimental_t *out);

#endif
