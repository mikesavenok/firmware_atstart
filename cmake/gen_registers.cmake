# =============================================================================
# gen_registers.cmake — автогенерация раздела «Карта регистров Modbus»
#                       в doc/REGISTERS.md по X-спискам modbus_map.h.
#
# Только CMake, без Python и внешних утилит:
#   cmake -DMODBUS_MAP_H=<...> [-DMODBUS_TABLE_H=<...>] [-DMODBUS_MAP_C=<...>]
#         -DREGISTERS_MD=<...> -P cmake/gen_registers.cmake
#
# Что делает скрипт:
#   1) находит в modbus_map.h блоки «#define MODBUS_..._LIST(X) ...» и разбирает
#      строки X(тип, имя, "описание");
#   2) считает адреса так же, как их считает компилятор: в регистровом сегменте
#      сначала идёт весь блок REAL (4 байта на переменную), затем блок INT
#      (структура S_Modbus...Fields = real_regs -> int_regs);
#   3) печатает карту в консоль и заменяет текст между маркерами в REGISTERS.md.
#
# Любая ошибка разбора — FATAL_ERROR: сборка останавливается, doc не портится.
# =============================================================================
cmake_minimum_required(VERSION 3.22)

# Параметры приходят через -D (в script-режиме это обычные переменные) — здесь
# только умолчания, чтобы скрипт не падал от неопределённых имён.
if(NOT DEFINED MODBUS_MAP_H)
    set(MODBUS_MAP_H "")
endif()
if(NOT DEFINED MODBUS_TABLE_H)
    set(MODBUS_TABLE_H "")
endif()
if(NOT DEFINED MODBUS_MAP_C)
    set(MODBUS_MAP_C "")
endif()
if(NOT DEFINED REGISTERS_MD)
    set(REGISTERS_MD "")
endif()

if(NOT EXISTS "${MODBUS_MAP_H}")
    message(FATAL_ERROR "gen_registers: не найден modbus_map.h (MODBUS_MAP_H='${MODBUS_MAP_H}')")
endif()
if(NOT EXISTS "${REGISTERS_MD}")
    message(FATAL_ERROR "gen_registers: не найден REGISTERS.md (REGISTERS_MD='${REGISTERS_MD}')")
endif()

set(MARKER_BEGIN "<!-- AUTO-GENERATED BEGIN: cmake/gen_registers.cmake -->")
set(MARKER_END   "<!-- AUTO-GENERATED END -->")

# =============================================================================
# Вспомогательные функции
# =============================================================================

# Строки файла. В script-режиме список — это строка с «;», поэтому описания в
# X-списках не должны содержать «;» (в текущем modbus_map.h их нет).
function(gen_read_lines path out_var)
    file(READ "${path}" content)
    string(REPLACE "\r" "" content "${content}")
    string(REPLACE "\n" ";" content "${content}")
    set(${out_var} "${content}" PARENT_SCOPE)
endfunction()

# Текст блока «#define <list_name>(X) ...» вместе со всеми продолжениями строки.
function(gen_extract_block list_name lines out_var)
    set(in_block FALSE)
    set(block "")

    foreach(line IN LISTS lines)
        if(in_block)
            string(APPEND block "\n${line}")
            # Список кончился на строке без обратного слэша в конце
            string(REGEX MATCH "\\\\$" continued "${line}")
            if(NOT continued)
                set(in_block FALSE)
            endif()
            continue()
        endif()

        if(line MATCHES "^#[ \t]*define[ \t]+${list_name}\\(X\\)")
            set(in_block TRUE)
            set(block "${line}")
        endif()
    endforeach()

    if(block STREQUAL "")
        message(FATAL_ERROR "gen_registers: в modbus_map.h не найден список ${list_name}")
    endif()

    set(${out_var} "${block}" PARENT_SCOPE)
endfunction()

