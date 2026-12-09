# Super alias : une application PowerPC (code dans la fourche de données) dont
# outils/faire_super_alias.py assemble les ressources et l'archive (cible « paquet »).
# cmake -S super-alias -B build/super-alias -DCMAKE_TOOLCHAIN_FILE=<Retro68>/build/toolchain/powerpc-apple-macos/cmake/retroppc.toolchain.cmake
# cmake --build build/super-alias      ->  build/super-alias/Super alias dN.sit
cmake_minimum_required(VERSION 3.9)
project(SuperAlias C)

add_executable(superalias src/super_alias.c src/coffre.c)
set_target_properties(superalias PROPERTIES COMPILE_OPTIONS "-O2;-Wall;-Wno-multichar;-ffunction-sections")
set_target_properties(superalias PROPERTIES LINK_FLAGS "-Wl,-gc-sections")
add_custom_command(OUTPUT superalias.pef COMMAND ${MAKE_PEF} superalias -o superalias.pef DEPENDS superalias)

file(READ ${CMAKE_CURRENT_SOURCE_DIR}/outils/faire_super_alias.py FAIRE)
string(REGEX MATCH "VERSION = '(d[0-9]+)'" _ "${FAIRE}")
set(SIT "Super alias ${CMAKE_MATCH_1}.sit")
add_custom_command(OUTPUT ${SIT}
    COMMAND python3 -I ${CMAKE_CURRENT_SOURCE_DIR}/outils/faire_super_alias.py superalias.pef ${SIT}
            --fourche SuperAlias.rsrc --apercus apercus
    DEPENDS superalias.pef outils/faire_super_alias.py res/icones.txt "doc/Super alias ${CMAKE_MATCH_1} - Lisez-moi.txt")
add_custom_target(paquet ALL DEPENDS ${SIT})
