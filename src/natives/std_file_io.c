#include <unistd.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>
#include "natives/std_file_io.h"
#include "runtime/types/table.h"
#include "runtime/vm/context.h"


static const int32_t nl_default_file_open_flags = O_CREAT | O_RDWR;

[[nodiscard]]
bool nl_native_fio_file_open(context* c, uint8_t argc) {
    const value* const args = &c->stack_bp[2];

    if (args->tag != nl_vtag_str) {
        c->stack_bp[0] = (value) {
            .b = 0,
            .tag = nl_vtag_nil
        };

        return true;
    }

    const string* const path_string = ent_pool_get(&c->pool_s, (args->tag == nl_vtag_str) ? args->n : -1).p;
    const auto path_buf_size = path_string->n + 1;
    const int32_t fd_flags = (args[1].tag == nl_vtag_int) ? args[1].n | O_CREAT : nl_default_file_open_flags;

    NL_ALLOC_N(path_buf_size, char, path_buf, __FILE__, __LINE__)
    memcpy(path_buf, path_string->data, path_string->n);
    path_buf[path_buf_size - 1] = '\0';

    auto temp_fd = open(path_buf, fd_flags);
    free(path_buf);

    if (temp_fd == -1) {
        c->stack_bp[0] = (value) {
            .b = 0,
            .tag = nl_vtag_nil
        };

        return true;
    }

    // ! File object field values are just value triplets: int(fd) and string(path) and int(rw_flags).
    NL_ALLOC_N(3, value, file_object_fvals, __FILE__, __LINE__)

    file_object_fvals[nl_file_fd_offset] = (value) {
        .n = temp_fd,
        .tag = nl_vtag_int
    };
    file_object_fvals[nl_file_path_offset] = *args;
    file_object_fvals[nl_file_flags_offset] = (value) {
        .n = fd_flags,
        .tag = nl_vtag_int
    };

    const auto file_object_id = ent_pool_add(&c->pool_o, &(metatable) {
        .pvals = nullptr,
        .ivals = file_object_fvals,
        .shape_id = 0,
        .proto_obj_id = c->builtin_proto_ids[nl_builtin_id_file],
        .prop_cap = 0,
        .prop_n = 0,
        .item_cap = 2,
        .item_n = 2
    }).id;

    c->stack_bp[0] = (value) {
        .n = file_object_id,
        .tag = nl_vtag_obj
    };

    return true;
}

[[nodiscard]]
bool nl_native_file_get_path(context* c, uint8_t argc) {
    const value* const args = &c->stack_bp[0];
    const metatable* const file_object = ent_pool_get(&c->pool_o, (args->tag == nl_vtag_obj) ? args->n : -1).p;

    if (!file_object) {
        c->stack_bp[0] = (value) {
            .b = 0,
            .tag = nl_vtag_nil
        };

        return false;
    } else {
        c->stack_bp[0] = file_object->ivals[nl_file_path_offset];

        return true;
    }
}

[[nodiscard]]
bool nl_native_file_get_flag(context* c, uint8_t argc) {
    const value* const self_v = &c->stack_bp[0];
    const value* const args = &c->stack_bp[2];

    if (args->tag != nl_vtag_int) {
        c->stack_bp[0] = (value) {
            .b = 0,
            .tag = nl_vtag_nil
        };

        return true;
    }

    const metatable* const file_object = ent_pool_get(&c->pool_o, (self_v->tag == nl_vtag_obj) ? self_v->n : -1).p;

    if (!file_object) {
        c->stack_bp[0] = (value) {
            .b = 0,
            .tag = nl_vtag_nil
        };

        return false;
    }

    const int32_t file_flag_bits = file_object->ivals[nl_file_flags_offset].n, file_flag_bitmask = args->n;

    c->stack_bp[0] = (value) {
        .n = (file_flag_bits & file_flag_bitmask) != 0,
        .tag = nl_vtag_bool
    };

    return true;
}

// [[nodiscard]]
// bool nl_native_file_set_flag(context* c, uint8_t argc);

[[nodiscard]]
bool nl_native_file_write(context* c, uint8_t argc) {
    const value* const self_v = &c->stack_bp[0];
    const value* const args = &c->stack_bp[2];
    const value arg_buf = args[0], arg_n = args[1];

    if ((arg_buf.tag != nl_vtag_obj && arg_buf.tag != nl_vtag_str) || arg_n.tag != nl_vtag_int) {
        c->stack_bp[0] = (value) {
            .b = 0,
            .tag = nl_vtag_nil
        };

        return true;
    }

    const metatable* const file_object = ent_pool_get(&c->pool_o, (self_v->tag == nl_vtag_obj) ? self_v->n : -1).p;
    const auto internal_fd = file_object->ivals[nl_file_fd_offset].n;
    ssize_t write_count = 0;

    if (arg_buf.tag == nl_vtag_str) {
        const string* const str_buffer = ent_pool_get_unchecked(&c->pool_s, arg_buf.n).p;

        write_count = write(internal_fd, str_buffer->data, arg_n.n);
    } else if (arg_buf.tag == nl_vtag_obj) {
        const metatable* const buffer_object = ent_pool_get_unchecked(&c->pool_o, arg_buf.n).p;

        for (uint32_t value_octet_pos = 0; value_octet_pos < arg_n.n; value_octet_pos++) {
            const uint8_t next_octet = buffer_object->ivals[value_octet_pos].n & 0xff;
            const auto temp_write_count = write(internal_fd, &next_octet, 1);

            if (temp_write_count >= 0) {
                write_count++;
            } else {
                write_count = -1;

                break;
            }
        }
    }

    c->stack_bp[0] = (value) {
        .n = write_count,
        .tag = nl_vtag_int
    };

    return true;
}

