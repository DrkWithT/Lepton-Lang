#include "driver/driver.h"
#include "runtime/vm/context.h"
#include "natives/std_misc.h"
#include "natives/std_fmt.h"
#include "natives/std_file_io.h"



// ? Special lexical items: keywords or operators in the Lepton language.
const lex_item lepton_lexical_specials[] = {
    (lex_item) { .s = {.s = "def", .n = 3}, .tag = nl_tk_kw_def},
    (lex_item) { .s = {.s = "fun", .n = 3}, .tag = nl_tk_kw_fun},
    (lex_item) { .s = {.s = "cond", .n = 4}, .tag = nl_tk_kw_cond },
    (lex_item) { .s = {.s = "else", .n = 4}, .tag = nl_tk_kw_else },
    (lex_item) { .s = {.s = "loop", .n = 4}, .tag = nl_tk_kw_loop },
    (lex_item) { .s = {.s = "break", .n = 5}, .tag = nl_tk_kw_break },
    (lex_item) { .s = {.s = "continue", .n = 8}, .tag = nl_tk_kw_continue },
    (lex_item) { .s = {.s = "ret", .n = 3}, .tag = nl_tk_kw_ret },
    (lex_item) { .s = {.s = "nil", .n = 3}, .tag = nl_tk_kw_nil },
    (lex_item) { .s = {.s = "true", .n = 4}, .tag = nl_tk_kw_true },
    (lex_item) { .s = {.s = "false", .n = 5}, .tag = nl_tk_kw_false },
    (lex_item) { .s = {.s = "new", .n = 3}, .tag = nl_tk_kw_new },
    (lex_item) { .s = {.s = "self", .n = 4}, .tag = nl_tk_kw_self },
    (lex_item) { .s = {.s = "pun", .n = 3}, .tag = nl_tk_kw_pun },
    (lex_item) { .s = {.s = "?", .n = 1}, .tag = nl_tk_op_nullish },
    (lex_item) { .s = {.s = "~", .n = 1}, .tag = nl_tk_op_bitnot },
    (lex_item) { .s = {.s = "??", .n = 2}, .tag = nl_tk_op_coalesce },
    (lex_item) { .s = {.s = "%", .n = 1}, .tag = nl_tk_op_mod },
    (lex_item) { .s = {.s = "*", .n = 1}, .tag = nl_tk_op_mul },
    (lex_item) { .s = {.s = "/", .n = 1}, .tag = nl_tk_op_div },
    (lex_item) { .s = {.s = "+", .n = 1}, .tag = nl_tk_op_add },
    (lex_item) { .s = {.s = "-", .n = 1}, .tag = nl_tk_op_sub },
    (lex_item) { .s = {.s = "&", .n = 1}, .tag = nl_tk_op_bitand },
    (lex_item) { .s = {.s = "^", .n = 1}, .tag = nl_tk_op_bitxor },
    (lex_item) { .s = {.s = "|", .n = 1}, .tag = nl_tk_op_bitor },
    (lex_item) { .s = {.s = "<<", .n = 2}, .tag = nl_tk_op_bitshl },
    (lex_item) { .s = {.s = ">>", .n = 2}, .tag = nl_tk_op_bitshr },
    (lex_item) { .s = {.s = "==", .n = 2}, .tag = nl_tk_op_equals },
    (lex_item) { .s = {.s = "!=", .n = 2}, .tag = nl_tk_op_bang_equals },
    (lex_item) { .s = {.s = "<", .n = 1}, .tag = nl_tk_op_lt },
    (lex_item) { .s = {.s = ">", .n = 1}, .tag = nl_tk_op_gt },
    (lex_item) { .s = {.s = "<=", .n = 2}, .tag = nl_tk_op_lte },
    (lex_item) { .s = {.s = ">=", .n = 2}, .tag = nl_tk_op_gte },
    (lex_item) { .s = {.s = "&&", .n = 2}, .tag = nl_tk_op_and },
    (lex_item) { .s = {.s = "||", .n = 2}, .tag = nl_tk_op_or },
    (lex_item) { .s = {.s = "=", .n = 1}, .tag = nl_tk_op_bind },
    (lex_item) { .s = {.s = "*=", .n = 2}, .tag = nl_tk_op_bind_mul },
    (lex_item) { .s = {.s = "/=", .n = 2}, .tag = nl_tk_op_bind_div },
    (lex_item) { .s = {.s = "+=", .n = 2}, .tag = nl_tk_op_bind_add },
    (lex_item) { .s = {.s = "-=", .n = 2}, .tag = nl_tk_op_bind_sub },
    (lex_item) { .s = {.s = "->", .n = 2}, .tag = nl_tk_arrow },
    (lex_item) { .s = {.s = nullptr, .n = 0}, .tag = nl_tk_unknown }
};

