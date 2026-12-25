# classic-mac-tools - lire REPRISE.txt d'abord

But : outils ouverts pour Mac OS 9 (PowerPC, Classic, SheepShaver / SSS) :
Plume, PlumeWeb, Iconizer, Convertir WebP, Alex grey, UX fixer. Dépôt
public.

Règles d'Alex : réponses en français, concises, niveau de confiance en %,
peu d'émojis ; peu de procédures à retenir ; fichier à éditer = commande
complète avec chemin entier et sudo oui/non ; livraisons Mac OS 9 en .sit
(noms <= 31 caractères, Lisez-moi MacRoman CR, ASCII). Commits :
12020669+alollini@users.noreply.github.com ; Alex fait les merges. Rien du
code de Power Windows. Thèmes Kaleidoscope privés : jamais dans le dépôt.
Interface : lire doc/UX guidelines.txt avant de toucher à une fenêtre.

Compiler et essayer : LISEZMOI.txt (COMPILER, ESSAIS), README.md (Tests).
Publier : un seul workflow, lancé par Alex (Actions > Build and release), une
release = classic-mac-tools.sit. Artifacts : 1 jour. Pas d'autre workflow.
Absent du dépôt : Universal Interfaces d'Apple (chez Alex), ROM, disques
.dsk, thèmes privés. Manuel : REPRISE.txt + LISEZMOI.txt (à tenir à jour).

Boîtes aux lettres, à lire au début de chaque tour : ShapeShiftShaver et
Ptolemy-Ports, docs/threads.txt ; la nôtre : plume/FILS.txt.

État (25 déc.) : Plume d24 et PlumeWeb b3 (plumeweb/, ex Plume Browser) à
essayer par Alex. Web chiffré par l'hôte (commun/hote_web/) : attend SSS
r80. Réseau, moteur de page et enregistrement des images dans commun/ pour
Plume et PlumeWeb (REPRISE.txt, « Un seul code ») ; avant livraison :
outils/verifier_app.py. Plume d23 et Iconizer d9 testés ; UX fixer d6 testé
et validé (conseillé à la place de Power Windows), d8 sans défaut chez Alex
(22 déc.), d9 (mode ShapeShiftShaver) validé avec SSS r76, d10 (pointeur,
textes) dans le paquet ; Super alias supprimé.
