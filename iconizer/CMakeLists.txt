# Droplet « Iconizer » pour Mac OS 9 / Classic (PowerPC), suite de Convertir WebP 1.3.
# cmake -S iconizer -B build/iconizer -DCMAKE_TOOLCHAIN_FILE=<retro68>/toolchain/powerpc-apple-macos/cmake/retroppc.toolchain.cmake
cmake_minimum_required(VERSION 3.9)
project(Iconizer C)

set(RACINE ${CMAKE_CURRENT_SOURCE_DIR}/..)
set(W ${RACINE}/third_party/libwebp)

# Décodeur libwebp seul + demux (liste reprise de makefile.unix)
file(READ ${W}/makefile.unix MAKEFILE)
set(WEBP_SRC)
foreach(groupe DEC_OBJS DSP_DEC_OBJS UTILS_DEC_OBJS DEMUX_OBJS)
    string(REGEX MATCH "${groupe} = \\\\\n([^\n]*\\\\\n)*" bloc "${MAKEFILE}")
    string(REGEX MATCHALL "src/[a-z_/0-9]+\\.o" objs "${bloc}")
    foreach(o ${objs})
        string(REGEX REPLACE "\\.o$" ".c" c ${o})
        list(APPEND WEBP_SRC ${W}/${c})
    endforeach()
endforeach()

list(APPEND REZ_INCLUDE_PATH ${CMAKE_CURRENT_SOURCE_DIR})
# Mémoire : tous les blocs de libwebp et de stb passent par cv_mem_* (cv_mem_mac.c),
# qui prend les gros dans la mémoire libre du Mac plutôt que dans la partition.
set_source_files_properties(${W}/src/utils/utils.c PROPERTIES
    COMPILE_DEFINITIONS "malloc=cv_mem_malloc;calloc=cv_mem_calloc;free=cv_mem_free")

# AltiVec : seul cv_altivec.c est compilé avec -maltivec (instructions
# vectorielles exécutées seulement si Gestalt dit que le processeur en a).
set_source_files_properties(${RACINE}/commun/cv_altivec.c PROPERTIES
    COMPILE_OPTIONS "-maltivec;-mcpu=7400;-Wa,-maltivec;-I${RACINE}/third_party/altivec")

add_application(Iconizer
    iconizer.c
    ${RACINE}/commun/cv_mem_mac.c
    ${RACINE}/commun/cv_core.c
    ${RACINE}/commun/cv_jpeg.c
    ${RACINE}/commun/cv_altivec.c
    ${RACINE}/commun/cv_icone.c
    ${RACINE}/commun/cv_icone_mac.c
    ${RACINE}/commun/cv_apercu.c
    ${WEBP_SRC}
    iconizer.r
    CREATOR WbCv
)
target_compile_definitions(Iconizer PRIVATE CV_MEM_EXTERNE CV_AVEC_ALTIVEC CV_AVEC_GIF)
target_include_directories(Iconizer PRIVATE
    ${RACINE}/commun ${W} ${W}/src ${RACINE}/third_party/stb ${CMAKE_CURRENT_SOURCE_DIR})
set_target_properties(Iconizer PROPERTIES COMPILE_OPTIONS "-O2;-ffp-contract=off;-ffunction-sections;-Wall;-Wno-multichar")
set_target_properties(Iconizer PROPERTIES LINK_FLAGS "-Wl,-gc-sections")
target_link_libraries(Iconizer AppearanceLib ControlsLib m)
