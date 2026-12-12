#pragma once

#include "common/basics.h"
#include "common/strs.h"


typedef struct nl_context_t context;

typedef enum nl_fio_flags_t {
    nl_fio_flag_r = 0b100,
    nl_fio_flag_w = 0b010,
    nl_fio_flag_rw = 0b110,
    nl_fio_flag_x = 0b001
} fio_flags;

typedef enum nl_file_prop_ids_t {
    nl_file_fd_offset = 0,
    nl_file_path_offset = 1,
    nl_file_flags_offset = 2
} file_prop_ids;

[[nodiscard]]
bool nl_native_fio_open(context* c, uint8_t argc);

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
