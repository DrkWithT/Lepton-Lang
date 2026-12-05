#pragma once

#include "runtime/code/bytecode.h"
#include "runtime/types/closures.h"
#include "runtime/objects/shape_manager.h"
#include "runtime/gc/gc.h"



typedef enum nl_context_flags_t : uint16_t {
    nl_ctxf_pending = 0x1,
    nl_ctxf_ok = 0x2,
    nl_ctxf_err_ref = 0x4,
    nl_ctxf_err_mem = 0x8,
    nl_ctxf_err_op = 0x10
} context_flags;

typedef struct nl_context_frame_t {
    const inst* caller_base_ip;
    const inst* caller_ip;
    const value* caller_kp;
    ic* caller_icaches;
    value* caller_stack_base;
    uint32_t caller_stack_top;
    int32_t closure_id; // todo: replace with `value closure;`
    uint16_t cid;
    uint8_t argc;
} context_frame;

/**
 ### ABOUT

 This data type encapsulates the entire runtime state of the Neu language. It is meant to hold VM state for managing memory, execution location, call frames, etc. Also, native functions which are added to the interpreter MUST take in a pointer to this state.

 */
// TODO: Add shape_manager into context before implementing object handling methods.
typedef struct nl_context_t {
    ent_pool pool_s;    // interned strings
    ent_pool pool_o;    // objects (metatables)
    ent_pool pool_c;    // closures
    shm shapes;         // shape manager
    gc collector;       // the chad generational GC vs. the virgin, naive mark-and-sweep GC*
    dynbuf chunks;
    dynbuf frames;
    value* stack;       // all register slots
    value* gv;          // global values buffer
    const inst* base_ip;     // code start of chunk
    const inst* ip;  // points to first byte of encoded instruction
    const value* kp;    // points to chunk constants
    ic* icp;            // points to chunk ICs
    value* stack_bp;
    nl_native_t* natives;   // points to buffer of native function pointers
    uint32_t curr_stack_tp;   // tracked stack top via callee register window
    uint32_t stack_sz;
    uint16_t gv_len;    // global value count (determined at bytecode compilation)
    uint16_t gv_cap;    // global value capacity (determined at bytecode compilation)
    uint16_t flags;
    uint16_t curr_ic_id;
} context;

[[nodiscard]]
context context_new(program pg, size_t shape_capacity);

void context_del(context* c);

[[nodiscard]]
value context_try_closurify(context* c, uint16_t chunk_id);

bool context_invoke_with(context* c, value callee, uint16_t result_reg, uint8_t argc);

[[nodiscard]]
entity_handle_mut context_create_with_trait(context* c, value trait_v, uint16_t initial_named_props_n);

[[nodiscard]]
entity_handle_mut context_create_array(context* c, const value* window, uint16_t length);

void context_seal_object(context* c, value object_v);

[[nodiscard]]
entity_handle_mut context_pun_object(context* c, value model_v, value vals_v);

void context_init_property(context* c, value object_v, uint16_t key_id, value initial_v);

[[nodiscard]]
bool context_set_property(context* c, value object_v, uint16_t key_id, value v);

[[nodiscard]]
value* context_get_property(context* c, value object_v, uint16_t key_id);

[[nodiscard]]
bool context_set_computed_index(context* c, value object_v, value key_v, value v);

[[nodiscard]]
const value* context_get_computed_index(const context* c, value object_v, value key_v);

[[nodiscard]]
bool context_convert_to_bool(const context* c, value v);

[[nodiscard]]
int32_t context_convert_to_i32(const context* c, value v);

[[nodiscard]]
float context_convert_to_f32(const context* c, value v);

[[nodiscard]]
bool context_test_equality(const context* c, value lhs, value rhs);

[[nodiscard]]
const value* context_get_upvalue(const context* c, uint16_t id);

void context_set_upvalue(context* c, uint16_t id, value v);

void context_close_upvalues(context* c);
