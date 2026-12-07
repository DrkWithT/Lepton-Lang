#include <math.h>
#include <assert.h>
#include "common/strs.h"
#include "runtime/types/closures.h"
#include "runtime/types/table.h"
#include "runtime/objects/shape.h"
#include "runtime/vm/context.h"



constexpr size_t nl_default_stack_size = 8192;
constexpr size_t nl_default_arg_regs_n = 255;
constexpr size_t nl_default_max_scope_depth = 100;
constexpr int32_t nl_ic_dud_offset = -1;
constexpr uint16_t nl_ic_leeways[] = {
    [nl_ics_idle] = 1,
    [nl_ics_mono] = 10, // ! allow 10 misses to quickly transition to PIC if needed.
    [nl_ics_poly] = 1000,
    [nl_ics_dead] = 40000
};

typedef int32_t(*nl_ic_resolver_t)(const ic* cache, int32_t reciever_shape_id);
typedef void(*nl_ic_adaptor_t)(ic* cache);
typedef void(*nl_ic_updater_t)(ic* cache, int32_t reciever_shape_id, int32_t offset, int32_t object_id);

[[nodiscard]]
NL_CXX_INLINE int32_t nl_ic_lookup_idle_or_dead(const ic* cache, int32_t reciever_shape_id) {
    return nl_ic_dud_offset;
}

[[nodiscard]]
NL_CXX_INLINE int32_t nl_ic_lookup_mono(const ic* cache, int32_t reciever_shape_id) {
    if (cache->shape_ids[0] == reciever_shape_id) {
        return cache->obj_offsets[0];
    }

    return nl_ic_dud_offset;
}

[[nodiscard]]
static int32_t nl_ic_lookup_poly(const ic* cache, int32_t reciever_shape_id) {
    const int32_t* const ic_shape_cache = cache->shape_ids;
    const int32_t* const ic_object_offsets = cache->obj_offsets;

    if (ic_shape_cache[0] == reciever_shape_id) {
        return ic_object_offsets[0];
    } else if (ic_shape_cache[1] == reciever_shape_id) {
        return ic_object_offsets[1];
    } else if (ic_shape_cache[2] == reciever_shape_id) {
        return ic_object_offsets[2];
    } else if (ic_shape_cache[3] == reciever_shape_id) {
        return ic_object_offsets[3];
    }

    return nl_ic_dud_offset;
}

void nl_ic_promote_idle(ic* cache) {
    cache->state = nl_ics_mono;
    cache->leeway = nl_ic_leeways[nl_ics_mono];
}

void nl_ic_promote_mono(ic* cache) {
    cache->state = nl_ics_poly;
    cache->leeway = nl_ic_leeways[nl_ics_poly];
}

void nl_ic_retire([[maybe_unused]] ic* cache) {}

NL_CXX_INLINE void nl_ic_update_idle(ic* cache, int32_t reciever_shape_id, int32_t offset, int32_t object_id) {
    cache->shape_ids[0] = reciever_shape_id;
    cache->obj_offsets[0] = offset;
    cache->recv_ids[0] = object_id;
}

NL_CXX_INLINE void nl_ic_update_mono(ic* cache, int32_t reciever_shape_id, int32_t offset, int32_t object_id) {
    cache->shape_ids[0] = reciever_shape_id;
    cache->obj_offsets[0] = offset;
    cache->recv_ids[0] = object_id;
}

NL_CXX_INLINE void nl_ic_update_poly(ic* cache, int32_t reciever_shape_id, int32_t offset, int32_t object_id) {
    // ! Poor man's KEY % IC_ENTRY_WINDOW bucketing for a poly IC will cheaply "pseudo-randomize" placement of an updated entry to hit later.
    const auto bucket = reciever_shape_id & 3;

    cache->shape_ids[bucket] = reciever_shape_id;
    cache->obj_offsets[bucket] = offset;
    cache->recv_ids[bucket] = object_id;
}

NL_CXX_INLINE void nl_ic_update_dead([[maybe_unused]] ic* cache, [[maybe_unused]] int32_t reciever_shape_id, [[maybe_unused]] int32_t offset, [[maybe_unused]] int32_t object_id) {}

