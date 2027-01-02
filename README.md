# Classic Mac Tools

Small tools for working with today's web and images on PowerPC Macs running
Mac OS 9 (and Classic on Mac OS X Tiger), plus their companions for modern
macOS and Linux. Written for the daily work of Espace Lollini
(astrophilately), with Photoshop and Quark XPress on Mac OS 9.

**One file, one installer.** Open `classic-mac-tools.sit` with StuffIt Expander on
the Mac (Mac OS 8.1 to 9.2.2, or Classic in Mac OS X Tiger). It gives one folder:
in it, a folder for each tool, ready to open, with its Read Me, and **Installer**.
Use the tools from there, or let Installer do it. It knows the system it is in, puts each tool where it
belongs, and says why a tool does not suit this Mac. Nothing is overwritten or
deleted: an older version goes to "Old versions", and "Remove All" puts
everything back as it was. Convertir WebP, for modern macOS and Linux, is a file
apart in the same release. Where each version was
tried: `installeur/ESSAIS.txt`. On a 68k Mac (Basilisk II), System Folder Cleaner,
GaiaBench_68k and Alex grey work; the others say in plain English that they need a
PowerPC.

| Tool | Runs on | What it does | Ready-made file |
|---|---|---|---|
| **Plume** 1.0d27 | Mac OS 8.5 to 9.2.2, Classic (PowerPC), SheepShaver | Claude (Anthropic) on Mac OS 9: chat, translation, rewriting; a text-mode web tab (French and English Wikipedia, RocketLaunch.Live, Spaceflight Now, Espace Lollini, Action Retro's FrogFind, ordinary pages over https or http, read as Lynx would) whose large-enough page images fill the Images tab; Wikimedia Commons image search. A download cut on the way is still saved, and said so (red bottom on its icon). Commons images in Max, Large (3840 px) or Medium (1920 px) size. A locked or full disk is seen before downloading. A picture can also be dragged to the desktop or any folder; Control-click (right button) gives a contextual menu everywhere | [`downloads/Plume d27.sit`](downloads/) |
| **PlumeWeb** b9 (trial) | Mac OS 8.5 to 9.2.2, Classic (PowerPC), SheepShaver | A light web browser for today's sites, over https. It does not reproduce a page, it lays it out again in the system's fonts: text, links, images, tables, forms, left, right, centred. No JavaScript (a page made only of it stays empty, and PlumeWeb says so), so nearly no ads. 4 MB of memory for the application; tabs in a column, kept on disk; search with FrogFind, Mojeek, DuckDuckGo or Wikipedia; pages of pictures from Flickr, Wikimedia Commons, NASA and ESA; a picture dragged to the desktop arrives full size, with its icon, ready for Photoshop. Tried on Mac OS 9.0.4 in ShapeShiftShaver; not yet confirmed in Classic or on a real Mac | [`downloads/PlumeWeb b9.sit`](downloads/) |
| **Iconizer** d10 | Mac OS 9.0.4 to 9.2.2, Classic (PowerPC), SheepShaver | Droplet: walks a whole folder hierarchy, converts WebP to JPG/PNG, gives every JPG, PNG and GIF a custom 32 x 32 icon made from the image, sets Mac OS 9 names and file types. JPG and PNG keep only the image and the icon; GIF keep their other resources. Incomplete images (cut downloads) are reported, their icon showing the missing part in pure red. JPEGs of 1024 px and more are read at 1/8 scale: 64 times less memory, 2 to 18 times faster, same icon. A locked volume (or a read-only share) is seen before starting, and said. EPS files can get the same icon, made from the preview they already carry for QuarkXPress (asked first, No by default; the preview is kept as is) | [`downloads/Iconizer d10.sit`](downloads/) |
| **Convertir WebP** v3 | macOS (droplet), Linux | Converts WebP and AVIF to JPG (quality 99, 4:4:4) or PNG when transparent; names kept Mac OS 9 compatible (31 characters, MacRoman). On Linux, files arriving in the Downloads folder are converted automatically | [`downloads/Convertir-WebP-v3.zip`](downloads/) |
| **UX fixer** d17 | Mac OS 8.5 to 9.2.2, Classic (PowerPC), SheepShaver | A control panel with three things. **Show the desktop**: pointer in the bottom-right corner, every window leaves and the real desktop is usable; same corner or Esc, everything is back as it was (only Apple's own means: other programs are hidden by the Finder). **Exposé, all windows** (d14, in ShapeShiftShaver r80 or later; elsewhere its box is grey): pointer in the top-right corner, every window of every program is shown smaller, none over another; a click brings one to the front, Esc leaves. Windows that were covered are drawn too: behind the scene each program draws them again, without moving any (d16). **Solid dragging**: windows move with their contents instead of the grey outline, 60 frames per second, also at the screen edge, in applications that drag windows themselves (DragGrayRgn) and in the Mac OS 9 Finder, which draws its own outline. Only the active window, when nothing covers it; Command held, an excluded application or any doubt gives the usual outline, and the panel counts why. Optional: let the other applications redraw what the moving window uncovers. In ShapeShiftShaver r76 or later, the emulator itself moves the picture of the window, and Mac OS works only at the start and at the end of the drag. Written from scratch (nothing from Power Windows). **Recommended in place of Power Windows**: tried on Mac OS 9.0.4 (ShapeShiftShaver) with the Finder and QuarkXPress 3.32, as smooth in our use, and a window that touches a palette simply keeps the usual outline, where Power Windows gave us trouble in QuarkXPress. The installer turns Power Windows off; if it is still on, UX fixer does not load, and says so. English and French: its Language menu. On a 68k Mac it shows its icon crossed out in red at startup, and does nothing | [`downloads/UX fixer d15.sit`](downloads/) |
| **System Folder Cleaner** 7 | Mac OS 8.1 to 9.2.2, 68k and PowerPC, Classic; Basilisk II, SheepShaver | Tells what the System Folder lacks (OpenGL, RAVE, the game sprockets, CarbonLib, printing), which files are damaged or too old, and which drivers serve no purpose in an emulator or in Classic. Sets them aside, repairs from a healthy disk (in Classic, from Tiger), puts back. It also says what differs from the healthy disks of our labs (8.1, 9.0.4, 9.2.2), and fetches a missing piece from another disk, or from a System Folder opened from a `.sit`. It names the marks of the old Mac viruses it knows; it is not an antivirus. It deletes nothing. English and French: its Language menu. Began in [ShapeShiftShaver](https://github.com/alollini/ShapeShiftShaver) and [Ptolemy-Ports](https://github.com/alollini/Ptolemy-Ports) | [`downloads/System Folder Cleaner 7.sit`](downloads/) |
| **GaiaBench** 41 | `GaiaBench_Altivec`: PowerPC, Mac OS 8.5 to 9.2.2, Classic, SheepShaver. `GaiaBench_68k`: 68020 to 68040, System 7.1 to Mac OS 9.2.2, Basilisk II | Is this Mac, or this emulator, right and fast? The same trials everywhere, one text log to compare. A world of 1,103,093 stars computed from the measures of ESA's Gaia (its fingerprint must be the same on every machine) and shown on the screen; processor instructions one by one (21,684 cases on PowerPC, 11,685 on 68k); memory, QuickDraw, and on PowerPC AltiVec, RAVE, DrawSprocket, OpenGL. A trial that crashes is left out at the next launch. On 68k the world needs a 68040 with its coprocessor. All in English | [`downloads/GaiaBench 41.sit`](downloads/) |
| **Classic propre** | Mac OS X 10.4 Tiger | First aid when Classic no longer starts: from Tiger, it looks at Classic's System Folder, starts Classic and finds what stops it. In French. Open `Classic propre.term` | `classic-propre/` |
| **Alex grey** (final) | Kaleidoscope 2.x on Mac OS 9 (tested on 9.0.4 and real Macs) | A Kaleidoscope scheme: a quiet grey Platinum with plain title bars (no stripes on windows, dialogs, alerts and floating palettes) and plain scroll thumbs. It carries its own Platinum colours, so dialogs and tabs are right from startup (near-empty schemes such as "a greyscale kaleidoscope" show white backgrounds and flat tabs until reselected). All 18 accent colours (menu highlight, scroll thumbs, progress bars); Sapphire recommended. Optional green arrow cursor. Every picture is drawn by `alex-grey/faire_alex_grey.py` | [`downloads/Alex grey.sit`](downloads/) |

Development versions ("d" = development, "b" = beta): tried on Mac OS 9.0.4 in
SheepShaver and ShapeShiftShaver (Mac mini M4) and, but for PlumeWeb, in
Classic on Mac OS X 10.4 Tiger (Mac mini G4, Power Mac G5). Try Iconizer on a
copy of a folder first.

In [ShapeShiftShaver](https://github.com/alollini/ShapeShiftShaver) r80 or
later, the host computer makes the https connections for Plume and PlumeWeb,
with its own encryption and certificates: faster, and always up to date. Their
Preferences say who does it (line "Encryption"). On a real Mac they do it
themselves (TLS 1.2). The door, Gestalt `'SSSh'`, and the host's side are in
`commun/hote_web/` (MIT), free for any emulator and any Mac OS 9 program.

The user guides are plain text files inside each archive, in English; in French
too, but for Iconizer and GaiaBench.

Plume needs your own Claude API key (https://console.anthropic.com), billed
by use. The key is stored in Plume's preferences file on the Mac and is sent
only to Anthropic.

Plume introduces itself the same way to every server, on Mac OS 9, in
SheepShaver or under Classic: `Plume/1.0d27 (alollini's Plume browser;
Macintosh; PPC Mac OS 9.0.4; +https://www.espacelollini.com/) Certainly/BearSSL`.

## Releases

Three files per release: `classic-mac-tools.sit` (the installer and the tools of
`downloads/`, each in its own folder, nothing packed twice),
`Convertir-WebP-vN.zip`, and `Plume-pour-Firefox-N.zip` for the Firefox of the
computer that emulates the Mac.
Each round is merged into `main`; older tools stay in the history.
The workflow
`.github/workflows/publier.yml` (Actions tab, "Build and release", Run
workflow) runs the Linux test suites and packages them; with "publish"
checked it creates the release, and refuses to if that very archive has not run
in a real Mac OS yet (`installeur/ESSAIS.txt`). Plume and PlumeWeb are PowerPC
applications built with Retro68 and Apple's Universal Interfaces, which cannot
be redistributed, so they are not recompiled in the cloud: the release holds
the archives of `downloads/`, byte for byte. To resume the work from scratch,
read `docs/manual.txt` (French).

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
                  Pillow), MacRoman names, temporary memory on Mac OS 9;
                  web/ (the page engine), hote_web/ (the web by the host
                  computer), dragging, contextual menu
plume/            Plume: src/, res/ (Rez), doc/ (user guides), tests/,
                  patches/certainly-plume.diff
plumeweb/         PlumeWeb: src/ (window, tabs, menus), res/, doc/ (user
                  guides, design choices), tests/
iconizer/         Iconizer: iconizer.c, resources, guide, design notes, tests/
alex-grey/        Alex grey: faire_alex_grey.py (draws the scheme, builds
                  the archive), Read Me, green arrow cursor, tests/
ux-fixer/         UX fixer: src/ (INIT and control panel, PowerPC, with a
                  28-byte 68k relay), outils/faire_tdb.py (assembles the
                  control panel and its archive), doc/ (guide, design
                  choices), tests/ (with a small simulated Mac OS 9 that
                  runs the shipped PowerPC code)
installeur/       the installer: one 68k program, tests/ (on disks in memory,
                  every disk operation refused in turn; in Executor)
nettoyeur/        System Folder Cleaner (68k), tests/ (GPL 2 or later)
classic-propre/   Classic propre, and the .term file Tiger opens (GPL 2 or later)
gaiabench/        GaiaBench 41: benchmarks and checks for Mac OS 8 and 9, Classic and
                  the emulators, PowerPC and 68k from the same source (GPL 2 or
                  later); came from espacelollini-gaia-voyage-dev
convertir-webp/   webpconv_unix.c (Linux and macOS), build and installer
                  scripts, guides, tests/
outils/           faire_installeur.py (builds the release), inventaire.py (reads any
                  Mac disk image: what each piece of a System Folder is worth, and
                  where a missing one can be had), packaging (StuffIt
                  "SIT!" archives, MacBinary), banc/ (test benches), icon test
                  kit, MacRoman tables, Plume's root certificates
third_party/      included: stb (public domain / MIT), altivec.h (from GCC)
downloads/        ready-made archives (inputs of the release)
doc/              UX guidelines: the principles every choice is checked against;
                  Installeur.txt: the single installer; GitHub.txt: rules for this
                  repository (French)
FILS.txt          notes to the sister projects (French)
docs/manual.txt   how to resume the work: state, rules, workflow (French)
LISEZMOI.txt      detailed technical overview (French)
```

Comments in the code are in French.

## Building

Mac OS 9 programs are built with [Retro68](https://github.com/autc04/Retro68)
and the Universal Interfaces 3.4.2:

```
build-toolchain.bash --no-68k --skip-thirdparty --universal --ninja
```

UX fixer uses only the open-source Multiversal Interfaces
(`build-toolchain.bash --no-68k --no-carbon --multiversal --ninja`).

The installer and System Folder Cleaner are 68k programs, built with the
ready-made image `ghcr.io/autc04/retro68` (`installeur/CMakeLists.txt`,
`nettoyeur/CMakeLists.txt`).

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
cmake -S plumeweb -B build/plumeweb -DCMAKE_TOOLCHAIN_FILE=$T && cmake --build build/plumeweb
cmake -S iconizer -B build/iconizer -DCMAKE_TOOLCHAIN_FILE=$T && cmake --build build/iconizer
cmake -S ux-fixer -B build/ux-fixer -DCMAKE_TOOLCHAIN_FILE=$T && cmake --build build/ux-fixer
bash convertir-webp/build.sh linux        # or macos-arm64, macos-x86_64 (zig: pip install ziglang)
bash convertir-webp/make_mac_installer.sh
```

Packaging into StuffIt archives (`outils/paquet_sit.py`) is described in
`LISEZMOI.txt`.

## Tests (Linux)

```
bash convertir-webp/tests/lancer.sh   # same output on PC, PowerPC, PowerPC AltiVec (qemu)
cd plume    && bash tests/web.sh      # web tab: sample pages, damaged pages, simulated tab
cd plume    && bash tests/images.sh   # Images tab, contextual menu, window placement (needs Pillow with WebP)
cd plume    && bash tests/hote.sh     # Plume through the host's door, against a server full of traps (openssl, libcurl)
bash plumeweb/tests/essais.sh         # names, forms, search; damaged pages, tabs and replies
cd iconizer && bash tests/icone.sh    # icons against Pillow (Pillow, numpy; qemu-ppc)
cd iconizer && bash tests/fourche.sh
cd iconizer && bash tests/droplet.sh  # whole droplet on a simulated Mac volume
cd iconizer && bash tests/encodeur.sh # AltiVec merges in the Mac objects (Retro68 objdump in PATH)
cd iconizer && bash tests/ecart.sh
cd iconizer && bash tests/progressif.sh
bash nettoyeur/tests/essai.sh         # System Folder Cleaner on disks in memory (m68k-linux-gnu-gcc, qemu-m68k)
bash installeur/tests/essai.sh        # the installer, the same way: 8.1, 9.0.4, Classic; every disk operation refused in turn
bash alex-grey/tests/verifier.sh      # published archive = what faire_alex_grey.py makes
bash ux-fixer/tests/verifier.sh       # settings, exclusion list, drag geometry, Expose layout, 68k relay on an emulated 68040 (pip install unicorn); archive = faire_tdb.py; the shipped INIT in a simulated Mac OS 9 (corners, desktop, Expose, failures, random actions)
```

Plume's C tests run under AddressSanitizer and UndefinedBehaviorSanitizer.

## Licence

The code of this repository is under the MIT licence (see `LICENSE`), except
`installeur/`, `nettoyeur/`, `classic-propre/` and the GaiaBench program: GNU GPL 2 or later (see
`nettoyeur/COPYING`), as in the projects they come from.

Third-party parts keep their own licences:

- libwebp: BSD (Google), fetched separately
- Certainly and BearSSL: MIT, fetched separately; `plume/patches/certainly-plume.diff` adapts Certainly
- jsmn: MIT, fetched separately
- stb_image and stb_image_write: public domain or MIT (`third_party/stb/LICENSE`); stb_image 2.34 carries upstream commit f602184 (26 Nov 2026), which fixes progressive JPEGs (2.31 to 2.34 refused some valid ones and decoded the bottom of others wrongly)
- icon resampling follows Pillow's calculations: MIT-CMU (`commun/LICENCE-Pillow.txt`)
- `third_party/altivec/altivec.h`: GCC header, GPL v3 with the GCC Runtime Library Exception (see the header)
- Plume's root certificates (`plume/src/ca_racines.c`) and PlumeWeb's (`commun/web/racines.c`) come from Mozilla's CA list and Certainly
- the Earth of PlumeWeb's icon: NASA, Blue Marble (R. Stockli, Goddard Space Flight Center), public domain

Plume shows content from Wikipedia (CC BY-SA), RocketLaunch.Live ("Data by
RocketLaunch.Live") and Spaceflight Now (articles and photos belong to their
authors).

Developed by alollini (Espace Lollini) with Claude (Anthropic).
