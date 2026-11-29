#!/bin/bash
# =============================================================================
#  installer-convertisseur-images.sh  -  v3, 24 novembre 2026
#
#  Une fois installé, tout fichier WebP ou AVIF qui arrive dans le dossier
#  Téléchargements est converti automatiquement, puis l'original est supprimé :
#    - image sans transparence  ->  JPG qualité 99, 4:4:4 (pas de sous-échantillonnage)
#    - image avec transparence  ->  PNG 8 bits RGBA (s'ouvre dans Krita et Photoshop 7)
#  Le type est reconnu par le CONTENU du fichier, pas par son extension :
#  beaucoup de sites envoient du WebP dans un fichier nommé .png ou .jpg.
#  Nom de sortie compatible Mac OS 9 : 31 caractères maximum extension comprise,
#  caractères MacRoman uniquement, « : » remplacé par « - ».
#  (Mêmes règles que les droplets Mac OS 9, Tiger et macOS.)
#
#  Installer    :  bash ~/Téléchargements/installer-convertisseur-images.sh
#  Désinstaller :  bash ~/Téléchargements/installer-convertisseur-images.sh --desinstaller
#  (pas de sudo : le mot de passe n'est demandé que si ImageMagick manque)
#
#  Journal des conversions :  journalctl --user -u convertir-images-web -n 30
# =============================================================================

set -u
NOM=convertir-images-web
BIN="$HOME/.local/bin/$NOM"
UNITES="$HOME/.config/systemd/user"

# --- Désinstallation ---------------------------------------------------------
if [ "${1:-}" = "--desinstaller" ]; then
    systemctl --user disable --now "$NOM.path" 2>/dev/null
    rm -f "$BIN" "$UNITES/$NOM.path" "$UNITES/$NOM.service"
    systemctl --user daemon-reload 2>/dev/null
    echo "Convertisseur désinstallé (ImageMagick reste installé)."
    exit 0
fi

# --- ImageMagick : présent ? sinon on l'installe (seul moment où sudo sert) --
if ! command -v magick >/dev/null && ! command -v convert >/dev/null; then
    echo "ImageMagick absent : installation (mot de passe demandé)..."
    sudo apt-get install -y imagemagick || { echo "Échec de l'installation d'ImageMagick."; exit 1; }
fi
if command -v magick >/dev/null; then LISTE="magick -list format"; else LISTE="convert -list format"; fi
FORMATS=$($LISTE 2>/dev/null)
echo "$FORMATS" | grep -q  'WEBP'          || echo "ATTENTION : cet ImageMagick ne lit pas le WebP."
echo "$FORMATS" | grep -qE 'AVIF|HEIC'     || echo "ATTENTION : cet ImageMagick ne lit pas l'AVIF (le WebP sera quand même traité)."

# --- Dossier surveillé : le Téléchargements de la session ---------------------
DOSSIER=$(xdg-user-dir DOWNLOAD 2>/dev/null)
if [ -z "$DOSSIER" ] || [ "$DOSSIER" = "$HOME" ] || [ ! -d "$DOSSIER" ]; then
    for d in "$HOME/Téléchargements" "$HOME/Downloads"; do [ -d "$d" ] && DOSSIER=$d && break; done
fi
[ -d "${DOSSIER:-}" ] || { echo "Dossier Téléchargements introuvable."; exit 1; }

# --- Script de conversion -----------------------------------------------------
mkdir -p "$(dirname "$BIN")" "$UNITES"
{
printf "#!/bin/bash\n# Dossier surveillé (fixé à l'installation) :\nDOSSIER='%s'\n" "${DOSSIER//\'/\'\\\'\'}"
cat <<'FIN_SCRIPT'
# =============================================================================
#  convertir-images-web  -  lancé automatiquement par systemd à chaque arrivée
#  de fichier dans le dossier ci-dessus. Peut aussi s'utiliser à la main :
#      ~/.local/bin/convertir-images-web  fichier(s) ou dossier(s)
# =============================================================================

# Réglages ---------------------------------------------------------------------
FORMAT_ALPHA=png     # images AVEC transparence : png (garde l'alpha) ou jpg (fond blanc)
QUALITE_JPG=99

set -u
export LC_ALL=C.UTF-8   # longueur des noms comptée en caractères, pas en octets
if command -v magick >/dev/null; then IM=(magick); ID=(magick identify)
else IM=(convert); ID=(identify); fi

# Reconnaît le format par les premiers octets (signature), jamais par l'extension.
type_image() {
    local sig
    sig=$(head -c 40 -- "$1" 2>/dev/null | LC_ALL=C tr -c 'A-Za-z0-9' '.')
    case $sig in
        RIFF????WEBP*)                    echo webp ;;
        ????ftyp*avif*|????ftyp*avis*)    echo avif ;;
    esac
}

