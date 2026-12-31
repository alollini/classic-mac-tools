/* UX fixer - tableau de bord (cdev, PowerPC). Les réglages s'appliquent tout
 * de suite à l'INIT déjà chargé (fiche Gestalt) et vont dans le fichier de
 * préférences, relu au démarrage suivant. */
#include "ux_fixer.h"

/* Messages du Control Panel (Devices.h) */
enum { mInit = 0, mHit, mClose, mNul, mUpdate, mActiv, mDeactiv, mKey, mMach,
       mUndo, mCut, mCopy, mPaste, mClear, mCursor };
/* Éléments du DITL, dans l'ordre */
enum { iPlein = 1, iRedessiner, iHote, iHoteEtat, iBureau, iBureauEtat, iExpose, iAnime, iExposeEtat,
       iTitreExclues, iExclues, iEtat, iAide, iVersion, iLangue, iMasques, iEntieres };  /* d15 : les deux derniers, à la fin : les numéros d'avant ne bougent pas */
/* d13 : les éléments au texte fixe, dans l'ordre de S_CASES (STR#) */
static const short CASES[] = { iPlein, iRedessiner, iHote, iBureau, iExpose, iAnime, iTitreExclues, iAide, iMasques, iEntieres };
enum { NB_CASES = sizeof(CASES) / sizeof(CASES[0]) };

static Reglages r;
static long vu = -1;               /* somme des compteurs déjà affichée */
static long vuHote = -1;           /* de même pour la ligne de l'hôte (d9) */
static long vuCoins = -1;          /* et pour celles des coins (d11) */
static long version;               /* interface de ShapeShiftShaver, 0 : non détecté */
static short textes = UX_ID;       /* d13 : la liste de textes de la langue : UX_ID anglais, UX_ID + 1 français */

static Fiche *LaFiche(long *code)
{
    long v = 0;
    *code = 0;
    if (Gestalt(UX_SIGNATURE, &v) || v == 0) return NULL;
    if (v <= UX_CODES) { *code = v; return NULL; }
    if (((Fiche *)v)->signature != UX_SIGNATURE || ((Fiche *)v)->version != UX_FICHE) {
        *code = -1;                /* autre version chargée : redémarrer */
        return NULL;
    }
    return (Fiche *)v;
}

static Handle Element(DialogPtr d, short n, short k)
{
    short type; Handle h; Rect b;
    GetDialogItem(d, n + k, &type, &h, &b);
    return h;
}

static void Ajouter(Str255 s, ConstStr255Param a)
{
    short i;
    for (i = 1; i <= a[0] && s[0] < 255; i++) s[++s[0]] = a[i];
}

static void AjouterIndex(Str255 s, short k)
{
    Str255 t;
    GetIndString(t, textes, k);
    Ajouter(s, t);
}

/* Ajoute le texte k du STR#, ^0 à ^(nv-1) remplacés par les nombres v,
 * et ^ suivi d'un chiffre au-delà par nom (d4). */
static void Modele(Str255 s, short k, const long *v, short nv, ConstStr255Param nom)
{
    Str255 m, t;
    short i, j;
    GetIndString(m, textes, k);
    for (i = 1; i <= m[0]; i++) {
        if (m[i] == '^' && i < m[0] && m[i + 1] >= '0' && m[i + 1] <= '9') {
            j = m[++i] - '0';
            if (j < nv) { NumToString(v[j], t); Ajouter(s, t); }
            else if (nom) Ajouter(s, nom);
        } else if (s[0] < 255) s[++s[0]] = m[i];
    }
}

