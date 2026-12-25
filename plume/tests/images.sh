#!/bin/bash
# Essais de l'onglet Images hors Mac (voir tests/test_images.c).
# Usage, depuis atelier/plume : bash tests/images.sh   (Pillow avec WebP)
set -eu
R=..; W=$R/third_party/libwebp; T=$(mktemp -d)   # depuis plume/ ; chemins relatifs (espaces dans le nom du dossier)
python3 -I - "$T" <<'PY'
import sys, os, json
from PIL import Image, ImageDraw
d = sys.argv[1]; os.chdir(d)
def motif(w, h, mode='RGB'):
    im = Image.new(mode, (w, h), (0, 0, 0, 0) if mode == 'RGBA' else (30, 90, 200))
    ImageDraw.Draw(im).rectangle((w * 3 // 10, h * 3 // 10, w * 7 // 10, h * 7 // 10), fill=(230, 10, 10, 255)[:len(mode)])
    return im
motif(250, 250, 'RGBA').save('vign_alpha.png')
motif(250, 188).save('vign.jpg', quality=85)
motif(250, 250).save('vign_svg.png')
motif(250, 188).save('vign.webp', quality=80)
motif(300, 300).save('original.png')
motif(400, 300).save('original.webp', quality=85)
motif(200, 200, 'RGBA').save('original_alpha.webp', quality=85)
motif(640, 480).save('original.jpg', quality=90)
motif(480, 480).save('rendu.png')
open('vide.json', 'w').write('{"batchcomplete":true}')
# d19 : tailles autour de la règle (petit côté > 123, grand côté > 219)
motif(100, 100).save('p100.jpg', quality=85)
motif(600, 100).save('bande.jpg', quality=85)
motif(300, 150).save('large.jpg', quality=85)
motif(220, 220).save('c220.png')
motif(219, 219).convert('P').save('c219.gif')
motif(124, 220).save('l124.png')
motif(123, 300).save('l123.jpg', quality=85)
motif(150, 100).save('vign150.jpg', quality=85)
motif(80, 60).save('mini.webp', quality=80)
# d20 : JPEG coupé (liaison fermée en route) : sa fin FFD9 manque
open('coupe.jpg', 'wb').write(open('large.jpg', 'rb').read()[:-300])
motif(400, 300).save('prog.jpg', quality=85, progressive=True)   # 1.0d21 : JPEG progressif reçu en partie
U = 'https:\\/\\/upload.wikimedia.org\\/wikipedia\\/commons\\/'
def page(pid, idx, titre, mime, w, h, octets, nom, vign, lic, art):
    return ('{"pageid":%d,"ns":6,"title":"%s","index":%d,"imagerepository":"local","imageinfo":[{'
            '"size":%d,"width":%d,"height":%d,"thumburl":"%sthumb\\/a\\/ab\\/%s\\/%s","thumbwidth":250,'
            '"thumbheight":188,"responsiveUrls":{"1.5":"x","2":"y"},"url":"%sa\\/ab\\/%s",'
            '"descriptionurl":"https:\\/\\/commons.wikimedia.org\\/wiki\\/X","mime":"%s",'
            '"extmetadata":{"LicenseShortName":{"value":"%s","source":"commons-desc-page","hidden":""},'
            '"Artist":{"value":"%s","source":"commons-desc-page"}}}]}'
            % (pid, titre, idx, octets, w, h, U, nom, vign, U, nom, mime, lic, art))
long_art = 'Un auteur au nom vraiment tr\\u00e8s long, suivi d\'une institution, d\'un d\\u00e9partement et d\'une ville lointaine'
pages = [
  page(300, 2, 'File:Crew-12 SpaceX patch.webp', 'image\\/webp', 400, 300, 5120, 'Crew-12_SpaceX_patch.webp',
       '250px-Crew-12_SpaceX_patch.webp.jpg', 'Public domain', 'NASA\\/Kim Shiflett'),
  page(120, 4, 'File:\\u00c9quipage Crew-12 \\u2014 portrait officiel avec un titre tr\\u00e8s long.jpg', 'image\\/jpeg',
       640, 480, 40000, 'Equipage.jpg', '250px-Equipage.jpg', 'CC BY 2.0', 'NASA'),
  page(410, 1, 'File:SpaceX Crew-12 mission patch.png', 'image\\/png', 1000, 1000, 81234,
       'SpaceX_Crew-12_mission_patch.png', '250px-SpaceX_Crew-12_mission_patch.png', 'CC BY-SA 4.0',
       '<bdi><a href=\\"\\/\\/commons.wikimedia.org\\/wiki\\/User:Example\\" title=\\"User:Example\\">Example &amp; NASA<\\/a>\\n<\\/bdi>'),
  page(500, 3, 'File:Crew-12 insignia.svg', 'image\\/svg+xml', 512, 512, 9000, 'Crew-12_insignia.svg',
       '250px-Crew-12_insignia.svg.png', 'CC0', 'SpaceX'),
  page(777, 5, 'File:Logo transparent.webp', 'image\\/webp', 200, 200, 3000, 'Logo_transparent.webp',
       '250px-Logo_transparent.webp', 'CC BY-SA 3.0', long_art),
]
open('recherche.json', 'w').write('{"batchcomplete":true,"continue":{"gsroffset":12,"continue":"gsroffset||"},'
                                  '"query":{"pages":[' + ','.join(pages) + ']}}')
json.loads(open('recherche.json').read())          # JSON valide
# d15 : fichiers d'une page de Wikipédia (titles=..., sans « index », un absent de Commons)
open('titres.json', 'w').write('{"batchcomplete":true,"query":{"pages":[' + pages[0] + ',' + pages[2] +
    ',{"ns":6,"title":"File:Absent.jpg","missing":true}]}}')
json.loads(open('titres.json').read())
open('rendu.json', 'w').write('{"batchcomplete":true,"query":{"pages":[{"pageid":500,"ns":6,"title":"File:Crew-12 insignia.svg",'
    '"imagerepository":"local","imageinfo":[{"thumburl":"' + U + 'thumb\\/c\\/cd\\/Crew-12_insignia.svg\\/1920px-Crew-12_insignia.svg.png",'
    '"thumbwidth":1920,"thumbheight":1920,"url":"' + U + 'c\\/cd\\/Crew-12_insignia.svg"}]}]}}')
PY
SRC=$(cd $W && sed -n '/^\(DEC\|DSP_DEC\|UTILS_DEC\|DEMUX\)_OBJS/,/^$/p' makefile.unix | grep -o 'src/[a-z_/0-9]*\.o' | sed 's/\.o$/.c/')
WEBP=$(for s in $SRC; do echo $W/$s; done)
gcc -std=gnu99 -O1 -g -fsanitize=address,undefined -Wall -Wno-multichar -Wno-unused-parameter -Wno-unused-function \
    -DCV_AVEC_GIF -DIMAGE_ESSAI -Itests/stub_img -Itests/stub -Isrc -I$R/commun -I$R/third_party/jsmn -I$W -I$W/src -I$R/third_party/stb \
    tests/test_images.c src/api.c src/texte.c src/format.c $R/commun/cv_core.c $R/commun/cv_jpeg.c $R/commun/cv_icone.c $R/commun/image_mac.c $R/commun/glisser.c \
    $WEBP -lm -o $T/essai 2>&1 \
    | grep -v "third_party\|commun/cv_core\|^In file\|^ *|\|^ *[0-9]* |" | head -30 || true
ASAN_OPTIONS=detect_leaks=1 $T/essai $T
gcc -std=gnu99 -O1 -g -fsanitize=address,undefined -Wall -Wno-multichar -Wno-unused-parameter -Wno-misleading-indentation \
    -Itests/stub_img -Itests/stub -Isrc -I$R/commun tests/test_menu.c $R/commun/menu_texte.c src/texte.c -o $T/menu
$T/menu
rm -rf $T
