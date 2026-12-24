# EACT2: eActivity, an add-in of its own that CG100+ opens from its cell on HOME (cgos/src/home.c). It is
# CG100+'s own code with another main(): the maths, the graphs and the apps behind the strips are the same
# files, and what neither eActivity nor a strip uses is dropped by the linker (--gc-sections).
# Build it together with CG100+: both read and write CG100P.VAR and the settings file.
cmake_minimum_required(VERSION 3.15)
project(EACT VERSION 1.0 LANGUAGES C ASM)
include(${CMAKE_CURRENT_SOURCE_DIR}/../lib/cg100.cmake)

set(CGOS "${CMAKE_CURRENT_SOURCE_DIR}/../cgos/src")
file(GLOB EACT_SOURCES CONFIGURE_DEPENDS "${CGOS}/*.c")
list(REMOVE_ITEM EACT_SOURCES "${CGOS}/main.c" "${CGOS}/home.c")
cg100_addin(TARGET eact FILE "EACT.g3a" NAME "eActivity" GIAC ROM 3
  ICON_UNS assets/icon-uns.png ICON_SEL assets/icon-sel.png
  # as cgos: the text of these files and of all that is link-time optimised is kept deflated, and unpacked before
  # main() (cgos/src/coldstr.c, a constructor)
  COLD conic.c x_basen.c cas_cmd.c help.c settings.c homesearch.c DEFLATE ../cgos/tools/deflate.py
  # ... and these files' constants on their own, unpacked when they are first needed, the largest taking turns in one
  # area: the code asks for them by these names (cgos/src/coldstr.h), so the list is cgos/CMakeLists.txt's, less Python
  LATE sci=*/cgos/src/sci.c.obj,*/cgos/src/sci_mr.c.obj lab=*/cgos/src/sci_chem.c.obj,*/cgos/src/sci_bio.c.obj phys=*/cgos/src/sci_phys.c.obj solve=*/cgos/src/x_solve.c.obj,*/cgos/src/x_eqx.c.obj,*/cgos/src/x_alg.c.obj,*/cgos/src/x_mech.c.obj catalog=*/cgos/src/catalog.c.obj formula=*/cgos/src/x_formula.c.obj,*/cgos/src/x_freebody.c.obj notes=*/cgos/src/x_statnotes.c.obj
  SHARE solve lab phys
  SOURCES src/main.c ${EACT_SOURCES})
target_include_directories(eact PRIVATE "${CGOS}")
# as cgos: the active theme's palette goes on the way to the display (theme.c)
target_link_options(eact PRIVATE -Wl,--wrap=dupdate -Wl,--wrap=cg_update_rect)
# ... a crash and abort() leave a record for CG100P.LOG (elog.c)
target_link_options(eact PRIVATE -Wl,--wrap=cu_panic_show -Wl,--wrap=abort)
# ... and the same flags, file by file (cgos/CMakeLists.txt says why): they must be the same everywhere to be inlined
foreach(f src/main.c ${EACT_SOURCES})
  get_filename_component(n "${f}" NAME_WE)
  if(NOT n MATCHES "^(g3d_draw|cudb_img|theme|inflate|keywait|boot)$")
    set_property(SOURCE "${f}" APPEND PROPERTY COMPILE_OPTIONS -fno-move-loop-invariants -fno-tree-loop-im -fno-tree-dominator-opts -fno-caller-saves -fmerge-all-constants -fno-tree-sra -fno-reorder-blocks -fno-tree-pre -frename-registers -fno-tree-forwprop -fno-optimize-sibling-calls)
    if(n MATCHES "^(sci.*|x_formula|x_freebody|x_solve|x_eqx|x_alg|x_mech|x_statnotes|catalog)$")          # (LATE, above)
      set_property(SOURCE "${f}" APPEND PROPERTY COMPILE_OPTIONS -fno-merge-constants)
      if(NOT n MATCHES "^(x_formula|x_freebody|catalog)$")
        set_property(SOURCE "${f}" APPEND PROPERTY COMPILE_OPTIONS -fno-inline-small-functions)
      endif()
    elseif(NOT n MATCHES "^(boot|main|coldstr|inflate|theme|elog|keywait|rigcfg)$")
      set_property(SOURCE "${f}" APPEND PROPERTY COMPILE_OPTIONS -flto)
    endif()
  endif()
endforeach()
target_link_options(eact PRIVATE -Wl,-O2 -flto=auto)