static const nl_ic_resolver_t nl_ic_resolvers[] = {
    [nl_ics_idle] = nl_ic_lookup_idle_or_dead,
    [nl_ics_mono] = nl_ic_lookup_mono,
    [nl_ics_poly] = nl_ic_lookup_poly,
    [nl_ics_dead] = nl_ic_lookup_idle_or_dead,
};

static const nl_ic_adaptor_t nl_ic_adaptors[] = {
    [nl_ics_idle] = nl_ic_promote_idle,
    [nl_ics_mono] = nl_ic_promote_mono,
    [nl_ics_poly] = nl_ic_retire,
    [nl_ics_dead] = nl_ic_retire,
};

static const nl_ic_updater_t nl_ic_updaters[] = {
    [nl_ics_idle] = nl_ic_update_idle,
    [nl_ics_mono] = nl_ic_update_mono,
    [nl_ics_poly] = nl_ic_update_poly,
    [nl_ics_dead] = nl_ic_update_dead,
};


[[nodiscard]]
int32_t context_lookup_ic(ic* cache, int32_t reciever_shape_id) {
    const auto ic_state_id = cache->state;
    const auto checked_offset = nl_ic_resolvers[ic_state_id](cache, reciever_shape_id);

    if (checked_offset != nl_ic_dud_offset) {
        return checked_offset;
    }

    // ! Here, the IC has missed too much predictions. Update its state.
    if (--cache->leeway < 1) {
        nl_ic_adaptors[ic_state_id](cache);
    }

    return nl_ic_dud_offset;
}

[[nodiscard]]
NL_CXX_INLINE const shape_ent* context_lookup_shape_slot(const shape* target_shape, uint16_t key_id) {
    const shape_ent* const shape_entries = target_shape->entries.data;
    const auto shape_entry_n = target_shape->entries.n;

    for (uint32_t entry_pos = 0; entry_pos < shape_entry_n; entry_pos++) {
        if (shape_entries[entry_pos].key_sid == key_id) {
            return &shape_entries[entry_pos];
        }
    }

    return nullptr;
}



[[nodiscard]]
context context_new(program pg, size_t shape_capacity) {
    const auto vm_initial_chunk = (chunk*) dynbuf_get_mut(&pg.chunks, pg.entry_cid);
    const inst* vm_initial_ip = vm_initial_chunk->bc;
    const value* vm_initial_kp = vm_initial_chunk->kd;
    auto vm_initial_icp = vm_initial_chunk->icv;

    auto shapes = shm_new(shape_capacity, (uint16_t[]) { 3, 4 });

    {
        shape base_shape = {
            .entries = dynbuf_new(sizeof(shape_ent), 4, nullptr),
            .id = 0
        };

        if (shm_add_shape(&shapes, &base_shape) == -1) {
            NL_PANIC("Failed to intern blank object layout. This may be a bug", __FILE__, __LINE__)
        }
    }

    NL_ALLOC_N(nl_default_stack_size, value, vm_stack_buf, __FILE__, __LINE__)
    vm_stack_buf[0] = (value) { .b = 0, .tag = nl_vtag_nil };
    vm_stack_buf[1] = (value) { .b = 0, .tag = nl_vtag_nil };

    auto frame_stack = dynbuf_new(sizeof(context_frame), nl_default_max_scope_depth, dud_deleter);

    {
        context_frame top_frame = {
            .caller_base_ip = nullptr,
            .caller_ip = nullptr,
            .caller_kp = nullptr,
            .caller_icaches = nullptr,
            .caller_stack_base = vm_stack_buf,
            .caller_stack_top = vm_initial_chunk->regs_n,
            .closure_id = -1,
            .cid = pg.entry_cid,
            .argc = 0
        };

        dynbuf_push(&frame_stack, &top_frame);
    }

    return (context) {
        .pool_s = pg.pool_s,
        .pool_o = pg.pool_o,
        .pool_c = pg.pool_c,
        .shapes = shapes,
        .collector = gc_new(pg.pool_o.max_id, vm_stack_buf, nl_default_stack_size),
        .chunks = pg.chunks,
        .frames = frame_stack,
        .stack = vm_stack_buf,
        .gv = pg.gv,
        .base_ip = vm_initial_ip,
        .ip = vm_initial_ip,
        .kp = vm_initial_kp,
        .icp = vm_initial_icp,
        .stack_bp = vm_stack_buf,
        .natives = pg.natives,
        .curr_stack_tp = vm_initial_chunk->regs_n,
        .stack_sz = nl_default_stack_size,
        .gv_cap = pg.gv_cap,
        .gv_len = pg.gv_len,
        .flags = nl_ctxf_pending,
        .curr_ic_id = 0
    };
}

