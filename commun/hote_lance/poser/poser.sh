#!/bin/sh
# poser.sh LISTE DOSSIER_PARTAGE : dans « Applications Unix » du dossier partage, un lanceur par .desktop de la liste.
# A passer par la session, avant le depart du Mac (Fusion-1999, ou qui veut) ; sans sudo ; 0,1 s ; le repeter ne change rien.
# Il ne touche qu'a ses lanceurs (createur HLan) : un autre fichier du meme nom reste, et c'est dit. Rien n'est efface.
set -e
ici=$(cd "$(dirname "$0")" && pwd) ; L=$1 ; P=$2
[ -d "$L" ] && [ -d "$P" ] && [ -w "$P" ] || { echo "usage : poser.sh LISTE DOSSIER_PARTAGE" ; exit 1 ; }
[ -e "$P/._Applications Unix" ] || tar -xzf "$ici/applications-unix.tar.gz" -C "$P" --no-same-owner
mkdir -p "$P/Applications Unix" ; cd "$P/Applications Unix"
for f in "$L"/*.desktop ; do
  [ -f "$f" ] || continue
  n=${f##*/} ; n=${n%.desktop}
  case $n in ''|.*|' '*|*'.'|*' '|*[!A-Za-z0-9\ .-]*) echo "nom refuse : $n" ; continue ;; esac
  [ ${#n} -le 31 ] || { echo "nom trop long : $n" ; continue ; }
  if [ -e "$n" ] && { [ -s "$n" ] || [ "$(dd if="./._$n" bs=1 skip=54 count=4 2>/dev/null)" != HLan ] ; } ; then
    echo "deja la, pas de nous : $n" ; continue ; fi
  # deja la : laisse, avec l icone que quelqu un lui a donnee
  [ -e "$n" ] || { cp "$ici/lanceur.appledouble" "./._$n.neuf" ; mv -f "./._$n.neuf" "./._$n" ; : > "$n" ; echo "pose : $n" ; }
done
