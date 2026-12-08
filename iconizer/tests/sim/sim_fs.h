/* sim_fs.h - volume simulé (sim_fs.c) */
#ifndef SIM_FS_H
#define SIM_FS_H
#define SIM_MAX 256
#define SIM_RACINE 2           /* « Disque » */
#define SIM_SYSTEME 5          /* « Dossier Système » */
#define SIM_BUREAU 6           /* « Desktop Folder » */
typedef struct {
    int pris, dossier, verrou;
    long id, parent;
    unsigned char nom[64];
    OSType type, cre;
    uint16_t drapeaux;
    uint32_t cr, md;
    unsigned char *d[2];       /* fourche de données, de ressources */
    long lg[2];
} Noeud;
extern Noeud sim_n[SIM_MAX];
extern unsigned long sim_horloge, sim_libre_ko;
extern unsigned char sim_texte0[256], sim_texte1[256];
extern int sim_alertes;
extern unsigned char sim_question[256];
extern int sim_dialogues, sim_reponse_eps, sim_defaut, sim_annuler;   /* d9 : question des EPS (1 Non, 2 Oui) */
extern long sim_gestalt_ppc;          /* bits de Gestalt('ppcf') : 1 << 4 = AltiVec */
/* d8 : volumes en lecture seule. Le même catalogue, vu par un autre numéro de
 * volume : SIM_VOL_VERROU (« CD Essai ») se dit verrouillé dans ses attributs
 * et refuse toute écriture (vLckdErr) ; SIM_VOL_PARTAGE (« Partage ») se dit
 * libre mais refuse d'écrire (afpAccessDenied, droits d'un partage). */
#define SIM_VOL_VERROU  (-2)
#define SIM_VOL_PARTAGE (-3)
int sim_ajouter(long dir, const char *nom_mr, int dossier, long id);
int sim_trouver(long dir, const unsigned char *nom);
#endif
