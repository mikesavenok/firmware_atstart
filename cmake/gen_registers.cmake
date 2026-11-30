# =============================================================================
# gen_registers.cmake — карта регистров Modbus в doc/registers.csv.
#
# Только CMake, без Python:
#   cmake -DMODBUS_MAP_H=<...> -DMODBUS_TABLE_H=<...> -DMODBUS_MAP_C=<...>
#         -DREGISTERS_CSV=<...> -P cmake/gen_registers.cmake
#
# Источник — X-списки prg_modbus.h (PRG_ModbusTCP). Адреса считаются так, как их
# раскладывает компилятор: сначала весь блок REAL, сразу за ним блок 16-битных
# (S_ModbusHolding / S_ModbusInput = real_regs -> int_regs).
#
# Файл: UTF-8 с BOM, разделитель «;», CRLF — открывается в Excel двойным
# щелчком, кириллица не ломается, в git диффится как текст.
#
# Правило проекта: вложенность if/foreach — не более 2 уровней на функцию.
# =============================================================================
cmake_minimum_required(VERSION 3.22)

set(CSV_HEADER "Функция;Адрес;Переменная в карте;Тип;Описание")

# UTF-8 BOM: без него Excel открывает файл в системной кодировке
string(ASCII 239 187 191 BOM)

# Шаблон одной строки X-списка: X(тип, имя, переменная_алгоритма, "описание")
set(ENTRY_PATTERN "X\\(([A-Za-z0-9_]+)[ \t]*,[ \t]*([A-Za-z0-9_]+)[ \t]*,[ \t]*([A-Za-z0-9_.]+)[ \t]*,[ \t]*\"([^\"]*)\"\\)")

foreach(var MODBUS_MAP_H MODBUS_TABLE_H MODBUS_MAP_C REGISTERS_CSV)
    if(NOT DEFINED ${var})
        set(${var} "")
    endif()
endforeach()

if(NOT EXISTS "${MODBUS_MAP_H}")
    message(FATAL_ERROR "gen_registers: не найден prg_modbus.h ('${MODBUS_MAP_H}')")
endif()
if(REGISTERS_CSV STREQUAL "")
    message(FATAL_ERROR "gen_registers: не задан REGISTERS_CSV")
endif()

# -----------------------------------------------------------------------------
# Чтение файлов
# -----------------------------------------------------------------------------

# Строки файла. Сначала склеиваем продолжения макросов: строка, кончающаяся
# обратным слэшем, и следующая за ней — один логический список.
# После склейки CR выброшен, а каждая строка стала элементом списка («;»).
function(gen_lines path out_var)
    set(text "")
    if(EXISTS "${path}")
        file(READ "${path}" text)
        string(REPLACE "\r" "" text "${text}")
        string(REGEX REPLACE "\\\\[ \t]*\n" " " text "${text}")
    endif()
    string(REPLACE "\n" ";" text "${text}")
    set(${out_var} "${text}" PARENT_SCOPE)
endfunction()

# Число из «#define <name> <число>»; 0, если не найдено.
function(gen_define path name out_var)
    set(value 0)
    gen_lines("${path}" lines)
    foreach(line IN LISTS lines)
        if(line MATCHES "^#[ \t]*define[ \t]+${name}[ \t]+([0-9]+)")
            set(value ${CMAKE_MATCH_1})
        endif()
    endforeach()
    set(${out_var} ${value} PARENT_SCOPE)
endfunction()

# Тело одного X-списка. После склейки продолжений это ровно одна строка файла:
# «#define MODBUS_COIL_LIST(X) X(uint8_t, ...) X(uint8_t, ...) ...».
function(gen_block define_name out_var)
    set(block "")
    foreach(line IN LISTS MODBUS_MAP_LINES)
        if(line MATCHES "#[ \t]*define[ \t]+${define_name}\\(X\\)")
            set(block "${line}")
        endif()
    endforeach()

    if(block STREQUAL "")
        message(FATAL_ERROR "gen_registers: в prg_modbus.h нет списка ${define_name}")
    endif()
    set(${out_var} "${block}" PARENT_SCOPE)
endfunction()

# -----------------------------------------------------------------------------
# Разбор строк списка
# -----------------------------------------------------------------------------

