/* contrat.h - lancer un programme de l'hôte depuis Mac OS : Gestalt 'SSSl', interface 1.
 * SPDX-License-Identifier: MIT
 * Copyright (c) 2026 alollini (Espace Lollini), avec Claude.
 *
 * PROJET du 30 déc. 2026 (ORCHESTRE 009, C) : à relire par SSS, PP et Fusion avant
 * d'écrire une ligne de code. Rien n'est encore fait, ni ici ni chez eux.
 *
 * Le dossier « Applications Unix » du Mac contient un lanceur par programme de l'hôte
 * (Firefox, LXTerminal...). Ouvert, le lanceur donne son NOM à l'émulateur, qui lance ce
 * qui porte ce nom dans SA liste. Sur un vrai Mac ce Gestalt n'existe pas.
 *
 * Gestalt 'SSSl' rend l'adresse d'une fonction de l'émulateur, appelée comme celles de
 * 'SSSw' et de 'SSSh' :   long f(long op, long a, long b, long c, long d)
 * Négatif : refus ou erreur. Aucune opération n'attend.
 *
 * LES CINQ RÈGLES DE SÛRETÉ (ORCHESTRE 009 ; elles passent avant tout le reste)
 *  1. Le Mac donne un NOM, rien d'autre : ni commande, ni option, ni chemin, ni fichier
 *     à ouvrir. Lettres sans accent, chiffres, espace, point, tiret ; 1 à 31 caractères ;
 *     ni espace ni point en tête ou en queue. Tout autre nom : HL_E_NOM, sans chercher.
 *  2. L'hôte ne lance que ce qui porte ce nom dans sa liste : le fichier « NOM.desktop »
 *     du dossier de la liste, comparé octet pour octet (majuscules comprises). Il en lit
 *     la ligne Exec= lui-même, en retire les %f %u %F %U et autres codes, et la lance
 *     SANS interprète de commandes (execvp, CreateProcess, NSTask : jamais system() ni
 *     « sh -c »). Un .desktop sans Exec=, ou qui est un lien vers ailleurs : refusé.
 *  3. La liste est hors de tout dossier que le Mac peut écrire : ni dossier partagé, ni
 *     disque du Mac. Sous Fusion : /EMULATION/Applications Unix, à root, lisible par tous.
 *     L'émulateur vérifie au lancement qu'aucun dossier partagé ne la contient ni ne la
 *     recouvre ; sinon, pas de porte.
 *  4. Pas de liste, pas de porte : sans ce dossier, le Gestalt n'est pas installé.
 *  5. Chaque demande est notée dans le journal de l'émulateur, acceptée ou refusée, avec
 *     le nom tel qu'il a été reçu (les octets hors règle 1 écrits en hexadécimal).
 *  De plus : pas plus d'un lancement par seconde (HL_E_PLEIN), contre un programme du Mac
 *  qui s'emballerait.
 *
 * Ce fichier est lu des deux côtés : par l'émulateur (hl_commun.c, à écrire ici, copié tel
 * quel par SSS et PP) et par le lanceur (à écrire ici, 68k et PowerPC). Il ne dépend de rien. */
#ifndef HL_CONTRAT_H
#define HL_CONTRAT_H

#define HL_GESTALT 0x5353536CL      /* 'SSSl' */
#define HL_INTERFACE 1

enum {
    HL_VERSION = 0,     /*                          -> 1 */
    HL_NOMBRE,          /*                          -> combien de programmes dans la liste (64 au plus), relue à chaque fois */
    HL_NOM,             /* (rang, adresse, max)     -> longueur ; le nom du rang 0, 1, 2... en ordre alphabétique, chaîne C
                         *   en ASCII, pour que l'installeur fasse un lanceur par programme. Un .desktop dont le nom
                         *   ne suit pas la règle 1 n'est pas compté. */
    HL_LANCE,           /* (nom)                    -> 0 : lancé. nom : chaîne C, règle 1 */
    HL_ICONE            /* (rang, adresse, max)     -> réservé (l'icône du programme, plus tard) : HL_E_INCONNU */
};

enum {
    HL_E_INCONNU = -1,  /* opération inconnue */
    HL_E_NOM     = -2,  /* nom hors de la règle 1, ou absent de la liste */
    HL_E_ADRESSE = -3,  /* adresse hors de la mémoire du Mac */
    HL_E_ECHEC   = -4,  /* dans la liste, mais l'hôte n'a pas pu le lancer (voir son journal) */
    HL_E_PLEIN   = -5   /* un lancement il y a moins d'une seconde */
};

#define HL_NOM_MAX   31
#define HL_LISTE_MAX 64
#endif
