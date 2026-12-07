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



NL_CXX_INLINE bool gc_queue_is_empty(const gc* g) {
    return g->ring_head == g->ring_tail;
}

void gc_push_packet(gc* g, gc_packet packet) {
    g->packet_ring[g->ring_head] = packet;
    g->ring_head++;
    g->ring_head &= (g->ring_cap - 1);
}

[[nodiscard]]
gc_packet gc_pop_packet(gc* g) {
    if (!gc_queue_is_empty(g)) {
        const auto temp = g->packet_ring[g->ring_tail];

        g->ring_tail++;
        g->ring_tail &= (g->ring_cap - 1);

        return temp;
    }

    return nl_gc_dud_packet_v;
}



void gc_noop([[maybe_unused]] gc* g, [[maybe_unused]] ent_pool* objects, [[maybe_unused]] ent_pool* strings, [[maybe_unused]] ent_pool* closures, [[maybe_unused]] gc_packet packet);
void gc_mark(gc* g, ent_pool* objects, ent_pool* strings, ent_pool* closures, gc_packet packet);

void gc_queue_none([[maybe_unused]] gc* g, [[maybe_unused]] ent_pool* objects, [[maybe_unused]] ent_pool* strings, [[maybe_unused]] ent_pool* closures, [[maybe_unused]] int32_t id);
void gc_queue_object_children(gc* g, ent_pool* objects, [[maybe_unused]] ent_pool* strings, ent_pool* closures, int32_t id);
void gc_queue_string_children([[maybe_unused]] gc* g, [[maybe_unused]] ent_pool* objects, [[maybe_unused]] ent_pool* strings, [[maybe_unused]] ent_pool* closures, [[maybe_unused]] int32_t id);
void gc_queue_closure_children(gc* g, ent_pool* objects, [[maybe_unused]] ent_pool* strings, ent_pool* closures, int32_t id);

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
    } else if (entity_id <= target_domain_pool->tenure_id) {
        // ! IMPORTANT: do not delete immortal builtin objects below this ID to avoid use-after-frees.
        return;
    }

    target_domain_pool->metadata[entity_id] |= nl_reach_bitmask;

    const uint8_t curr_metadata = target_domain_pool->metadata[entity_id];

    if ((curr_metadata & nl_age_bitmask) < nl_gc_coming_of_age_v) {
        // ! Case 1: young object
        // ? Lookup and dispatch the appropriate child queueing function based on whether an object, string, or closure was visited. This eliminates an extra branch and check.
        gc_queuer_table[entity_domain](g, objects, strings, closures, entity_id);
    } else if ((curr_metadata & nl_dirty_bitmask) != 0) {
        // ! Case 2: old and dirty object
        gc_queuer_table[entity_domain](g, objects, strings, closures, entity_id);
        target_domain_pool->metadata[entity_id] &= (uint8_t) ~nl_dirty_bitmask;
    } // ! Case 3: old and clean objects must be safe skips in converse of cases 1 and 2.
}

void gc_mark_full(gc* g, ent_pool* objects, ent_pool* strings, ent_pool* closures, gc_packet next_packet) {
    const auto entity_id = next_packet.id;
    const auto gc_action = next_packet.a;
    const auto entity_domain = next_packet.d;
    const auto entity_metadata = next_packet.metadata;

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
    } else if (entity_id <= target_domain_pool->tenure_id) {
        return;
    }

    target_domain_pool->metadata[entity_id] |= nl_reach_bitmask;

    gc_queuer_table[entity_domain](g, objects, strings, closures, entity_id);
}

void gc_queue_none([[maybe_unused]] gc* g, [[maybe_unused]] ent_pool* objects, [[maybe_unused]] ent_pool* strings, [[maybe_unused]] ent_pool* closures, [[maybe_unused]] int32_t id) {}

void gc_queue_object_children(gc* g, ent_pool* objects, [[maybe_unused]] ent_pool* strings, ent_pool* closures, int32_t id) {
    const metatable* const target_object = ent_pool_get_unchecked(objects, id).p;
    const auto target_props_n = target_object->prop_n;
    const auto target_items_n = target_object->item_n;

    // ? Scan properties for objects and closures referenced...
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
                .metadata = pval_metadata
            });
        } else if (pval->tag == nl_vtag_closure) {
            const auto clos_metadata = closures->metadata[pval->n];

            if ((clos_metadata & nl_reach_bitmask) != 0) {
                continue;
            }

            gc_push_packet(g, (gc_packet) {
                .id = pval->n,
                .d = nl_gc_dom_closures,
                .a = nl_gc_act_mark,
                .metadata = clos_metadata
            });
        }
    }

    // ? Scan for object and closure referenced...
    for (uint16_t item_pos = 0; item_pos < target_items_n; item_pos++) {
        const value* const ival = &target_object->ivals[item_pos];

        if (ival->tag == nl_vtag_obj) {
            const auto ival_metadata = objects->metadata[ival->n];

            if ((ival_metadata & nl_reach_bitmask) != 0) {
                continue;
            }

            gc_push_packet(g, (gc_packet) {
                .id = ival->n,
                .d = nl_gc_dom_objects,
                .a = nl_gc_act_mark,
                .metadata = ival_metadata
            });
        } else if (ival->tag == nl_vtag_closure) {
            const auto clos_metadata = closures->metadata[ival->n];

            if ((clos_metadata & nl_reach_bitmask) != 0) {
                continue;
            }

            gc_push_packet(g, (gc_packet) {
                .id = ival->n,
                .d = nl_gc_dom_closures,
                .a = nl_gc_act_mark,
                .metadata = clos_metadata
            });
        }
    }
}

