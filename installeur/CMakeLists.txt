# L'installeur de Classic Mac Tools (application 68k), avec Retro68 :
#   cmake -S installeur -B build/installeur -DCMAKE_TOOLCHAIN_FILE=<Retro68>/m68k-apple-macos/cmake/retro68.toolchain.cmake
#   cmake --build build/installeur   -> Installer.bin (MacBinary), sans son paquet
# puis outils/faire_installeur.py y met les outils et fait le .sit.
cmake_minimum_required(VERSION 3.10)
project(Installer C)
add_application(Installer
    installeur.c
    installeur.r
    CREATOR "CMTi")
target_compile_options(Installer PRIVATE -Os -ffunction-sections -fexec-charset=MACINTOSH -Wno-multichar -Wall -Wno-pointer-sign)
set_target_properties(Installer PROPERTIES LINK_FLAGS "-Wl,-gc-sections")
