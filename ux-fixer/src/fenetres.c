/* UX fixer - la table des fenêtres de tous les programmes (d11).
 *
 * WindowList ne contient que les fenêtres du programme en cours. Mais notre
 * filtre d'événements passe dans chaque programme quand il est devant : il y
 * recense les siennes. Règle : une fenêtre n'est lue que dans son programme ;
 * ailleurs, son adresse n'est qu'un nom (elle a pu être fermée).
 *
 * Quand : à son arrivée au premier plan, quand une de ses fenêtres devient
 * active, et après un clic (elle a pu être déplacée).
 * Appeler, pour Exposé, demande à tous de se recenser. Dans le vrai Mac OS le
 * filtre n'est appelé que chez le programme de devant (d12) : les autres
 * reçoivent un Apple event à nous (d14, plus bas), comme le Finder pour le
 * bureau (Repere, bureau.c).
 *
 * L'ordre des programmes sur l'écran est celui de leur dernier passage
 * devant (Mac OS 9 amène toutes les fenêtres d'un programme à la fois). */
#include "interne.h"

Programme progs[NB_PROGS];
Fenetre fens[NB_FENS];
long tour;
Boolean appelPhotos;
static unsigned long horloge;
static long numero = 16;                 /* images 1 à 15 : réservées (expose.c) */

enum { G_RIEN, G_PALETTE, G_DIALOGUE, G_DOC };
enum { TITRE_MIN = 18 };                 /* barre d'une palette : 12 à 16 pixels (16 : la palette d'outils de Photoshop 6, vue au
                                          * labo ; d14 la prenait pour une fenêtre, à 16) ; d'une fenêtre : 19 et plus */

static void Oublier(short i)
{
    if (fens[i].photo) hote(H_OUBLIE, fens[i].id, 0, 0, 0);
    fens[i].photo = false;
    fens[i].w = NULL;
}

/* Rend les lignes des programmes qui ont quitté */
void Purger(void)
{
    ProcessInfoRec info;
    short i, k;
    for (i = 0; i < NB_PROGS; i++) {
        if (!progs[i].pris) continue;
        info.processInfoLength = sizeof(info);
        info.processName = NULL;
        info.processAppSpec = NULL;
        if (GetProcessInformation(&progs[i].psn, &info) == noErr) continue;
        for (k = 0; k < NB_FENS; k++)
            if (fens[k].w && fens[k].prog == i) Oublier(k);
        progs[i].pris = false;
    }
}

static short LigneProgramme(const ProcessSerialNumber *psn)      /* créée au besoin ; -1 : table pleine */
{
    ProcessInfoRec info;
    Programme *p;
    Str255 nom;
    short i, k, libre = -1;
    for (k = 0; k < 2; k++) {
        for (i = 0; i < NB_PROGS; i++) {
            if (!progs[i].pris) { if (libre < 0) libre = i; }
            else if (MemePsn(&progs[i].psn, psn)) return i;
        }
        if (libre >= 0) break;
        Purger();
    }
    if (libre < 0) return -1;
    p = &progs[libre];
    p->psn = *psn;
    nom[0] = 0;
    info.processInfoLength = sizeof(info);
    info.processName = nom;
    info.processAppSpec = NULL;
    if (GetProcessInformation(&p->psn, &info) != noErr) return -1;
    p->finder = info.processSignature == 'MACS' && info.processType == 'FNDR';
    p->fond = (info.processMode & modeOnlyBackground) != 0 || info.processType == 'appe';
    p->exclu = p->modale = p->cache = p->muet = p->abonne = p->essaye = false;
    p->quand = 0;
    p->tour = -1;
    if (nom[0] > 31) nom[0] = 31;
    for (i = 0; i <= nom[0]; i++) p->nom[i] = nom[i];
    p->pris = true;
    return libre;
}

short LigneFinder(void)
{
    short i;
    for (i = 0; i < NB_PROGS; i++) if (progs[i].pris && progs[i].finder) return i;
    return -1;
}

static Boolean Vide(const Rect *r) { return r->right <= r->left || r->bottom <= r->top; }

/* Fenêtre surgissante du Finder : un onglet au bas de l'écran, plus étroit
 * que la fenêtre une fois ouverte. Elle reste avec le bureau. */
static Boolean Onglet(WindowPeek x, const Rect *s)
{
    Rect rc[12];
    if (s->bottom < coins.ecran.bottom) return false;
    if (s->bottom - s->top < 40) return true;                     /* fermée : l'onglet seul */
    return RectsRegion((const short *)*x->strucRgn, rc, 12) > 0
        && (rc[0].right - rc[0].left) * 5L < (s->right - s->left) * 4L;
}