# Разбор строк X(тип, имя, "описание") на три параллельных списка.
function(gen_parse_list list_name block types_var names_var descs_var)
    set(types "")
    set(names "")
    set(descs "")

    string(REGEX MATCHALL
           "X\\([A-Za-z0-9_]+[ \t]*,[ \t]*[A-Za-z0-9_]+[ \t]*,[ \t]*\"[^\"]*\"\\)"
           entries "${block}")

    if(entries STREQUAL "")
        message(FATAL_ERROR "gen_registers: список ${list_name} не содержит ни одной строки X(тип, имя, \"описание\")")
    endif()

    foreach(entry IN LISTS entries)
        string(REGEX MATCH
               "X\\(([A-Za-z0-9_]+)[ \t]*,[ \t]*([A-Za-z0-9_]+)[ \t]*,[ \t]*\"([^\"]*)\"\\)"
               match "${entry}")
        list(APPEND types "${CMAKE_MATCH_1}")
        list(APPEND names "${CMAKE_MATCH_2}")
        list(APPEND descs "${CMAKE_MATCH_3}")
    endforeach()

    set(${types_var} "${types}" PARENT_SCOPE)
    set(${names_var} "${names}" PARENT_SCOPE)
    set(${descs_var} "${descs}" PARENT_SCOPE)
endfunction()

# Дополнить строку пробелами слева/справа до нужной ширины (для консольной таблицы).
function(gen_pad_left text width out_var)
    string(LENGTH "${text}" len)
    math(EXPR fill "${width} - ${len}")
    set(pad "")
    if(fill GREATER 0)
        string(REPEAT " " ${fill} pad)
    endif()
    set(${out_var} "${pad}${text}" PARENT_SCOPE)
endfunction()

function(gen_pad_right text width out_var)
    string(LENGTH "${text}" len)
    math(EXPR fill "${width} - ${len}")
    set(pad "")
    if(fill GREATER 0)
        string(REPEAT " " ${fill} pad)
    endif()
    set(${out_var} "${text}${pad}" PARENT_SCOPE)
endfunction()

# Тип из X-списка -> размер в байтах, число регистров Modbus, подпись для doc.
function(gen_type_info c_type out_bytes out_regs out_markdown)
    if(c_type STREQUAL "float")
        set(bytes 4)
        set(regs 2)
        set(markdown "REAL")
    elseif(c_type STREQUAL "uint8_t")
        set(bytes 1)
        set(regs 1)
        set(markdown "BOOL")
    elseif(c_type STREQUAL "int16_t")
        set(bytes 2)
        set(regs 1)
        set(markdown "INT16")
    elseif(c_type STREQUAL "uint16_t")
        set(bytes 2)
        set(regs 1)
        set(markdown "UINT16")
    else()
        message(FATAL_ERROR "gen_registers: неизвестный тип '${c_type}' в X-списке (ожидается float, int16_t, uint16_t, uint8_t)")
    endif()

    set(${out_bytes} ${bytes} PARENT_SCOPE)
    set(${out_regs} ${regs} PARENT_SCOPE)
    set(${out_markdown} "${markdown}" PARENT_SCOPE)
endfunction()

# Одна строка консольной карты:
#   addr=  0 (2 regs) | setpoint        | Уставка (задание)
# regs = 2 (REAL), 1 (INT/WORD), 0 (бит).
function(gen_print_line addr regs name desc)
    gen_pad_left("${addr}" 3 addr_text)

    if(regs EQUAL 2)
        set(size_text "(2 regs)")
    elseif(regs EQUAL 1)
        set(size_text "(1 reg )")
    else()
        set(size_text "(1 bit )")
    endif()

    gen_pad_right("${name}" 15 name_text)
    message("  addr=${addr_text} ${size_text} | ${name_text} | ${desc}")
endfunction()

