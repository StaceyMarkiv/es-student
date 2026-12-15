add_library(st7789_bus STATIC src/st7789-bus.c)
target_link_libraries(st7789_bus PUBLIC pif)
target_include_directories(st7789_bus PUBLIC include)

add_library(st7789 STATIC src/st7789-driver.c)
target_link_libraries(st7789 PUBLIC st7789_bus mif)
target_include_directories(st7789 PUBLIC include)