static void Etat(DialogPtr d, short n)
{
    Str255 s, t;
    long code;
    Fiche *f = LaFiche(&code);
    s[0] = 0;
    if (f) {
        long v[3];
        long somme = f->pleins + f->contours + f->grisVus + f->images + f->ticks + f->photos;
        if (somme == vu) return;                       /* rien de neuf : pas de clignotement */
        vu = somme;
        AjouterIndex(s, S_CHARGE);
        NumToString(f->pleins, t); Ajouter(s, t);
        if (f->finder || f->gris) {                    /* d5 : par quelle porte */
            v[0] = f->finder; v[1] = f->gris;
            Modele(s, S_GRIS, v, 2, NULL);
        }
        AjouterIndex(s, S_CONTOURS);
        NumToString(f->contours, t); Ajouter(s, t);
        if (f->contours) Modele(s, S_RAISONS, f->raisons, R_NB, f->dernier);   /* pourquoi */
        AjouterIndex(s, S_POINT);
        if (f->ticks) {                                /* d6 : rythme du dernier geste plein */
            v[0] = f->images; v[1] = f->ticks; v[2] = f->pauses;
            Modele(s, S_RYTHME, v, 3, NULL);
            if (f->photos >= 0) {                      /* d8 : pas servis par la photo */
                v[0] = f->photos;
                Modele(s, S_PHOTO, v, 1, NULL);
            }
        }
        if (f->grisSans) {                             /* d5 ; d10 : seulement s'il y a à dire (255 caractères) */
            v[0] = f->grisVus; v[1] = f->grisSans;
            Modele(s, S_VUS, v, 2, NULL);
        }
        if (f->classic) AjouterIndex(s, S_CLASSIC);
    } else {
        if (vu == -2) return;
        vu = -2;
        AjouterIndex(s, code == UX_SAUTE ? S_SAUTE : code == UX_MEMOIRE ? S_MEMOIRE : code == UX_POWER ? S_POWER :
                        code == -1 ? S_AUTRE_VERSION : S_PAS_CHARGE);
    }
    SetDialogItemText(Element(d, n, iEtat), s);
}

/* d9 : la ligne sous la case « ShapeShiftShaver ». La détection est faite
 * ici même (Gestalt), pour être visible avant le premier geste. */
static void EtatHote(DialogPtr d, short n)
{
    Str255 s;
    long code, v[4], t = 0, somme;
    Fiche *f = LaFiche(&code);
    if (vuHote == -1) {                                /* une fois par ouverture du tableau de bord */
        version = 0;
        if (Gestalt(UX_HOTE, &t) == noErr && t != 0)
            version = ((HoteProc)t)(H_VERSION, 0, 0, 0, 0);
    }
    somme = version * 1000003 + (f ? f->hotes * 1009 + f->refus * 7 + f->raisonRefus : 0);
    if (somme == vuHote) return;
    vuHote = somme;
    s[0] = 0;
    if (version >= 1) {
        v[0] = version;
        v[1] = f ? f->hotes : 0;
        v[2] = f ? f->refus : 0;
        v[3] = f ? f->raisonRefus : 0;                 /* 0 : aucun refus ; sinon H_REFUS_* */
        Modele(s, S_HOTE_OUI, v, 4, NULL);
    } else AjouterIndex(s, S_HOTE_NON);
    SetDialogItemText(Element(d, n, iHoteEtat), s);
}

/* d11 : sous « Voir le bureau » et « Exposé » : la dernière fois, et ce qui
 * a manqué. Exposé est grisé (HOTE_EXPOSE), et la ligne dit pourquoi. */
static void Raison(Str255 s, long x)
{
    if (x <= 0 || x >= X_NB) return;
    AjouterIndex(s, S_ARRET);
    AjouterIndex(s, S_ARRET + (short)x);
}

static void EtatCoins(DialogPtr d, short n)
{
    Str255 s;
    long code, v[3], somme;
    Fiche *f = LaFiche(&code);
    Boolean classic = f && f->classic;
    somme = version * 1000003 + (f ? f->bureaux * 1009 + f->bureauArret * 7 + f->erreurAE + f->exposes * 10007
                                     + f->exposeArret * 77 + f->fenetres : 0);
    if (somme == vuCoins) return;
    vuCoins = somme;
    HiliteControl((ControlHandle)Element(d, n, iBureau), classic ? 255 : 0);
    HiliteControl((ControlHandle)Element(d, n, iExpose), classic || version < HOTE_EXPOSE ? 255 : 0);
    HiliteControl((ControlHandle)Element(d, n, iAnime), classic || version < HOTE_EXPOSE ? 255 : 0);
    HiliteControl((ControlHandle)Element(d, n, iMasques), classic || version < HOTE_EXPOSE ? 255 : 0);
    HiliteControl((ControlHandle)Element(d, n, iEntieres), classic || version < HOTE_EXPOSE ? 255 : 0);

    s[0] = 0;
    if (classic) AjouterIndex(s, S_COINS_CLASSIC);
    else if (f) {
        if (f->bureaux) {
            v[0] = f->bureaux; v[1] = f->masques; v[2] = f->poussees;
            Modele(s, S_BUREAU, v, 3, NULL);
        }
        Raison(s, f->bureauArret);
        if (f->erreurAE) { v[0] = f->erreurAE; Modele(s, S_ERREUR, v, 1, NULL); }
    }
    SetDialogItemText(Element(d, n, iBureauEtat), s);

    s[0] = 0;
    if (version < HOTE_EXPOSE) AjouterIndex(s, S_EXPOSE_NON);
    else if (f) {
        if (f->exposes) {
            v[0] = f->exposes; v[1] = f->fenetres; v[2] = f->entieres;
            Modele(s, S_EXPOSE, v, 3, NULL);
        }
        Raison(s, f->exposeArret);
    }
    SetDialogItemText(Element(d, n, iExposeEtat), s);
}

