#pragma once

#include "common/basics.h"
#include "common/strs.h"
#include <sys/fcntl.h>


typedef struct nl_context_t context;

typedef enum nl_fio_flags_t {
    nl_fio_flag_r = O_RDONLY,
    nl_fio_flag_rw = O_RDWR
} fio_flags;

typedef enum nl_file_prop_ids_t {
    nl_file_fd_offset = 0,
    nl_file_path_offset = 1,
    nl_file_flags_offset = 2
} file_prop_ids;

[[nodiscard]]
bool nl_native_fio_file_open(context* c, uint8_t argc);

[[nodiscard]]
bool nl_native_file_get_path(context* c, uint8_t argc);

[[nodiscard]]
bool nl_native_file_get_flag(context* c, uint8_t argc);

// [[nodiscard]]
// bool nl_native_file_set_flag(context* c, uint8_t argc);

[[nodiscard]]
bool nl_native_file_write(context* c, uint8_t argc);

[[nodiscard]]
bool nl_native_file_read(context* c, uint8_t argc);

[[nodiscard]]
bool nl_native_file_timestamp(context* c, uint8_t argc);

[[nodiscard]]
bool nl_native_file_close(context* c, uint8_t argc);