// ! IMPORTANT: NO-OP as Lepton strings are not conglomerate types.
void gc_queue_string_children([[maybe_unused]] gc* g, [[maybe_unused]] ent_pool* objects, [[maybe_unused]] ent_pool* object_heap, ent_pool* other_pool_2, [[maybe_unused]] int32_t id) {}

void gc_queue_closure_children(gc* g, ent_pool* objects, ent_pool* string, ent_pool* closures, int32_t id) {
    const closure* const target_closure = ent_pool_get_unchecked(closures, id).p;
    const uint16_t closure_upvals_n = target_closure->upvals_cap;

    for (uint16_t upval_pos = 0; upval_pos < closure_upvals_n; upval_pos++) {
        const upvalue* const upval_ref = &target_closure->upvals[upval_pos];
        const auto upval_kind = upval_ref->ref->tag;

        if (upval_kind == nl_vtag_obj) {
            const auto upval_obj_id = upval_ref->ref->n;
            const auto upval_obj_metadata = objects->metadata[upval_obj_id];
    
            if ((upval_obj_metadata & nl_reach_bitmask) != 0) {
                continue;
            }
    
            gc_push_packet(g, (gc_packet) {
                .id = upval_obj_id,
                .d = nl_gc_dom_objects,
                .a = nl_gc_act_mark,
                .metadata = upval_obj_metadata
            });
        } else if (upval_kind == nl_vtag_closure) {
            const auto upval_clos_id = upval_ref->ref->n;
            const auto upval_clos_metadata = closures->metadata[upval_clos_id];

            if ((upval_clos_metadata & nl_reach_bitmask) != 0) {
                continue;
            }

            gc_push_packet(g, (gc_packet) {
                .id = upval_clos_id,
                .d = nl_gc_dom_closures,
                .a = nl_gc_act_mark,
                .metadata = upval_clos_metadata
            });
        }
    }
}

[[nodiscard]]
gc gc_new(uint32_t queue_capacity, value* vm_stack_p, int32_t stack_size) {
    NL_ALLOC_N(queue_capacity, gc_packet, temp_ring_buf, __FILE__, __LINE__)

    return (gc) {
        .packet_ring = temp_ring_buf,
        .stack_bp = vm_stack_p,
        .stack_scan_tp = vm_stack_p,
        .ring_head = 0,
        .ring_tail = 0,
        .ring_cap = queue_capacity
    };
}

void gc_del(gc* g) {
    if (g->packet_ring) {
        free(g->packet_ring);
        g->packet_ring = nullptr;
    }
}

void gc_scan_roots(gc* g, ent_pool* objects, ent_pool* strings, ent_pool* closures, const value* stack_top) {
    const value* stack_it = g->stack_bp;

    for (; stack_it < stack_top; stack_it++) {
        if (stack_it->tag == nl_vtag_obj) {
            gc_push_packet(g, (gc_packet) {
                .id = stack_it->n,
                .d = nl_gc_dom_objects,
                .a = nl_gc_act_mark,
                .metadata = objects->metadata[stack_it->n]
            });
        }
    }

    const int32_t* const dirty_ids = objects->dirty_old_ids.data;
    const auto dirty_ids_n = objects->dirty_old_ids.n;

    // ! Visit old objects WITH young children for just their children only. This ensures all young objects are reached per minor sweep.
    for (uint32_t dirty_id_pos = 0; dirty_id_pos < dirty_ids_n; dirty_id_pos++) {
        const auto target_dirty_id = dirty_ids[dirty_id_pos];

        objects->metadata[target_dirty_id] &= (uint8_t) ~nl_dirty_bitmask;
        gc_queuer_table[nl_gc_dom_objects](g, objects, strings, closures, target_dirty_id);
    }
}