/* La fenêtre du bureau : au Finder, sans titre, presque tout l'écran */
static Boolean EstBureau(WindowPeek x)
{
    Rect s = (**x->strucRgn).rgnBBox, c = (**x->contRgn).rgnBBox;
    return !Vide(&c) && c.top - s.top < TITRE_MIN
        && s.right - s.left >= (coins.ecran.right - coins.ecran.left) * 3L / 4
        && s.bottom - s.top >= (coins.ecran.bottom - coins.ecran.top) * 3L / 4;
}

/* Dans le Finder : la fenêtre du bureau, ou NULL. La dernière de sa liste ;
 * sous 9.0.4 elle n'a pas de structure (d12, vu dans le vrai Mac OS). Sa
 * région visible dit où le bureau se voit, compte tenu des fenêtres de tous
 * les programmes. */
WindowPeek FenetreBureau(void)
{
    WindowPeek x, b = NULL;
    for (x = PremiereFenetre(); x; x = x->nextWindow) if (x->visible) b = x;
    return b && b->strucRgn && b->contRgn && (EmptyRgn(b->strucRgn) || EstBureau(b)) ? b : NULL;
}

/* Genre d'une fenêtre visible du programme en cours, d'après ses mesures (le
 * genre déclaré, lui, dépend du dessin : Platinum, Kaleidoscope...) :
 *  - barre de titre ordinaire, ou grande fenêtre sans bord : un document ;
 *  - bord épais sans barre de titre : un dialogue ;
 *  - le reste, une palette : elle suit les fenêtres de son programme. */
static short Genre(WindowPeek x, Boolean finder)
{
    Rect s = (**x->strucRgn).rgnBBox, c = (**x->contRgn).rgnBBox;
    short l = s.right - s.left, h = s.bottom - s.top, titre, bord;
    if (l < 16 || h < 10) return G_RIEN;
    titre = Vide(&c) ? h : c.top - s.top;                         /* enroulée : il ne reste que le titre */
    bord = Vide(&c) ? 0 : c.left - s.left;
    if (finder && (EstBureau(x) || Onglet(x, &s))) return G_RIEN;
    if (titre >= TITRE_MIN) return G_DOC;
    if (titre >= 4 && bord >= 4 && l >= 200 && h >= 70) return G_DIALOGUE;
    if (titre < 4 && bord < 4 && l >= 200 && h >= 100 && x->windowKind != dialogKind) return G_DOC;
    return G_PALETTE;
}

/* Numéro de la première vraie fenêtre du programme p ; 0 : aucune */
long Active(short p)
{
    short i, a = -1;
    for (i = 0; i < NB_FENS; i++)
        if (fens[i].w && fens[i].prog == p && fens[i].doc && !fens[i].masquee && (a < 0 || fens[i].ordre < fens[a].ordre)) a = i;
    return a < 0 ? 0 : fens[a].id;
}

Boolean EstDocument(WindowPeek x, Boolean finder)
{
    return x->strucRgn && x->contRgn && Genre(x, finder) == G_DOC;
}

static short LigneFenetre(short p, WindowRef w)                   /* créée au besoin ; -1 : table pleine */
{
    short i, libre = -1;
    for (i = 0; i < NB_FENS; i++) {
        if (!fens[i].w) { if (libre < 0) libre = i; }
        else if (fens[i].w == w && fens[i].prog == p) return i;
    }
    if (libre >= 0) {
        fens[libre].w = w;
        fens[libre].prog = p;
        fens[libre].id = numero++;
        fens[libre].quand = 0;
        fens[libre].photo = fens[libre].entiere = fens[libre].masquee = fens[libre].refaire = false;
        fens[libre].nom[0] = 0;
    }
    return libre;
}

/* Sa part de l'écran : le reste ne peut être ni vu, ni photographié */
Rect Part(const Rect *r)
{
    Rect p;
    if (!SectRect(r, &coins.ecran, &p)) p = *r;
    return p;
}

/* Une fenêtre fermée depuis laisse sa place à autre chose : ses trois poignées
 * n'y sont plus. (L'adresse, notée dans son programme, est en mémoire vive.) */
