# Снимает тег и хеш и пишет generated/fw_version.h.
#
# GitVersion.cmake подключает этот файл через include(WriteFirmwareVersion)
# и при конфигурации вызывает write_firmware_version(). Перед каждой сборкой тот же файл
# запускается ещё раз отдельным процессом (cmake -P): у сборки нет функций,
# определённых при конфигурации. В режиме -P тело ниже вызывает ту же функцию.
#
# Git вызывается в SOURCE_DIR, поэтому worktree, новый тег и грязное дерево
# видны без подписки на служебные файлы: ссылки worktree лежат не там, где
# файл HEAD, а loose-тег появляется файлом, которого на прошлой конфигурации
# ещё не было.
#
# В образ попадает релизный тег вида <пакет>-<мажор>.<минор>.<патч>.
# Если на коммите теги нескольких пакетов, выбор задаёт FW_PRODUCT - иначе
# это был бы чужой пакет. Прочие теги используются, только когда релизного
# нет и такой тег ровно один. Грязное дерево дописывает к тегу -dirty;
# хеш при этом остаётся префиксом HEAD, чтобы образ всё ещё указывал коммит.

# Поле tag в fw_info_t - 32 байта вместе с завершающим нулём.
set(_fw_tag_capacity 31)
# Поле commit - 16 байт. Берём фиксированные 12 символов полного хеша:
# git rev-parse --short удлиняет запись сам, когда префикс перестаёт быть
# уникальным, и две сборки одного коммита разошлись бы.
set(_fw_hash_length 12)

function(_fw_git out_var)
    execute_process(
            COMMAND "${GIT_EXECUTABLE}" ${ARGN}
            WORKING_DIRECTORY "${SOURCE_DIR}"
            OUTPUT_VARIABLE _out
            ERROR_VARIABLE _err
            RESULT_VARIABLE _rc
            OUTPUT_STRIP_TRAILING_WHITESPACE
    )
    set(${out_var} "${_out}" PARENT_SCOPE)
    set(_fw_git_rc "${_rc}" PARENT_SCOPE)
    set(_fw_git_err "${_err}" PARENT_SCOPE)
endfunction()

# Сравнивает a и b как номера версии. Результат TRUE, если a новее.
function(_fw_version_greater a_maj a_min a_pat b_maj b_min b_pat out)
    set(_greater FALSE)
    if (a_maj GREATER b_maj)
        set(_greater TRUE)
    elseif (a_maj EQUAL b_maj AND a_min GREATER b_min)
        set(_greater TRUE)
    elseif (a_maj EQUAL b_maj AND a_min EQUAL b_min AND a_pat GREATER b_pat)
        set(_greater TRUE)
    endif ()
    set(${out} "${_greater}" PARENT_SCOPE)
endfunction()

# Ведущие нули нельзя оставлять: для CMake 08 - не число, а битый восьмеричный.
function(_fw_decimal out value)
    string(REGEX REPLACE "^0+" "" value "${value}")
    if (value STREQUAL "")
        set(value 0)
    endif ()
    set(${out} "${value}" PARENT_SCOPE)
endfunction()

function(_fw_parse_release name out_ok)
    set(${out_ok} FALSE PARENT_SCOPE)
    if (NOT name MATCHES "^([A-Za-z][A-Za-z0-9._-]*)-([0-9]+)\\.([0-9]+)\\.([0-9]+)$")
        return()
    endif ()
    set(_pkg "${CMAKE_MATCH_1}")
    _fw_decimal(_maj "${CMAKE_MATCH_2}")
    _fw_decimal(_min "${CMAKE_MATCH_3}")
    _fw_decimal(_pat "${CMAKE_MATCH_4}")
    set(_fw_pkg "${_pkg}" PARENT_SCOPE)
    set(_fw_maj "${_maj}" PARENT_SCOPE)
    set(_fw_min "${_min}" PARENT_SCOPE)
    set(_fw_pat "${_pat}" PARENT_SCOPE)
    set(${out_ok} TRUE PARENT_SCOPE)
