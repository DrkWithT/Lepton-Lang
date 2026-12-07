#pragma once

#include "common/strs.h"
#include "runtime/vm/context.h"



[[nodiscard]]
bool nl_native_assert(context* c, uint8_t arg_count);

[[nodiscard]]
bool nl_native_printf(context* c, uint8_t argc);

[[nodiscard]]
bool nl_native_prompt(context* c, uint8_t argc);
