add_library(stdio-text-protocol-old STATIC
    src/stdio-text-protocol-old.c
)

target_include_directories(stdio-text-protocol-old PUBLIC
    include
)

target_link_libraries(stdio-text-protocol-old PRIVATE
    pico_stdlib
    pico_unique_id
)