# Значение «#define <name> <число>» из файла; если файла нет — значение по умолчанию.
function(gen_read_define path define_name default_value out_var)
    set(value ${default_value})

    if(EXISTS "${path}")
        gen_read_lines("${path}" lines)
        foreach(line IN LISTS lines)
            if(line MATCHES "^#[ \t]*define[ \t]+${define_name}[ \t]+([0-9]+)")
                set(value ${CMAKE_MATCH_1})
            endif()
        endforeach()
    endif()

    set(${out_var} ${value} PARENT_SCOPE)
endfunction()

# -----------------------------------------------------------------------------
# Регистровый сегмент: все REAL, затем все INT (как в структуре real_regs->int_regs).
#   out_var    — готовый markdown-раздел;
#   @FROM@/@TO@ в note заменяются на границы свободного запаса сегмента.
# -----------------------------------------------------------------------------
function(gen_register_section real_list int_list prefix heading max_regs console_label test_addr test_value note out_var)
    gen_extract_block(${real_list} "${MODBUS_MAP_LINES}" real_block)
    gen_parse_list(${real_list} "${real_block}" real_types real_names real_descs)
    gen_extract_block(${int_list} "${MODBUS_MAP_LINES}" int_block)
    gen_parse_list(${int_list} "${int_block}" int_types int_names int_descs)

    set(md "## ${heading}\n\n| Адрес | Поле в списке | В программе | Тип | Смысл |\n|---|---|---|---|---|\n")

    # Блок REAL: адрес = байтовое смещение / 2 (регистр = 2 байта)
    set(byte_offset 0)
    message("[${console_label} REAL]")
    foreach(c_type c_name c_desc IN ZIP_LISTS real_types real_names real_descs)
        gen_type_info("${c_type}" bytes regs type_md)
        math(EXPR addr "${byte_offset} / 2")
        math(EXPR last "${addr} + ${regs} - 1")

        if(regs EQUAL 2)
            set(addr_text "${addr}..${last}")
        else()
            set(addr_text "${addr}")
        endif()

        gen_print_line(${addr} ${regs} "${c_name}" "${c_desc}")
        string(APPEND md "| ${addr_text} | `${c_name}` | `${prefix}${c_name}` | ${type_md} | ${c_desc} |\n")

        math(EXPR byte_offset "${byte_offset} + ${bytes}")
    endforeach()

    # INT-блок начинается сразу за REAL: структура требует выравнивания по float
    math(EXPR real_rem "${byte_offset} % 4")
    if(NOT real_rem EQUAL 0)
        message(FATAL_ERROR "gen_registers: блок ${real_list} занимает ${byte_offset} байт (не кратен 4) — INT-блок не встанет без дырки")
    endif()

    math(EXPR addr "${byte_offset} / 2")
    message("[${console_label} INT]")
    foreach(c_type c_name c_desc IN ZIP_LISTS int_types int_names int_descs)
        gen_type_info("${c_type}" bytes regs type_md)
        math(EXPR last "${addr} + ${regs} - 1")

        if(regs EQUAL 2)
            set(addr_text "${addr}..${last}")
        else()
            set(addr_text "${addr}")
        endif()

        gen_print_line(${addr} ${regs} "${c_name}" "${c_desc}")
        string(APPEND md "| ${addr_text} | `${c_name}` | `${prefix}${c_name}` | ${type_md} | ${c_desc} |\n")

        math(EXPR addr "${addr} + ${bytes} / 2")
    endforeach()

    # Служебное тестовое число — в последнем регистре сегмента
    math(EXPR spare_to "${max_regs} - 1")
    if(test_value GREATER 0)
        string(APPEND md "| ${test_addr} | — | — | UINT16 | тестовое число ${test_value}, пишет `ModbusMap_Init()` |\n")
        math(EXPR spare_to "${test_addr} - 1")
    endif()

    if(addr LESS_EQUAL spare_to)
        string(REPLACE "@FROM@" "${addr}" note "${note}")
        string(REPLACE "@TO@" "${spare_to}" note "${note}")
        string(APPEND md "\n${note}\n")
    endif()

    set(${out_var} "${md}" PARENT_SCOPE)
endfunction()