void context_del(context* c) {
    ent_pool_del(&c->pool_s);
    ent_pool_del(&c->pool_o);
    ent_pool_del(&c->pool_c);

    shm_del(&c->shapes);
    gc_del(&c->collector);

    dynbuf_del(&c->chunks);
    dynbuf_del(&c->frames);

    if (c->stack) {
        free(c->stack);
        c->stack = nullptr;
    }

    if (c->gv) {
        free(c->gv);
        c->gv = nullptr;
    }

    if (c->natives) {
        free(c->natives);
        c->natives = nullptr;
    }
}

// ! IMPORTANT: Only used in `context_try_closurify`. 
[[nodiscard]]
upvalue context_mk_upvalue_from(context* c, uint16_t uv_cid, uint16_t uv_reg_slot) {
    context_frame* frame_it = dynbuf_last_mut(&c->frames);
    context_frame* const frame_base = c->frames.data;

    for (; frame_it->caller_stack_base != nullptr && frame_it->cid != uv_cid; frame_it--) {}

    if (!frame_it->caller_stack_base) {
        NL_PANIC("Invalid capture of variable could not be resolved here. This may be an implementation bug.", __FILE__, __LINE__)
    }

    return (upvalue) {
        .ref = frame_it->caller_stack_base + uv_reg_slot,
        .v = { .b = 0, .tag = nl_vtag_nil },
        .cid = frame_it->cid,
        .id = uv_reg_slot,
        .closed = false
    };
}

[[nodiscard]]
value context_try_closurify(context* c, uint16_t chunk_id) {
    // todo: use gc_collect(&c->collector, &c->pool_o, &c->pool_s, &c->pool_c, c->stack_bp);
    chunk* closure_chunk = dynbuf_get_mut_unchecked(&c->chunks, chunk_id);
    const uint32_t* upvalue_metadata = closure_chunk->upval_entries;
    const auto upvalue_count = closure_chunk->upvals_n;
    NL_ALLOC_N(upvalue_count, upvalue, upval_buf, __FILE__, __LINE__)

    for (uint16_t upval_slot = 0; upval_slot < upvalue_count; upval_slot++) {
        const uint16_t upvalue_cid = upvalue_metadata[upval_slot] & 0x0000ffff;
        const uint16_t upvalue_slot = (upvalue_metadata[upval_slot] & 0xffff0000) >> 16;

        upval_buf[upval_slot] = context_mk_upvalue_from(c, upvalue_cid, upvalue_slot);
    }

    closure temp_closure = {
        .bc = closure_chunk,
        .upvals = upval_buf,
        .upvals_cap = upvalue_count,
        .cid = chunk_id,
        .persist = false
    };

    auto closure_handle = ent_pool_add(&c->pool_c, &temp_closure);

    if (closure_handle.id < 0) {
        return (value) { .b = 0, .tag = nl_vtag_nil };
    }

    return (value) {
        .n = closure_handle.id,
        .tag = nl_vtag_closure
    };
}

bool context_invoke_with(context* c, value callee, uint16_t result_reg, uint8_t argc) {
    const chunk* const caller_chunk = dynbuf_get_unchecked(&c->chunks, ((const context_frame*) dynbuf_last_unchecked(&c->frames))->cid);
    closure* target_closure = ent_pool_get_mut(&c->pool_c,
        callee.tag == nl_vtag_closure ? callee.n : -1
    ).p;

    if (!target_closure) {
        return false;
    }

    chunk* target_chunk = dynbuf_get_mut_unchecked(&c->chunks, target_closure->cid);

    dynbuf_push(&c->frames, &(context_frame) {
        .caller_base_ip = c->base_ip,
        .caller_ip = c->ip + 1,
        .caller_kp = c->kp,
        .caller_icaches = c->icp,
        .caller_stack_base = c->stack_bp,
        .caller_stack_top = c->curr_stack_tp,
        .closure_id = callee.n,
        .cid = target_closure->cid,
        .argc = argc
    });

    c->base_ip = target_chunk->bc;
    c->ip = target_chunk->bc;
    c->kp = target_chunk->kd;
    c->icp = target_chunk->icv;
    c->stack_bp = c->stack_bp + result_reg;
    c->curr_stack_tp = (c->stack_bp - c->stack) + result_reg + target_chunk->regs_n;

    return true;
}