/* d12 : Contrôle-clic (bouton droit) dans la liste des programmes exclus, le
 * seul texte à saisir ici : Couper et Copier s'il y a une sélection, Coller si
 * le presse-papiers contient du texte (doc/UX guidelines.txt, section 6 ; sans
 * style, « Coller sans mise en forme » ferait la même chose que Coller).
 * C'est l'INIT qui prend ce clic, dans son filtre d'événements : sinon le
 * Dialog Manager le suivrait jusqu'au relâchement, et la sélection serait
 * perdue. INIT absent : un clic ordinaire. */
static void MenuTexte(DialogPtr d, Point ou)
{
    enum { MENU = 20123 };
    TEHandle te = ((DialogPeek)d)->textH;
    MenuHandle m;
    GrafPtr garde;
    Point p = ou;
    Str255 t;
    long off;
    short i, clic, choix, n = 0, quoi[3];
    if (!te) return;
    GetPort(&garde);
    SetPort((GrafPtr)d);
    GlobalToLocal(&p);
    clic = TEGetOffset(p, te);
    if (clic < (**te).selStart || clic > (**te).selEnd) TESetSelect(clic, clic, te);   /* hors de la sélection */
    SetPort(garde);
    if ((**te).selEnd > (**te).selStart) { quoi[n++] = S_COUPER; quoi[n++] = S_COPIER; }
    if (GetScrap(NULL, 'TEXT', &off) > 0) quoi[n++] = S_COLLER;
    if (n == 0) return;
    t[0] = 0;
    m = NewMenu(MENU, t);
    if (!m) return;
    for (i = 0; i < n; i++) {
        GetIndString(t, textes, quoi[i]);
        AppendMenu(m, t);
    }
    InsertMenu(m, -1);                               /* -1 : hors de la barre des menus */
    choix = (short)PopUpMenuSelect(m, ou.v, ou.h + 1, 0);    /* mot bas : la commande, ou 0 */
    DeleteMenu(MENU);
    DisposeMenu(m);
    if (choix < 1 || choix > n) return;
    switch (quoi[choix - 1]) {
    case S_COUPER: DialogCut(d);   ZeroScrap(); TEToScrap(); break;
    case S_COPIER: DialogCopy(d);  ZeroScrap(); TEToScrap(); break;
    case S_COLLER: if (TEFromScrap() == noErr) DialogPaste(d); break;
    }
}

static void Appliquer(void)
{
    long code;
    Fiche *f = LaFiche(&code);
    if (f) f->r = r;              /* effet immédiat */
    EcrireReglages(&r);
}

static void Cases(DialogPtr d, short n)
{
    SetControlValue((ControlHandle)Element(d, n, iPlein), r.plein);
    SetControlValue((ControlHandle)Element(d, n, iRedessiner), r.redessiner);
    SetControlValue((ControlHandle)Element(d, n, iHote), r.hote);
    SetControlValue((ControlHandle)Element(d, n, iBureau), r.bureau);
    SetControlValue((ControlHandle)Element(d, n, iExpose), r.expose);
    SetControlValue((ControlHandle)Element(d, n, iAnime), r.anime);
    SetControlValue((ControlHandle)Element(d, n, iMasques), !(r.sans & SANS_MASQUES));
    SetControlValue((ControlHandle)Element(d, n, iEntieres), !(r.sans & SANS_ENTIERES));
}

