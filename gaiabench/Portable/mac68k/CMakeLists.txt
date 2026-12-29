# GaiaBench_68k — le même programme que GaiaBench_Altivec, pour le 68k (68020 à 68040, System 7.1 à Mac OS 9.2), chaîne Retro68 :
#   bash gaiabench/construire.sh <dossier>      (ou : cmake <ce dossier> -DCMAKE_TOOLCHAIN_FILE=<toolchain>/m68k-apple-macos/cmake/retro68.toolchain.cmake)
cmake_minimum_required(VERSION 3.10)
project(GaiaBench_68k C)
find_package(Python3 COMPONENTS Interpreter REQUIRED)
set(P ${CMAKE_CURRENT_SOURCE_DIR}/..)
set(B ${CMAKE_CURRENT_BINARY_DIR})
configure_file(${P}/Monde.bin ${B}/Monde.dat COPYONLY)
add_custom_command(OUTPUT ${B}/cas68k.dat
    COMMAND ${Python3_EXECUTABLE} -I ${P}/sonde68k/gen_cases.py ${B}
    DEPENDS ${P}/sonde68k/gen_cases.py)
# $$read lit à côté du .r : il est recopié là, et daté d'après les cas (sinon une ancienne ressource resterait en place)
add_custom_command(OUTPUT ${B}/gaiabench68k.r
    COMMAND ${CMAKE_COMMAND} -E copy ${CMAKE_CURRENT_SOURCE_DIR}/gaiabench68k.r ${B}/gaiabench68k.r
    COMMAND ${CMAKE_COMMAND} -E touch ${B}/gaiabench68k.r
    DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/gaiabench68k.r ${B}/cas68k.dat ${P}/Monde.bin)
# Deux façons de compiler dans un seul programme (pont68k.h dit pourquoi) :
#   ENTIERS : tout 68020, sans une instruction du coprocesseur (avec -m68020 seul, gcc s'en sert : la Sonde 68k 1 s'arrêtait partout) ;
#   CALCULS : le 68040 et son coprocesseur ; fp2 et fp3 sont perdus à chaque appel, comme le veut le Mac (gcc, lui, les croit gardés).
# -fno-caller-saves (40) : avec « fp2 et fp3 perdus », gcc 16.1 les range avant un appel et les reprend faux ; la carte du gaz sortait fausse
# (empreinte f53f1dc5 au lieu d'accb6a0a) et les images noires (Alex, Basilisk II r82 et r88, 29 déc.). Le gcc 13 des bancs n'a pas ce défaut :
# essais.sh rejoue donc les vrais fichiers objets, que construire.sh met dans brut/calculs.
set(ENTIERS ${P}/mac9/main_sonde_mac9.c ${P}/mac9/commun_mac9.c ${P}/mac9/composants.c ${P}/mac9/fenetres.c ${P}/mac9/essai_niveau.c
    essai_sonde68k.c remplacants68k.c texte68k.c ${P}/mac9/crc68k.c ${P}/sonde68k/coeur68k.c ${P}/sonde68k/vitesse68k.c)
set(CALCULS pont68k.c ${P}/noyau.c ${P}/monde.c ${P}/maths.c ${P}/sonde.c)
add_application(GaiaBench_68k ${ENTIERS} ${P}/mac9/essai_monde.c ${CALCULS} ${P}/sonde68k/fpu68k.c ${B}/gaiabench68k.r CREATOR "GVsn")
target_compile_options(GaiaBench_68k PRIVATE -O2 -m68020 -ffunction-sections -Wno-multichar)
set_source_files_properties(${ENTIERS} ${P}/mac9/essai_monde.c PROPERTIES COMPILE_OPTIONS "-msoft-float")
set_source_files_properties(${P}/mac9/crc68k.c PROPERTIES COMPILE_OPTIONS "-msoft-float;-fomit-frame-pointer;-ffreestanding;-fno-builtin")
set_source_files_properties(${CALCULS} PROPERTIES COMPILE_OPTIONS
    "-m68040;-ffp-contract=off;-fcall-used-fp2;-fcall-used-fp3;-fno-caller-saves;-include;${CMAKE_CURRENT_SOURCE_DIR}/pont68k.h")
set_target_properties(GaiaBench_68k PROPERTIES LINK_FLAGS "-Wl,-gc-sections")
add_custom_command(TARGET GaiaBench_68k POST_BUILD
    COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/verifier.py ${CMAKE_OBJDUMP} $<TARGET_FILE:GaiaBench_68k>.gdb ${B}/CMakeFiles/GaiaBench_68k.dir)
