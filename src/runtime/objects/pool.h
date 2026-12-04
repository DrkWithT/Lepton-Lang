#pragma once

#include "common/dynbuf.h"



typedef enum nl_pool_gc_masks_t : uint8_t {
    nl_defaults_bitmask = 0b00000000,
    nl_reach_bitmask = 0b10000000,
    nl_immortal_bitmask = 0b01000000,
    nl_age_bitmask = 0b00111111,
} gc_masks;

/**
 ### ABOUT
 - Represents a "locator" into a pool of objects. The `p` pointer points to the actual entity AND the `id` is not `-1` iff the entity exists.
 ### USES
 - If the interpreter needs to register some built-in objects in Neu, a handle can be returned to access the object and patch some data into it.
 - The `id` can be stored in a compact VM `Value` to refer to objects.
 */
typedef struct nl_entity_handle_mut_t {
    void* p;        // non-owning mutable pointer to object
    int32_t id;     // ID into object's pool
} entity_handle_mut;

/// Readonly variation of `entity_handle_mut`.
typedef struct nl_entity_handle_t {
    const void* p;
    int32_t id;
} entity_handle;

/**
 ### ABOUT
 - Contains a buffer of raw memory containing one type of object. The memory itself just stores the bits of the objects contiguously, but is still raw bytes from malloc. IDs that each correspond to the location of an object (address of 1st byte) are used for getting/setting objects.
 - See comments in this type for a nice ASCII diagram ;)
 - For generational mark-and-sweep GC, a nursery stack of young object IDs and metadata buffer is also kept. Each byte tracks reachability and age for an object of its ID.
    - Format: `0bRiaaaaaa`
    - `R` is the MSB for marking reachability of the object.
    - `i` is the immortality / tenure bit that prevents minor sweeping on the object.
    - `a` means an age counter bit.
 */
typedef struct nl_entity_pool_t {
    /// Mem: | ... object-0-bits ... | ... object-1-bits ... | ... object-2-bits ... | ... |
    // dynbuf mem;         // stores memory with object bits in-place
    dynbuf free_ids;    // stores int32_t values in-place
    dynbuf young_ids;   // tracks recent, very collectible objects
    nl_deleter_t deleter;
    void* mem;
    uint8_t* metadata;  // GC metadata for all object IDs
    size_t obj_size;    // size in bytes of type
    size_t cost;        // current "score" of pooled memory usage
    size_t gc_cost;     // "score" of memory usage where GC sweep is needed
    int32_t next_id;    // next ID (corresponds to `mem.data + sizeof(entity_type) * ID`)
    int32_t max_id;     // maximum usable ID
    int32_t tenure_id;
} ent_pool;

[[nodiscard]]
ent_pool ent_pool_new(size_t object_size, int32_t capacity, nl_deleter_t df);
void ent_pool_del(ent_pool* self);

NL_CXX_INLINE void ent_pool_tenure(ent_pool* p) {
    p->tenure_id = p->next_id - 1;
}

[[nodiscard]]
NL_CXX_INLINE bool ent_pool_gc_ripe(const ent_pool* p) {
    return p->cost >= p->gc_cost;
}

[[nodiscard]]
NL_CXX_INLINE void* ent_pool_data_mut(ent_pool* self) {
    return self->mem;
}

[[nodiscard]]
NL_CXX_INLINE const void* ent_pool_data(ent_pool* self) {
    return self->mem;
}

[[nodiscard]]
NL_CXX_INLINE int32_t ent_pool_max_id(const ent_pool* self) {
    return self->max_id;
}

[[nodiscard]]
NL_CXX_INLINE entity_handle ent_pool_get(const ent_pool* self, int32_t id) {
    if (id < 0 || id >= self->next_id) {
        NL_PANIC("Invalid ID passed to immutable ent_pool_get(): expected id in [0; next_id)", __FILE__, __LINE__)
    }

    return (entity_handle) {
        .p = ((const uint8_t*) self->mem) + (self->obj_size * (size_t) id),
        .id = id
    };
}

[[nodiscard]]
NL_CXX_INLINE entity_handle_mut ent_pool_get_mut(ent_pool* self, int32_t id) {
    if (id < 0 || id >= self->next_id) {
        NL_PANIC("Invalid ID passed to mutating ent_pool_get_mut(): expected id in [0; next_id)", __FILE__, __LINE__)
    }

    return (entity_handle_mut) {
        .p = ((uint8_t*) self->mem) + (self->obj_size * (size_t) id),
        .id = id
    };
}

[[nodiscard]]
NL_CXX_INLINE entity_handle ent_pool_get_unchecked(const ent_pool* self, int32_t id) {
    return (entity_handle) {
        .p = ((const uint8_t*) self->mem) + (self->obj_size * (size_t) id),
        .id = id
    };
}

[[nodiscard]]
NL_CXX_INLINE entity_handle_mut ent_pool_get_mut_unchecked(ent_pool* self, int32_t id) {
    return (entity_handle_mut) {
        .p = ((uint8_t*) self->mem) + (self->obj_size * (size_t) id),
        .id = id
    };
}

[[nodiscard]]
entity_handle_mut ent_pool_add(ent_pool* self, const void* object_p);

void ent_pool_erase(ent_pool* self, int32_t cell_id);

void ent_pool_erase_unchecked(ent_pool* self, int32_t cell_id);

NL_CXX_INLINE void ent_pool_reset_marks(ent_pool* self) {
    for (int32_t metadata_pos = 0; metadata_pos < self->max_id; metadata_pos++) {
        self->metadata[metadata_pos] &= (uint8_t) 0b01111111;
    }
}
