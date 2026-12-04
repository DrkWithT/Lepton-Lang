#pragma once

#include "common/strs.h"
#include "runtime/vm/context.h"



[[nodiscard]]
bool nl_native_printf(context* c, uint8_t argc);