endfunction()

# Выбирает тег коммита. Пустая строка означает «релизного имени нет».
function(_fw_select_tag out_tag)
    _fw_git(_listed for-each-ref --points-at=HEAD --format=%(refname:short) refs/tags)
    if (NOT _fw_git_rc EQUAL 0)
        message(WARNING "GitVersion: не удалось прочитать теги (${_fw_git_err})")
        set(${out_tag} "" PARENT_SCOPE)
        return()
    endif ()

    set(_release "")
    set(_other "")
    if (NOT _listed STREQUAL "")
        string(REPLACE "\n" ";" _names "${_listed}")
        foreach (_name IN LISTS _names)
            if (_name STREQUAL "")
                continue()
            endif ()
            _fw_parse_release("${_name}" _is_release)
            if (_is_release)
                list(APPEND _release "${_name}")
            elseif (_name MATCHES "^[A-Za-z0-9._+-]+$")
                list(APPEND _other "${_name}")
            else ()
                message(WARNING
                        "GitVersion: тег [${_name}] пропущен - в идентификатор прошивки он не помещается")
            endif ()
        endforeach ()
    endif ()

    set(_chosen "")
    set(_best_maj -1)
    set(_best_min -1)
    set(_best_pat -1)
    set(_packages "")

    foreach (_name IN LISTS _release)
        _fw_parse_release("${_name}" _is_release)
        list(APPEND _packages "${_fw_pkg}")
        if (FW_PRODUCT AND NOT _fw_pkg STREQUAL FW_PRODUCT)
            continue()
        endif ()
        _fw_version_greater("${_fw_maj}" "${_fw_min}" "${_fw_pat}"
                "${_best_maj}" "${_best_min}" "${_best_pat}" _newer)
        if (NOT _chosen OR _newer)
            set(_chosen "${_name}")
            set(_best_maj "${_fw_maj}")
            set(_best_min "${_fw_min}")
            set(_best_pat "${_fw_pat}")
        endif ()
    endforeach ()

    if (_packages)
        list(REMOVE_DUPLICATES _packages)
    endif ()
    list(LENGTH _packages _nprod)

    if (FW_PRODUCT)
        if (NOT _chosen AND _release)
            message(WARNING
                    "GitVersion: на коммите нет тега ${FW_PRODUCT}-x.y.z, в прошивку пойдёт untagged")
        endif ()
    elseif (_nprod GREATER 1)
        list(JOIN _packages ", " _pkg_list)
        message(WARNING
                "GitVersion: на коммите теги разных пакетов (${_pkg_list}). Задайте FW_PRODUCT, в прошивку пойдёт untagged")
        set(_chosen "")
    endif ()

    if (NOT _chosen AND NOT _release)
        list(LENGTH _other _nother)
        if (_nother EQUAL 1)
            list(GET _other 0 _chosen)
        elseif (_nother GREATER 1)
            list(JOIN _other ", " _other_list)
            message(WARNING
                    "GitVersion: на коммите несколько тегов без версии пакета (${_other_list}), в прошивку пойдёт untagged")
        endif ()
    endif ()

    set(${out_tag} "${_chosen}" PARENT_SCOPE)
endfunction()

