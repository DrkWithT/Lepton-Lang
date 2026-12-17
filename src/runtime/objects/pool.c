#include "pool.h"

#ifdef NEU_ENABLE_ASSERTS
#include <assert.h>
#endif


static constexpr int32_t nl_invalid_ent_pool_id = -1;

static constexpr entity_handle nl_invalid_ent_handle = {
    .p = nullptr,
    .id = nl_invalid_ent_pool_id
};



[[nodiscard]]
NL_CXX_INLINE size_t ent_pool_calc_gc_cost(size_t object_size, int32_t max_id, int32_t ratio_top, int32_t ratio_bottom) {
    return (object_size * max_id * ratio_top) / ratio_bottom;
}

[[nodiscard]]
static int32_t ent_pool_gen_id(ent_pool* p) {
    auto maybe_free_id_ptr = (int32_t*)dynbuf_last(&p->free_ids);
    if (!maybe_free_id_ptr) {
        const auto fresh_id = p->next_id;

        if (fresh_id >= p->max_id) {
            NL_PANIC("Exhausted ent_pool here: the fresh_id has exceeded the max_id.", __FILE__, __LINE__)
        } else {
            p->next_id++;
        }

        return fresh_id;
    } else {
        const auto reused_id = *maybe_free_id_ptr;

        dynbuf_pop(&p->free_ids);

        return reused_id;
    }
}

[[nodiscard]]
ent_pool ent_pool_new(size_t object_size, int32_t capacity, nl_deleter_t df) {
    if (!df) {
        NL_PANIC("An invalid 'df' was passed to ent_pool_new() here: a non-null deleter is required for objects!", __FILE__, __LINE__);
    }

    if (capacity < 0) {
        NL_PANIC("Invalid capacity passed to ent_pool_new() here: expected positive count!", __FILE__, __LINE__)
    }

    // ! IMPORTANT: presize the reserved buffer for all objects that will be managed, avoiding a false nullptr upon indexing otherwise: this internal dynbuf would be incorrectly "empty".
    void* temp_mem = calloc(capacity, object_size);
    if (!temp_mem) {
        NL_PANIC("Failed to allocate memory for entity pool here.", __FILE__, __LINE__)
    }

    auto temp_free_ids = dynbuf_new(sizeof(int32_t), capacity, nullptr);
    auto temp_young_ids = dynbuf_new(sizeof(int32_t), capacity, nullptr);
    auto temp_dirty_old_ids = dynbuf_new(sizeof(int32_t), capacity, nullptr);
    NL_ALLOC_N(capacity, uint8_t, temp_metadata, __FILE__, __LINE__)

    return (ent_pool) {
        .mem = temp_mem,
        .free_ids = temp_free_ids,
        .young_ids = temp_young_ids,
        .dirty_old_ids = temp_dirty_old_ids,
        .deleter = df,
        .metadata = temp_metadata,
        .obj_size = object_size,
        .cost = 0,
        .gc_cost = ent_pool_calc_gc_cost(object_size, capacity, 2, 3),  // ! GC collect this pool if ~ 67% is full.
        .next_id = 0,
        .max_id = capacity,
        .tenure_id = 0
    };
}

void ent_pool_del(ent_pool* self) {
    const auto entity_size = self->obj_size;

    if (self->mem != nullptr) {
        for (int32_t del_id = 0; del_id < self->next_id; del_id++) {
            self->deleter(((uint8_t*) self->mem) + (del_id * entity_size));
        }
        free(self->mem);
        self->mem = nullptr;
    }

    dynbuf_del(&self->free_ids);
    dynbuf_del(&self->young_ids);
    dynbuf_del(&self->dirty_old_ids);
    
    if (self->metadata != nullptr) {
        free(self->metadata);
        self->metadata = nullptr;
    }
}

[[nodiscard]]
entity_handle_mut ent_pool_add(ent_pool* self, const void* object_p) {
    auto dest_id = ent_pool_gen_id(self);
    auto dest_cell = ((uint8_t*) self->mem) + (dest_id * self->obj_size);

    memcpy(dest_cell, object_p, self->obj_size);
    dynbuf_push(&self->young_ids, &dest_id);
    self->metadata[dest_id] = nl_defaults_bitmask;
    self->cost += self->obj_size;

    return (entity_handle_mut) {
        .p = dest_cell,
        .id = dest_id
    };
}

void ent_pool_erase(ent_pool* self, int32_t cell_id) {
    if (cell_id <= self->tenure_id || cell_id >= self->max_id) {
        return;
    }

    if (self->deleter != nullptr) {
        self->deleter(((uint8_t*) self->mem) + (cell_id * self->obj_size));
    }

    dynbuf_push(&self->free_ids, &cell_id);
    self->cost -= self->obj_size;
}

void ent_pool_erase_unchecked(ent_pool* self, int32_t cell_id) {
    if (self->deleter != nullptr) {
        self->deleter(((uint8_t*) self->mem) + (cell_id * self->obj_size));
    }

    dynbuf_push(&self->free_ids, &cell_id);
    self->cost -= self->obj_size;
}
