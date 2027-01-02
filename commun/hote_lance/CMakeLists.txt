# lanceur.c (68k, Mac OS 7.5 à 9.2.2) : docker, voir construire.sh
cmake_minimum_required(VERSION 3.10)
project(Lanceur C)
add_application(Lanceur lanceur.c lanceur.r CREATOR "HLan")
target_compile_options(Lanceur PRIVATE -Os -m68000 -ffunction-sections -Wno-multichar -Wall -Wno-pointer-sign)
set_target_properties(Lanceur PROPERTIES LINK_FLAGS "-Wl,-gc-sections")
