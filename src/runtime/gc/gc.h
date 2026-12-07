#pragma once

#include "runtime/types/value.h"
#include "runtime/objects/pool.h"



// Where the GC aware entity is stored.
typedef enum nl_gc_domain_t : uint8_t {
    nl_gc_dom_noop = 0x00,      // dud
    nl_gc_dom_objects = 0x01,   // in `context::pool_o`
    nl_gc_dom_strings = 0x02,   // in `context::pool_s`
    nl_gc_dom_closures = 0x03,  // in `context::pool_c`
} gc_domain;

// Index into GC dispatch table for `gc_packet::a`.
typedef enum nl_gc_action_t : uint8_t {
    nl_gc_act_noop,
    nl_gc_act_mark,
} gc_action;

// Unit of pending work for the GC. The pending work is a piece of info which tells where and what is being marked or swept.
typedef struct nl_gc_packet_t {
    int32_t id;         // where the entity is in its domain (ID)
    gc_domain d;        // where the GC must mark / reap the ID
    gc_action a;        // what the GC should do with the ID
    uint8_t metadata;   // metadata from entity pool (see `src/ent_pool.h` comments)
} gc_packet;

typedef struct nl_gc_state_t gc;
typedef void(*nl_gc_func_t)(gc* g, ent_pool* objects, ent_pool* strings, ent_pool* closures, gc_packet packet);
typedef void(*nl_gc_queuer_t)(gc* g, ent_pool* objects, ent_pool* strings, ent_pool* closures, int32_t entity_id);

typedef struct nl_gc_state_t {
    gc_packet* packet_ring;  // ring buffer queueing GC work items (see `gc_packet`)
    value* stack_bp;
    value* stack_scan_tp;
    uint32_t ring_head;
    uint32_t ring_tail;
    uint32_t ring_cap;
} gc;

// ! API NOTE: queue_capacity MUST be a power of 2.
[[nodiscard]]
gc gc_new(uint32_t queue_capacity, value* vm_stack_p, int32_t stack_size);

void gc_del(gc* g);

void gc_collect(gc* g, ent_pool* objects, ent_pool* strings, ent_pool* closures, const value* stack_top);

void gc_clear_bfs_queue(gc* g);
