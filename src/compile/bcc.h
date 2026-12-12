#pragma once

#include "common/strs.h"
#include "common/dynbuf.h"
#include "frontend/ast.h"
#include "runtime/types/table.h"
#include "runtime/code/bytecode.h"



typedef enum nl_bcc_symtag_t : uint8_t {
    nl_bcc_sym_invalid,
    nl_bcc_sym_non_locator,     // for statements which do something vs. return a value necessarily / skipped AST nodes
    nl_bcc_sym_prop_key_imm,    // for mapping property names as immediate u16 IDs
    nl_bcc_sym_acc_r,           // call result
    nl_bcc_sym_k,               // constant `value`
    nl_bcc_sym_global_k,
    nl_bcc_sym_local_r,
    nl_bcc_sym_foreign_local,
    nl_bcc_sym_upvalue
} symtag;

typedef struct nl_bcc_syminfo_t {
    str name;
    int32_t n;
    uint16_t cid;
    symtag tag;
} syminfo;

typedef enum nl_bcc_flag_t {
    nl_bcc_cf_ok = 0x1,
    nl_bcc_cf_in_of_lhs = 0x2,
    nl_bcc_cf_pass_defs = 0x4,
    nl_bcc_cf_started_fun_body = 0x8,
    nl_bcc_cf_at_last_fun_item = 0x10,
    nl_bcc_cf_in_call = 0x20,
} bcc_flag;

typedef struct nl_bcc_result_t {
    int32_t n;
    uint16_t flags;
    uint16_t cid;
    uint16_t extra_dest_reg;    // ! IMPORTANT: only usable if `.with_extra = true` (local register only)
    symtag domain;
    bool with_extra;
} bcc_result;

typedef struct nl_bcc_loopinfo_t {
    dynbuf rep_iposv;   // continue jump locations
    dynbuf exit_iposv;  // break jump locations
    uint16_t acc_reg;   // loop result register for yielded values
} bcc_loopinfo;

typedef struct nl_bcc_symscope_t {
    dynbuf infos;       // vector of `syminfo`s
    str name;
    uint16_t top_konst; // next constant ID
    uint16_t next_ic;   // next IC ID
    uint16_t next_key_id;   // next property name as ID
    uint16_t cid;       // associated chunk ID of scope's function
    uint16_t rc;        // register usage
} symscope;

typedef struct nl_bcc_state_t {
    dynbuf scopes;          // scope stack
    dynbuf loops;           // loop info stack with `bcc_loopinfo`s
    ent_pool pool_s;        // interned strings
    ent_pool pool_o;        // objects (metatables)
    ent_pool pool_c;        // closures
    shm shapes;             // shape manager
    dynbuf chunks;          // bytecode chunks
    value* gvals;           // pre-allocated superglobal array
    nl_native_t* natives;   // pre-allocated native function pointers
    int32_t* builtin_proto_ids;
    const str* source;
    uint16_t gvals_cap;
    uint16_t gvals_n;
    uint16_t natives_cap;
    uint16_t natives_n;
    uint16_t top_reg;       // next register (stack allocated position)
    uint16_t curr_cid;      // currently emitting chunk ID
    uint16_t entry_cid;     // main chunk ID (`0`)
    uint16_t errors;
    uint16_t line;
    uint16_t col;
} bcc_state;

[[nodiscard]]
bcc_state nl_bcc_state_new(int32_t max_strings, int32_t max_objects, int32_t max_closures);

void nl_bcc_state_del(bcc_state* bcc);

NL_CXX_INLINE void nl_bcc_bind_builtin_trait_id(bcc_state* bcc, uint8_t slot, int32_t trait_id) {
    bcc->builtin_proto_ids[slot] = trait_id;
}

// ! SAFETY: parameter `n` MUST equal the number of properties which MUST BE the lengths of `str[]` names and `value[]` pvals.
[[maybe_unused]]
entity_handle_mut nl_bcc_record_global_object(bcc_state* bcc, str name, const str* names, const value* pvals, uint16_t n, int32_t proto_id);

int32_t nl_bcc_record_native_callable(bcc_state* bcc, const str* name, nl_native_t f);

[[nodiscard]]
program nl_bcc_compile_tu(bcc_state* bcc, const ast_unit* tu);
