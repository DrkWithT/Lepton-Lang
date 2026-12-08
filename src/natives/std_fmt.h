#pragma once

#include "runtime/vm/context.h"



[[nodiscard]]
bool nl_native_str_format(context* c, uint8_t argc);

[[nodiscard]]
bool nl_native_str_trim(context* c, uint8_t argc);