static void partition_dead_ids(dynbuf* target_pool_special_ids) {
    int32_t* const special_ids_list = target_pool_special_ids->data;
    const auto special_ids_count = target_pool_special_ids->n;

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
    uint32_t high_id_pos = (special_ids_count > 0) ? special_ids_count - 1 : 0;

    // Step 3
    while (low_id_pos < high_id_pos) {
        if (special_ids_list[low_id_pos] == -1) {
            if (special_ids_list[high_id_pos] == -1) {
                high_id_pos--;
            } else {
                const int32_t temp_young_id = special_ids_list[low_id_pos];

                special_ids_list[low_id_pos] = special_ids_list[high_id_pos];
                special_ids_list[high_id_pos] = temp_young_id;

                low_id_pos++;
                high_id_pos--;
            }
        } else {
            low_id_pos++;
        }
    }

    target_pool_special_ids->n = low_id_pos;
}

[[nodiscard]]
bool gc_collect_young(gc* g, ent_pool* objects, ent_pool* strings, ent_pool* closures, const value* stack_top) {
    // ? 1. Mark reachable objects from stack roots...
    gc_clear_bfs_queue(g);
    gc_scan_roots(g, objects, strings, closures, stack_top);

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
                ent_pool_erase(objects, next_young_target_id);
                next_young_ids[young_object_id_pos] = -1;
            } else {
                // ! IMPORTANT: track aging of GC managed object.
                objects->metadata[next_young_target_id]++;
                objects->metadata[next_young_target_id] &= (uint8_t) ~nl_reach_bitmask;

                if ((objects->metadata[next_young_target_id] & nl_age_bitmask) >= nl_gc_coming_of_age_v) {
                    // ! IMPORTANT: promote GC managed object to older generation upon reaching a ripe-old age. Also, mark the newly promoted object as dirty for future passes.
                    next_young_ids[young_object_id_pos] = -1;
                    dynbuf_push(&objects->dirty_old_ids, &next_young_target_id);

                    objects->metadata[next_young_target_id] |= nl_dirty_bitmask;
                }
            }
        }
    }

    // ? 3. Partition out reaped IDs (`-1`) in young object and dirty old list to the end for reuse, allowing the lists to truncate length and reuse back slots.
    partition_dead_ids(&objects->young_ids);

    return !ent_pool_gc_ripe(objects); // && !ent_pool_gc_ripe(strings) && !ent_pool_gc_ripe(closures);
}

void gc_collect_old(gc* g, ent_pool* objects, ent_pool* strings, ent_pool* closures, const value* stack_top) {
    gc_clear_bfs_queue(g);
    gc_scan_roots(g, objects, strings, closures, stack_top);

    while (!gc_queue_is_empty(g)) {
        const gc_packet next_packet = gc_pop_packet(g);

        gc_mark_full(g, objects, strings, closures, next_packet);
    }

    // ? 2. Only do a minor sweep by reaping objects in the nursery (young IDs list).
    int32_t* const next_young_ids = objects->young_ids.data;
    const auto object_id_total = objects->next_id;

    for (uint32_t next_object_id = objects->tenure_id + 1; next_object_id < object_id_total; next_object_id++) {
        if ((objects->metadata[next_object_id] & nl_reach_bitmask) == 0) {
            ent_pool_erase_unchecked(objects, next_object_id);
            next_young_ids[next_object_id] = -1;
        } else {
            // ! IMPORTANT: Still track aging of GC managed object.
            objects->metadata[next_object_id]++;
            objects->metadata[next_object_id] &= (uint8_t) ~nl_reach_bitmask;

            if ((objects->metadata[next_object_id] & nl_age_bitmask) >= nl_gc_coming_of_age_v) {
                // ! IMPORTANT: Still promote GC managed object to older generation upon reaching a ripe-old age. Also, mark the newly promoted object as dirty for future passes.
                next_young_ids[next_object_id] = -1;
                dynbuf_push(&objects->dirty_old_ids, &next_object_id);

                objects->metadata[next_object_id] |= nl_dirty_bitmask;
            }
        }
    }

    // ? 3. Partition out reaped IDs (`-1`) in young object and dirty old list to the end for reuse, allowing the lists to truncate length and reuse back slots.
    partition_dead_ids(&objects->young_ids);

    // ! 4. Lazy clear dirty old object IDs to ensure a clean slate for the next GC cycle.
    objects->dirty_old_ids.n = 0;
}

void gc_collect(gc* g, ent_pool* objects, ent_pool* strings, ent_pool* closures, const value* stack_top) {
    if (!ent_pool_gc_ripe(objects)) {
        return;
    }

    if (!gc_collect_young(g, objects, strings, closures, stack_top)) {
        gc_collect_old(g, objects, strings, closures, stack_top);
    }
}

void gc_clear_bfs_queue(gc* g) {
    g->ring_head = g->ring_tail;
}