Boolean EstLa(const Fenetre *f)
{
    WindowPeek x = (WindowPeek)f->w;
    return x && x->strucRgn == f->struc && x->contRgn == f->cadre && (StringHandle)x->titleHandle == f->titre
        && *f->struc && *f->cadre && ((GrafPtr)x)->visRgn && *((GrafPtr)x)->visRgn
        && x->visible && EqualRect(&(**f->struc).rgnBBox, &f->r);
}

short Recenser(const ProcessSerialNumber *moi)
{
    static Str255 t;
    short p = LigneProgramme(moi), ordre = 0, i, k, g;
    WindowPeek x;
    Programme *pr;
    Fenetre *f;
    GrafPtr garde;
    Point z;
    Rect b;
    Boolean devant, tete = true, active = false;

    if (p < 0) return -1;
    pr = &progs[p];
    pr->tour = tour;
    pr->muet = false;
    if (pr->fond) return p;
    pr->exclu = fiche.r.exclues[0] != 0 && NomExclu(pr->nom, fiche.r.exclues);
    pr->modale = false;
    devant = MemePsn(moi, &coins.devant);
    if (devant) pr->quand = ++horloge;
    for (i = 0; i < NB_FENS; i++) if (fens[i].prog == p) fens[i].la = false;

    GetPort(&garde);
    for (x = PremiereFenetre(); x; x = x->nextWindow) {
        if (x->visible && x->strucRgn && x->contRgn && EmptyRgn(x->strucRgn)) {
            /* d14 : son programme est masqué (menu Application). Mac OS la dit visible et vide son cadre (lu au labo) ;
             * une fenêtre que son programme cache lui-même, elle, n'est plus « visible » : celle-là est oubliée.
             * Si on la connaît, sa ligne et son image restent : « Tout afficher » la rendait avec des trous gris */
            for (i = 0; i < NB_FENS; i++)
                if (fens[i].w == (WindowRef)x && fens[i].prog == p) fens[i].la = fens[i].masquee = true;
            continue;
        }
        g = x->visible && x->strucRgn && x->contRgn ? Genre(x, pr->finder) : G_RIEN;
        if (g == G_RIEN) continue;
        b = (**x->strucRgn).rgnBBox;
        /* En tête, active, sans case de fermeture : ce dialogue attend une réponse */
        if (tete && x->hilited && !x->goAwayFlag && (x->windowKind == dialogKind || g == G_DIALOGUE))
            pr->modale = true;
        if (g == G_DOC) tete = false;
        i = LigneFenetre(p, (WindowRef)x);
        if (i < 0) break;
        f = &fens[i];
        if (f->entiere) {
            Rect avant = Part(&f->r), neuf = Part(&b);
            if (!MemeTaille(&avant, &neuf)) f->entiere = f->refaire = false;    /* autre taille : l'hôte repart de zéro */
        }
        f->la = true;
        f->masquee = false;
        f->ordre = ordre++;
        f->doc = g == G_DOC;
        f->r = b;
        f->struc = x->strucRgn;
        f->cadre = x->contRgn;
        f->titre = (StringHandle)x->titleHandle;
        f->cont = (**x->contRgn).rgnBBox;
        SetPort((GrafPtr)x);
        z.h = z.v = 0;
        LocalToGlobal(&z);
        f->vue = (**((GrafPtr)x)->visRgn).rgnBBox;
        if (!Vide(&f->vue)) {
            f->vue.left += z.h; f->vue.right += z.h; f->vue.top += z.v; f->vue.bottom += z.v;
        }
        f->zero = z;
        GetWTitle((WindowRef)x, t);
        if (t[0] > 31) t[0] = 31;
        for (k = 0; k <= t[0] && t[k] == f->nom[k]; k++) ;
        if (k <= t[0]) {                                          /* autre titre : peut-être une autre fenêtre */
            for (k = 0; k <= t[0]; k++) f->nom[k] = t[k];
            if (f->photo) hote(H_OUBLIE, f->id, 0, 0, 0);
            f->photo = f->entiere = false;
        }
        if (devant && !active && f->doc) {
            active = true;
            f->quand = ++horloge;
        }
    }
    SetPort(garde);
    for (i = 0; i < NB_FENS; i++)
        if (fens[i].w && fens[i].prog == p && !fens[i].la) Oublier(i);
    return p;
}