# -----------------------------------------------------------------------------
# Битовый сегмент (coils / discrete_inputs): адрес = номер бита, 1 бит на запись.
# -----------------------------------------------------------------------------
function(gen_bit_section list_name prefix heading max_bits console_label note out_var)
    gen_extract_block(${list_name} "${MODBUS_MAP_LINES}" block)
    gen_parse_list(${list_name} "${block}" types names descs)

    set(md "## ${heading}\n\n| Адрес | Поле в списке | В программе | Смысл |\n|---|---|---|---|\n")

    set(addr 0)
    message("[${console_label}]")
    foreach(c_type c_name c_desc IN ZIP_LISTS types names descs)
        gen_type_info("${c_type}" bytes regs type_md)
        if(NOT c_type STREQUAL "uint8_t")
            message(FATAL_ERROR "gen_registers: в списке ${list_name} тип '${c_type}', а ожидается uint8_t (один бит)")
        endif()

        gen_print_line(${addr} 0 "${c_name}" "${c_desc}")
        string(APPEND md "| ${addr} | `${c_name}` | `${prefix}${c_name}` | ${c_desc} |\n")

        math(EXPR addr "${addr} + 1")
    endforeach()

    math(EXPR spare_to "${max_bits} - 1")
    if(addr LESS_EQUAL spare_to)
        string(REPLACE "@FROM@" "${addr}" note "${note}")
        string(REPLACE "@TO@" "${spare_to}" note "${note}")
        string(APPEND md "\n${note}\n")
    endif()

    set(${out_var} "${md}" PARENT_SCOPE)
endfunction()

# =============================================================================
# Основная часть: размеры сегментов, тест-значение, сборка markdown
# =============================================================================
gen_read_lines("${MODBUS_MAP_H}" MODBUS_MAP_LINES)

gen_read_define("${MODBUS_TABLE_H}" MODBUS_COILS_COUNT 0 coils_max)
gen_read_define("${MODBUS_TABLE_H}" MODBUS_DISCRETE_INPUTS_COUNT 0 discrete_max)
gen_read_define("${MODBUS_TABLE_H}" MODBUS_HOLDING_REGISTERS_COUNT 0 holding_max)
gen_read_define("${MODBUS_TABLE_H}" MODBUS_INPUT_REGISTERS_COUNT 0 input_max)

if(coils_max EQUAL 0 OR discrete_max EQUAL 0 OR holding_max EQUAL 0 OR input_max EQUAL 0)
    message(WARNING "gen_registers: размеры сегментов не прочитаны (MODBUS_TABLE_H='${MODBUS_TABLE_H}') — строки про запас сегмента не выводятся")
endif()

gen_read_define("${MODBUS_MAP_C}" MODBUS_MAP_TEST_VALUE 0 test_value)
math(EXPR test_addr "${holding_max} - 1")
if(test_value EQUAL 0)
    set(test_addr -1)
endif()

message("")
message("=== КАРТА РЕГИСТРОВ MODBUS ===")

gen_bit_section(MODBUS_COIL_LIST "in_"
                "coils — битовые команды от SCADA (FC01/05/0F)" ${coils_max} "FC01 Coils"
                "Команды — **уровни**, а не импульсы: сбрасывает их SCADA или сам алгоритм,\nкогда команда отработана. Адреса @FROM@..@TO@ — запас сегмента (в структуре их нет,\n`memcpy` копирует только занятые поля)."
                coils_md)

gen_bit_section(MODBUS_CONTACT_LIST "out_"
                "discrete_inputs — битовые статусы (FC02)" ${discrete_max} "FC02 Discrete Inputs"
                "Адреса @FROM@..@TO@ — запас сегмента."
                contacts_md)

gen_register_section(MODBUS_HOLDING_REAL_LIST MODBUS_HOLDING_INT_LIST "in_"
                     "holding_registers — уставки от SCADA (FC03/06/10)" ${holding_max} "FC03 Holding"
                     ${test_addr} ${test_value}
                     "Адреса @FROM@..@TO@ — запас сегмента. Тест-значение лежит в последнем регистре\nнамеренно: список переменных растёт от 0, и служебное число не мешает."
                     holding_md)