[[nodiscard]]
entity_handle_mut context_create_with_trait(context* c, value trait_v, uint16_t initial_named_props_n) {
    // ! IMPORTANT: Attempt GC collection just before creating a new object. There is a check for a GC threshold to avoid unneeded GC cycles.
    gc_collect(&c->collector, &c->pool_o, &c->pool_s, &c->pool_c, c->stack + c->curr_stack_tp);

    int32_t trait_object_id = -1;

    if (trait_v.tag == nl_vtag_obj) {
        trait_object_id = ent_pool_get_mut(&c->pool_o, trait_v.n).id;
    }

    NL_ALLOC_N(initial_named_props_n, value, temp_pvals, __FILE__, __LINE__)
    NL_ALLOC_N(4, value, temp_ivals, __FILE__, __LINE__)

    metatable temp_object = {
        .pvals = temp_pvals,
        .ivals = temp_ivals,
        .shape_id = 0,
        .proto_obj_id = trait_object_id,
        .prop_n = 0,
        .prop_cap = initial_named_props_n,
        .item_n = 0,
        .item_cap = 4
    };

    return ent_pool_add(&c->pool_o, &temp_object);
}

[[nodiscard]]
entity_handle_mut context_create_array(context* c, const value* window, uint16_t length) {
    // ! IMPORTANT: Attempt GC collection just before creating a new object. There is a check for a GC threshold to avoid unneeded GC cycles.
    gc_collect(&c->collector, &c->pool_o, &c->pool_s, &c->pool_c, c->stack_bp);

    NL_ALLOC_N(length, value, temp_item_buf, __FILE__, __LINE__)

    memcpy(temp_item_buf, window, sizeof(value) * length);

    metatable temp_object = {
        .pvals = nullptr,
        .ivals = temp_item_buf,
        .shape_id = 0,
        .proto_obj_id = -1,
        .prop_n = 0,
        .prop_cap = 0,
        .item_n = length,
        .item_cap = length
    };

    return ent_pool_add(&c->pool_o, &temp_object);
}

void context_seal_object(context* c, value object_v) {
    // ! BCC only emits sealing of properties for objects via `bcc_emit_new_table()`, so this unchecked lookup is sound.
    metatable* const target_object = ent_pool_get_mut_unchecked(&c->pool_o, object_v.n).p;
    shape* const target_object_shape = shm_get_shape_mut(&c->shapes, target_object->shape_id);

    shape_ent* const shape_entries = target_object_shape->entries.data;
    const uint16_t shape_entry_n = target_object_shape->entries.n;

    for (uint16_t prop_offset = 0; prop_offset < shape_entry_n; prop_offset++) {
        shape_entries[prop_offset].meta &= (uint8_t) (~nl_prop_may_del);
    }
}

[[nodiscard]]
entity_handle_mut context_pun_object(context* c, value model_v, value vals_v) {
    if (model_v.tag != nl_vtag_obj || vals_v.tag != nl_vtag_obj) {
        return (entity_handle_mut) { .p = nullptr, .id = -1 };
    }

    const metatable* const model_object = ent_pool_get_unchecked(&c->pool_o, model_v.n).p;
    const metatable* const source_object = ent_pool_get_unchecked(&c->pool_o, vals_v.n).p;

    if (model_object->prop_n != source_object->item_n) {
        return (entity_handle_mut) { .p = nullptr, .id = -1 };
    }

    const auto model_props_n = model_object->prop_n;

    NL_ALLOC_N(model_props_n, value, temp_prop_buf, __FILE__, __LINE__)
    memcpy(temp_prop_buf, (const value*) source_object->ivals, model_props_n * sizeof(value));
    NL_ALLOC_N(4, value, temp_items_buf, __FILE__, __LINE__)

    return ent_pool_add(&c->pool_o, &(metatable) {
        .pvals = temp_prop_buf,
        .ivals = temp_items_buf,
        .shape_id = model_object->shape_id,
        .proto_obj_id = model_object->proto_obj_id,
        .prop_n = model_props_n,
        .prop_cap = model_props_n,
        .item_n = 0,
        .item_cap = 4
    });
}