/* d13 : tout le tableau de bord dans la langue choisie ; sans choix, celle du
 * système : le français pour la France, la Belgique, le Canada, le Luxembourg
 * et la Suisse, sinon l'anglais (la règle de l'installeur). */
static void Langue(DialogPtr d, short n)
{
    Str255 t;
    short k, l = r.langue;
    if (l == SYSTEME) {
        long p = GetScriptManagerVariable(40);         /* smRegionCode */
        l = p == 1 || p == 6 || p == 11 || p == 18 || p == 98 ? FRANCAIS : ANGLAIS;
    }
    textes = l == FRANCAIS ? UX_ID + 1 : UX_ID;
    SetControlValue((ControlHandle)Element(d, n, iLangue), l);
    for (k = 0; k < NB_CASES; k++) {
        GetIndString(t, textes, S_CASES + k);
        if (CASES[k] == iTitreExclues || CASES[k] == iAide) SetDialogItemText(Element(d, n, CASES[k]), t);
        else SetControlTitle((ControlHandle)Element(d, n, CASES[k]), t);
    }
    vu = vuHote = vuCoins = -1;                        /* les lignes d'état se récrivent */
}

/* Point d'entrée du fragment du tableau de bord */
long Panneau(short message, short item, short n, short id, EventRecord *ev,
             long valeur, DialogPtr d)
{
    long code;
    Fiche *f;
    Str255 t;
    short i;
    Point ou;
    Handle h;
    (void)id; (void)ev;

    switch (message) {
    case mInit:
        f = LaFiche(&code);
        if (f) r = f->r;
        else LireReglages(&r);
        Cases(d, n);
        SetDialogItemText(Element(d, n, iExclues), r.exclues);
        if (f) {
            GetDialogItem(d, n + iExclues, &i, &h, &f->zone);
            f->clic.v = f->clic.h = 0;
            f->panneau = (WindowRef)d;
        }
        Langue(d, n);
        Etat(d, n);
        EtatHote(d, n);
        EtatCoins(d, n);
        break;
    case mHit:
        if (item - n == iPlein) r.plein = !r.plein;
        else if (item - n == iRedessiner) r.redessiner = !r.redessiner;
        else if (item - n == iHote) r.hote = !r.hote;
        else if (item - n == iBureau) r.bureau = !r.bureau;
        else if (item - n == iExpose) r.expose = !r.expose;
        else if (item - n == iAnime) r.anime = !r.anime;
        else if (item - n == iMasques) r.sans ^= SANS_MASQUES;
        else if (item - n == iEntieres) r.sans ^= SANS_ENTIERES;
        else if (item - n == iLangue) {                /* le choix est gardé, même s'il est celui du système */
            i = GetControlValue((ControlHandle)Element(d, n, iLangue));
            if (i != ANGLAIS && i != FRANCAIS) break;
            r.langue = (Boolean)i;
            Langue(d, n);
            Appliquer();
            Etat(d, n);
            EtatHote(d, n);
            EtatCoins(d, n);
            break;
        } else break;
        Cases(d, n);                  /* pas le texte : une saisie en cours reste */
        Appliquer();
        break;
    case mClose:                      /* la liste d'exclusion s'applique ici */
        f = LaFiche(&code);
        if (f) f->panneau = NULL;
        GetDialogItemText(Element(d, n, iExclues), t);
        for (i = 0; i <= t[0] && t[i] == r.exclues[i]; i++) ;
        if (i <= t[0]) {
            for (i = 0; i <= t[0]; i++) r.exclues[i] = t[i];
            Appliquer();
        }
        break;
    case mNul:                        /* compteurs à jour pendant les essais */
        f = LaFiche(&code);
        if (f && (f->clic.v || f->clic.h)) {
            ou = f->clic;
            f->clic.v = f->clic.h = 0;
            MenuTexte(d, ou);
        }
        Etat(d, n);
        EtatHote(d, n);
        EtatCoins(d, n);
        break;
    case mCut:   DialogCut(d);    break;
    case mCopy:  DialogCopy(d);   break;
    case mPaste: DialogPaste(d);  break;
    case mClear: DialogDelete(d); break;
    }
    return valeur;
}
