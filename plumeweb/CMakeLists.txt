# PlumeWeb - navigateur léger pour Mac OS 9 (PowerPC).
# cmake -S . -B build/ppc -DCMAKE_TOOLCHAIN_FILE=<Retro68>/build/toolchain/powerpc-apple-macos/cmake/retroppc.toolchain.cmake
cmake_minimum_required(VERSION 3.12)
project(PlumeWeb C)
set(CMAKE_C_STANDARD 99)
set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -O2")

set(R ${CMAKE_SOURCE_DIR}/..)
set(CERT ${R}/third_party/certainly)
set(PLUME ${R}/plume/src)
# Le moteur de page et le réseau : communs avec Plume (docs/manual.txt, 6f, « Un seul code »)
set(WEB ${R}/commun/web)

# -DLIBRE=ON : sans rien d'Apple (../commun/entetes_libres, ../commun/ot_libre.c) : c'est ce que fait construire.sh
option(LIBRE "en-têtes libres à la place des Universal Interfaces" OFF)
if(LIBRE)
    include_directories(${R}/commun/entetes_libres)
endif()

# Chiffrement : comme Plume (Certainly et BearSSL), avec toutes les racines du
# magasin de Mozilla (commun/web/racines.c, outils/gen_racines.py --toutes) et
# les chaînes de certificats remises en ordre (commun/web/nav_x509.c).
add_subdirectory(${CERT}/bearssl ${CMAKE_BINARY_DIR}/bearssl)
add_library(certainly STATIC
    ${CERT}/src/certainly.c ${CERT}/src/ot_transport.c ${CERT}/src/entropy.c
    ${WEB}/racines.c ${WEB}/nav_x509.c ${CERT}/src/tls13_keysched.c ${CERT}/src/tls13_record.c
    ${CERT}/src/tls13_handshake.c)
target_include_directories(certainly PUBLIC ${CERT}/include PRIVATE ${CERT}/src ${CERT}/bearssl/inc ${WEB})
target_compile_definitions(certainly PRIVATE CERTAINLY_X509_ORDRE CERTAINLY_SESSIONS=12)
target_compile_options(certainly PRIVATE "SHELL:-include Files.h" "SHELL:-include Events.h" -O0)
target_compile_options(bearssl PRIVATE -O2 -ffp-contract=off)
if(PONT)
    target_link_libraries(certainly PRIVATE bearssl)
    set_source_files_properties(${CERT}/src/ot_transport.c PROPERTIES COMPILE_DEFINITIONS "ot_transport_pump=ot_transport_pump_vrai")
else()
    target_link_libraries(certainly PRIVATE bearssl
        PUBLIC OpenTransportLib OpenTptInternetLib)
    if(NOT LIBRE)
        target_link_libraries(certainly PUBLIC OpenTransportAppPPC OpenTptInetPPC)
    endif()
endif()

# Ressources : source UTF-8 -> MacRoman pour Rez
add_custom_command(OUTPUT ${CMAKE_BINARY_DIR}/navigateur_mr.r ${CMAKE_BINARY_DIR}/icones.r
    COMMAND iconv -f UTF-8 -t MACINTOSH ${CMAKE_SOURCE_DIR}/res/plumeweb.r > ${CMAKE_BINARY_DIR}/navigateur_mr.r
    COMMAND ${CMAKE_COMMAND} -E copy ${CMAKE_SOURCE_DIR}/res/icones.r ${CMAKE_BINARY_DIR}/icones.r
    DEPENDS ${CMAKE_SOURCE_DIR}/res/plumeweb.r ${CMAKE_SOURCE_DIR}/res/icones.r)
list(APPEND REZ_INCLUDE_PATH ${CMAKE_BINARY_DIR})
if(LIBRE)
    list(APPEND REZ_INCLUDE_PATH ${R}/commun/entetes_libres)
endif()

