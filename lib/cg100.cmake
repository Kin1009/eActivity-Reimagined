# Shared build rules for fx-CG100 add-ins. In an add-in's CMakeLists.txt:
#
#   cmake_minimum_required(VERSION 3.15)
#   project(MyAddin VERSION 1.0 LANGUAGES C ASM)
#   include(${CMAKE_CURRENT_SOURCE_DIR}/../lib/cg100.cmake)
#   cg100_addin(TARGET myaddin FILE "MyAddin.g3a" NAME "MyAddin"
#     ICON_UNS assets/icon-uns.png ICON_SEL assets/icon-sel.png
#     SOURCES src/main.c
#     ASSETS assets/ship.png)          # optional, see assets/fxconv-metadata.txt

include(GenerateG3A)
include(Fxconv)
find_package(Gint 2.11 REQUIRED)

# Stock gint has no OS 02.20 table: require the CG100 fork.
file(STRINGS "${GINT_CONFIG_PATH}" CG_HAS_FORK REGEX "^#define GINT_CG100_OS_COMPAT 1$")
if(NOT CG_HAS_FORK)
  message(FATAL_ERROR "Needs the CG100 gint fork: run tools/get-toolchain.sh, or see docs/DEVELOPING.md")
endif()
# V101TLB: lib keeps the add-in's code pages mapped with gint-cu's page-table miss handler
# (lib/codemap.c), so the gint must be gint-cu with GINT_CU_FLASH. With another gint the add-in
# would build and then crash at its first file call, so stop here instead.
get_filename_component(CG_GINT_INC "${GINT_CONFIG_PATH}" DIRECTORY)
set(CG_HAS_FLASH "")
if(EXISTS "${CG_GINT_INC}/cu.h")
  file(STRINGS "${CG_GINT_INC}/cu.h" CG_HAS_FLASH REGEX "^#define GINT_CU_FLASH ")
endif()
if(NOT CG_HAS_FLASH)
  message(FATAL_ERROR "lib needs gint-cu with GINT_CU_FLASH (github.com/PointOfPressure/gint-cu, ./cu-build.sh <toolchain>): tools/get-toolchain.sh installs it")
endif()

set(CG_LIB_DIR "${CMAKE_CURRENT_LIST_DIR}")

# Fonts: each is a folder of grid PNGs made by tools/mkfont.py.
set(CG_FONT_OBJECTS "")
function(cg_font name grid height)
  set(out "${CMAKE_CURRENT_BINARY_DIR}/${name}.o")
  file(GLOB blocks "${CG_LIB_DIR}/fonts/${name}/*.png")
  add_custom_command(OUTPUT "${out}"
    COMMAND fxconv -f "${CG_LIB_DIR}/fonts/${name}" -o "${out}" --cg --toolchain=sh-elf
            name:${name} charset:unicode grid.size:${grid} height:${height}
            proportional:true char-spacing:0
    DEPENDS ${blocks}
    COMMENT "Font ${name}")
  set(CG_FONT_OBJECTS ${CG_FONT_OBJECTS} "${out}" PARENT_SCOPE)
endfunction()
cg_font(font_s    11x13 13)
cg_font(font_m    14x17 17)
cg_font(font_l    25x23 23)
cg_font(font_mono 13x14 14)

