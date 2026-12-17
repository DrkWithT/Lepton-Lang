cmake_minimum_required(VERSION 3.31)

project(neulang)

add_library(neu_impl)
target_include_directories(neu_impl PUBLIC "${NEU_INCLUDES}")
target_sources(neu_impl PRIVATE
    "${NEU_SRCS}/common/strs.c"
    "${NEU_SRCS}/common/dynbuf.c"
    "${NEU_SRCS}/frontend/token.c"
    "${NEU_SRCS}/frontend/lexer.c"
    "${NEU_SRCS}/frontend/ast.c"
    "${NEU_SRCS}/frontend/parser.c"
    "${NEU_SRCS}/compile/bcc.c"
    "${NEU_SRCS}/runtime/objects/pool.c"
    "${NEU_SRCS}/runtime/types/table.c"
    "${NEU_SRCS}/runtime/types/closures.c"
    "${NEU_SRCS}/runtime/objects/shape_manager.c"
    "${NEU_SRCS}/runtime/code/bytecode.c"
    "${NEU_SRCS}/runtime/gc/gc.c"
    "${NEU_SRCS}/runtime/vm/context.c"
    "${NEU_SRCS}/runtime/vm/dispatcher.c"
    "${NEU_SRCS}/natives/std_misc.c"
    "${NEU_SRCS}/natives/std_fmt.c"
    "${NEU_SRCS}/natives/std_file_io.c"
    "${NEU_SRCS}/driver/driver.c"
)
if (DEFINED NEU_ENABLE_ASSERTS)
    target_compile_definitions(neu_impl PRIVATE "NEU_ENABLE_ASSERTS")
endif ()

add_executable(neu "${NEU_SRCS}/main.c")
target_include_directories(neu PRIVATE "${NEU_INCLUDES}")
target_link_libraries(neu PRIVATE neu_impl m)
target_compile_options(neu PRIVATE "-Wshadow" "-Wsign-conversion")

if (DEFINED NEU_SANITIZER_OPTS)
    target_link_options(neu PRIVATE "-fsanitize=address")
endif ()
