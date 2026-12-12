#include "natives/std_fmt.h"
#include "common/strs.h"
#include "runtime/vm/context.h"



[[nodiscard]]
bool nl_native_str_len(context* c, uint8_t argc) {
    const value* args_it = &c->stack_bp[2];
    const string* const fmt_string = ent_pool_get(&c->pool_s, (args_it->tag == nl_vtag_str) ? args_it->n : -1).p;

    if (!fmt_string) {
        c->stack_bp[0] = (value) {
            .b = 0,
            .tag = nl_vtag_nil
        };

        return false;
    }

    const int32_t s_length = fmt_string->n;

    c->stack_bp[0] = (value) {
        .n = s_length,
        .tag = nl_vtag_int
    };

    return true;
}

[[nodiscard]]
bool nl_native_str_get_char(context* c, uint8_t argc) {
    const value* args_it = &c->stack_bp[2];
    const string* const src_string = ent_pool_get(&c->pool_s, (args_it->tag == nl_vtag_str) ? args_it->n : -1).p;

    if (!src_string) {
        c->stack_bp[0] = (value) {
            .b = 0,
            .tag = nl_vtag_nil
        };
        
        return false;
    }

    const auto pos_v = args_it[1];

    if (pos_v.tag != nl_vtag_int) {
        c->stack_bp[0] = (value) {
            .b = 0,
            .tag = nl_vtag_nil
        };

        return true;
    }

    const auto pos_i32 = pos_v.n;

    if (pos_i32 < 0 || pos_i32 >= src_string->n) {
        c->stack_bp[0] = (value) {
            .b = 0,
            .tag = nl_vtag_nil
        };

        return true;
    }

    c->stack_bp[0] = (value) {
        .n = src_string->data[pos_i32],
        .tag = nl_vtag_int
    };

    return true;
}

[[nodiscard]]
bool nl_native_str_slice(context* c, uint8_t argc) {
    const value* args_it = &c->stack_bp[2];
    const string* const fmt_string = ent_pool_get(&c->pool_s, (args_it->tag == nl_vtag_str) ? args_it->n : -1).p;

    if (!fmt_string) {
        c->stack_bp[0] = (value) {
            .b = 0,
            .tag = nl_vtag_nil
        };

        return false;
    }

    const value slice_start_v = args_it[1], slice_length_v = args_it[2];

    if (slice_start_v.tag != nl_vtag_int || slice_length_v.tag != nl_vtag_int) {
        c->stack_bp[0] = (value) {
            .b = 0,
            .tag = nl_vtag_nil
        };

        return true;
    }

    const int32_t slice_start = slice_start_v.n, slice_length = slice_length_v.n;

    if (slice_start < 0 || slice_start + slice_length > fmt_string->n) {
        c->stack_bp[0] = (value) {
            .b = 0,
            .tag = nl_vtag_nil
        };

        return true;
    }

    auto s_sliced = string_new(&fmt_string->data[slice_start], slice_length);

    c->stack_bp[0] = (value) {
        .n = ent_pool_add(&c->pool_s, &s_sliced).id,
        .tag = nl_vtag_str
    };

    return true;
}