function(cg100_addin)
  cmake_parse_arguments(A "" "TARGET;FILE;NAME;ICON_UNS;ICON_SEL;DEFLATE;ROM;ROM_K;SHARE_ROOM;PARTS_NOTE" "SOURCES;ASSETS;COLD;LATE;LATE_CODE;SHARE;HEAP;PARTS;PART_TABLES" ${ARGN})
  # V101TLB: lib/tlb (CGDoom's, GPL-2.0 only) is gone; lib/codemap.c and codemap.S do its job
  file(GLOB CG_LIB_SOURCES CONFIGURE_DEPENDS "${CG_LIB_DIR}/*.c" "${CG_LIB_DIR}/*.S")
  if(A_ASSETS)
    fxconv_declare_assets(${A_ASSETS} WITH_METADATA)
  endif()
  add_executable(${A_TARGET} ${A_SOURCES} ${A_ASSETS} ${CG_LIB_SOURCES} ${CG_FONT_OBJECTS})
  # RIG1: build-cg/cg_build.h (written by build.sh: the build id remote.c answers "ver" with)
  target_include_directories(${A_TARGET} PRIVATE "${CG_LIB_DIR}" "${CMAKE_CURRENT_BINARY_DIR}")
  target_compile_options(${A_TARGET} PRIVATE
    $<$<COMPILE_LANGUAGE:C>:-std=gnu11>
    -Os -Wall -Wextra -ffunction-sections -fdata-sections)
  target_link_options(${A_TARGET} PRIVATE -Wl,--gc-sections
    "-Wl,-Map=${CMAKE_CURRENT_BINARY_DIR}/${A_TARGET}.map")
  # ROM n: the add-in may be n MiB. ROM_K k: k KiB instead (CG100+: 2020, so a file of 2 MiB with its 28 KiB of header). The Casio Unlocked
  # loader copies up to 3520 KiB to RAM: 0x370000 bytes, not counting the file's 0x7000 of header (CODE_MAX, G3A_HEADER in cu-loader's
  # src). It does count the 4 bytes of checksum behind the image, which the linker doesn't know of: cgos/tests/loadertest.py and CI look
  # at the file itself. What the image takes, the heap loses: CG100+'s limit is that of its core, the rest is in PARTS (docs/ARCHITECTURE.md).
  set(rom "$ENV{CG_ROM_MIB}")
  if(NOT rom)
    set(rom "${A_ROM}")
  endif()
  # V110COLOUR: lib/opt: optional parts of the base, in an archive: the linker takes a file out of it only when the
  # add-in calls something in it, so an add-in that does not is the same file as without lib/opt (cgos is one)
  file(GLOB CG_OPT_SOURCES CONFIGURE_DEPENDS "${CG_LIB_DIR}/opt/*.c")
  add_library(${A_TARGET}_opt STATIC ${CG_OPT_SOURCES})
  target_include_directories(${A_TARGET}_opt PRIVATE "${CG_LIB_DIR}")
  target_compile_options(${A_TARGET}_opt PRIVATE -std=gnu11 -Os -Wall -Wextra -ffunction-sections -fdata-sections)
  target_link_libraries(${A_TARGET}_opt PRIVATE Gint::Gint)
  target_link_libraries(${A_TARGET} ${A_TARGET}_opt)
  target_link_libraries(${A_TARGET} Gint::Gint)
  # FLASH1: CG_ROM_MIB (environment), else ROM, else 2: the add-in's rom region in MiB. gint's fxcg50.ld
  # gives 2 MiB; a copy with more is used instead. Over 3.4 MiB of image the Casio Unlocked loader
  # runs the add-in from flash (cu-loader flash1), which needs gint-cu with GINT_CU_FLASH.
  if(rom AND rom GREATER 2)
    execute_process(COMMAND fxsdk path sysroot OUTPUT_VARIABLE sysroot OUTPUT_STRIP_TRAILING_WHITESPACE)
    file(READ "${sysroot}/sh3eb-elf/lib/fxcg50.ld" ld)
    set(rom_l "${rom}M")
    if(A_ROM_K AND "${rom}" STREQUAL "${A_ROM}")
      set(rom_l "${A_ROM_K}K")
    endif()
    string(REPLACE "o = 0x00300000, l = 2M" "o = 0x00300000, l = ${rom_l}" ld3 "${ld}")
    if(ld3 STREQUAL ld)
      message(FATAL_ERROR "ROM: fxcg50.ld has changed")
    endif()
    set(ld "${ld3}")
    file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/rom.ld" "${ld}")
    set_target_properties(Gint::Gint PROPERTIES INTERFACE_LINK_OPTIONS "-T;${CMAKE_CURRENT_BINARY_DIR}/rom.ld")
  endif()
  # V110FIN: COLD file ...: source files whose string literals the add-in holds deflated (coldlink.py), to save size; the
  # add-in says when they are unpacked (cgos/src/coldstr.c). DEFLATE: cgos/tools/deflate.py.
  # An add-in with any of this is copied to RAM: over 3 MiB it would run from flash, where the memory behind it is another
  if(A_COLD)
    if(rom AND rom GREATER 3)
      message(FATAL_ERROR "COLD, LATE and PARTS are for an add-in that is copied to RAM (ROM 3 at most)")
    endif()
    if(NOT (rom AND rom GREATER 2))     # (else: ld is the larger one, from above)
      execute_process(COMMAND fxsdk path sysroot OUTPUT_VARIABLE sysroot OUTPUT_STRIP_TRAILING_WHITESPACE)
      file(READ "${sysroot}/sh3eb-elf/lib/fxcg50.ld" ld)
    endif()
    set(cold "")
    foreach(f ${A_COLD})
      string(APPEND cold "\t\t*/${f}.obj(.rodata.str1.4 .rodata.*.str1.4)\n")
    endforeach()
    # V110G3D: and of every file that is link-time optimised (their literals come out of GCC's own units, so the listed
    # files may be too; the add-in unpacks before anything of theirs runs)
    string(APPEND cold "\t\t*.ltrans.o(.rodata.str1.4 .rodata.*.str1.4)\n")
    # LATE name=pattern[,pattern] ...: all the constants (tables and text) of the object files that match are packed on their own and
    # unpacked by the add-in when it first needs them (LATE(name), cgos/src/coldstr.h). Those files must not be
    # link-time optimised (their constants would come out of GCC's units) and take -fno-merge-constants (ld would move
    # their text to the first file that has the same)
    # SHARE name ...: these of them take turns in one area as large as the largest (src/coldstr.h says how). Each is a section
    # of its own there; ld refuses one that refers to another (NOCROSSREFS), and coldlink.py takes them out of the file
    # That area is not static RAM (gint, the add-in and the user stack have 512 KiB of it together): its addresses are past the
    # largest image the loader copies to RAM, and lib/codemap.c gives them memory of the heap. So only an add-in that runs from RAM
    # can have it: ROM_K says how large that may be. HEAP name ...: packs that are there too, each in a place of its own
    # SHARE_ROOM n: that area may have n bytes. A pack that needs more ends the build (coldlink.py): the heap has that less
    # LATE_CODE name=pattern[,pattern] ...: in the pack of that name (one of SHARE or HEAP) also the machine code of these files, after its
    # constants: 30 % smaller there. It runs where it is unpacked; src/coldstr.h says what that asks of the code. pattern/fit: a
    # file with more code than SHARE_ROOM leaves room for. coldlink.py takes its largest functions until the room is full, by itself at
    # every link, and the others stay outside as usual (@fit and @rest are its places in cold.ld). CG_LATE_CODE_SKIP=name
    # (environment, tests/latecodetest.py): not for that pack
    set(coded "")
    set(rest "")
    # PART_TABLES name ...: constants of a part that other files read. Those files must have the part open when they do (LATE,
    # src/coldstr.h): a closed part's addresses read as 0. Any other such use ends the build (coldlink.py)
    # V200CORE: PARTS FILE.CGP=name[,name] ...: these of LATE, constants and code, are not in the add-in: coldlink.py writes them to a
    # file of their own, and the add-in reads it when something calls one of their functions (docs/ARCHITECTURE.md, cgos/src/parts.h)
    set(part_names "")
    set(part_note "\t/* PARTS_NOTE ${CMAKE_CURRENT_SOURCE_DIR}/${A_PARTS_NOTE} */\n\t/* PART_TABLES ${A_PART_TABLES} */\n")
    foreach(l ${A_PARTS})
      string(REGEX MATCH "^(\\.?[A-Z0-9]+\\.CGP)=([a-z,]+)$" ok "${l}")
      if(NOT ok)
        message(FATAL_ERROR "PARTS: FILE.CGP=name,name, not ${l}")
      endif()
      string(APPEND part_note "\t/* PART ${CMAKE_MATCH_1} ${CMAKE_MATCH_2} */\n")
      string(REPLACE "," ";" names "${CMAKE_MATCH_2}")
      list(APPEND part_names ${names})
    endforeach()
    foreach(l ${A_LATE})
      string(REGEX MATCH "^([a-z]+)=(.+)$" ok "${l}")
      set(n "${CMAKE_MATCH_1}")
      if(ok AND n IN_LIST part_names)
        string(REPLACE "," ";" files "${CMAKE_MATCH_2}")
        foreach(p ${files})
          string(APPEND code_${n} "\t\t*/${A_TARGET}.dir/${p}(.text .text.*)\n")
          string(APPEND coded " */${A_TARGET}.dir/${p}")
        endforeach()
      endif()
    endforeach()
    foreach(l ${A_LATE_CODE})
      string(REGEX MATCH "^([a-z]+)=(.+)$" ok "${l}")
      set(n "${CMAKE_MATCH_1}")
      string(REPLACE "," ";" files "${CMAKE_MATCH_2}")
      if(NOT ok OR NOT (n IN_LIST A_SHARE OR n IN_LIST A_HEAP) OR NOT A_SHARE_ROOM)
        message(FATAL_ERROR "LATE_CODE: name=pattern with a name of SHARE or HEAP, and SHARE_ROOM, not ${l}")
      endif()
      if(n STREQUAL "$ENV{CG_LATE_CODE_SKIP}")
        continue()
      endif()
      foreach(p ${files})
        if(p MATCHES "^(.+)/fit$")
          set(p "${CMAKE_MATCH_1}")
          string(APPEND code_${n} "\t\t@fit */${A_TARGET}.dir/${p}\n")
          string(APPEND rest "\n\t\t@rest */${A_TARGET}.dir/${p}")
        else()
          string(APPEND code_${n} "\t\t*/${A_TARGET}.dir/${p}(.text .text.*)\n")
        endif()
        string(APPEND coded " */${A_TARGET}.dir/${p}")
      endforeach()
    endforeach()
    if(coded)
      string(REPLACE "\t\t*(.text .text.*)\n" "\t\t*(EXCLUDE_FILE(${coded}) .text EXCLUDE_FILE(${coded}) .text.*)${rest}\n" ld2 "${ld}")
      if(ld2 STREQUAL ld)
        message(FATAL_ERROR "LATE_CODE: fxcg50.ld has changed")
      endif()
      set(ld "${ld2}")
    endif()
    set(share "")
    set(heap "")
    set(part "")
    set(order "")
    foreach(l ${A_LATE})
      string(REGEX MATCH "^([a-z]+)=(.+)$" ok "${l}")
      if(NOT ok)
        message(FATAL_ERROR "LATE: name=pattern, not ${l}")
      endif()
      set(n "${CMAKE_MATCH_1}")
      string(REPLACE "," ";" files "${CMAKE_MATCH_2}")
      string(APPEND order " ${n}")
      set(pack "\t\t_late_${n}_ram = . ;\n")
      foreach(p ${files})
        string(APPEND pack "\t\t*/${A_TARGET}.dir/${p}(.rodata .rodata.*)\n")
      endforeach()
      string(APPEND pack "\t\t. = ALIGN(4);\n\t\t_late_${n}_code = . ;\n${code_${n}}\t\t_late_${n}_end = . ;\n")
      if(n IN_LIST part_names)
        # (behind it one page more, only addresses: parts.c's open_part, V210PARTERR. Then the addresses of its variables that nothing else names: coldlink.py keeps the others in .bss, as .bss_shared)
        set(vars "")
        foreach(p ${files})
          string(APPEND vars "\t\t*/${A_TARGET}.dir/${p}(.bss .bss.* COMMON)\n")
        endforeach()
        string(APPEND part "\t.late_${n} : ALIGN(4096) {\n${pack}\t} > late :NONE\n\t.vars_${n} (ALIGN(4096) + 4096) (NOLOAD) : ALIGN(4096) {\n\t\t_vars_${n}_ram = . ;\n${vars}\t\t. = ALIGN(4);\n\t\t_vars_${n}_end = . ;\n\t} > late :NONE\n")
      elseif(n IN_LIST A_SHARE)
        string(APPEND share "\t\t.late_${n} {\n${pack}\t\t}\n")
      elseif(n IN_LIST A_HEAP)
        set(heap_${n} "\t.late_${n} : ALIGN(16) {\n${pack}\t} > late :NONE\n")
      else()
        string(APPEND cold "\t\t. = ALIGN(16);\n${pack}")
      endif()
    endforeach()
    foreach(n ${A_HEAP})        # (they lie in HEAP's order; unpacked at the quiet moments in LATE's)
      string(APPEND heap "${heap_${n}}")
    endforeach()
    if(share)
      set(share "\t/* SHARE_ROOM ${A_SHARE_ROOM} */\n\tOVERLAY ORIGIN(late) : NOCROSSREFS {\n${share}\t} > late :NONE\n")
    endif()
    if(share OR heap OR part)
      # (_far_ram to _far_end has its memory from the start; _part_ram to _part_end only addresses, until a part is opened)
      set(share "\t/* LATE${order} */\n${part_note}\t. = ORIGIN(late);\n${share}${heap}\t_far_ram = ORIGIN(late);\n\t_far_end = . ;\n\t. = ALIGN(4096);\n\t_part_ram = . ;\n${part}\t_part_end = . ;\n\n")
      set(late_at 0x00680000)
      string(REPLACE "MEMORY\n{\n" "MEMORY\n{\n\tlate (rwx): o = ${late_at}, l = 8M\n" ld2 "${ld}")
      if(ld2 STREQUAL ld)
        message(FATAL_ERROR "LATE: fxcg50.ld has changed")
      endif()
      set(ld "${ld2}")
    endif()
    if(part)
      string(REPLACE "\t\t*(.bss .bss.* COMMON)\n" "\t\t*(.bss .bss.* COMMON .bss_shared.*)\n" ld2 "${ld}")
      if(ld2 STREQUAL ld)
        message(FATAL_ERROR "PARTS: fxcg50.ld has changed")
      endif()
      set(ld "${ld2}")
    endif()
    # (first, so that .rodata's own pattern does not take them; ". > ram" puts .bss after it)
    string(REPLACE "\t.rodata : SUBALIGN(4) {" "\t.gint_bss ORIGIN(ram) : ALIGN(16) {\n\t\t_cold_ram = . ;\n${cold}\t\t. = ALIGN(16);\n\t} > ram :NONE\n\n${share}\t.rodata : SUBALIGN(4) {" ld2 "${ld}")
    string(REPLACE "\t. = ORIGIN(ram);\n" "" ld2 "${ld2}")
    # (the packed bytes last: how long they are moves nothing that the packed tables point to)
    string(REPLACE "\t\t*(.rodata .rodata.*)\n" "\t\t*(EXCLUDE_FILE(*cold_z.o) .rodata EXCLUDE_FILE(*cold_z.o) .rodata.*)\n\t\t*cold_z.o(.rodata.cold_z)\n" ld3 "${ld2}")
    if(ld3 STREQUAL ld2)
      message(FATAL_ERROR "COLD: fxcg50.ld has changed")
    endif()
    set(ld2 "${ld3}")
    if(ld2 STREQUAL ld)
      message(FATAL_ERROR "COLD: fxcg50.ld has changed")
    endif()
    file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/cold.ld" "${ld2}")
    set_target_properties(Gint::Gint PROPERTIES INTERFACE_LINK_OPTIONS "-T;${CMAKE_CURRENT_BINARY_DIR}/cold.ld")
    target_compile_definitions(${A_TARGET} PRIVATE CG_COLD=1)
    set_target_properties(${A_TARGET} PROPERTIES RULE_LAUNCH_LINK "python3 ${CG_LIB_DIR}/coldlink.py ${CMAKE_CURRENT_SOURCE_DIR}/${A_DEFLATE}"
      LINK_DEPENDS "${CG_LIB_DIR}/coldlink.py")
  endif()
  # V101TLB (tests only): CG_CODEMAP_TEST=1 (environment) drops the code's TLB entries before every OS
  # call (lib/codemap.c), so the OS world's misses are served by lib/codemap.S (tools/build-codemap-test.sh)
  if("$ENV{CG_CODEMAP_TEST}")
    target_compile_definitions(${A_TARGET} PRIVATE CG_CODEMAP_TEST=1)
  endif()
  # FLASH1 (tests only): CG_PAD_KIB (environment): that many KiB of known words in the image
  # (bigtest/gen.py), never read, to try flash mode with a real add-in before giac is in it
  set(pad "$ENV{CG_PAD_KIB}")
  if(pad)
    set(bin "${CMAKE_CURRENT_BINARY_DIR}/cg_pad.bin")
    add_custom_command(OUTPUT "${bin}" COMMAND python3 "${CG_LIB_DIR}/../bigtest/gen.py" "${bin}" ${pad}
      COMMENT "cg_pad.bin: ${pad} KiB")
    file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/cg_pad.S"
      "    .section .rodata.cg_pad\n    .balign 4\n    .global _cg_pad\n_cg_pad:\n    .incbin \"cg_pad.bin\"\n")
    set_source_files_properties("${CMAKE_CURRENT_BINARY_DIR}/cg_pad.S" PROPERTIES OBJECT_DEPENDS "${bin}"
      COMPILE_OPTIONS "-Wa,-I${CMAKE_CURRENT_BINARY_DIR}")
    target_sources(${A_TARGET} PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/cg_pad.S")
    target_link_options(${A_TARGET} PRIVATE -Wl,--undefined=_cg_pad)
  endif()
  generate_g3a(TARGET ${A_TARGET} OUTPUT "${A_FILE}" NAME "${A_NAME}"
    ICONS ${A_ICON_UNS} ${A_ICON_SEL})
endfunction()
