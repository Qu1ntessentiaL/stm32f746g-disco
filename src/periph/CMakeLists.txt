add_library(periph OBJECT ${CMAKE_CURRENT_LIST_DIR}/gpio.c)
target_include_directories(periph PUBLIC ${CMAKE_CURRENT_LIST_DIR})
target_link_libraries(periph PUBLIC hal)