# Rend un nom lisible sous Mac OS 9 : caractères MacRoman seulement
# (é, à, ç... sont gardés ; emoji, chinois... deviennent « _ »), « : » -> « - ».
nom_mac() {
    local r
    r=$(printf '%s' "$1" | iconv -f UTF-8 -t MACINTOSH//TRANSLIT 2>/dev/null \
                         | iconv -f MACINTOSH -t UTF-8 2>/dev/null) \
        || r=$(printf '%s' "$1" | LC_ALL=C tr -c 'A-Za-z0-9 ._()-' '_')
    r=${r//:/-}; r=${r//\?/_}; r=${r//[[:cntrl:]]/_}
    printf '%s' "${r:-image}"
}

# Assemble racine + suffixe + extension en 31 caractères au plus ;
# c'est la racine qu'on raccourcit, jamais le suffixe ni l'extension.
nom_31() {   # $1 racine, $2 suffixe (« » ou « -2 »...), $3 extension
    local max=$(( 31 - ${#2} - ${#3} - 1 )) r=$1
    r=${r:0:max}
    while [ -n "$r" ] && [[ $r == *[\ .] ]]; do r=${r%?}; done   # ni espace ni point final
    printf '%s%s.%s' "${r:-image}" "$2" "$3"
}

# Convertit un fichier ; renvoie 0 si converti, 1 sinon.
convertir() {
    local f=$1 type codeur opaque ext dossier nom racine dest tmp n=1
    type=$(type_image "$f"); [ -n "$type" ] || return 1

    # Le préfixe de codeur (webp:, avif:) empêche ImageMagick de « deviner »
    # un autre format : protection contre les fichiers piégés.
    for codeur in $type $([ "$type" = avif ] && echo heic); do
        opaque=$("${ID[@]}" -format '%[opaque]' "$codeur:$f[0]" 2>/dev/null) && break
    done
    [ -n "$opaque" ] || { echo "Illisible, laissé en place : $f"; return 1; }

    case $opaque in
        [Tt]rue) ext=jpg; set -- -alpha off ;;
        *) if [ "$FORMAT_ALPHA" = png ]; then ext=png; set --
           else ext=jpg; set -- -background white -alpha remove -alpha off; fi ;;
    esac

    case $f in */*) dossier=${f%/*} ;; *) dossier=. ;; esac
    nom=${f##*/}
    case $nom in ?*.*) racine=${nom%.*} ;; *) racine=$nom ;; esac
    racine=$(nom_mac "$racine")
    dest="$dossier/$(nom_31 "$racine" "" "$ext")"
    # Ne jamais écraser un autre fichier : « nom-2.jpg », « nom-3.jpg »...
    while [ "$dest" != "$f" ] && [ -e "$dest" ]; do
        n=$((n+1)); dest="$dossier/$(nom_31 "$racine" "-$n" "$ext")"
    done

    tmp="$dossier/.conversion-$$.tmp"
    if [ "$ext" = jpg ]; then
        "${IM[@]}" "$codeur:$f[0]" "$@" -type TrueColor -depth 8 \
            -quality "$QUALITE_JPG" -sampling-factor 1x1 "jpg:$tmp" 2>/dev/null
    else
        # png32 = RGBA 8 bits : évite un PNG indexé que Photoshop 7 ouvrirait en Couleurs indexées
        "${IM[@]}" "$codeur:$f[0]" -depth 8 "png32:$tmp" 2>/dev/null
    fi

    # On ne supprime l'original que si le nouveau fichier est valide.
    if [ -s "$tmp" ] && "${ID[@]}" -format '%m' "$tmp" >/dev/null 2>&1; then
        touch -r "$f" "$tmp"
        mv -f -- "$tmp" "$dest"
        [ "$dest" != "$f" ] && rm -f -- "$f"
        echo "$type -> $ext : ${dest##*/}"
        return 0
    fi
    rm -f -- "$tmp"
    echo "Échec de conversion, original conservé : $f"
    return 1
}

