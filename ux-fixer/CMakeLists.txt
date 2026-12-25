# UX fixer : deux fragments PowerPC (INIT et tableau de bord), assemblés en un
# fichier 'cdev' par outils/faire_tdb.py (cible « paquet »).
# cmake -S ux-fixer -B build/ux-fixer -DCMAKE_TOOLCHAIN_FILE=<Retro68>/build/toolchain/powerpc-apple-macos/cmake/retroppc.toolchain.cmake
# cmake --build build/ux-fixer      ->  build/ux-fixer/UX fixer dN.sit
cmake_minimum_required(VERSION 3.9)
project(UXfixer C)

# Code accéléré : pas d'application, juste un fragment dont le point d'entrée
# est la fonction appelée par Mixed Mode (-e). -gc-sections retire le reste.
set(COMMUN src/reglages.c src/glisse.c)
add_executable(init src/init.c src/coins.c src/fenetres.c src/bureau.c src/expose.c src/places.c ${COMMUN})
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
add_custom_command(OUTPUT ${SIT}
    COMMAND python3 -I ${CMAKE_CURRENT_SOURCE_DIR}/outils/faire_tdb.py init.pef panneau.pef ${SIT}
            --fourche UXfixer.rsrc --apercus apercus
    DEPENDS init.pef panneau.pef outils/faire_tdb.py "doc/UX fixer ${CMAKE_MATCH_1} - Lisez-moi.txt")
add_custom_target(paquet ALL DEPENDS ${SIT})
