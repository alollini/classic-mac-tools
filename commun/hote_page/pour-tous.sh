#!/bin/sh
# pour-tous.sh Plume.xpi [RACINE] - « Plume pour Firefox » pour tous les utilisateurs d'un Linux, du premier coup. sudo : OUI.
# Pour Fusion (sur le clone : RACINE est le dossier ou il est monte), ou pour un poste. Rien a faire ensuite dans Firefox.
# Il ecrit trois choses, et le dit :
#   /usr/local/lib/plume                          le relais et l'extension
#   /usr/lib/mozilla/native-messaging-hosts       la fiche par laquelle Firefox trouve le relais
#   /etc/firefox/policies/policies.json           la regle qui installe l'extension (ce qui y est deja reste)
# Plume.xpi doit etre SIGNE par Mozilla : le Firefox ordinaire refuse les autres, sans exception. Pourquoi ne pas couper cette
# verification (possible dans Firefox ESR seulement) : elle protege d'autres extensions que la notre.
# Le retirer :  pour-tous.sh retirer [RACINE]
set -e
ici=$(cd "$(dirname "$0")" && pwd) ; X=$1 ; R=${2%/} ; ID=plume@alollini
L=$R/usr/local/lib/plume ; F=$R/usr/lib/mozilla/native-messaging-hosts ; P=$R/etc/firefox/policies/policies.json
regle() {                      # regle URL : l'ajoute ; sans URL : l'ote
  python3 -I - "$P" "$ID" "$1" <<'FIN'
import json, os, sys
p, i, url = sys.argv[1:4]
d = json.load(open(p, encoding='utf-8')) if os.path.exists(p) else {}        # illisible : on s'arrete, rien n'est touche
r = d.setdefault('policies', {}).setdefault('ExtensionSettings', {})
if url: r[i] = {'installation_mode': 'normal_installed', 'install_url': url}  # « normal » : chacun peut encore la couper chez lui
else:
    r.pop(i, None)
    if not r: del d['policies']['ExtensionSettings']
if d == {'policies': {}}: os.path.exists(p) and os.remove(p)
else:
    os.makedirs(os.path.dirname(p), exist_ok=True); n = p + '.neuf'
    with open(n, 'w', encoding='utf-8') as f: json.dump(d, f, indent=2, ensure_ascii=False); f.write('\n')
    os.chmod(n, 0o644); os.replace(n, p)
FIN
}
if [ "$X" = retirer ] ; then
  regle "" ; rm -f "$F/plume_relais.json" "$L/plume_relais" "$L"/Plume-*.xpi ; rmdir "$L" 2>/dev/null || true
  echo "Plume pour Firefox : retire." ; exit 0
fi
[ -f "$X" ] || { echo "usage : pour-tous.sh Plume.xpi [RACINE]" ; exit 1 ; }
V=$(python3 -I -c 'import json, sys, zipfile
z = zipfile.ZipFile(sys.argv[1]); m = json.loads(z.read("manifest.json"))
if m["browser_specific_settings"]["gecko"]["id"] != sys.argv[2]: sys.exit("ce n est pas Plume")
if "META-INF/mozilla.rsa" not in z.namelist() and sys.argv[3] != "1": sys.exit("Plume.xpi n est pas signe par Mozilla : Firefox le refuserait (PLAN.txt, 5)")
print(m["version"])' "$X" "$ID" "${PLUME_ESSAI:-0}") || exit 1
case $(uname -m) in x86_64|amd64) m=intel ;; aarch64|arm64) m=arm ;; *) echo "processeur pas prevu" ; exit 1 ;; esac
mkdir -p "$L" "$F"
for f in "$ici/programmes/relais-linux-$m:$L/plume_relais:755" "$X:$L/Plume-$V.xpi:644" ; do
  s=${f%%:*} ; d=${f#*:} ; o=${d##*:} ; d=${d%:*} ; cp "$s" "$d.neuf" ; chmod "$o" "$d.neuf" ; mv -f "$d.neuf" "$d"
done
printf '{"name":"plume_relais","description":"Plume","path":"/usr/local/lib/plume/plume_relais","type":"stdio","allowed_extensions":["%s"]}\n' "$ID" > "$F/plume_relais.json"
regle "file:///usr/local/lib/plume/Plume-$V.xpi"      # le numero est dans le nom : une nouvelle version se reinstalle d'elle-meme
for f in "$L"/Plume-*.xpi ; do [ "$f" = "$L/Plume-$V.xpi" ] || rm -f "$f" ; done
echo "Plume pour Firefox $V : pose. Au prochain depart de Firefox."