# Parcourt un dossier (premier niveau seulement).
# COMPTE = nombre converti ; EN_COURS = 1 si un fichier est encore en train
# d'arriver (téléchargement Firefox .part, ou fichier modifié il y a < 3 s).
# Arguments après le dossier : critères find en plus (ex. -mmin -10).
traiter_dossier() {
    local d=$1 ligne f t maintenant
    shift
    COMPTE=0; EN_COURS=0
    maintenant=$(date +%s)
    while IFS= read -r -d '' ligne; do
        t=${ligne%%$'\t'*}; t=${t%%.*}; f=${ligne#*$'\t'}
        if [ -e "$f.part" ] || [ $((maintenant - t)) -lt 3 ]; then
            EN_COURS=1; continue                 # pas encore complet : on repassera
        fi
        [ -n "${ECHEC[$f]:-}" ] && continue   # déjà tenté sans succès pendant ce passage
        if convertir "$f"; then COMPTE=$((COMPTE+1)); else ECHEC[$f]=1; fi
    done < <(find "$d" -maxdepth 1 -type f -size +11c \
                ! -name '.*' ! -name '*.part' ! -name '*.crdownload' "$@" -printf '%T@\t%p\0')
}

# Un téléchargement est-il en cours ? (.part ou .crdownload qui grossit encore)
telechargement_en_cours() {
    find "$DOSSIER" -maxdepth 1 \( -name '*.part' -o -name '*.crdownload' \) \
         -mmin -2 -print -quit | grep -q .
}

declare -A ECHEC

# Un seul passage à la fois (les arrivées rapprochées attendent leur tour).
exec 9>"${XDG_RUNTIME_DIR:-/tmp}/convertir-images-web.lock"
flock -w 300 9 || exit 0

if [ $# -gt 0 ]; then                        # usage manuel
    for cible in "$@"; do
        if [ -d "$cible" ]; then traiter_dossier "$cible"
        elif [ -f "$cible" ]; then convertir "$cible"; fi
    done
    exit 0
fi

# Usage automatique.
# Firefox crée d'abord un fichier vide « image.webp » et « image.webp.part »,
# remplit le .part, puis le renomme. Le tout premier événement lance ce script
# trop tôt, et systemd ignore les suivants tant qu'il tourne : on attend donc
# nous-mêmes la fin des téléchargements en cours, en repassant toutes les 2 s
# (une heure au plus), sur les seuls fichiers récents.
traiter_dossier "$DOSSIER"
for passage in $(seq 1 1800); do
    if [ "$COMPTE" -eq 0 ]; then
        [ "$EN_COURS" -eq 1 ] || telechargement_en_cours || break
        sleep 2
    fi
    traiter_dossier "$DOSSIER" -mmin -10
done
FIN_SCRIPT
} > "$BIN"
chmod 755 "$BIN"

# --- Unités systemd (surveillance du dossier) ---------------------------------
cat > "$UNITES/$NOM.path" <<EOF
[Unit]
Description=Surveille $DOSSIER (WebP, AVIF)

[Path]
PathChanged=$DOSSIER
Unit=$NOM.service

[Install]
WantedBy=default.target
EOF

cat > "$UNITES/$NOM.service" <<EOF
[Unit]
Description=Convertit les WebP et AVIF reçus dans $DOSSIER

[Service]
Type=oneshot
Nice=10
ExecStart=$BIN
EOF

if systemctl --user daemon-reload 2>/dev/null && systemctl --user enable --now "$NOM.path" 2>/dev/null; then
    echo "Installé. Dossier surveillé : $DOSSIER"
    echo "Les WebP/AVIF déjà présents dans ce dossier seront convertis à la prochaine arrivée de fichier."
else
    echo "Script installé dans $BIN, mais systemd utilisateur ne répond pas :"
    echo "la conversion automatique n'est pas active sur cette machine."
fi