# Части одной строки X(тип, имя, переменная_алгоритма, "описание").
# Берём тип (\1), короткое имя (\2) и описание (\4).
function(gen_entry_parts entry out_type out_name out_desc)
    string(REGEX REPLACE "${ENTRY_PATTERN}" "\\1" c_type "${entry}")
    string(REGEX REPLACE "${ENTRY_PATTERN}" "\\2" c_name "${entry}")
    string(REGEX REPLACE "${ENTRY_PATTERN}" "\\4" c_desc "${entry}")

    if(c_type STREQUAL "${entry}")
        message(FATAL_ERROR "gen_registers: не разобрана строка '${entry}'")
    endif()

    set(${out_type} "${c_type}" PARENT_SCOPE)
    set(${out_name} "${c_name}" PARENT_SCOPE)
    set(${out_desc} "${c_desc}" PARENT_SCOPE)
endfunction()

# Один X-список -> три параллельных списка: типы, имена, описания.
function(gen_parse define_name out_types out_names out_descs)
    gen_block(${define_name} block)
    string(REGEX MATCHALL "${ENTRY_PATTERN}" entries "${block}")

    set(types "")
    set(names "")
    set(descs "")
    foreach(entry IN LISTS entries)
        gen_entry_parts("${entry}" c_type c_name c_desc)
        list(APPEND types "${c_type}")
        list(APPEND names "${c_name}")
        list(APPEND descs "${c_desc}")
    endforeach()

    if(types STREQUAL "")
        message(FATAL_ERROR "gen_registers: список ${define_name} пуст")
    endif()
    set(${out_types} "${types}" PARENT_SCOPE)
    set(${out_names} "${names}" PARENT_SCOPE)
    set(${out_descs} "${descs}" PARENT_SCOPE)
endfunction()

# -----------------------------------------------------------------------------
# Строки CSV
# -----------------------------------------------------------------------------

# Тип из списка -> «байт;регистров;подпись для таблицы».
function(gen_type c_type out_var)
    if(c_type STREQUAL "float")
        set(info "4;2;REAL")
    elseif(c_type STREQUAL "int16_t")
        set(info "2;1;INT16")
    elseif(c_type STREQUAL "uint16_t")
        set(info "2;1;UINT16")
    elseif(c_type STREQUAL "uint8_t")
        set(info "1;1;BOOL")
    else()
        message(FATAL_ERROR "gen_registers: неизвестный тип '${c_type}' (ожидается float, int16_t, uint16_t, uint8_t)")
    endif()
    set(${out_var} "${info}" PARENT_SCOPE)
endfunction()

# Адрес для строки CSV: переменная на 2 регистра -> «0..1», иначе «0».
function(gen_address addr regs out_var)
    set(text "${addr}")
    if(regs EQUAL 2)
        math(EXPR last "${addr} + 1")
        set(text "${addr}..${last}")
    endif()
    set(${out_var} "${text}" PARENT_SCOPE)
endfunction()


# Регистровый сегмент: REAL-блок, за ним INT-блок (адрес = байтовое смещение / 2).
function(gen_reg_rows real_list int_list func out_var)
    set(rows "")

    # REAL-блок: каждая переменная — 4 байта, адрес = смещение / 2
    gen_parse(${real_list} types names descs)
    set(byte_offset 0)
    foreach(c_type c_name c_desc IN ZIP_LISTS types names descs)
        gen_type("${c_type}" info)
        list(GET info 0 bytes)
        list(GET info 1 regs)
        list(GET info 2 type_md)
        math(EXPR addr "${byte_offset} / 2")
        gen_address(${addr} ${regs} addr_text)
        string(APPEND rows "${func};${addr_text};${c_name};${type_md};${c_desc}\n")
        math(EXPR byte_offset "${byte_offset} + ${bytes}")
    endforeach()

    # INT-блок идёт сразу за REAL: структура требует кратности 4
    math(EXPR rem "${byte_offset} % 4")
    if(NOT rem EQUAL 0)
        message(FATAL_ERROR "gen_registers: блок ${real_list} занимает ${byte_offset} байт (не кратен 4)")
    endif()
    math(EXPR addr "${byte_offset} / 2")

    # INT-блок: каждая переменная — 2 байта, адрес = предыдущий + 1
    gen_parse(${int_list} types names descs)
    foreach(c_type c_name c_desc IN ZIP_LISTS types names descs)
        gen_type("${c_type}" info)
        list(GET info 0 bytes)
        list(GET info 1 regs)
        list(GET info 2 type_md)
        gen_address(${addr} ${regs} addr_text)
        string(APPEND rows "${func};${addr_text};${c_name};${type_md};${c_desc}\n")
        math(EXPR addr "${addr} + ${bytes} / 2")
    endforeach()

    set(${out_var} "${rows}" PARENT_SCOPE)