void context_init_property(context* c, value object_v, uint16_t key_id, value initial_v) {
    // ! BCC only emits the opcode using this method in freshly created object expressions, so an unchecked lookup is sound.
    metatable* const target_object = ent_pool_get_mut_unchecked(&c->pool_o, object_v.n).p;
    shape_transitions* target_shape_transitions_list = shm_get_mut_shape_transits(&c->shapes, target_object->shape_id);

    {
        const auto target_transition_n = target_shape_transitions_list->entries_n;

        for (uint16_t transit_pos = 0; transit_pos < target_transition_n; transit_pos++) {
            if (target_shape_transitions_list->keys[transit_pos] == key_id) {
                // ! Shape transitions always start from blank {}, and each new transition in additive order is placed for each new property. Also, the number of properties added in such an order is already known to BCC. We only need to update the next property slot for this object.
                target_object->shape_id = target_shape_transitions_list->dest_ids[transit_pos];

                // assert(target_object->prop_n < target_object->prop_cap); // ! enable on debug builds
                target_object->pvals[target_object->prop_n] = initial_v;
                target_object->prop_n += 1;

                return;
            }
        }
    }

    shape* const target_object_shape = shm_get_shape_mut_unchecked(&c->shapes, target_object->shape_id);
    const auto duped_object_shape_next_pos = target_object->prop_n;
    const auto duped_object_shape_cap = duped_object_shape_next_pos + 1;

    NL_ALLOC_N(duped_object_shape_cap, shape_ent, duped_shape_entries_raw, __FILE__, __LINE__)
    memcpy(duped_shape_entries_raw, target_object_shape->entries.data, duped_object_shape_next_pos * sizeof(shape_ent));

    dynbuf duped_shape_entries = {
        .data = duped_shape_entries_raw,
        .del_fn = nullptr,
        .item_size = sizeof(shape_ent),
        .cap = duped_object_shape_cap,
        .n = duped_object_shape_next_pos
    };

    {
        shape_ent incoming_prop = {
            .key_sid = key_id,
            .offset = duped_object_shape_next_pos,
            .meta = nl_prop_default
        };

        dynbuf_push(&duped_shape_entries, &incoming_prop);
    }

    // ! Add property slot of object and map it within the fresh shape which is interned.
    const auto fresh_shape_id = shm_add_shape(&c->shapes, 
        &(shape) {
            .entries = duped_shape_entries,
            .id = 0
        }
    );

    target_object->shape_id = fresh_shape_id;
    target_object->pvals[duped_object_shape_next_pos] = initial_v;
    target_object->prop_n = duped_object_shape_next_pos + 1;

    sht_add_transit(target_shape_transitions_list, key_id, fresh_shape_id);
}

[[nodiscard]]
bool context_set_property(context* c, value object_v, uint16_t key_id, value v) {
    if (object_v.tag != nl_vtag_obj) {
        return false;
    }

    ic* const buddy_ic = &c->icp[c->curr_ic_id];
    metatable* target_object = ent_pool_get_mut_unchecked(&c->pool_o, object_v.n).p;
    const auto object_id = object_v.n;
    const auto object_shape_id = target_object->shape_id;
    const auto ic_result_offset = context_lookup_ic(buddy_ic, object_shape_id);

    // ! IC Hits, so we're in "La La Land". Just use the cached offset according to the object's layout vs. a full shape lookup.
    if (ic_result_offset != nl_ic_dud_offset) {
        target_object = ent_pool_get_mut_unchecked(&c->pool_o, buddy_ic->recv_ids[ic_result_offset]).p;
        target_object->pvals[ic_result_offset] = v;

        return true;
    }

    // ! Otherwise, we need to update the now invalidated IC with this fresh miss as entry 1. This LRU behavior MAY avoid future unlucky property lookups.
    // ! IMPORTANT: Because prototypes are fixed and inaccessible from the language level AND objects are sealed on creation, the prototype chains of every object are always consistent. A shape of a polymorphic object will always correspond to the same prototype chain, so we can cache the youngest child object's shape 1-to-1 to the reciever (prototype) and its offset.
    int32_t found_shape_id = object_shape_id, found_offset = -1, found_recv_object_id = object_id;
    
    // ! Walk up sealed prototype chain of object for the new 
    for (; target_object != nullptr; target_object = ent_pool_get_mut(&c->pool_o, target_object->proto_obj_id).p) {
        const shape* target_shape = shm_get_shape_unchecked(&c->shapes, target_object->shape_id);
        const shape_ent* target_entry = context_lookup_shape_slot(target_shape, key_id);

        if (target_entry != nullptr) {
            found_shape_id = target_entry->key_sid; // shape ID key
            found_offset = target_entry->offset;
            break;
        }

        found_recv_object_id = target_object->proto_obj_id;
    }

    target_object->pvals[found_offset] = v;

    nl_ic_updaters[buddy_ic->state](buddy_ic, found_shape_id, found_offset, found_recv_object_id);

    return true;
}