/* --- l'appel général (d14) ---------------------------------------------------
 * Un programme de derrière ne passe pas par notre filtre : on lui envoie un
 * Apple event 'UXfx' 'rece'. Il le reçoit dans sa boucle, même derrière, et le
 * confie à Recense, inscrite dans SA table la première fois qu'il est passé
 * devant (Inscrire) : il se recense donc chez lui, à un moment où il traite ses
 * événements. Plutôt que de lire ses fenêtres d'ici : leur adresse n'est qu'un
 * nom hors de chez lui, il a pu les fermer.
 * Un programme d'avant le Système 7 n'entend pas : il garde ce qu'on a vu de
 * lui la dernière fois qu'il était devant. */
static UniversalProcPtr recense;

static pascal OSErr Recense(const AppleEvent *ev, AppleEvent *rep, long x)
{
    ProcessSerialNumber moi;
    short p;
    (void)ev; (void)rep; (void)x;
    if (GetCurrentProcess(&moi) != noErr) return noErr;
    p = Recenser(&moi);
    if (p >= 0 && appelPhotos && !progs[p].exclu && !progs[p].fond && ExposePossible()) Photographier(p, true);
    return noErr;
}

Boolean FenetresPreparer(void)
{
    recense = NewRoutineDescriptor((ProcPtr)Recense, 0x0FE0, kPowerPCISA);        /* pascal OSErr (ptr, ptr, long) */
    return recense != NULL;
}

void Inscrire(short p)                           /* une fois par programme ; s'il n'a pas la place, tant pis */
{
    if (progs[p].essaye || progs[p].fond) return;
    progs[p].essaye = true;
    progs[p].abonne = AEInstallEventHandler(UX_SIGNATURE, 'rece', (AEEventHandlerUPP)recense, 0, false) == noErr;
}

/* Chacun se recense quand il reçoit la main, c'est-à-dire quand celui de
 * devant rappelle WaitNextEvent ; lui-même, par le filtre (Passage). */
void Appeler(Boolean photos)
{
    ProcessSerialNumber moi;
    AEDesc cible;
    AppleEvent ev, rep;
    short i;
    tour++;
    appelPhotos = photos;
    Purger();
    if (GetCurrentProcess(&moi) != noErr) return;
    for (i = 0; i < NB_PROGS; i++) {
        if (!progs[i].pris || !progs[i].abonne || MemePsn(&progs[i].psn, &moi)) continue;
        if (AECreateDesc('psn ', (Ptr)&progs[i].psn, sizeof(ProcessSerialNumber), &cible) != noErr) continue;
        if (AECreateAppleEvent(UX_SIGNATURE, 'rece', &cible, kAutoGenerateReturnID, kAnyTransactionID, &ev) == noErr) {
            if (AESend(&ev, &rep, 0x00000001 | 0x00000010 | 0x00001000, 0, -1, NULL, NULL) != noErr)
                progs[i].abonne = false;         /* sans réponse, sans dialogue, sans enregistrement ; refusé : il n'entend pas */
            AEDisposeDesc((AEDesc *)&ev);
        }
        AEDisposeDesc(&cible);
    }
}

/* fini : l'attente a assez duré ; ceux qui n'ont pas répondu ne seront plus
 * attendus aux prochains appels (jusqu'à ce qu'ils répondent). */
Boolean Complet(Boolean fini)
{
    ProcessSerialNumber psn;
    short k, p;
    Boolean tous = true;
    psn.highLongOfPSN = 0;
    psn.lowLongOfPSN = kNoProcess;
    for (k = 0; k < 64 && GetNextProcess(&psn) == noErr; k++) {
        p = LigneProgramme(&psn);
        if (p < 0 || progs[p].fond || progs[p].tour == tour || !progs[p].abonne) continue;    /* (qui n'entend pas n'est pas attendu) */
        if (fini) progs[p].muet = true;
        else if (!progs[p].muet) tous = false;
    }
    return tous || fini;
}

static Boolean Dessus(const Fenetre *a, const Fenetre *b)
{
    if (a->prog == b->prog) return a->ordre < b->ordre;
    return progs[a->prog].quand > progs[b->prog].quand;
}

/* Les lignes de la table, de la fenêtre la plus haute à la plus basse */
short Pile(short *idx) { return PileAvec(idx, false); }

short PileAvec(short *idx, Boolean masquees)     /* d15 : avec celles des programmes masqués, pour Exposé */
{
    short n = 0, i, j;
    for (i = 0; i < NB_FENS; i++) {
        if (!fens[i].w || (fens[i].masquee && !masquees)) continue;
        for (j = n++; j > 0 && Dessus(&fens[i], &fens[idx[j - 1]]); j--) idx[j] = idx[j - 1];
        idx[j] = i;
    }
    return n;
}