endfunction()

# Битовый сегмент: адрес = номер бита, 1 бит на переменную (только uint8_t).
function(gen_bit_rows list_name func out_var)
    set(rows "")
    set(addr 0)
    gen_parse(${list_name} types names descs)
    foreach(c_type c_name c_desc IN ZIP_LISTS types names descs)
        if(NOT c_type STREQUAL "uint8_t")
            message(FATAL_ERROR "gen_registers: в списке ${list_name} тип '${c_type}' (для бита нужен uint8_t)")
        endif()
        string(APPEND rows "${func};${addr};${c_name};BOOL;${c_desc}\n")
        math(EXPR addr "${addr} + 1")
    endforeach()
    set(${out_var} "${rows}" PARENT_SCOPE)
endfunction()

# -----------------------------------------------------------------------------
# Сборка файла: порядок строк — coils, discrete, holding, input
# -----------------------------------------------------------------------------
gen_lines("${MODBUS_MAP_H}" MODBUS_MAP_LINES)
gen_define("${MODBUS_TABLE_H}" MODBUS_HOLDING_REGISTERS_COUNT holding_max)
gen_define("${MODBUS_MAP_C}" MODBUS_MAP_TEST_VALUE test_value)

if(holding_max EQUAL 0)
    message(FATAL_ERROR "gen_registers: не прочитан MODBUS_HOLDING_REGISTERS_COUNT из modbus_table.h")
endif()

gen_bit_rows(MODBUS_COIL_LIST    "FC01" coil_rows)
gen_bit_rows(MODBUS_CONTACT_LIST "FC02" contact_rows)
gen_reg_rows(MODBUS_HOLDING_REAL_LIST MODBUS_HOLDING_INT_LIST "FC03" holding_rows)
gen_reg_rows(MODBUS_INPUT_REAL_LIST   MODBUS_INPUT_INT_LIST   "FC04" input_rows)

# Контроль: ни одна строка X(...) файла не должна остаться вне списков
set(parsed_total 0)
foreach(list_name MODBUS_COIL_LIST MODBUS_CONTACT_LIST MODBUS_HOLDING_REAL_LIST
                  MODBUS_HOLDING_INT_LIST MODBUS_INPUT_REAL_LIST MODBUS_INPUT_INT_LIST)
    gen_parse(${list_name} ctrl_types ctrl_names ctrl_descs)
    list(LENGTH ctrl_types ctrl_count)
    math(EXPR parsed_total "${parsed_total} + ${ctrl_count}")
endforeach()

set(file_total 0)
foreach(line IN LISTS MODBUS_MAP_LINES)
    string(REGEX MATCHALL "${ENTRY_PATTERN}" found "${line}")
    list(LENGTH found found_count)
    math(EXPR file_total "${file_total} + ${found_count}")
endforeach()

if(NOT file_total EQUAL parsed_total)
    message(FATAL_ERROR "gen_registers: разобрано ${parsed_total} строк X(), а в файле ${file_total} — проверьте «;» в описании и «\\» в конце строки")
endif()

# Служебное тестовое число — последний регистр holding (пишет PrgModbus_Init)
if(test_value GREATER 0)
    math(EXPR test_addr "${holding_max} - 1")
    string(APPEND holding_rows "FC03;${test_addr};-;UINT16;Тестовое число ${test_value}\n")
endif()

set(csv "${CSV_HEADER}\n")
string(APPEND csv "${coil_rows}")
string(APPEND csv "${contact_rows}")
string(APPEND csv "${holding_rows}")
string(APPEND csv "${input_rows}")

# Идемпотентность: файл не трогаем, если содержимое не изменилось
set(existing "")
if(EXISTS "${REGISTERS_CSV}")
    file(READ "${REGISTERS_CSV}" existing)
    string(REPLACE "\r" "" existing "${existing}")
    string(REPLACE "${BOM}" "" existing "${existing}")
endif()
if(existing STREQUAL csv)
    message("registers.csv: без изменений")
    return()
endif()

# file(WRITE) на Windows сам переводит \n в CRLF — двойной конвертации нет
file(WRITE "${REGISTERS_CSV}" "${BOM}${csv}")
message("registers.csv: обновлён")

