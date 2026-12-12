#include "natives/std_misc.h"
#include "common/strs.h"
#include "runtime/vm/context.h"



constexpr size_t nl_readline_max_n = 64;

bool nl_native_assert(context* c, uint8_t arg_count) {
    const auto tested_value = c->stack_bp[2];
    const auto failure_msg = c->stack_bp[3];

    if (tested_value.tag != nl_vtag_bool || tested_value.b != 0x01) {
        const auto msg_string_handle = ent_pool_get(&c->pool_s, failure_msg.n);
        const auto msg_string_p = (const string*) msg_string_handle.p;

        if (msg_string_p) {
            fprintf(stdout, "\x1b[1;31mASSERT FAILED:\x1b[0m ");
            string_output(stdout, msg_string_p);
            fprintf(stdout, "\n");
        } else {
            fprintf(stderr, "\x1b[1;31mASSERT FAILED:\x1b[0m Expected true value here.\n");
        }
        
        return false;
    }

    c->stack_bp[0] = (value) { .b = 0, .tag = nl_vtag_nil };

    return true;
}

[[nodiscard]]
bool nl_native_printf(context* c, uint8_t argc) {
    // ! + 2 from layout's BP: | RET-REG === SELF === BP | CALLEE-VALUE | LOCAL_REGS, etc....
    const value* args_it = &c->stack_bp[2];
    const string* const fmt_string = ent_pool_get(&c->pool_s, (args_it->tag == nl_vtag_str) ? args_it->n : -1).p;
    
    if (!fmt_string) {
        c->stack_bp[0] = (value) { .b = 0, .tag = nl_vtag_nil };
        
        return false;
    }

    const auto fmt_string_len = fmt_string->n;

    // ? Pass fmt string.
    args_it++;
    argc--;

    for (size_t str_pos = 0; str_pos < fmt_string_len; ) {
        char c1 = fmt_string->data[str_pos], c2 = fmt_string->data[str_pos];

        if (c1 == '\\' && c2 == '?') {
            fputc(c2, stdout);
            str_pos += 2;
        } else if (c1 != '?') {
            fputc(c1, stdout);
            str_pos++;
        } else if (argc > 0) {
            // ? display the next argument on '?' symbol if there's a pending count of them...
            switch (args_it->tag) {
                case nl_vtag_nil:
                    fputs("nil", stdout);
                    break;
                case nl_vtag_bool:
                    fputs(args_it->b ? "true" : "false", stdout);
                    break;
                case nl_vtag_int:
                    fprintf(stdout, "%d", args_it->n);
                    break;
                case nl_vtag_num:
                    fprintf(stdout, "%f", args_it->f);
                    break;
                case nl_vtag_str: {
                    const string* const s_ref = ent_pool_get_unchecked(&c->pool_s, args_it->n).p;

                    fwrite(s_ref->data, sizeof(char), s_ref->n, stdout);
                } break;
                case nl_vtag_obj:
                    fprintf(stdout, "object(%d)", args_it->n);
                    break;
                case nl_vtag_closure:
                    fprintf(stdout, "closure(%d)", args_it->n);
                    break;
                default:
                    break;
            }

            args_it++;
            argc--;
            str_pos++;
        }
    }

    c->stack_bp[0] = (value) { .b = 0, .tag = nl_vtag_nil };

    return true;
}

[[nodiscard]]
bool nl_native_prompt(context* c, uint8_t argc) {
    const value* const prompt_str = &c->stack_bp[2];
    const string* const prompt_s = ent_pool_get(&c->pool_s, (prompt_str->tag == nl_vtag_str) ? prompt_str->n : -1).p;

    if (!prompt_s) {
        c->stack_bp[0] = (value) { .b = 0, .tag = nl_vtag_nil };

        return false;
    }

    char buf[nl_readline_max_n + 1] = {0};
    string s = string_dud();
    bool has_error = false;

    while (true) {
        auto read_data = fgets(buf, nl_readline_max_n, stdin);

        if (!read_data || ferror(stdin)) {
            has_error = true;
            break;
        }

        const auto read_count = strnlen(buf, nl_readline_max_n);

        if (read_count > 0) {
            buf[read_count - 1] = '\0';
            string_append_raw(&s, buf, read_count);
        }

        memset(buf, '\0', nl_readline_max_n);

        if (read_count < nl_readline_max_n) {
            break;
        }
    }

    if (!has_error) {
        entity_handle_mut input_s_handle = ent_pool_add(&c->pool_s, &s);

        if (input_s_handle.p != nullptr) {
            c->stack_bp[0] = (value) {
                .n = input_s_handle.id,
                .tag = nl_vtag_str
            };

            c->stack_bp[0] = (value) {
                .n = input_s_handle.id,
                .tag = nl_vtag_str
            };

            return true;
        }
    }

    string_del(&s);

    c->stack_bp[0] = (value) {
        .b = 0,
        .tag = nl_vtag_nil
    };

    return true;
}
