#include "common/strs.h"
#include "runtime/types/closures.h"
#include "runtime/types/table.h"
#include "runtime/gc/gc.h"


static constexpr gc_packet nl_gc_dud_packet_v = {
    .id = -1,
    .d = nl_gc_dom_noop,
    .a = nl_gc_act_noop,
    .metadata = 0x00
};

// ? NOTE: Holds how many nursery sweeps before an object's age exempts it from the nursery into the elders.
static constexpr uint8_t nl_gc_coming_of_age_v = 4;



void gc_push_packet(gc* g, gc_packet packet) {
    const auto pos = g->ring_cap - 1;

    if (pos >= g->ring_tail) {
        g->packet_ring[pos] = packet;
        g->ring_head++;
    }
}

[[nodiscard]]
gc_packet gc_pop_packet(gc* g) {
    const auto pos = g->ring_cap - 1;

    if (pos < g->ring_head) {
        const auto temp = g->packet_ring[pos];

        g->ring_tail++;

        return temp;
    }

    return nl_gc_dud_packet_v;
}

NL_CXX_INLINE bool gc_queue_is_empty(const gc* g) {
    return g->ring_head == g->ring_tail;
}



void gc_noop([[maybe_unused]] gc* g, [[maybe_unused]] ent_pool* objects, [[maybe_unused]] ent_pool* strings, [[maybe_unused]] ent_pool* closures, [[maybe_unused]] gc_packet packet);
void gc_mark(gc* g, ent_pool* objects, ent_pool* strings, ent_pool* closures, gc_packet packet);

void gc_queue_none([[maybe_unused]] gc* g, [[maybe_unused]] ent_pool* pool, [[maybe_unused]] int32_t id);
void gc_queue_object_children(gc* g, ent_pool* objects, int32_t id);
void gc_queue_string_children([[maybe_unused]] gc* g, [[maybe_unused]] ent_pool* objects, [[maybe_unused]] int32_t id);
void gc_queue_closure_children(gc* g, ent_pool* objects, int32_t id);

const nl_gc_func_t gc_dispatch_table[] = {
    [nl_gc_act_noop] = gc_noop,
    [nl_gc_act_mark] = gc_mark,
};

const nl_gc_queuer_t gc_queuer_table[] = {
    [nl_gc_dom_noop] = gc_queue_none,
    [nl_gc_dom_objects] = gc_queue_object_children,
    [nl_gc_dom_strings] = gc_queue_string_children,
    [nl_gc_dom_closures] = gc_queue_closure_children,
};



void gc_noop([[maybe_unused]] gc* g, [[maybe_unused]] ent_pool* objects, [[maybe_unused]] ent_pool* strings, [[maybe_unused]] ent_pool* closures, [[maybe_unused]] gc_packet packet) {}

void gc_mark(gc* g, ent_pool* objects, ent_pool* strings, ent_pool* closures, gc_packet packet) {
    const auto entity_id = packet.id;
    const auto gc_action = packet.a;
    const auto entity_domain = packet.d;
    const auto entity_metadata = packet.metadata;

    if (entity_id == -1 || (entity_metadata & nl_reach_bitmask) != 0) {
        return;
    }

    ent_pool* target_domain_pool = nullptr;

    switch (entity_domain) {
        case nl_gc_dom_objects:
            target_domain_pool = objects;
            break;
        case nl_gc_dom_strings:
            target_domain_pool = strings;
            break;
        case nl_gc_dom_closures:
            target_domain_pool = closures;
            break;
        default:
            break;
    }

    if (!target_domain_pool) {
        return;
    }

    target_domain_pool->metadata[entity_id] |= nl_reach_bitmask;
    gc_queuer_table[entity_domain](g, target_domain_pool, entity_id);
}

void gc_queue_none([[maybe_unused]] gc* g, [[maybe_unused]] ent_pool* pool, [[maybe_unused]] int32_t id) {}

void gc_queue_object_children(gc* g, ent_pool* objects, int32_t id) {
    const metatable* const target_object = ent_pool_get_unchecked(objects, id).p;
    const auto target_props_n = target_object->prop_n;
    const auto target_items_n = target_object->item_n;

    // ? Queue all soon-to-be reachable objects referenced by the visited object.
    for (uint16_t prop_pos = 0; prop_pos < target_props_n; prop_pos++) {
        const value* const pval = &target_object->pvals[prop_pos];

        if (pval->tag == nl_vtag_obj) {
            const auto pval_metadata = objects->metadata[pval->n];

            if ((pval_metadata & nl_reach_bitmask) != 0) {
                continue;
            }

            gc_push_packet(g, (gc_packet) {
                .id = pval->n,
                .d = nl_gc_dom_objects,
                .a = nl_gc_act_mark,
                .metadata = objects->metadata[pval->n]
            });
        }
    }
}

// ! IMPORTANT: NO-OP as Lepton strings are not conglomerate types.
void gc_queue_string_children([[maybe_unused]] gc* c, [[maybe_unused]] ent_pool* objects, [[maybe_unused]] int32_t id) {}

void gc_queue_closure_children([[maybe_unused]] gc* c, [[maybe_unused]] ent_pool* objects, [[maybe_unused]] int32_t id) {
    // todo: implement like gc_queue_object_children via scanning upvalues' ref pointers.
}