# Images : le coeur commun (../commun), libwebp (décodeur seul), stb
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
set_source_files_properties(${W}/src/utils/utils.c PROPERTIES
    COMPILE_DEFINITIONS "malloc=cv_mem_malloc;calloc=cv_mem_calloc;free=cv_mem_free")
set_property(SOURCE ${WEBP_SRC} ${PARTAGE} APPEND PROPERTY COMPILE_OPTIONS
    -O2 -ffp-contract=off -ffunction-sections -w)
set_property(SOURCE ${R}/commun/cv_altivec.c APPEND PROPERTY COMPILE_OPTIONS
    -maltivec -mcpu=7400 -Wa,-maltivec -I${R}/third_party/altivec)

# Essais dans un émulateur sans réseau : -DESSAI=ON remplace le réseau par des
# fichiers (tests/reseau_local.c) ; ni Certainly ni Open Transport.
option(ESSAI "réseau remplacé par un dossier de fichiers" OFF)
# -DPONT=ON : tout le vrai réseau (nav_net.c, Certainly, BearSSL), seul Open
# Transport est remplacé par des fichiers reliés à des sockets (tests/hote/pont.py).
option(PONT "Open Transport remplacé par un pont vers la machine hôte" OFF)
# -DPORTE=ON (avec PONT) : en plus, la porte 'SSSh' de ShapeShiftShaver, vers le module
# ../commun/hote_web tournant sous Linux (tests/porte_pont.c, tests/hote/porte.c).
option(PORTE "la porte du Web par l'hôte, par le même pont" OFF)
if(ESSAI)
    set(RESEAU tests/reseau_local.c tests/manques.c)
elseif(PONT)
    set(RESEAU ${WEB}/nav_net.c ${R}/commun/reseau.c tests/ot_pont.c tests/manques.c)
    if(PORTE)
        list(APPEND RESEAU tests/porte_pont.c)
        set_source_files_properties(${R}/commun/reseau.c PROPERTIES COMPILE_DEFINITIONS "Gestalt=gestalt_essai")
    endif()
else()
    set(RESEAU ${WEB}/nav_net.c ${R}/commun/reseau.c ${R}/commun/ot_libre.c)
endif()

add_application(PlumeWeb
    src/plumeweb.c src/nav_onglet.c ${R}/commun/glisser.c ${R}/commun/menu_texte.c
    ${WEB}/nav_page.c ${WEB}/nav_ff.c ${WEB}/nav_vue.c ${WEB}/nav_interne.c ${WEB}/nav_html.c ${WEB}/nav_css.c
    ${WEB}/nav_doc.c ${WEB}/nav_mise.c ${WEB}/nav_url.c ${WEB}/nav_gzip.c ${RESEAU}
    ${PLUME}/texte.c ${PLUME}/journal.c ${R}/commun/image_mac.c
    ${PARTAGE} ${WEBP_SRC}
    ${CMAKE_BINARY_DIR}/navigateur_mr.r
    CREATOR PlWb)
target_include_directories(PlumeWeb PRIVATE src ${WEB} ${CERT}/src ${CERT}/include ${R}/commun ${W} ${W}/src ${R}/third_party/stb)
target_compile_definitions(PlumeWeb PRIVATE CV_MEM_EXTERNE CV_AVEC_ALTIVEC CV_AVEC_GIF MAX_GROS=600
    JOURNAL_NOM="PlumeWeb Journal" JOURNAL_VERSION="PlumeWeb 1.0b9")
target_compile_options(PlumeWeb PRIVATE -Os -Wall -Wno-unused-parameter -Wno-multichar)
set_target_properties(PlumeWeb PROPERTIES LINK_FLAGS "-Wl,-gc-sections")
if(ESSAI)
    target_link_libraries(PlumeWeb AppearanceLib ControlsLib m)
else()
    target_link_libraries(PlumeWeb certainly AppearanceLib ControlsLib m)
endif()