[[nodiscard]]
value* context_get_property(context* c, value object_v, uint16_t key_id) {
    if (object_v.tag != nl_vtag_obj) {
        return nullptr;
    }

    ic* const buddy_ic = &c->icp[c->curr_ic_id];
    metatable* target_object = ent_pool_get_mut_unchecked(&c->pool_o, object_v.n).p;
    const auto object_id = object_v.n;
    const auto object_shape_id = target_object->shape_id;
    const auto ic_result_offset = context_lookup_ic(buddy_ic, object_shape_id);

    // ! IC Hits, so we're in "La La Land". Just use the cached offset according to the object's layout vs. a full shape lookup.
    if (ic_result_offset != nl_ic_dud_offset) {
        target_object = ent_pool_get_mut_unchecked(&c->pool_o, buddy_ic->recv_ids[ic_result_offset]).p;

        return &target_object->pvals[ic_result_offset];
    }

    // ! Otherwise, we need to update the now invalidated IC with this fresh miss as entry 1. This LRU behavior MAY avoid future unlucky property lookups.
    // ! IMPORTANT: Because prototypes are fixed and inaccessible from the language level AND objects are sealed on creation, the prototype chains of every object are always consistent. A shape of a polymorphic object will always correspond to the same prototype chain, so we can cache the youngest child object's shape 1-to-1 to the reciever (prototype) and its offset.
    int32_t found_shape_id = object_shape_id, found_offset = -1, found_recv_object_id = object_id;
    
    // ! Walk up sealed prototype chain of object for the new 
    for (; target_object != nullptr; target_object = ent_pool_get_mut(&c->pool_o, target_object->proto_obj_id).p) {
        const shape* target_shape = shm_get_shape_unchecked(&c->shapes, target_object->shape_id);
        const shape_ent* target_entry = context_lookup_shape_slot(target_shape, key_id);

        if (target_entry != nullptr) {
            found_shape_id = target_entry->key_sid; // shape ID key
            found_offset = target_entry->offset;
            break;
        }

        found_recv_object_id = target_object->proto_obj_id;
    }

    nl_ic_updaters[buddy_ic->state](buddy_ic, found_shape_id, found_offset, found_recv_object_id);

    return &target_object->pvals[found_offset];
}

[[nodiscard]]
bool context_set_computed_index(context* c, value object_v, value key_v, value v) {
    metatable* const target_object = (object_v.tag == nl_vtag_obj)
        ? ent_pool_get_mut_unchecked(&c->pool_o, object_v.n).p
        : nullptr;
    const auto index = context_convert_to_i32(c, key_v);

    if (!target_object || index < 0 || index >= UINT16_MAX) {
        return false;
    }

    const auto target_object_items_n = target_object->item_n;
    const auto target_object_items_new_cap = index + 1;

    if (index >= target_object_items_n) {
        auto temp_items_buf = realloc(target_object->ivals, sizeof(value) * target_object_items_new_cap);

        if (!temp_items_buf) {
            NL_PANIC("Failed to grow array for requested reserve to position N.", __FILE__, __LINE__)
        }

        target_object->ivals = temp_items_buf;
        target_object->item_cap = target_object_items_new_cap;
        target_object->item_n = target_object_items_new_cap;
    }

    target_object->ivals[index] = v;

    return true;
}