[[nodiscard]]
bool nl_native_file_read(context* c, uint8_t argc) {
    const value* const self_v = &c->stack_bp[0];
    const value* const args = &c->stack_bp[2];
    const value arg_buf = args[0], arg_n = args[1];

    if (arg_buf.tag != nl_vtag_obj || arg_n.tag != nl_vtag_int) {
        c->stack_bp[0] = (value) {
            .b = 0,
            .tag = nl_vtag_nil
        };

        return true;
    }

    const metatable* const file_object = ent_pool_get(&c->pool_o, (self_v->tag == nl_vtag_obj) ? self_v->n : -1).p;

    if (!file_object) {
        c->stack_bp[0] = (value) {
            .b = 0,
            .tag = nl_vtag_nil
        };

        return false;
    }

    metatable* const buffer_object = ent_pool_get_mut_unchecked(&c->pool_o, arg_buf.n).p;
    const auto internal_fd = file_object->ivals[nl_file_fd_offset].n;

    if (arg_n.n < 0 || arg_n.n >= buffer_object->item_n) {
        c->stack_bp[0] = (value) {
            .b = 0,
            .tag = nl_vtag_nil
        };

        return true;
    }

    ssize_t read_count = 0;
    uint8_t temp = 0;

    for (uint16_t read_slot_pos = 0; read_slot_pos < arg_n.n; read_slot_pos++) {
        const auto temp_read_count = read(internal_fd, &temp, 1);

        if (temp_read_count >= 0) {
            read_count++;
        } else {
            read_count = -1;

            break;
        }

        const auto buffer_next_pos = buffer_object->item_n;
        const auto buffer_cap = buffer_object->item_cap;
        const auto buffer_new_cap = buffer_object->item_cap * 2;

        if (buffer_next_pos >= buffer_cap) {
            auto new_octet_items_buf = realloc(buffer_object->ivals, sizeof(value) * buffer_new_cap);

            if (!new_octet_items_buf) {
                NL_PANIC("Could not reallocate items buffer of passed object in native_file_read, possibly from invalid size?", __FILE__, __LINE__)
            }

            buffer_object->ivals = new_octet_items_buf;
            buffer_object->item_cap = buffer_new_cap;
        }

        buffer_object->ivals[buffer_next_pos] = (value) {
            .n = temp,
            .tag = nl_vtag_int
        };
        buffer_object->item_n++;
    }

    c->stack_bp[0] = (value) {
        .n = read_count,
        .tag = nl_vtag_int
    };

    return true;
}

[[nodiscard]]
bool nl_native_file_timestamp(context* c, uint8_t argc) {
    const value* const self_v = &c->stack_bp[0];
    const metatable* const file_object = ent_pool_get(&c->pool_o, (self_v->tag == nl_vtag_obj) ? self_v->n : -1).p;

    if (!file_object) {
        c->stack_bp[0] = (value) {
            .b = 0,
            .tag = nl_vtag_nil
        };

        return false;
    }

    const int32_t internal_fd = file_object->ivals[nl_file_fd_offset].n;
    struct stat fd_info = {0};

    if (fstat(internal_fd, &fd_info) != 0) {
        c->stack_bp[0] = (value) {
            .b = 0,
            .tag = nl_vtag_nil
        };

        return true;
    }

    c->stack_bp[0] = (value) {
        .f = (float) fd_info.st_atimespec.tv_sec + (float) fd_info.st_atimespec.tv_nsec / 1000000000.0f,
        .tag = nl_vtag_num
    };

    return true;
}

[[nodiscard]]
bool nl_native_file_close(context* c, uint8_t argc) {
    const value* const self_v = &c->stack_bp[0];
    const metatable* const file_object = ent_pool_get(&c->pool_o, (self_v->tag == nl_vtag_obj) ? self_v->n : -1).p;

    if (!file_object) {
        c->stack_bp[0] = (value) {
            .b = 0,
            .tag = nl_vtag_nil
        };

        return false;
    }

    const int32_t internal_fd = file_object->ivals[nl_file_fd_offset].n;

    // ! IMPORTANT: Check against freed tombstone FD to avoid 'double-frees' of resource.
    if (internal_fd != -1) {
        close(internal_fd);
        file_object->ivals[nl_file_fd_offset].n = -1;
    }

    return true;
}
