#ifndef CLOCK_SYNC_H
#define CLOCK_SYNC_H
#include "esp_err.h"
#include <stdint.h>
#include "stdbool.h"

typedef struct {
    int64_t timestamp_current;
    int64_t timestamp_last_synced;
    bool b_clock_trusted;
} clock_sync_s;

esp_err_t clock_sync_init(void);
esp_err_t clock_sync_get_time_ref(clock_sync_s *time_ref_out);

#endif
