# Plume - traduction (et bientôt chat) avec Claude, pour Mac OS 9 (PowerPC).
# cmake -S . -B build/ppc -DCMAKE_TOOLCHAIN_FILE=<Retro68>/build/toolchain/powerpc-apple-macos/cmake/retroppc.toolchain.cmake
cmake_minimum_required(VERSION 3.12)
project(Plume C)
set(CMAKE_C_STANDARD 99)
set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -O2")   # -O2 partout (pas de -O3)

# Arborescence commune : ../commun (code partagé avec Iconizer et Convertir
# WebP), ../third_party (bibliothèques), ../outils
set(R ${CMAKE_SOURCE_DIR}/..)
set(CERT ${R}/third_party/certainly)

# BearSSL (via Certainly) et Certainly lui-même. Racines de confiance :
# src/ca_racines.c (29, voir outils/gen_racines.py) au lieu des 10 de
# Certainly (ca_roots.c) : sites ordinaires de l'onglet Web (1.0d15).
add_subdirectory(${CERT}/bearssl ${CMAKE_BINARY_DIR}/bearssl)
add_library(certainly STATIC
    ${CERT}/src/certainly.c ${CERT}/src/ot_transport.c ${CERT}/src/entropy.c
    ${CMAKE_SOURCE_DIR}/src/ca_racines.c ${CERT}/src/tls13_keysched.c ${CERT}/src/tls13_record.c
    ${CERT}/src/tls13_handshake.c)
target_include_directories(certainly PUBLIC ${CERT}/include PRIVATE ${CERT}/src ${CERT}/bearssl/inc)
target_compile_options(certainly PRIVATE "SHELL:-include Files.h" "SHELL:-include Events.h" -O0)
target_compile_options(bearssl PRIVATE -O2 -ffp-contract=off)
# BearSSL optimisé (1.0d8) : validé par tests/tls_ppc (même source, PowerPC
# 32 bits sous qemu-ppc, contre OpenSSL : RSA et ECDSA, X25519, P-256, P-384,
# P-521, AES-GCM 128 et 256, reprise de session, 219 Ko vérifiés à l'octet).
# Certainly reste en -O0, comme son auteur l'a validé.
target_link_libraries(certainly PRIVATE bearssl
    PUBLIC OpenTransportLib OpenTransportAppPPC OpenTptInternetLib OpenTptInetPPC)

# Ressources : source UTF-8 -> MacRoman pour Rez
add_custom_command(OUTPUT ${CMAKE_BINARY_DIR}/plume_mr.r ${CMAKE_BINARY_DIR}/icone.r
    COMMAND iconv -f UTF-8 -t MACINTOSH ${CMAKE_SOURCE_DIR}/res/plume.r > ${CMAKE_BINARY_DIR}/plume_mr.r
    COMMAND ${CMAKE_COMMAND} -E copy ${CMAKE_SOURCE_DIR}/res/icone.r ${CMAKE_BINARY_DIR}/icone.r
    DEPENDS ${CMAKE_SOURCE_DIR}/res/plume.r ${CMAKE_SOURCE_DIR}/res/icone.r)
list(APPEND REZ_INCLUDE_PATH ${CMAKE_BINARY_DIR})

# Onglet Images : coeur commun avec Iconizer et Convertir WebP (../commun), décodeur
# libwebp seul + demux (liste reprise de makefile.unix), stb (PNG, JPEG, GIF)
set(W ${R}/third_party/libwebp)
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
set(PARTAGE ${R}/commun/cv_core.c ${R}/commun/cv_jpeg.c ${R}/commun/cv_altivec.c ${R}/commun/cv_mem_mac.c
    ${R}/commun/cv_icone.c ${R}/commun/cv_icone_mac.c)
# Tous les blocs de libwebp et de stb passent par cv_mem_* (mémoire temporaire)
set_source_files_properties(${W}/src/utils/utils.c PROPERTIES
    COMPILE_DEFINITIONS "malloc=cv_mem_malloc;calloc=cv_mem_calloc;free=cv_mem_free")
# Images : -O2 (vitesse), -ffp-contract=off (JPEG identique à celui de stb,
# vérifié octet par octet dans les tests de Convertir WebP)
set_property(SOURCE ${WEBP_SRC} ${PARTAGE} APPEND PROPERTY COMPILE_OPTIONS
    -O2 -ffp-contract=off -ffunction-sections -w)
# AltiVec : seul cv_altivec.c est compilé avec -maltivec (instructions
# vectorielles exécutées seulement si Gestalt dit que le processeur en a)
set_property(SOURCE ${R}/commun/cv_altivec.c APPEND PROPERTY COMPILE_OPTIONS
    -maltivec -mcpu=7400 -Wa,-maltivec -I${R}/third_party/altivec)

add_application(Plume
    src/plume.c src/requete.c src/api.c src/texte.c src/prefs.c src/journal.c src/format.c src/conv.c
    src/images.c src/web.c src/web_doc.c ${R}/commun/reseau.c ${R}/commun/image_mac.c ${R}/commun/glisser.c ${R}/commun/menu_texte.c
    ${PARTAGE} ${WEBP_SRC}
    ${CERT}/examples/postman/http.c
    ${CMAKE_BINARY_DIR}/plume_mr.r
    CREATOR Plum)
target_include_directories(Plume PRIVATE src ${CERT}/src ${R}/commun ${R}/third_party/jsmn ${CERT}/examples/postman
    ${W} ${W}/src ${R}/third_party/stb)
target_compile_definitions(Plume PRIVATE CV_MEM_EXTERNE CV_AVEC_ALTIVEC CV_AVEC_GIF)
target_compile_options(Plume PRIVATE -Os -Wall -Wno-unused-parameter -Wno-multichar)
set_target_properties(Plume PROPERTIES LINK_FLAGS "-Wl,-gc-sections")
target_link_libraries(Plume certainly AppearanceLib ControlsLib m)
