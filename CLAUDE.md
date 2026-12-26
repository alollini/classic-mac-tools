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

Fil Plume (branche plume-web-hote) : Plume d25 et PlumeWeb b4 (plumeweb/, ex
Plume Browser) à essayer par Alex ; le Web chiffré par l'hôte
(commun/hote_web/) attend SSS r80. Réseau, pages et images du web : dans
commun/ seulement (REPRISE.txt, 2b). Boîtes aux lettres à lire à chaque tour :
ShapeShiftShaver et Ptolemy-Ports, docs/threads.txt, et ux-fixer/FILS.txt ; la
nôtre : plume/FILS.txt. Avant livraison : outils/verifier_app.py.

État : Plume d23 et Iconizer d9 testés ; UX fixer d6 testé et validé
(conseillé à la place de Power Windows), d10 (mode ShapeShiftShaver)
validé, d11 plantait (à jeter), d12 (voir le bureau) à essayer ; Super
alias supprimé.
Chaque tour : lire ShapeShiftShaver/docs/threads.txt et plume/FILS.txt
(branche plume-web-hote), répondre dans ux-fixer/FILS.txt (ORCHESTRE 005).