/* ---------------------------------------------------------------------------
 * Les images (hôte, interface 2) : ce qui se voit d'une fenêtre ; ce qui est
 * couvert garde l'image d'avant. Mac OS, lui, ne garde rien.
 *  - le contenu : la région visible que Mac OS tient à jour (visRgn), moins
 *    ce que le programme n'a pas encore redessiné (updateRgn) ;
 *  - le cadre : d'après la table. Si Mac OS dit caché un morceau de contenu
 *    que la table croit visible (fenêtre flottante, programme qui n'a pas
 *    répondu), elle se trompe sur ce qui couvre : pas de cadre cette fois ;
 *  - les palettes du programme, posées sur la fenêtre, sont prises avec elle,
 *    comme on la voit : sans cela, un trou gris à leur place ;
 *  - le Finder ajoute son bureau (image numéro 1), de la même façon.
 * ------------------------------------------------------------------------- */
enum { PH_MAX = 32 };

/* Des miettes seulement : coins arrondis, ombre */
static Boolean Miettes(RgnHandle r)
{
    Rect rc[PH_MAX];
    short n = RectsRegion((const short *)*r, rc, PH_MAX), i;
    if (n < 0) return false;
    for (i = 0; i < n; i++)
        if (rc[i].right - rc[i].left > 16 && rc[i].bottom - rc[i].top > 2) return false;
        else if (rc[i].bottom - rc[i].top > 16) return false;
    return true;
}

static Boolean bureauVu;                 /* le Finder a donné son bureau */

/* Les fenêtres du programme p, qui est le programme en cours et vient de se
 * recenser. neuves (d14) : chez un programme de derrière, seulement celles dont
 * on n'a pas toute l'image. Ce qui s'en voit là est dessiné « inactif » (barre
 * de titre unie, ascenseurs vides) : posé sur l'image prise devant, cela donnait
 * une fenêtre moitié active, moitié inactive (vu au labo). */
void Photographier(short p, Boolean neuves)
{
    short idx[NB_FENS], n = Pile(idx), i, k;
    Rect rc[PH_MAX], part;
    Fenetre *f;
    RgnHandle libre = NewRgn(), pal = NewRgn(), r = NewRgn(), t = NewRgn(), v = NewRgn();
    if (libre && pal && r && t && v) {
        CopyRgn(GetGrayRgn(), libre);
        for (i = 0; i < n; i++) {
            f = &fens[idx[i]];
            if (f->prog != p && (progs[f->prog].cache || progs[f->prog].quand < progs[p].quand)) continue;
            RectRgn(t, &f->r);
            if (f->prog == p && !f->doc) {
                UnionRgn(pal, t, pal);
                continue;
            }
            if (f->prog == p && !(neuves && f->entiere) && (!Vide(&f->vue) || Vide(&f->cont))) {   /* rien du contenu ne se voit : pas d'image */
                SectRgn(t, libre, r);                             /* r : ce qu'aucune fenêtre ne couvre */
                CopyRgn(((WindowPeek)f->w)->contRgn, t);          /* d14 : la région, pas son cadre : la case de taille n'en est pas */
                CopyRgn(((GrafPtr)f->w)->visRgn, v);
                OffsetRgn(v, f->zero.h, f->zero.v);
                DiffRgn(t, v, t);                                 /* du contenu, ce que Mac OS dit caché... */
                DiffRgn(t, pal, t);                               /* ... autrement que par ses palettes */
                SectRgn(t, r, v);                                 /* inattendu */
                DiffRgn(r, t, r);
                if (!Miettes(v)) {
                    CopyRgn(((WindowPeek)f->w)->contRgn, t);
                    SectRgn(r, t, r);
                }
                DiffRgn(r, ((WindowPeek)f->w)->updateRgn, r);     /* en coordonnées de l'écran */
                if (f->entiere) DiffRgn(r, pal, r);               /* d16 : elle a déjà ce qu'il y a sous les palettes */
                part = Part(&f->r);
                k = RectsRegion((const short *)*r, rc, PH_MAX);
                RectRgn(t, &part);
                if (EqualRgn(r, t)) k = 0;                        /* tout le cadre donné */
                else if (k == 0) k = -1;                          /* rien ne se voit */
                if (k >= 0 && hote(H_PHOTO, f->id, (long)&part, k, (long)rc) >= 0) {
                    const Boolean allumee = ((WindowPeek)f->w)->hilited != 0;
                    f->photo = true;
                    SectRgn(t, GetGrayRgn(), v);
                    DiffRgn(v, r, v);
                    if (Miettes(v)) { f->entiere = true; f->refaire = false; f->allumee = allumee; f->prise = TickCount(); }
                    else if (f->entiere && f->allumee != allumee) f->refaire = true;       /* moitié active, moitié inactive */
                }
            }
            RectRgn(t, &f->r);
            DiffRgn(libre, t, libre);
        }
    }
    if (r && progs[p].finder) {                  /* (le bureau n'a qu'un aspect : toujours) */
        WindowPeek x = FenetreBureau();
        Point z;
        GrafPtr garde;
        GetPort(&garde);
        if (x) {
            SetPort((GrafPtr)x);
            z.h = z.v = 0;
            LocalToGlobal(&z);
            CopyRgn(((GrafPtr)x)->visRgn, r);
            OffsetRgn(r, z.h, z.v);
            DiffRgn(r, x->updateRgn, r);
            k = RectsRegion((const short *)*r, rc, PH_MAX);
            if (k > 0) hote(H_PHOTO, 1, (long)&coins.ecran, k, (long)rc);
            bureauVu = true;
        }
        SetPort(garde);
    }
    if (libre) DisposeRgn(libre);
    if (pal) DisposeRgn(pal);
    if (r) DisposeRgn(r);
    if (t) DisposeRgn(t);
    if (v) DisposeRgn(v);
}

