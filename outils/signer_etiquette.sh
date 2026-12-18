#!/bin/bash
# Étiquette annotée SIGNÉE (signature SSH), poussée, puis vérifiée par GitHub.
# Usage : SIGNING_KEY=... bash outils/signer_etiquette.sh ETIQUETTE "message"
# La clé privée n'existe que le temps de la signature (fichier 0600 effacé).
# Échec si le secret manque ou si GitHub ne dit pas « verified » : la clé
# publique doit être inscrite dans le compte alollini comme clé de SIGNATURE.
set -euo pipefail
tag=$1; msg=$2
[ -n "${SIGNING_KEY:-}" ] || { echo "Secret SIGNING_KEY absent ou vide du dépôt"; exit 1; }
cle=$(mktemp); trap 'rm -f "$cle"' EXIT; chmod 600 "$cle"
printf '%s\n' "$SIGNING_KEY" > "$cle"
git config user.name alollini
git config user.email 12020669+alollini@users.noreply.github.com
git config gpg.format ssh
git config user.signingkey "$cle"
git tag -s "$tag" -m "$msg" "$GITHUB_SHA"
git push origin "refs/tags/$tag"
obj=$(git rev-parse "refs/tags/$tag")
v=$(gh api "repos/$GITHUB_REPOSITORY/git/tags/$obj" -q '(.verification.verified|tostring)+" "+.verification.reason')
echo "Étiquette $tag : $v"
[ "${v%% *}" = true ] || { echo "Non vérifiée par GitHub (clé de signature inscrite ?)"; exit 1; }
