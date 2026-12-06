#include "natives/io_builtins.h"



[[nodiscard]]
bool nl_native_printf(context* c, uint8_t argc) {
    // ! + 2 from layout's BP: | RET-REG === SELF === BP | CALLEE-VALUE | LOCAL_REGS, etc....
    const value* args_it = c->stack_bp + 2;
    const int32_t fmt_string_id = (args_it[0].tag == nl_vtag_str) ? args_it[0].n : -1;
    const string* const fmt_string = ent_pool_get(&c->pool_s, fmt_string_id).p;
    const auto fmt_string_len = fmt_string->n;

    if (!fmt_string) {
        c->stack_bp[0] = (value) { .b = 0, .tag = nl_vtag_nil };

        return false;
    }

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
