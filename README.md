# Classic Mac tools: Plume, Iconizer, Convertir WebP, Alex grey, UX fixer, Super alias

Small tools for working with today's web and images on PowerPC Macs running
Mac OS 9 (and Classic on Mac OS X Tiger), plus their companions for modern
macOS and Linux. Written for the daily work of Espace Lollini
(astrophilately), with Photoshop and Quark XPress on Mac OS 9.

| Tool | Runs on | What it does | Ready-made file |
|---|---|---|---|
| **Plume** 1.0d23 | Mac OS 8.5 to 9.2.2, Classic (PowerPC), SheepShaver | Claude (Anthropic) on Mac OS 9: chat, translation, rewriting; a text-mode web tab (French and English Wikipedia, RocketLaunch.Live, Spaceflight Now, Espace Lollini, Action Retro's FrogFind, ordinary pages over https or http, read as Lynx would) whose large-enough page images fill the Images tab; Wikimedia Commons image search. A download cut on the way is still saved, and said so (red bottom on its icon). Commons images in Max, Large (3840 px) or Medium (1920 px) size. A locked or full disk is seen before downloading | [`downloads/Plume d23.sit`](downloads/) |
| **Iconizer** d9 | Mac OS 9.0.4 to 9.2.2, Classic (PowerPC), SheepShaver | Droplet: walks a whole folder hierarchy, converts WebP to JPG/PNG, gives every JPG, PNG and GIF a custom 32 x 32 icon made from the image, sets Mac OS 9 names and file types. JPG and PNG keep only the image and the icon; GIF keep their other resources. Incomplete images (cut downloads) are reported, their icon showing the missing part in pure red. JPEGs of 1024 px and more are read at 1/8 scale: 64 times less memory, 2 to 18 times faster, same icon. A locked volume (or a read-only share) is seen before starting, and said. EPS files can get the same icon, made from the preview they already carry for QuarkXPress (asked first, No by default; the preview is kept as is) | [`downloads/Iconizer d9.sit`](downloads/) |
| **Convertir WebP** v3 | macOS (droplet), Linux | Converts WebP and AVIF to JPG (quality 99, 4:4:4) or PNG when transparent; names kept Mac OS 9 compatible (31 characters, MacRoman). On Linux, files arriving in the Downloads folder are converted automatically | [`downloads/Convertir-WebP-v3.zip`](downloads/) |
| **UX fixer** d4 | Mac OS 8.5 to 9.2.2, Classic (PowerPC), SheepShaver | A control panel, first module of a planned "UX fixer": windows move with their contents instead of the grey outline, 30 frames per second, also at the screen edge and in applications that drag windows themselves (DragGrayRgn). Only the active window, when nothing covers it; Command held, an excluded application or any doubt gives the usual outline, and the panel counts why. Optional: let the other applications redraw what the moving window uncovers. Written from scratch (nothing from Power Windows). Test version | [`downloads/UX fixer d4.sit`](downloads/) |
| **Super alias** d4 | Mac OS 9 (PowerPC), SheepShaver | Makes icons that mount an AppleShare volume over TCP/IP in one double-click, where AppleTalk does not reach (SheepShaver): no Chooser, no retyping, ordinary aliases no longer needed. Server address, volume, name and password are encrypted in each icon (ChaCha20-Poly1305, 256-bit key); the key stays on the Mac, so a copied icon reveals nothing. The volume is picked from the server's own list. A server that is off or unreachable is reported within 17 seconds; a running server that AppleShare refuses because its ping check fails (emulator network) is named as such, with the remedy in the Read Me. Test version | [`downloads/Super alias d4.sit`](downloads/) |
| **Alex grey** (final) | Kaleidoscope 2.x on Mac OS 9 (tested on 9.0.4 and real Macs) | A Kaleidoscope scheme: a quiet grey Platinum with plain title bars (no stripes on windows, dialogs, alerts and floating palettes) and plain scroll thumbs. It carries its own Platinum colours, so dialogs and tabs are right from startup (near-empty schemes such as "a greyscale kaleidoscope" show white backgrounds and flat tabs until reselected). All 18 accent colours (menu highlight, scroll thumbs, progress bars); Sapphire recommended. Optional green arrow cursor. Every picture is drawn by `alex-grey/faire_alex_grey.py` | [`downloads/Alex grey.sit`](downloads/) |

Development versions ("d" = development): tested on Mac OS 9.0.4 in
SheepShaver (Mac mini M4) and in Classic on Mac OS X 10.4 Tiger (Mac mini G4,
Power Mac G5). Try Iconizer on a copy of a folder first.

The user guides are plain text files inside each archive: French for all
three tools, English too for Plume.

Plume needs your own Claude API key (https://console.anthropic.com), billed
by use. The key is stored in Plume's preferences file on the Mac and is sent
only to Anthropic.

Plume introduces itself the same way to every server, on Mac OS 9, in
SheepShaver or under Classic: `Plume/1.0d23 (alollini's Plume browser;
Macintosh; PPC Mac OS 9.0.4; +https://www.espacelollini.com/) Certainly/BearSSL`.

## Releases

Ready-made archives are also published as GitHub releases. The workflow
`.github/workflows/publier.yml` (Actions tab, "Build and release", Run
workflow) runs the Linux test suites on GitHub's servers and packages the
tested archives from `downloads/`; with "publish" checked it creates the
release. Plume and Iconizer are PowerPC applications built with Retro68 and
Apple's Universal Interfaces, which cannot be redistributed, so they are not
recompiled in the cloud: the published archives are the ones built and tried
on the Macs.

## Note for SheepShaver users: AltiVec

SheepShaver's AltiVec interpreter (Kheperix) computes some instructions
wrongly when the destination register is also a source (`vmrghh v1,v0,v1`,
`vperm`, `vsldoi`, `vpk*`, `vupkh*`...). A real G4 gets them right. JPEGs
encoded with AltiVec under SheepShaver came out with a grid of dots. Since
Iconizer d3 and Plume d14, the code avoids these cases, tests the AltiVec
encoder on a reference image at start-up and falls back to plain C if the
result is wrong. Iconizer also compares each converted copy with the original
before deleting a WebP.

## Repository layout

```
commun/           shared core, C99 without the Toolbox: format detection,
                  WebP/PNG/JPEG/GIF decoding, JPEG encoder (byte-identical to
                  stb_image_write) with AltiVec, 32 x 32 icons (same bytes as
                  Pillow), MacRoman names, temporary memory on Mac OS 9
plume/            Plume: src/, res/ (Rez), doc/ (user guides), tests/,
                  patches/certainly-plume.diff
iconizer/         Iconizer: iconizer.c, resources, guide, design notes, tests/
alex-grey/        Alex grey: faire_alex_grey.py (draws the scheme, builds
                  the archive), Read Me, green arrow cursor, tests/
ux-fixer/         UX fixer: src/ (INIT and control panel, PowerPC),
                  outils/faire_tdb.py (assembles the control panel and its
                  archive), doc/ (guide, design choices), tests/
super-alias/      Super alias: src/ (application, encryption, AppleShare
                  mount record), outils/faire_super_alias.py (resources and
                  archive), res/icones.txt, doc/, tests/ (sim/: the whole
                  application on a simulated Mac)
convertir-webp/   webpconv_unix.c (Linux and macOS), build and installer
                  scripts, guides, tests/
outils/           packaging (StuffIt "SIT!" archives, MacBinary), icon test
                  kit, MacRoman tables, Plume's root certificates
third_party/      included: stb (public domain / MIT), altivec.h (from GCC)
downloads/        ready-made archives
LISEZMOI.txt      detailed technical overview (French)
```

Comments in the code are in French.

## Building

Mac OS 9 programs are built with [Retro68](https://github.com/autc04/Retro68)
and the Universal Interfaces 3.4.2:

```
build-toolchain.bash --no-68k --skip-thirdparty --universal --ninja
```

UX fixer and Super alias use only the open-source Multiversal Interfaces
(`build-toolchain.bash --no-68k --no-carbon --multiversal --ninja`).

Fetch the libraries that are not included:

```
git clone --depth 1 --branch v1.6.0 https://github.com/webmproject/libwebp.git third_party/libwebp
git clone https://github.com/minorbug/Certainly.git third_party/certainly
(cd third_party/certainly && git checkout 1cb5848 && git apply ../../plume/patches/certainly-plume.diff)
git clone https://github.com/zserge/jsmn.git third_party/jsmn
```

Then, from the repository root:

```
T=<Retro68>/build/toolchain/powerpc-apple-macos/cmake/retroppc.toolchain.cmake
cmake -S plume -B build/plume -DCMAKE_TOOLCHAIN_FILE=$T && cmake --build build/plume
cmake -S iconizer -B build/iconizer -DCMAKE_TOOLCHAIN_FILE=$T && cmake --build build/iconizer
cmake -S ux-fixer -B build/ux-fixer -DCMAKE_TOOLCHAIN_FILE=$T && cmake --build build/ux-fixer
cmake -S super-alias -B build/super-alias -DCMAKE_TOOLCHAIN_FILE=$T && cmake --build build/super-alias
bash convertir-webp/build.sh linux        # or macos-arm64, macos-x86_64 (zig: pip install ziglang)
bash convertir-webp/make_mac_installer.sh
```

Packaging into StuffIt archives (`outils/paquet_sit.py`) is described in
`LISEZMOI.txt`.

## Tests (Linux)

```
bash convertir-webp/tests/lancer.sh   # same output on PC, PowerPC, PowerPC AltiVec (qemu)
cd plume    && bash tests/web.sh      # web tab: sample pages, damaged pages, simulated tab
cd plume    && bash tests/images.sh   # Images tab (needs Pillow with WebP)
cd iconizer && bash tests/icone.sh    # icons against Pillow (Pillow, numpy; qemu-ppc)
cd iconizer && bash tests/fourche.sh
cd iconizer && bash tests/droplet.sh  # whole droplet on a simulated Mac volume
cd iconizer && bash tests/encodeur.sh # AltiVec merges in the Mac objects (Retro68 objdump in PATH)
cd iconizer && bash tests/ecart.sh
cd iconizer && bash tests/progressif.sh
bash alex-grey/tests/verifier.sh      # published archive = what faire_alex_grey.py makes
bash ux-fixer/tests/verifier.sh       # settings file, exclusion list; archive = what faire_tdb.py makes
bash super-alias/tests/verifier.sh    # encryption vs OpenSSL (also big-endian, qemu); archive; whole app on a simulated Mac
```

Plume's C tests run under AddressSanitizer and UndefinedBehaviorSanitizer.

## Licence

The code of this repository is under the MIT licence (see `LICENSE`).

Third-party parts keep their own licences:

- libwebp: BSD (Google), fetched separately
- Certainly and BearSSL: MIT, fetched separately; `plume/patches/certainly-plume.diff` adapts Certainly
- jsmn: MIT, fetched separately
- stb_image and stb_image_write: public domain or MIT (`third_party/stb/LICENSE`); stb_image 2.34 carries upstream commit f602184 (26 Nov 2026), which fixes progressive JPEGs (2.31 to 2.34 refused some valid ones and decoded the bottom of others wrongly)
- icon resampling follows Pillow's calculations: MIT-CMU (`commun/LICENCE-Pillow.txt`)
- `third_party/altivec/altivec.h`: GCC header, GPL v3 with the GCC Runtime Library Exception (see the header)
- Plume's root certificates (`plume/src/ca_racines.c`) come from Mozilla's CA list and Certainly

Plume shows content from Wikipedia (CC BY-SA), RocketLaunch.Live ("Data by
RocketLaunch.Live") and Spaceflight Now (articles and photos belong to their
authors).

Developed by alollini (Espace Lollini) with Claude (Anthropic).
