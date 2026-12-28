add_library(settings OBJECT ${CMAKE_CURRENT_LIST_DIR}/settings.c)
target_include_directories(settings PUBLIC ${CMAKE_CURRENT_LIST_DIR})
target_link_libraries(settings PUBLIC mem_layout)
