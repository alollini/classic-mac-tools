# classic-mac-tools - lire REPRISE.txt d'abord

But : outils ouverts pour Mac OS 8.1 à 9.2.2 (Basilisk II, ShapeShiftShaver,
Classic, vrais Mac) : UX fixer, Plume, PlumeWeb, Iconizer, Alex grey, System
Folder Cleaner, Classic propre, GaiaBench. Un seul .sit, en clair : un
installeur et un dossier par outil (doc/Installeur.txt). À part : Convertir WebP (macOS,
Linux). Dépôt public. Un seul fil le tient depuis le 28 déc. 2026.

## Chaque tour
1. alollini/orchestre (privé, à ajouter au fil) : la dernière consigne, les
   journaux. Lire les boîtes des autres : ShapeShiftShaver, Ptolemy-Ports et
   Fusion-2005, docs/threads.txt ; espacelollini-gaia-voyage-dev, FILS.txt.
   Le fil « Coordination 3D » décide de l'ordre (ORCHESTRE 006 et 007 :
   REPRISE.txt, 1b et 1c) ; Alex porte ses messages.
   Puis GitHub : doc/GitHub.txt (pièges, compilations, issues, Retro68).
2. Travailler sur une branche ; À LA FIN DU TOUR, le fil la fusionne dans main et
   pousse (accord d'Alex pour tous les tours, 2 janv. 2027). Avant : tous les
   bancs de publier.yml, bons. Une fusion par tour (--no-ff) : si quelque chose
   casse, « git revert -m 1 » la défait, documents et sources. Jamais de push
   forcé. Alex essaie depuis les fichiers du release, pas ceux du fil : dire
   s'il faut « Run workflow », case « publish » cochée. Finir par
   REPRISE.txt (état) et FILS.txt (notre boîte).
3. Réponse à Alex : courte, en français, confiance en %, ce qui n'a pas été
   essayé, une seule chose à faire pour lui. UN essai au plus pour lui par
   tour, en une ligne : quoi, sur quelle machine, ce qu'il doit voir ; et sur
   un disque de travail seulement après une copie.

## Règles d'Alex
- Il n'est pas développeur ; sa mémoire des procédures est saturée. Fichier à
  éditer = commande complète, chemin entier, sudo oui ou non. Peu d'émojis.
- Pas essayé dans un vrai Mac OS : publié en « pre-release », pour les essayeurs,
  et dit en tête. La publication essayée d'avant reste ; elle ne s'efface, par
  Alex, qu'une fois la nouvelle essayée (Alex, 30 déc. ; installeur/ESSAIS.txt).
  Un banc d'essai va dans le dépôt le jour où il est écrit.
- Rien n'est supprimé sur GitHub sans son accord. Lui seul lance « Run
  workflow ». Pas d'autre workflow ; fichiers d'Actions gardés 1 jour.
- Commits : alollini, 12020669+alollini@users.noreply.github.com. Jamais de
  push forcé.
- Livraisons Mac OS 9 : .sit, noms de 31 caractères au plus, Lisez-moi en
  ASCII, fins de ligne CR.
- Jamais dans le dépôt : ROM, disques, Universal Interfaces d'Apple, clés, les
  deux thèmes Kaleidoscope privés d'Alex (seul « Alex grey » est public), ni
  rien du code de Power Windows.
- Code sûr, bref, léger, rapide ; commentaires là où ils aident Alex à se
  rappeler pourquoi ; dire pourquoi une solution vaut mieux qu'une autre.

## Interface
Lire « doc/UX guidelines.txt » avant de toucher à une fenêtre. Ce fil en est
le gardien pour les cinq dépôts, qui y renvoient sans le recopier : toute
nouvelle règle est d'abord montrée à Alex (ou vient de lui, mot pour mot),
puis annoncée dans FILS.txt.

## Une pièce n'a qu'un domicile
- Page web, réseau, images reçues, glisser, menu contextuel : dans commun/,
  jamais dans Plume ou PlumeWeb seuls.
- commun/hote_web/ : SSS et PP le recopient entier. Ne le changer que pour une
  vraie correction, et le leur dire.
- Ce qui vient d'un autre dépôt : noter le dépôt et le commit d'origine. Il
  n'efface sa copie qu'une fois la nôtre publiée et essayée par Alex.
- Licences : MIT ici ; installeur, nettoyeur, GaiaBench et Classic propre en GPL 2 ou
  suivante.

Compiler, essayer : LISEZMOI.txt. Avant de livrer une application PowerPC :
outils/verifier_app.py. À tenir à jour : REPRISE.txt, LISEZMOI.txt, README.md.
