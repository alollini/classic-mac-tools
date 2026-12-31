# UX fixer : deux fragments PowerPC (INIT et tableau de bord), assemblés en un
# fichier 'cdev' par outils/faire_tdb.py (cible « paquet »).
# cmake -S ux-fixer -B build/ux-fixer -DCMAKE_TOOLCHAIN_FILE=<Retro68>/build/toolchain/powerpc-apple-macos/cmake/retroppc.toolchain.cmake
# cmake --build build/ux-fixer      ->  build/ux-fixer/UX fixer dN.sit
cmake_minimum_required(VERSION 3.9)
project(UXfixer C)

# Code accéléré : pas d'application, juste un fragment dont le point d'entrée
# est la fonction appelée par Mixed Mode (-e). -gc-sections retire le reste.
set(COMMUN src/reglages.c src/glisse.c)
add_executable(init src/init.c src/coins.c src/fenetres.c src/bureau.c src/images.c src/expose.c src/places.c ${COMMUN})
add_executable(panneau src/panneau.c ${COMMUN})
foreach(f init panneau)
    set_target_properties(${f} PROPERTIES COMPILE_OPTIONS "-Os;-Wall;-Wno-multichar;-ffunction-sections")
    add_custom_command(OUTPUT ${f}.pef COMMAND ${MAKE_PEF} ${f} -o ${f}.pef DEPENDS ${f})
endforeach()
set_target_properties(init PROPERTIES LINK_FLAGS "-Wl,-eDemarrer -Wl,-gc-sections")
set_target_properties(panneau PROPERTIES LINK_FLAGS "-Wl,-ePanneau -Wl,-gc-sections")

file(READ ${CMAKE_CURRENT_SOURCE_DIR}/outils/faire_tdb.py FAIRE)
string(REGEX MATCH "VERSION = '(d[0-9]+)'" _ "${FAIRE}")
set(SIT "UX fixer ${CMAKE_MATCH_1}.sit")
# d13 : le début des deux codes, en 68k (depart68k.c) : ni bibliothèque ni variable, donc rien à lier ; pour 68000
get_filename_component(R68BIN "${CMAKE_C_COMPILER}" DIRECTORY)
foreach(f init panneau)
    set(o "")
    if(f STREQUAL init)
        set(o -DPOUR_INIT)
    endif()
    add_custom_command(OUTPUT ${f}68.bin
        COMMAND ${R68BIN}/m68k-apple-macos-gcc -Os -m68000 -msoft-float -fomit-frame-pointer -ffreestanding -fno-builtin -fno-toplevel-reorder --param=min-pagesize=0 -Wall -Wno-multichar ${o} -c ${CMAKE_CURRENT_SOURCE_DIR}/src/depart68k.c -o ${f}68.o
        COMMAND ${R68BIN}/m68k-apple-macos-objcopy -O binary -j .text ${f}68.o ${f}68.bin
        DEPENDS src/depart68k.c)
endforeach()
add_custom_command(OUTPUT ${SIT}
    COMMAND python3 -I ${CMAKE_CURRENT_SOURCE_DIR}/outils/faire_tdb.py init.pef panneau.pef init68.bin panneau68.bin ${SIT}
            --fourche UXfixer.rsrc --apercus apercus
    DEPENDS init.pef panneau.pef init68.bin panneau68.bin outils/faire_tdb.py "doc/UX fixer ${CMAKE_MATCH_1} - Read Me.txt")
add_custom_target(paquet ALL DEPENDS ${SIT})