function(_fw_query out_tag out_hash)
    set(_tag "unknown")
    set(_hash "unknown")

    if (NOT GIT_EXECUTABLE OR NOT EXISTS "${GIT_EXECUTABLE}")
        find_package(Git QUIET)
    endif ()
    if (NOT GIT_EXECUTABLE)
        message(WARNING "GitVersion: git не найден, версия сборки будет неизвестной")
        set(${out_tag} "${_tag}" PARENT_SCOPE)
        set(${out_hash} "${_hash}" PARENT_SCOPE)
        return()
    endif ()

    _fw_git(_git_dir rev-parse --absolute-git-dir)
    if (NOT _fw_git_rc EQUAL 0)
        message(WARNING "GitVersion: ${SOURCE_DIR} не репозиторий, версия сборки будет неизвестной")
        set(${out_tag} "${_tag}" PARENT_SCOPE)
        set(${out_hash} "${_hash}" PARENT_SCOPE)
        return()
    endif ()

    _fw_select_tag(_tag)
    if (_tag STREQUAL "")
        set(_tag "untagged")
    endif ()

    _fw_git(_full rev-parse HEAD)
    # {12,} в MATCHES нельзя: движок регулярных выражений CMake его не понимает.
    string(LENGTH "${_full}" _full_len)
    if (_fw_git_rc EQUAL 0 AND _full MATCHES "^[0-9a-fA-F]+$" AND NOT _full_len LESS _fw_hash_length)
        string(SUBSTRING "${_full}" 0 ${_fw_hash_length} _hash)
        string(TOLOWER "${_hash}" _hash)
    else ()
        message(WARNING "GitVersion: не удалось прочитать хеш HEAD, в прошивку пойдёт unknown")
        set(_hash "unknown")
    endif ()

    _fw_git(_dirty status --porcelain --untracked-files=no)
    if (NOT _fw_git_rc EQUAL 0)
        message(WARNING "GitVersion: не удалось проверить чистоту дерева (${_fw_git_err})")
    elseif (NOT _dirty STREQUAL "")
        set(_suffix "-dirty")
        string(LENGTH "${_suffix}" _suffix_len)
        math(EXPR _max_len "${_fw_tag_capacity} - ${_suffix_len}")
        string(LENGTH "${_tag}" _tag_len)
        if (_tag_len GREATER _max_len)
            string(SUBSTRING "${_tag}" 0 ${_max_len} _tag)
            message(WARNING "GitVersion: тег длиннее ${_max_len} символов, в прошивку попадёт [${_tag}${_suffix}]")
        endif ()
        set(_tag "${_tag}${_suffix}")
    else ()
        string(LENGTH "${_tag}" _tag_len)
        if (_tag_len GREATER _fw_tag_capacity)
            string(SUBSTRING "${_tag}" 0 ${_fw_tag_capacity} _tag)
            message(WARNING "GitVersion: тег длиннее ${_fw_tag_capacity} символов, в прошивку попадёт [${_tag}]")
        endif ()
    endif ()

    set(${out_tag} "${_tag}" PARENT_SCOPE)
    set(${out_hash} "${_hash}" PARENT_SCOPE)
endfunction()

# Пишет generated/fw_version.h. SOURCE_DIR и OUT_FILE задаёт вызывающий:
# GitVersion.cmake при конфигурации, аргументы -D при запуске cmake -P.
function(write_firmware_version)
    if (NOT DEFINED SOURCE_DIR OR NOT DEFINED OUT_FILE)
        message(FATAL_ERROR "GitVersion: нужны SOURCE_DIR и OUT_FILE")
    endif ()

    _fw_query(_fw_tag _fw_hash)

    set(_fw_header "#define FW_GIT_TAG \"${_fw_tag}\"\n#define FW_GIT_HASH \"${_fw_hash}\"\n")
    set(_fw_changed TRUE)
    if (EXISTS "${OUT_FILE}")
        file(READ "${OUT_FILE}" _fw_current)
        if (_fw_current STREQUAL _fw_header)
            set(_fw_changed FALSE)
        endif ()
    endif ()

    if (_fw_changed)
        get_filename_component(_fw_dir "${OUT_FILE}" DIRECTORY)
        file(MAKE_DIRECTORY "${_fw_dir}")
        file(WRITE "${OUT_FILE}" "${_fw_header}")
    endif ()

    if (FW_VERSION_REPORT OR _fw_changed)
        message(STATUS "Firmware version: tag=[${_fw_tag}] hash=[${_fw_hash}]")
    endif ()
endfunction()

if (CMAKE_SCRIPT_MODE_FILE)
    write_firmware_version()
endif ()