[[nodiscard]]
gc gc_new(int32_t queue_capacity, value* vm_stack_p, int32_t stack_size) {
    const auto checked_capacity = queue_capacity & (queue_capacity - 1);
    NL_ALLOC_N(checked_capacity, gc_packet, temp_ring_buf, __FILE__, __LINE__)

    return (gc) {
        .packet_ring = temp_ring_buf,
        .stack_bp = vm_stack_p,
        .stack_scan_tp = vm_stack_p,
        .ring_head = 0,
        .ring_tail = 0,
        .ring_cap = checked_capacity
    };
}

void gc_del(gc* g) {
    if (g->packet_ring) {
        free(g->packet_ring);
        g->packet_ring = nullptr;
    }
}

void gc_scan_stack(gc* g, ent_pool* objects, ent_pool* strings, ent_pool* closures, const value* stack_top) {
    const value* stack_it = g->stack_bp;

    for (; stack_it < stack_top; stack_it++) {
        if (stack_it->tag == nl_vtag_obj) {
            gc_push_packet(g, (gc_packet) {
                .id = stack_it->n,
                .d = nl_gc_dom_objects,
                .a = nl_gc_act_mark,
                .metadata = (objects->metadata[stack_it->n] |= nl_reach_bitmask)
            });
        }
    }
}

[[nodiscard]]
bool gc_collect_young(gc* g, ent_pool* objects, ent_pool* strings, ent_pool* closures, const value* stack_top) {
    // ? 1. Mark reachable objects from stack roots...
    while (!gc_queue_is_empty(g)) {
        const gc_packet next_packet = gc_pop_packet(g);

        gc_mark(g, objects, strings, closures, next_packet);
    }    

    // ? 2. Only do a minor sweep by reaping objects in the nursery (young IDs list).
    int32_t* const next_young_ids = objects->young_ids.data;
    const auto young_object_id_count = objects->young_ids.n;

    for (uint32_t young_object_id_pos = 0; young_object_id_pos < young_object_id_count; young_object_id_pos++) {
        const auto next_young_target_id = next_young_ids[young_object_id_pos];

        if (next_young_target_id != -1) {
            if ((objects->metadata[next_young_target_id] & nl_reach_bitmask) == 0) {
                ent_pool_erase_unchecked(objects, next_young_target_id);
                next_young_ids[young_object_id_pos] = -1;
            } else if ((objects->metadata[next_young_target_id] & nl_age_bitmask) >= nl_gc_coming_of_age_v) {
                // ! IMPORTANT: lift GC managed object to older generation upon a certain age.
                next_young_ids[young_object_id_pos] = -1;
            } else {
                // ! IMPORTANT: track aging of GC managed object.
                objects->metadata[next_young_target_id]++; 
            }
        }
    }

    // ? 3. Partition out reaped IDs (`-1`) in young object list to the end for reuse, allowing the dynamic young IDs list to truncate its length and later reuse slots towards its end.
    /**
     ALGORITHM:

     Purpose: See comment above!
     
     1. Let Y be the young ID list. N be the young ID list's current length which MUST BE at least 1.
     2. Let L be the lower swap index at 0. Let H be the high swap index at N - 1.
     3. Until L >= H:
        If Y[L] == -1:
            If Y[H] == -1:
                H--
            Else:
                Swap Y[L] with Y[H]
                L++
                H--
        Else:
            L++
     4. Finally, truncate the young ID list's length to L.
     */
    // Steps 1 and 2
    uint32_t low_id_pos = 0;
    uint32_t high_id_pos = (young_object_id_count > 0) ? young_object_id_count - 1 : 0;

    // Step 3
    while (low_id_pos < high_id_pos) {
        if (next_young_ids[low_id_pos] == -1) {
            if (next_young_ids[high_id_pos] == -1) {
                high_id_pos--;
            } else {
                const int32_t temp_young_id = next_young_ids[low_id_pos];

                next_young_ids[low_id_pos] = next_young_ids[high_id_pos];
                next_young_ids[high_id_pos] = temp_young_id;

                low_id_pos++;
                high_id_pos--;
            }
        } else {
            low_id_pos++;
        }
    }

    // Step 4
    objects->young_ids.n = low_id_pos;

    // && !ent_pool_gc_ripe(strings) && !ent_pool_gc_ripe(closures);
    return !ent_pool_gc_ripe(objects);
}

void gc_collect_old(gc* g, ent_pool* objects, ent_pool* strings, ent_pool* closures, const value* stack_top) {
    ; // todo: implement
}

void gc_collect(gc* g, ent_pool* objects, ent_pool* strings, ent_pool* closures, const value* stack_top) {
    if (!ent_pool_gc_ripe(objects)) {
        return;
    }

    gc_scan_stack(g, objects, strings, closures, stack_top);

    if (!gc_collect_young(g, objects, strings, closures, stack_top)) {
        gc_collect_old(g, objects, strings, closures, stack_top);
    }

    ent_pool_reset_marks(objects);
    gc_reset(g);
}

void gc_reset(gc* g) {
    g->ring_head = g->ring_tail;
}
