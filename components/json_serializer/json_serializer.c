#include "json_serializer.h"
#include <__stdarg_va_list.h>
#include <stddef.h>
#include <stdarg.h>

typedef struct {
    char buf[JS_MONITORING_BUF_SIZE];
    size_t buf_cap;
    size_t len_written;
    bool write_failed;
} buf_info;

bool write_to_buf(buf_info* buf_info, const char* fmt , ...){
    va_list args;
    va_start(args, fmt);
    
}

