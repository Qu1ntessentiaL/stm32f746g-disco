# Рекурсивно находим все .c файлы в папке eez-ui и её подкаталогах
file(GLOB_RECURSE SOURCES
        ${CMAKE_CURRENT_LIST_DIR}/*.c
)

# Исключаем указанные файлы
set(EXCLUDE_FILES
        # ${CMAKE_CURRENT_LIST_DIR}/example.c
)

foreach (file ${EXCLUDE_FILES})
    list(REMOVE_ITEM SOURCES ${file})
endforeach ()

# Добавляем найденные исходники в target_sources
target_sources(${CMAKE_PROJECT_NAME} PUBLIC ${SOURCES})

# Путь к папке Src
set(SRC_DIR ${CMAKE_CURRENT_LIST_DIR}/src/ui)

# Рекурсивно находим все директории в папке Src и её подкаталогах
file(GLOB_RECURSE ALL_DIRS LIST_DIRECTORIES TRUE ${SRC_DIR}/*)

# Добавляем только директории
set(INCLUDE_DIRS "")
foreach(item ${ALL_DIRS})
    # Получаем директорию файла
    get_filename_component(dir_path "${item}" DIRECTORY)

    # Добавляем директорию, если её ещё нет в списке
    list(FIND INCLUDE_DIRS "${dir_path}" found)
    if(found EQUAL -1)
        list(APPEND INCLUDE_DIRS "${dir_path}")
    endif()
endforeach()

# Добавляем папки в target_include_directories
target_include_directories(${CMAKE_PROJECT_NAME} PUBLIC
        ${INCLUDE_DIRS}
)
