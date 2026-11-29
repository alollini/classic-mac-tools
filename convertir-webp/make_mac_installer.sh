#!/bin/bash
# Fabrique dist/installer-convertir-webp-mac.sh : un seul fichier contenant
# les deux binaires (Apple Silicon et Intel) et le droplet AppleScript.
set -eu
RACINE=$(cd "$(dirname "$0")/.." && pwd)        # atelier/
mkdir -p "$RACINE/dist"
OUT=$RACINE/dist/installer-convertir-webp-mac.sh
# binaires d'abord : bash convertir-webp/build.sh macos-arm64 (et macos-x86_64)

{
cat <<'ENTETE'
#!/bin/bash
# =============================================================================
#  installer-convertir-webp-mac.sh  -  v3, 28 novembre 2026
#
#  Crée le droplet « Convertir WebP » dans le dossier Applications.
#  Déposez dessus des images (ou un dossier) :
#    - WebP, AVIF : convertis en JPG qualité 99 (4:4:4), ou PNG s'il y a
#      de la transparence ; l'original est effacé une fois la copie vérifiée
#    - JPG, GIF, PNG : seul le nom est corrigé
#    - TIFF, EPS : nom jamais changé (liens de Quark XPress), type seulement
#    - noms de 31 caractères au plus (compatible Mac OS 9),
#      type et créateur Photoshop (8BIM)
#  Mode d'emploi complet : double-clic sur l'app, bouton « Lisez-moi ».
#  macOS 10.13 High Sierra et plus récent, Intel ou Apple Silicon.
#
#  Installer ou mettre à jour :
#      bash ~/Downloads/installer-convertir-webp-mac.sh     (sans sudo)
#  Une mise à jour garde l'app à sa place (et dans le Dock).
# =============================================================================
set -e

main() {
APPS=/Applications
[ -w "$APPS" ] || APPS="$HOME/Applications"
mkdir -p "$APPS"
APP="$APPS/Convertir WebP.app"
T=$(mktemp -d /tmp/convertir-webp.XXXXXX)
trap 'rm -rf "$T"' EXIT

case $(uname -m) in
    arm64)  binaire_arm64  > "$T/b64" ;;
    x86_64) binaire_x86_64 > "$T/b64" ;;
    *) echo "Processeur non pris en charge : $(uname -m)"; exit 1 ;;
esac
base64 --decode < "$T/b64" > "$T/webpconv" 2>/dev/null || base64 -D < "$T/b64" > "$T/webpconv"
chmod 755 "$T/webpconv"

# Le droplet : un petit AppleScript qui passe les fichiers déposés à webpconv.
cat > "$T/droplet.applescript" <<'FIN_AS'
on outil()
	set p to POSIX path of (path to me)
	if p does not end with "/" then set p to p & "/"
	return quoted form of (p & "Contents/Resources/webpconv")
end outil

on run
	set choix to button returned of (display dialog (do shell script outil() & " --aide") buttons {"Lisez-moi", "OK"} default button 2 with title "Convertir WebP")
	if choix is "Lisez-moi" then
		set p to POSIX path of (path to me)
		if p does not end with "/" then set p to p & "/"
		do shell script "open -e " & quoted form of (p & "Contents/Resources/Lisez-moi.txt")
	end if
end run

on open lesElements
	set args to ""
	repeat with e in lesElements
		set args to args & " " & quoted form of (POSIX path of (contents of e))
	end repeat
	-- la derniere ligne est le code de retour : 0 si aucun echec
	set r to do shell script outil() & " -c" & args & " 2>&1; echo $?"
	set retour to last paragraph of r
	set AppleScript's text item delimiters to return
	set texte to (paragraphs 1 thru -2 of r) as text
	set AppleScript's text item delimiters to ""
	if retour is "0" then
		display dialog texte buttons {"OK"} default button 1 with title "Convertir WebP" giving up after 4
	else
		display dialog texte buttons {"OK"} default button 1 with title "Convertir WebP" with icon caution
	end if
end open
FIN_AS

# Construit l'app à part, puis remplace seulement son contenu :
# le dossier de l'app reste le même, le Dock continue de la trouver.
osacompile -o "$T/Convertir WebP.app" "$T/droplet.applescript"
cp "$T/webpconv" "$T/Convertir WebP.app/Contents/Resources/webpconv"
chmod 755 "$T/Convertir WebP.app/Contents/Resources/webpconv"
{ printf '\357\273\277'; lisez_moi; } > "$T/Convertir WebP.app/Contents/Resources/Lisez-moi.txt"   # BOM : TextEdit lit bien les accents
if [ -d "$APP" ]; then
    rm -rf "$APP/Contents"
    mv "$T/Convertir WebP.app/Contents" "$APP/Contents"
else
    mv "$T/Convertir WebP.app" "$APP"
fi
codesign --force --deep --sign - "$APP" >/dev/null 2>&1 || true   # signature locale (ad hoc)
xattr -dr com.apple.quarantine "$APP" 2>/dev/null || true

# Essai à vide : le binaire doit répondre.
if "$APP/Contents/Resources/webpconv" --aide >/dev/null 2>&1; then
    echo "Installé : $APP"
    echo "Glissez-le dans le Dock si vous le souhaitez."
    open -R "$APP"
else
    echo "Le droplet est créé mais l'outil de conversion ne démarre pas sur ce Mac."
    exit 1
fi
}

# ----------------------------------------------------------------------------
# Binaires (compilés depuis cv_core.c + webpconv_unix.c, libwebp 1.6.0)
ENTETE
echo "lisez_moi() { cat <<'FIN_TXT'"
cat "$RACINE/convertir-webp/Convertir WebP macOS - Lisez-moi.txt"
echo "FIN_TXT"
echo "}"
for a in arm64 x86_64; do
    echo "binaire_$a() { cat <<'FIN_B64'"
    base64 -w 76 "$RACINE/build/macos-$a/webpconv"
    echo "FIN_B64"
    echo "}"
done
echo
echo 'main "$@"'
} > "$OUT"

chmod 755 "$OUT"
ls -l "$OUT"
