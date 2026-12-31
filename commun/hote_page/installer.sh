#!/bin/sh
# installer.sh - pose le relais de Plume pour Firefox, pour cet utilisateur seulement. Pas de sudo.
# Linux (PC, Raspberry Pi) et macOS 11 ou plus. Il écrit deux fichiers, et le dit :
#   le programme « plume_relais », et la fiche par laquelle Firefox le trouve.
# Le retirer :  sh installer.sh retirer
set -e
ici=$(cd "$(dirname "$0")" && pwd)
case "$(uname -s)" in
  Linux)  pour="$HOME/.local/share/plume"; fiche="$HOME/.mozilla/native-messaging-hosts"; s=linux ;;
  Darwin) pour="$HOME/Library/Application Support/Plume"; fiche="$HOME/Library/Application Support/Mozilla/NativeMessagingHosts"; s=mac ;;
  *) echo "Ce systeme n'est pas encore prevu : $(uname -s)"; exit 1 ;;
esac
case "$(uname -m)" in x86_64|amd64) m=intel ;; arm64|aarch64) m=arm ;; *) echo "Ce processeur n'est pas prevu : $(uname -m)"; exit 1 ;; esac
if [ "$1" = retirer ]; then
  rm -f "$pour/plume_relais" "$fiche/plume_relais.json"; rmdir "$pour" 2>/dev/null || true
  echo "Retire. Dans Firefox, enlevez aussi l'extension Plume."; exit 0
fi
[ -f "$ici/programmes/relais-$s-$m" ] || { echo "Il manque programmes/relais-$s-$m a cote de installer.sh"; exit 1; }
# ~/.mozilla, même si le profil est dans ~/.config/mozilla (Firefox récents) : c'est là qu'il cherche, et il ne change pas de profil (essayé, 153)
mkdir -p "$pour" "$fiche"
# cat, et non cp : une copie neuve, sans l'etiquette « telecharge d'Internet » que macOS refuserait a Firefox
cat "$ici/programmes/relais-$s-$m" > "$pour/plume_relais.neuf"
chmod 755 "$pour/plume_relais.neuf"; mv -f "$pour/plume_relais.neuf" "$pour/plume_relais"
printf '{"name":"plume_relais","description":"Plume","path":"%s","type":"stdio","allowed_extensions":["plume@alollini"]}\n' "$pour/plume_relais" > "$fiche/plume_relais.json"
echo "Fait :"
echo "  $pour/plume_relais"
echo "  $fiche/plume_relais.json"
echo
echo "Reste a faire, dans Firefox :"
echo "  1. adresse :  about:debugging#/runtime/this-firefox"
echo "  2. bouton  :  Charger un module complementaire temporaire..."
echo "  3. fichier :  $ici/Plume.xpi"
