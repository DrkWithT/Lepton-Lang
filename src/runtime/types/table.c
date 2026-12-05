#include <stdlib.h>
#include "runtime/types/table.h"



void metatable_del(void* t) {
    auto table_self = (metatable*) t;

    if (table_self->ivals != nullptr) {
        free(table_self->ivals);
        table_self->ivals = nullptr;
    }

    if (table_self->pvals != nullptr) {
        free(table_self->pvals);
        table_self->pvals = nullptr;
    }
}