int main(int argc, const char* argv[]) {
    auto neu_app = nl_driver_new((driver_config) {
        .codename_cstr_literal = "Lepton",
        .lepton_lexicals = lepton_lexical_specials,
        .version_major = 0,
        .version_minor = 4,
        .version_patch = 0,
        .max_strings = 1024,
        .max_objects = 16384,
        .max_closures = 8192
    });

    nl_driver_add_native_function(&neu_app, str_from_cstr("assert"), nl_native_assert);
    nl_driver_add_native_function(&neu_app, str_from_cstr("printf"), nl_native_printf);
    nl_driver_add_native_function(&neu_app, str_from_cstr("prompt"), nl_native_prompt);

    const int32_t file_trait_id = nl_driver_add_global_object(&neu_app,
        str_from_cstr("__TrtFile"),
        (str[]) {
            str_from_cstr("path"),
            str_from_cstr("getFlag"),
            str_from_cstr("write"),
            str_from_cstr("read"),
            str_from_cstr("timestamp")
        },
        (value[]) {
            (value) { .n = nl_driver_add_native_function(&neu_app, str_from_cstr("__file_get_path"), nl_native_file_get_path), .tag = nl_vtag_closure },
            (value) { .n = nl_driver_add_native_function(&neu_app, str_from_cstr("__file_get_flag"), nl_native_file_get_flag), .tag = nl_vtag_closure },
            (value) { .n = nl_driver_add_native_function(&neu_app, str_from_cstr("__file_write"), nl_native_file_write), .tag = nl_vtag_closure },
            (value) { .n = nl_driver_add_native_function(&neu_app, str_from_cstr("__file_read"), nl_native_file_read), .tag = nl_vtag_closure },
            (value) { .n = nl_driver_add_native_function(&neu_app, str_from_cstr("__file_timestamp"), nl_native_file_timestamp), .tag = nl_vtag_closure }
        },
        5,
        -1
    ).id;

    nl_driver_set_builtin_trait_id(&neu_app, nl_builtin_id_file, file_trait_id);

    nl_driver_add_global_object(&neu_app,
        str_from_cstr("FIO"),
        (str[]) {
            str_from_cstr("OPT_R"),
            str_from_cstr("OPT_RW"),
            str_from_cstr("openFile")
        },
        (value[]) {
            (value) { .n = nl_fio_flag_r, .tag = nl_vtag_int },
            (value) { .n = nl_fio_flag_rw, .tag = nl_vtag_int },
            (value) { .n = nl_driver_add_native_function(&neu_app, str_from_cstr("__fio_file_open"), nl_native_fio_file_open), .tag = nl_vtag_closure },
        },
        3,
        -1
    );

    nl_driver_add_global_object(&neu_app,
        str_from_cstr("Fmt"),
        (str[]) {
            str_from_cstr("len"),
            str_from_cstr("getChar"),
            str_from_cstr("slice"),
            str_from_cstr("format"),
            str_from_cstr("trim")
        },
        (value[]) {
            (value) { .n = nl_driver_add_native_function(&neu_app, str_from_cstr("__str_len"), nl_native_str_len), .tag = nl_vtag_closure },
            (value) { .n = nl_driver_add_native_function(&neu_app, str_from_cstr("__str_get_char"), nl_native_str_get_char), .tag = nl_vtag_closure },
            (value) { .n = nl_driver_add_native_function(&neu_app, str_from_cstr("__str_slice"), nl_native_str_slice), .tag = nl_vtag_closure },
            (value) { .n = nl_driver_add_native_function(&neu_app, str_from_cstr("__str_format"), nl_native_str_format), .tag = nl_vtag_closure },
            (value) { .n = nl_driver_add_native_function(&neu_app, str_from_cstr("__str_trim"), nl_native_str_trim), .tag = nl_vtag_closure }
        },
        5,
        -1
    );

    const auto status = nl_driver_run(&neu_app, argv, argc);

    nl_driver_del(&neu_app);

    return status;
}
