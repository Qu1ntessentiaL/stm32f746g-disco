# Идентификация сборки: тег и короткий хеш коммита.
#
# У версии два независимых потребителя, и определения FW_GIT_TAG / FW_GIT_HASH
# нельзя вешать на цели: через wsh-shell и logger они протекли бы во все файлы
# с журналом, и каждый коммит пересобирал бы полпроекта.
#   - third_party/wsh-shell/src/wsh_shell.c печатает их в приветствии консоли;
#   - src/platform/fw_info.c зашивает их в секцию .fw_info, чтобы версию можно
#     было прочитать прямо из образа, не запуская прошивку.
#
# Оба файла получают заголовок через -include, а не через общий INTERFACE.
# Заголовок переписывается перед сборкой и только если строка версии
# изменилась, поэтому без нового коммита, тега или правки дерева эти два
# файла не пересобираются. Снимать версию при конфигурации нельзя: после
# коммита в ней оставался бы прежний хеш, пока cmake не запустят руками,
# а новый тег и грязное дерево конфигурация не видит вовсе.

# Готовит цель fw_version, которая обновляет заголовок с FW_GIT_TAG и FW_GIT_HASH.
#
# Вызывать из корневого CMakeLists.txt до настройки сторонних библиотек.
# На саму цель подписывать потребителя не нужно - только
# apply_firmware_version_to_sources().
#
# Каталог фиксируется при подключении файла. Внутри функции
# CMAKE_CURRENT_LIST_DIR - это уже каталог вызывающего CMakeLists.txt.
set(_FW_VERSION_CMAKE_DIR "${CMAKE_CURRENT_LIST_DIR}")

# Имя модуля, а не cmake -P: иначе файл не входит в модель проекта и в CLion
# выглядит неиспользуемым. При подключении заголовок ещё не пишется — это
# делает write_firmware_version(), а перед сборкой тот же файл запускается
# отдельным процессом.
include(WriteFirmwareVersion)

function(add_firmware_version_target)
    set(_header "${CMAKE_BINARY_DIR}/generated/fw_version.h")
    set(FW_VERSION_HEADER "${_header}" PARENT_SCOPE)

    set(_product "")
    if (DEFINED FW_PRODUCT)
        set(_product "${FW_PRODUCT}")
    endif ()

    find_package(Git QUIET)
    set(_git "")
    if (GIT_FOUND)
        set(_git "${GIT_EXECUTABLE}")
    endif ()

    set(_script "${_FW_VERSION_CMAKE_DIR}/WriteFirmwareVersion.cmake")
    set(_write_args
            -DSOURCE_DIR=${CMAKE_SOURCE_DIR}
            -DOUT_FILE=${_header}
            -DFW_PRODUCT=${_product}
            -DGIT_EXECUTABLE=${_git}
    )

    set(SOURCE_DIR "${CMAKE_SOURCE_DIR}")
    set(OUT_FILE "${_header}")
    set(GIT_EXECUTABLE "${_git}")
    set(FW_VERSION_REPORT ON)
    write_firmware_version()

    # ALL: проверка выполняется при любой сборке, а не только когда кто-то
    # явно заказал цель. BYPRODUCTS с restat у Ninja не пересобирает
    # потребителей, если файл не перезаписан.
    add_custom_target(fw_version ALL
            COMMAND ${CMAKE_COMMAND} ${_write_args} -P ${_script}
            BYPRODUCTS ${_header}
            COMMENT "Firmware version"
            VERBATIM
    )
endfunction()

# Подключает заголовок версии только к перечисленным исходникам цели.
# Вызывать из того же каталожного scope, в котором эти файлы входят в цель:
# свойство SOURCE действует в пределах директории.
function(apply_firmware_version_to_sources target)
    if (NOT TARGET fw_version)
        message(FATAL_ERROR "GitVersion: сначала вызовите add_firmware_version_target()")
    endif ()
    if (NOT ARGN)
        message(FATAL_ERROR "GitVersion: не указаны исходники для ${target}")
    endif ()

    add_dependencies(${target} fw_version)

    foreach (_src IN LISTS ARGN)
        set_property(SOURCE "${_src}"
                APPEND PROPERTY COMPILE_OPTIONS
                "-include" "${FW_VERSION_HEADER}")
        set_property(SOURCE "${_src}"
                APPEND PROPERTY OBJECT_DEPENDS
                "${FW_VERSION_HEADER}")
    endforeach ()
endfunction()