gen_register_section(MODBUS_INPUT_REAL_LIST MODBUS_INPUT_INT_LIST "out_"
                     "input_registers — результаты алгоритма (FC04)" ${input_max} "FC04 Input"
                     -1 0
                     "Адреса @FROM@..@TO@ — запас сегмента."
                     input_md)

# --- Раздел «Сегменты» (размеры берутся из modbus_table.h) -------------------
set(sections "*Таблицы этого раздела генерируются при сборке из X-списков `modbus_map.h`\n(`cmake/gen_registers.cmake`) — вручную их не правят, правят список.*\n\n")
string(APPEND sections "## Сегменты\n\n| Функция | Сегмент | Размер | Доступ |\n|---|---|---|---|\n")
string(APPEND sections "| 0x01 / 0x05 / 0x0F | `coils` | ${coils_max} | чтение/запись |\n")
string(APPEND sections "| 0x02 | `discrete_inputs` | ${discrete_max} | только чтение |\n")
string(APPEND sections "| 0x03 / 0x06 / 0x10 | `holding_registers` | ${holding_max} | чтение/запись |\n")
string(APPEND sections "| 0x04 | `input_registers` | ${input_max} | только чтение |\n")
string(APPEND sections "\nРегистровые сегменты (${holding_max}) больше одного пакета: SCADA читает их блоками не\nболее 125 регистров, начиная с 0. Лимит 125 — это лимит запроса, а не сегмента.\n")

# --- Порядок разделов в документе: coils -> discrete -> holding -> input -----
string(APPEND sections "\n${coils_md}")
string(APPEND sections "\n${contacts_md}")
string(APPEND sections "\n${holding_md}")
string(APPEND sections "\n${input_md}")
string(REGEX REPLACE "\n+$" "" sections "${sections}")

# =============================================================================
# Замена текста между маркерами в doc/REGISTERS.md
# =============================================================================
file(READ "${REGISTERS_MD}" doc_raw)
string(REPLACE "\r" "" doc_raw "${doc_raw}")
get_filename_component(doc_name "${REGISTERS_MD}" NAME)

string(FIND "${doc_raw}" "${MARKER_BEGIN}" begin_pos)
string(FIND "${doc_raw}" "${MARKER_END}" end_pos)
if(begin_pos EQUAL -1 OR end_pos EQUAL -1)
    message(FATAL_ERROR "gen_registers: в REGISTERS.md нет маркеров:\n  ${MARKER_BEGIN}\n  ${MARKER_END}")
endif()
if(end_pos LESS begin_pos)
    message(FATAL_ERROR "gen_registers: в REGISTERS.md маркер END стоит раньше BEGIN")
endif()

string(LENGTH "${MARKER_BEGIN}" begin_len)
string(LENGTH "${MARKER_END}" end_len)
string(LENGTH "${doc_raw}" doc_len)

math(EXPR head_len "${begin_pos} + ${begin_len}")
math(EXPR tail_start "${end_pos} + ${end_len}")
math(EXPR tail_len "${doc_len} - ${tail_start}")

string(SUBSTRING "${doc_raw}" 0 ${head_len} doc_head)
string(SUBSTRING "${doc_raw}" ${tail_start} ${tail_len} doc_tail)
set(doc_new "${doc_head}\n${sections}\n${MARKER_END}${doc_tail}")

if(doc_new STREQUAL doc_raw)
    message("")
    message("${doc_name}: без изменений")
    return()
endif()

# file(WRITE) на Windows сам переводит \n в CRLF (текстовый режим), поэтому в
# тексте держим обычные \n: двойная конвертация дала бы \r\r\n.
file(WRITE "${REGISTERS_MD}" "${doc_new}")

message("")
message("${doc_name}: обновлён")