[[nodiscard]]
bool nl_native_str_format(context* c, uint8_t argc) {
    const value* args_it = &c->stack_bp[2];
    const string* const fmt_string = ent_pool_get(&c->pool_s, (args_it->tag == nl_vtag_str) ? args_it->n : -1).p;

    if (!fmt_string) {
        c->stack_bp[0] = (value) {
            .b = 0,
            .tag = nl_vtag_nil
        };

        return false;
    }

    const auto fmt_string_len = fmt_string->n;

    // ? Pass fmt string.
    args_it++;
    argc--;

    char extra_buf[64] = {0};
    string result_s = string_dud();

    for (size_t str_pos = 0; str_pos < fmt_string_len; ) {
        char c1 = fmt_string->data[str_pos], c2 = fmt_string->data[str_pos];

        if (c1 == '\\' && c2 == '?') {
            string_append_raw(&result_s, "?", 1);
            str_pos += 2;
        } else if (c1 != '?') {
            string_append_raw(&result_s, &c1, 1);
            str_pos++;
        } else if (argc > 0) {
            // ? display the next argument on '?' symbol if there's a pending count of them...
            switch (args_it->tag) {
                case nl_vtag_nil:
                    string_append_raw(&result_s, "nil", 3);
                    break;
                case nl_vtag_bool:
                    if (args_it->b) {
                        string_append_raw(&result_s, "true", 4);
                    } else {
                        string_append_raw(&result_s, "false", 5);
                    }

                    break;
                case nl_vtag_int: {
                    const int32_t wc_1 = sprintf(extra_buf, "%d", args_it->n);

                    if (wc_1 > 0) {
                        string_append_raw(&result_s, extra_buf, wc_1);
                        memset(extra_buf, '\0', 64);
                    }
                } break;
                case nl_vtag_num: {
                    const int32_t wc_2 = sprintf(extra_buf, "%f", args_it->f);

                    if (wc_2 > 0) {
                        string_append_raw(&result_s, extra_buf, wc_2);
                        memset(extra_buf, '\0', 64);
                    }
                } break;
                case nl_vtag_str: {
                    const string* const s_ref = ent_pool_get_unchecked(&c->pool_s, args_it->n).p;

                    string_append_raw(&result_s, s_ref->data, s_ref->n);
                } break;
                case nl_vtag_obj: {
                    const int32_t wc_3 = sprintf(extra_buf, "object(%d)", args_it->n);

                    if (wc_3 > 0) {
                        string_append_raw(&result_s, extra_buf, wc_3);
                        memset(extra_buf, '\0', 64);
                    }
                } break;
                case nl_vtag_closure: {
                    const int32_t wc_4 = sprintf(extra_buf, "closure(%d)", args_it->n);

                    if (wc_4 > 0) {
                        string_append_raw(&result_s, extra_buf, wc_4);
                        memset(extra_buf, '\0', 64);
                    }
                } break;
                default: break;
            }

            args_it++;
            argc--;
            str_pos++;
        }
    }

    c->stack_bp[0] = (value) {
        .n = ent_pool_add(&c->pool_s, &result_s).id,
        .tag = nl_vtag_str
    };

    return true;
}

[[nodiscard]]
bool nl_native_str_trim(context* c, uint8_t argc) {
    const value* arg_it = &c->stack_bp[2];
    const int32_t s_id = (arg_it->tag == nl_vtag_str) ? arg_it->n : -1;
    string* s_arg = ent_pool_get_mut(&c->pool_s, s_id).p;

    if (!s_arg) {
        c->stack_bp[0] = (value) { .b = 0, .tag = nl_vtag_nil };

        return false;
    }

    char* const end_it = s_arg->data + s_arg->n;
    char* trailing_it = (s_arg->n > 0) ? end_it - 1 : end_it;
    char* leading_it = s_arg->data;

    for (; leading_it < end_it; leading_it++) {
        switch (*leading_it) {
            case ' ':
            case '\t':
            case '\v':
            case '\r':
            case '\n': break;
            default: goto end_leading_ws_skip;
        }
    }

end_leading_ws_skip:

    for (; trailing_it >= leading_it; trailing_it--) {
        switch (*trailing_it) {
            case ' ':
            case '\t':
            case '\v':
            case '\r':
            case '\n': break;
            default: goto end_trailing_ws_skip;
        }
    }

end_trailing_ws_skip:

    if (leading_it < end_it) {        
        const size_t s_trimmed_length = trailing_it - leading_it + 1;

        memcpy(s_arg->data, leading_it, s_trimmed_length);
        s_arg->n = s_trimmed_length;
    }

    c->stack_bp[0] = (value) {
        .n = s_id,
        .tag = nl_vtag_str
    };

    return true;
}