/* ---------------------------------------------------------------------------
 * Après un appel, dans le programme de devant : quels programmes sont masqués
 * (menu Application) ? Ceux dont rien ne se voit, alors que rien ne couvre
 * leurs fenêtres. Exposé et le bureau n'y touchent pas.
 * ------------------------------------------------------------------------- */
static Boolean EstCache(const short *idx, short n, RgnHandle libre, RgnHandle essai, RgnHandle r, RgnHandle t)
{
    const Fenetre *f;
    Boolean cache = false;
    short i;
    CopyRgn(libre, essai);
    for (i = 0; i < n; i++) {
        f = &fens[idx[i]];
        if (!Vide(&f->vue)) return false;                         /* il s'en voit quelque chose */
        if (!Vide(&f->cont)) {
            RectRgn(t, &f->cont);
            SectRgn(t, essai, r);
            if ((**r).rgnBBox.right - (**r).rgnBBox.left > 4 && (**r).rgnBBox.bottom - (**r).rgnBBox.top > 4)
                cache = true;                                     /* on devrait en voir une partie */
        }
        RectRgn(t, &f->r);
        DiffRgn(essai, t, essai);
    }
    return cache;
}

/* bureau : l'hôte prend aussi la barre des menus et, si le Finder n'a pas
 * donné son bureau, ce que la table en laisse voir (image numéro 1) */
void Examiner(Boolean bureau)
{
    short idx[NB_FENS], n = Pile(idx), i, j, k, p;
    Rect rc[PH_MAX], b;
    RgnHandle libre = NewRgn(), essai = NewRgn(), r = NewRgn(), t = NewRgn();

    if (libre && essai && r && t) {
        CopyRgn(GetGrayRgn(), libre);
        for (i = 0; i < n; i = j) {                               /* un programme à la fois, du dessus au dessous */
            p = fens[idx[i]].prog;
            for (j = i; j < n && fens[idx[j]].prog == p; j++) ;
            progs[p].cache = progs[p].tour == tour && !MemePsn(&progs[p].psn, &coins.devant)
                             && EstCache(idx + i, j - i, libre, essai, r, t);
            if (progs[p].cache) continue;
            for (k = i; k < j; k++) {
                RectRgn(t, &fens[idx[k]].r);
                DiffRgn(libre, t, libre);
            }
        }
        if (bureau) {
            b = coins.ecran;
            b.bottom = b.top + HauteurMenus();                    /* la barre des menus en fait partie */
            RectRgn(t, &b);
            if (bureauVu) CopyRgn(t, libre);
            else UnionRgn(libre, t, libre);
            RectRgn(t, &coins.ecran);
            SectRgn(libre, t, libre);
            i = RectsRegion((const short *)*libre, rc, PH_MAX);
            if (i > 0) hote(H_PHOTO, 1, (long)&coins.ecran, i, (long)rc);
        }
    }
    if (libre) DisposeRgn(libre);
    if (essai) DisposeRgn(essai);
    if (r) DisposeRgn(r);
    if (t) DisposeRgn(t);
}
