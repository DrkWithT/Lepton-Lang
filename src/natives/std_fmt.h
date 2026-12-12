#pragma once

#include <stdint.h>



typedef struct nl_context_t context;

[[nodiscard]]
bool nl_native_str_len(context* c, uint8_t argc);

[[nodiscard]]
bool nl_native_str_get_char(context* c, uint8_t argc);

[[nodiscard]]
bool nl_native_str_slice(context* c, uint8_t argc);

[[nodiscard]]
bool nl_native_str_format(context* c, uint8_t argc);

[[nodiscard]]
bool nl_native_str_trim(context* c, uint8_t argc);
