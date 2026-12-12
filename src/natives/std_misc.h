#pragma once

#include <stdint.h>


typedef struct nl_context_t context;

[[nodiscard]]
bool nl_native_assert(context* c, uint8_t arg_count);

[[nodiscard]]
bool nl_native_printf(context* c, uint8_t argc);

[[nodiscard]]
bool nl_native_prompt(context* c, uint8_t argc);