[[nodiscard]]
const value* context_get_computed_index(const context* c, value object_v, value key_v) {
    const metatable* const target_object = (object_v.tag == nl_vtag_obj)
        ? ent_pool_get_unchecked(&c->pool_o, object_v.n).p
        : nullptr;
    const auto index = context_convert_to_i32(c, key_v);

    if (!target_object || index < 0 || index >= target_object->item_n) {
        return nullptr;
    }

    return &target_object->ivals[index];
}

[[nodiscard]]
bool context_convert_to_bool(const context* c, value v) {
    switch (v.tag) {
        case nl_vtag_nil: return false; break;
        case nl_vtag_bool: return v.b != 0; break;
        case nl_vtag_int: return v.n != 0; break;
        case nl_vtag_num: return v.f != 0.0f; break;
        case nl_vtag_str: return ((const string*) ent_pool_get_unchecked(&c->pool_s, v.n).p)->n > 0; break;
        case nl_vtag_obj: default: return true; break;
    }
}

[[nodiscard]]
int32_t context_convert_to_i32(const context* c, value v) {
    switch (v.tag) {
        case nl_vtag_bool: return v.b & 0x1;
        case nl_vtag_int: return v.n;
        case nl_vtag_num: return (int32_t) floorf(v.f);
        default: return 0;
    }
}

[[nodiscard]]
float context_convert_to_f32(const context* c, value v) {
    switch (v.tag) {
        case nl_vtag_bool: return (float) (v.b & 0x1);
        case nl_vtag_int: return (float) v.n;
        case nl_vtag_num: return v.f;
        default: return NAN;
    }
}

[[nodiscard]]
bool context_test_equality(const context* c, value lhs, value rhs) {
    if (lhs.tag != rhs.tag) {
        if ((lhs.tag == nl_vtag_int && rhs.tag == nl_vtag_num) || (lhs.tag == nl_vtag_num && rhs.tag == nl_vtag_int)) {
            return context_convert_to_f32(c, lhs) == context_convert_to_f32(c, rhs);
        }

        return false;
    }

    switch (lhs.tag) {
        case nl_vtag_nil: return true;
        case nl_vtag_bool: return lhs.b == rhs.b;
        case nl_vtag_int: return lhs.n == rhs.n;
        case nl_vtag_num: return lhs.f == rhs.f;
        case nl_vtag_str: {
            const string* const lhs_s = ent_pool_get_unchecked(&c->pool_s, lhs.n).p;
            const string* const rhs_s = ent_pool_get_unchecked(&c->pool_s, rhs.n).p;

            return string_eq_string(lhs_s, rhs_s);
        }
        case nl_vtag_obj: default: return lhs.n == rhs.n;
    }
}

[[nodiscard]]
const value* context_get_upvalue(const context* c, uint16_t uv_id) {
    // ! CALLEE values should be just above the CALLEE_BP (SELF).
    const closure* const callee = ent_pool_get_unchecked(&c->pool_c, c->stack_bp[1].n).p;

    return callee->upvals[uv_id].ref;
}

void context_set_upvalue(context* c, uint16_t uv_id, value v) {
    // ! CALLEE values should be just above the CALLEE_BP (SELF).
    closure* const callee = ent_pool_get_mut(&c->pool_c, c->stack_bp[1].n).p;

    callee->upvals[uv_id].ref[0] = v;
}

void context_close_upvalues(context* c) {
    closure* const callee = ent_pool_get_mut_unchecked(&c->pool_c, c->stack_bp[1].n).p;

    if (callee->persist || !callee->upvals) {
        return;
    }

    upvalue* callee_upvalue_it = callee->upvals;
    upvalue* const callee_upvalue_end = callee->upvals + callee->upvals_cap;

    for (; callee_upvalue_it != callee_upvalue_end; callee_upvalue_it++) {
        callee_upvalue_it->v = *callee_upvalue_it->ref;
        callee_upvalue_it->ref = &callee_upvalue_it->v;
        callee_upvalue_it->closed = true;
    }

    callee->persist = true;
}
