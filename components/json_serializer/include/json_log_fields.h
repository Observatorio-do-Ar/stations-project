#ifndef JSON_LOG_FIELDS
#define JSON_LOG_FIELDS

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef enum {
    LOG_CYCLE_CRITICAL_FAILURE,
    LOG_LINK_RESTORED,
} log_code_e;

typedef struct {
    const char *fw_version;      
    uint8_t     mac[6];          
    uint32_t    uptime_s;        
    bool        rssi_present;    
    int16_t     rssi_dbm;        
    log_code_e  log_code;        

    union {
        struct {
            int64_t timestamp_s; 
        } cycle_critical_failure;

        struct {
            int64_t instant_down;
            int64_t instant_up;
            bool    down_available;
            bool    up_available;
        } link_restored;
    } data;
} js_log_t;
#endif