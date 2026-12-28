add_library(eez_ui OBJECT
        ${CMAKE_CURRENT_LIST_DIR}/src/ui/ui.c
        ${CMAKE_CURRENT_LIST_DIR}/src/ui/screens.c
        ${CMAKE_CURRENT_LIST_DIR}/src/ui/images.c
        ${CMAKE_CURRENT_LIST_DIR}/src/ui/styles.c
)
target_include_directories(eez_ui PUBLIC ${CMAKE_CURRENT_LIST_DIR}/src/ui)
target_link_libraries(eez_ui PUBLIC lvgl)
