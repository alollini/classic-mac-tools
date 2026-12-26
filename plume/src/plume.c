/* plume.c - Plume : chat, traduction et reformulation avec Claude, pour Mac OS 9.
 *
 * Quatre onglets :
 *   Chat        conversations rangées dans « Plume Conversations » (voir conv.c,
 *               format.c) ; relire ne coûte rien, écrire envoie la conversation
 *   Traduction  deux champs, langues de départ et d'arrivée
 *   Reformuler  deux champs : raccourcir, mieux exprimer, corriger
 *   Images      recherche sur Wikimedia Commons (voir images.c)
 * Les requêtes HTTPS sont menées pas à pas depuis la boucle d'événements :
 * le Mac reste utilisable pendant l'attente. Une seule requête à la fois.
 *
 * Textes : MacRoman dans l'interface ; UTF-8 pour l'API et dans les fichiers
 * de conversation. Les chaînes de ce fichier sont en UTF-8, converties par
 * pstr() avant affichage.
 */
#include <Quickdraw.h>
#include <Fonts.h>
#include <QuickdrawText.h>   /* TruncString */
#include <MacWindows.h>
#include <Menus.h>
#include <TextEdit.h>
#include <Dialogs.h>
#include <Controls.h>
#include <ControlDefinitions.h>
#include <Appearance.h>
#include <Events.h>
#include <Scrap.h>
#include <AppleEvents.h>
#include <ToolUtils.h>
#include <Devices.h>
#include <Memory.h>
#include <Sound.h>
#include <Lists.h>
#include <DateTimeUtils.h>
#include <string.h>
#include <stdlib.h>
#include "reseau.h"
#include "certainly.h"
#include "api.h"
#include "texte.h"
#include "prefs.h"
#include "requete.h"
#include "journal.h"
#include "format.h"
#include "conv.h"
#include "images.h"
#include "web.h"
#include "image_mac.h"        /* image_encodeur ; commun avec PlumeWeb */
#include "glisser.h"
#include "menu_texte.h"       /* menu contextuel, le même que dans PlumeWeb */
#include "fenetre.h"
#include <Gestalt.h>
#include <OpenTransport.h>

/* --- Ressources et menus ---------------------------------------------- */
enum { mPomme = 128, mFichier = 129, mEdition = 130, mTaille = 131,
       mSource = 200, mCible = 201, mMode = 202 };
enum { iAPropos = 1 };
enum { iNouvelle = 1, iDossier = 2, iPrefs = 4, iQuitter = 6 };
enum { iAnnuler = 1, iCouper = 3, iCopier = 4, iColler = 5, iEffacer = 6, iToutSel = 8 };
enum { rOnglets = 128, rOngletsEn = 129, rDialPrefs = 128, rDialPrefsEn = 131,
       rAlerteInfo = 129, rAlerteErreur = 130 };
enum { ongletChat = 1, ongletTrad = 2, ongletReform = 3, ongletWeb = 4, ongletImages = 5, NB_ONGLETS = 5 };
enum { RQ_AUCUNE = 0, RQ_TRAD, RQ_TEST, RQ_CHAT, RQ_RESUME, RQ_REFORM };

/* Dialogue des préférences : numéros d'éléments */
enum { dOK = 1, dAnnuler = 2, dCle = 4, dModele = 6, dTester = 7, dResultat = 8,
       dContexte = 10, dTraduction = 12, dFrancais = 15, dEnglish = 16, dChiffre = 17 };

#define LARGEUR_MIN 640
#define HAUTEUR_MIN 340
#define MARGE 12
#define BARRE 16          /* largeur standard Mac OS : les thèmes dessinent flèches et curseur à taille fixe */
#define TE_MAX 32000
#define LARG_LISTE 180

/* --- Champs de texte ---------------------------------------------------- */
typedef struct {
    TEHandle      te;
    ControlHandle barre;
    Rect          cadre;
    short         onglet;
    Boolean       lecture;      /* lecture seule (historique du chat) */
    Boolean       style;        /* TextEdit stylé */
    Boolean       ligne;        /* une seule ligne, sans barre (recherche d'images) */
} Champ;
enum { cTradSrc, cTradDst, cRefSrc, cRefDst, cHist, cSaisie, cImgCherche, cWebAdr, cWeb, NB_CHAMPS };
#define NB_CHAMPS_MAX NB_CHAMPS
static Champ gC[NB_CHAMPS];

/* --- État -------------------------------------------------------------- */
static WindowPtr     gFen;
static ControlHandle gRacine, gOnglets, gPopSrc, gPopDst, gBtnTraduire;   /* 1.0d21 : sans Inverser */
static ControlHandle gPopMode, gBtnReform, gBtnNouvelle, gBtnEnvoyer;
static ListHandle    gListe;
static Rect          gListeCadre, gEtatR;
/* Dessin : chaque onglet est un panneau (user pane) incrusté dans le contrôle
 * à onglets ; les cadres, textes et la liste sont dessinés par des panneaux
 * à eux, dans l'ordre de la hiérarchie. Quand le système redessine l'onglet
 * (activation, clic...), tout son contenu suit, en une passe. */
static ControlHandle gPanneau[NB_ONGLETS + 1];  /* [ongletChat..ongletImages] */
static ControlHandle gVolet[NB_CHAMPS_MAX];     /* cadre + texte de chaque champ */
static ControlHandle gVoletListe, gNoteReform, gNoteChat;
static ControlHandle gFond;                     /* fond de fenêtre aux couleurs du thème */
static Rect          gOngletInterieur;          /* intérieur du panneau d'onglets (le reste est au fond) */
static ControlHandle gCaseWeb;                  /* « Sur Internet » : pour le prochain message seulement */
static Boolean       gReqWeb;                   /* la requête en cours cherche sur Internet */
static Boolean       gActif = true;             /* fenêtre au premier plan */
static int           gSuspendu;                 /* > 0 : dessins différés */
static RgnHandle     gClipAvant;
static Boolean       gDejaDessine;              /* premier dessin fait */
static TEHandle      gFocus;
static ControlActionUPP gActionBarre;
static MenuHandle    gMenuPomme, gMenuFichier, gMenuEdition, gMenuTaille, gMenuSrc, gMenuDst, gMenuMode;
static Prefs         gP;
static Requete       gReq;
static int           gReqType;
static ControlHandle gBtnReq;                  /* bouton devenu « Annuler » */
static char          gTitreReq[32];
static unsigned long gReqDebut, gDerniereSec;
static unsigned char gEtat[256];               /* ligne d'état, Pascal MacRoman */
static Boolean       gQuitter, gAuPremierPlan = true, gDossierOK;

/* Conversations */
static ConvInfo *gConvs;
static int       gNConvs;
static struct { unsigned char nom[32]; char *u8; long n; unsigned long date; } gConv;
static char     *gAttente;                     /* message gardé pendant le résumé */
static size_t    gAttenteN;

static const char AIDE[] =
    "### Conversations avec Claude\n"
    "Cliquez une conversation dans la colonne de gauche pour la relire : rien n'est "
    "envoyé à Claude tant que vous n'écrivez rien.\n\n"
    "Pour continuer une conversation, ou en commencer une nouvelle, écrivez dans le "
    "champ du bas puis **Envoyer** (ou Cmd-Entrée). Claude reçoit alors toute la "
    "conversation comme contexte.\n\n"
    "### Importer un résumé\n"
    "Déposez un fichier texte sur l'icône de Plume : il est rangé dans le dossier "
    "`Plume Conversations` et s'ouvre ici.\n\n"
    "### Conversations longues\n"
    "Au-delà de 24 000 caractères, Plume demande un résumé à Claude et continue "
    "dans un nouveau fichier, « nom_02 ».\n\n"
    "### Liens\n"
    "Une adresse https:// dans une réponse s'ouvre d'un clic dans l'onglet **Web**.\n";

static const char AIDE_EN[] =
    "### Conversations with Claude\n"
    "Click a conversation in the left column to read it again: nothing is sent "
    "to Claude until you write something.\n\n"
    "To continue a conversation, or start a new one, write in the bottom field, "
    "then **Send** (or Cmd-Return). Claude then receives the whole conversation "
    "as context.\n\n"
    "### Importing a summary\n"
    "Drop a text file on Plume's icon: it is filed in the `Plume Conversations` "
    "folder and opens here.\n\n"
    "### Long conversations\n"
    "Beyond 24,000 characters, Plume asks Claude for a summary and continues in a "
    "new file, “name_02”.\n\n"
    "### Links\n"
    "An https:// address in a reply opens with one click in the **Web** tab.\n";

/* --- Petits outils ------------------------------------------------------ */

#define P(s) ((ConstStr255Param)(s))   /* littéral \p... vers chaîne Pascal */

/* UTF-8 -> chaîne Pascal MacRoman */
static void pstr(const char *u8, unsigned char *p)
{
    p[0] = (unsigned char)utf8_vers_mr(u8, strlen(u8), p + 1, 254);
}

static void etat(const char *u8)
{
    pstr(u8, gEtat);
    if (gFen) {
        GrafPtr av;
        GetPort(&av);
        SetPort((GrafPtr)gFen);
        InvalRect(&gEtatR);
        SetPort(av);
    }
}

static void alerte(short id, const unsigned char *l1_mr, const unsigned char *l2_mr)
{
    unsigned char a[256], b[256];
    size_t n1 = l1_mr ? strlen((const char *)l1_mr) : 0, n2 = l2_mr ? strlen((const char *)l2_mr) : 0;
    if (n1 > 255) n1 = 255;
    if (n2 > 255) n2 = 255;
    a[0] = (unsigned char)n1; if (n1) memcpy(a + 1, l1_mr, n1);
    b[0] = (unsigned char)n2; if (n2) memcpy(b + 1, l2_mr, n2);
    ParamText(a, b, P("\p"), P("\p"));
    InitCursor();
    if (id == rAlerteErreur) StopAlert(id, NULL); else NoteAlert(id, NULL);
}

static void alerte_u8(short id, const char *l1, const char *l2)
{
    unsigned char a[256], b[256];
    utf8_vers_mr(l1, strlen(l1), a, sizeof a);
    utf8_vers_mr(l2 ? l2 : "", l2 ? strlen(l2) : 0, b, sizeof b);
    alerte(id, a, b);
}

static void nombre(char *dst, unsigned long v)
{
    char t[12]; int k = 0;
    do { t[k++] = (char)('0' + v % 10); v /= 10; } while (v && k < 11);
    while (k) *dst++ = t[--k];
    *dst = 0;
}

/* Nom de conversation (Pascal MacRoman) -> UTF-8, sans « .txt » */
static void nom_affiche(const unsigned char *nom, char *u8, size_t cap)
{
    mr_vers_utf8(nom + 1, fmt_racine(nom + 1, nom[0]), u8, cap);
}

static Boolean memes(const unsigned char *a, const unsigned char *b)
{
    return a[0] == b[0] && !memcmp(a + 1, b + 1, a[0]);
}

static void erreur_fichier(OSErr e)
{
    char m[80];
    size_t o;
    strcpy(m, L("Le disque a refusé l'écriture (erreur ", "The disk refused to write (error "));
    o = strlen(m);
    if (e < 0) { m[o++] = '-'; e = (OSErr)-e; }
    nombre(m + o, (unsigned long)e);
    strcat(m, ").");
    alerte_u8(rAlerteErreur, L("La conversation n'a pas pu être enregistrée.", "The conversation could not be saved."), m);
}

static short onglet(void) { return GetControlValue(gOnglets); }

/* Pendant une mise en place (taille, onglet, contenu), rien n'est dessiné ;
 * à la fin, la zone touchée est déclarée à redessiner : une seule passe,
 * complète, au prochain événement de mise à jour. */
static void suspendre(void)
{
    if (gSuspendu++ == 0) {
        Rect vide = { 0, 0, 0, 0 };
        gClipAvant = NewRgn();
        GetClip(gClipAvant);
        ClipRect(&vide);
    }
}

static void reprendre(const Rect *a_redessiner)
{
    if (gSuspendu > 0 && --gSuspendu == 0) {
        SetClip(gClipAvant);
        DisposeRgn(gClipAvant);
    }
    if (a_redessiner && gFen) InvalRect(a_redessiner);
}

/* --- Fonds -------------------------------------------------------------
 * Le port de la fenêtre garde un fond BLANC : TextEdit et la liste
 * effacent avec le fond courant, et une zone de saisie doit être plus
 * claire que ce qui l'entoure (convention Mac OS 8 et 9). Le fond du thème
 * (gris de Platinum, Kaleidoscope...) n'est posé que le temps de peindre
 * le fond de la fenêtre, puis on revient au blanc. */
static void fond_blanc(void)
{
    RGBColor blanc = { 0xFFFF, 0xFFFF, 0xFFFF }, noir = { 0, 0, 0 };
    BackPat(&qd.white);                 /* motif uni : remplace un motif de thème */
    RGBBackColor(&blanc);
    RGBForeColor(&noir);
    PenNormal();
}

static void ecran(SInt16 *prof, Boolean *couleur)
{
    GDHandle gd = GetMainDevice();
    *prof = (**(**gd).gdPMap).pixelSize;
    *couleur = *prof > 1;
}

static void fond_theme(void)
{
    SInt16 prof; Boolean coul;
    ecran(&prof, &coul);
    SetThemeBackground(gActif ? kThemeBrushModelessDialogBackgroundActive
                              : kThemeBrushModelessDialogBackgroundInactive, prof, coul);
}

static void texte_theme(Boolean discret)
{
    SInt16 prof; Boolean coul;
    ecran(&prof, &coul);
    SetThemeTextColor(gActif && !discret ? kThemeTextColorModelessDialogActive
                                         : kThemeTextColorModelessDialogInactive, prof, coul);
}

/* --- Champs de texte (TextEdit + barre de défilement) ------------------- */

static Champ *champ_te(TEHandle te)
{
    int i;
    for (i = 0; i < NB_CHAMPS; i++) if (gC[i].te == te) return &gC[i];
    return &gC[0];
}

static short pas(Champ *ch)
{
    return ch->style ? (short)(gP.taille + 5) : (**ch->te).lineHeight;
}

static void te_police(Champ *ch)
{
    TEHandle te = ch->te;
    FontInfo fi;
    if (ch->style) return;                        /* l'historique est remis en forme à part */
    TextFont(kFontIDGeneva);
    TextSize(gP.taille);
    TextFace(0);
    GetFontInfo(&fi);
    (**te).txFont = kFontIDGeneva;
    (**te).txSize = gP.taille;
    (**te).txFace = 0;
    (**te).fontAscent = fi.ascent;
    (**te).lineHeight = fi.ascent + fi.descent + fi.leading;
    TECalText(te);
}

/* Ajuste le maximum et la valeur de la barre d'après le texte. */
/* Défilement maximal : hauteur du texte moins hauteur visible */
static short barre_calcul(Champ *ch)
{
    TEHandle te = ch->te;
    short vue = (**te).viewRect.bottom - (**te).viewRect.top;
    long  haut = TEGetHeight((**te).nLines, 1, te), m;
    if ((**te).teLength > 0 && (*(**te).hText)[(**te).teLength - 1] == '\r')
        haut += pas(ch);
    m = haut > vue ? haut - vue : 0;
    if (m > 32000) m = 32000;
    return (short)m;
}

static void barre_maj(Champ *ch)
{
    TEHandle te = ch->te;
    short vue = (**te).viewRect.bottom - (**te).viewRect.top;
    short m = barre_calcul(ch), val;
    val = (**te).viewRect.top - (**te).destRect.top;
    if (val > m) { TEScroll(0, (short)(val - m), te); val = (short)m; }
    SetControlMaximum(ch->barre, m);
    SetControlViewSize(ch->barre, vue);          /* curseur proportionnel (défilement « intelligent ») */
    SetControlValue(ch->barre, val);
}

static void defiler_vers(TEHandle te, short nouvelle)
{
    short actuelle = (**te).viewRect.top - (**te).destRect.top;
    if (nouvelle != actuelle) TEScroll(0, actuelle - nouvelle, te);
}

static pascal void action_barre(ControlHandle b, ControlPartCode part)
{
    Champ *ch = NULL;
    TEHandle te;
    short val = GetControlValue(b), max = GetControlMaximum(b), page;
    int i;
    for (i = 0; i < NB_CHAMPS; i++) if (gC[i].barre == b) ch = &gC[i];
    if (!ch) return;
    te = ch->te;
    page = (**te).viewRect.bottom - (**te).viewRect.top - pas(ch);
    switch (part) {
    case kControlUpButtonPart:   val -= pas(ch); break;
    case kControlDownButtonPart: val += pas(ch); break;
    case kControlPageUpPart:     val -= page; break;
    case kControlPageDownPart:   val += page; break;
    case kControlIndicatorPart:  break;            /* barre « live » : valeur déjà à jour */
    default: return;
    }
    if (val < 0) val = 0;
    if (val > max) val = max;
    SetControlValue(b, val);
    fond_blanc();
    defiler_vers(te, val);
}

static void barre_suit(Champ *ch)
{
    SetControlValue(ch->barre, (**ch->te).viewRect.top - (**ch->te).destRect.top);
}

/* Après une modification du texte : caret visible et barre à jour. */
static void te_apres(Champ *ch)
{
    TESelView(ch->te);
    barre_maj(ch);
    barre_suit(ch);
}

static void te_texte(Champ *ch, const unsigned char *mr, size_t n)
{
    TEHandle te = ch->te;
    if (n > TE_MAX) n = TE_MAX;
    SetPort((GrafPtr)gFen);
    suspendre();
    TESetText((Ptr)mr, (long)n, te);
    TESetSelect(0, 0, te);
    TECalText(te);
    (**te).destRect.top = (**te).viewRect.top;       /* retour en haut */
    (**te).destRect.bottom = (**te).destRect.top + 10000;
    barre_maj(ch);
    reprendre(ch->onglet == onglet() ? &ch->cadre : NULL);   /* onglet caché : dessiné à son retour */
}

static void focus(TEHandle te)
{
    if (gFocus == te) return;
    if (gFocus) TEDeactivate(gFocus);
    gFocus = te;
    if (gFocus && gAuPremierPlan) TEActivate(gFocus);
}

/* Lecture seule : copie du texte sélectionné (sans les styles) */
static void copier_lecture(Champ *ch)
{
    TEHandle te = ch->te;
    long d = (**te).selStart, f = (**te).selEnd;
    if (f <= d) return;
    HLock((Handle)(**te).hText);
    ZeroScrap();
    PutScrap(f - d, 'TEXT', *(**te).hText + d);
    HUnlock((Handle)(**te).hText);
    TEFromScrap();          /* le presse-papiers interne suit : rien n'est écrasé en passant à une autre app */
}

/* --- Historique du chat : TextEdit stylé -------------------------------- */

static short taille_code(void)
{
    if (RealFont(kFontIDMonaco, gP.taille)) return gP.taille;
    return gP.taille < 12 ? 9 : 12;
}

/* Hauteur du haut de la ligne qui contient le caractère off */
static short haut_de(TEHandle te, long off)
{
    short l = 0, n = (**te).nLines;
    while (l + 1 < n && (**te).lineStarts[l + 1] <= off) l++;
    return l > 0 ? (short)TEGetHeight(l, 1, te) : 0;
}

/* Table de styles TextEdit pour un rendu (positions relatives au texte inséré).
 * Styles 0 à 7 : ceux du chat (format.h) ; 8 : lien (souligné, bleu) ;
 * 9 : titre d'une page web (gras, plus grand : 14, 18 ou 20 points, tailles
 * dessinées de Geneva, nettes sans lissage). */
#define NB_STYLES  WEB_NB_STYLES
#define RUNS_MAX   8000                          /* une page web dense en liens : 2 par lien */
static StScrpHandle styles_de(const FmtRun *runs, long nruns)
{
    static const short police[NB_STYLES] = { kFontIDGeneva, kFontIDGeneva, kFontIDGeneva, kFontIDMonaco,
                                             kFontIDMonaco, kFontIDGeneva, kFontIDGeneva, kFontIDGeneva,
                                             kFontIDGeneva, kFontIDGeneva };
    static const unsigned char face[NB_STYLES] = { 0, bold, italic, 0, 0, bold, bold, italic, underline, bold };
    short taille[NB_STYLES], haut[NB_STYLES], asc[NB_STYLES];
    StScrpHandle h;
    long k, nr = nruns > RUNS_MAX ? RUNS_MAX : nruns;
    int s;
    for (s = 0; s < NB_STYLES; s++) {            /* mesures de chaque style */
        FontInfo fi;
        taille[s] = (police[s] == kFontIDMonaco) ? taille_code() :
                    s == ST_GRAND ? (gP.taille < 12 ? 14 : gP.taille < 14 ? 18 : 20) : gP.taille;
        TextFont(police[s]); TextSize(taille[s]); TextFace(face[s]);
        GetFontInfo(&fi);
        haut[s] = fi.ascent + fi.descent + fi.leading;
        asc[s] = fi.ascent;
    }
    TextFont(kFontIDGeneva); TextSize(gP.taille); TextFace(0);
    if (nr == 0) nr = 1;
    h = (StScrpHandle)NewHandle(sizeof(short) + nr * sizeof(ScrpSTElement));
    if (!h) return NULL;
    (**h).scrpNStyles = (short)nr;
    for (k = 0; k < nr; k++) {
        ScrpSTElement *e = &(**h).scrpStyleTab[k];
        s = nruns ? runs[k].style : ST_TEXTE;
        if (s < 0 || s >= NB_STYLES || (k == nr - 1 && nr < nruns)) s = ST_TEXTE;   /* au-delà : texte simple */
        e->scrpStartChar = nruns ? runs[k].debut : 0;
        e->scrpHeight = haut[s];
        e->scrpAscent = asc[s];
        e->scrpFont = police[s];
        e->scrpFace = face[s];
        e->scrpSize = taille[s];
        e->scrpColor.red = e->scrpColor.green = e->scrpColor.blue = (s == ST_AVIS) ? 0x6666 : 0;
        if (s == ST_LIEN) e->scrpColor.blue = 0xCCCC;   /* bleu des liens */
    }
    return h;
}

/* Insère du texte stylé à la fin, sans dessiner : TextEdit ne met en page que
 * les lignes nouvelles (l'idée de pretext : ne jamais remesurer ce qui l'a déjà été). */
static void hist_inserer(TEHandle te, const unsigned char *t, long n, StScrpHandle h)
{
    RgnHandle ancien = NewRgn(), vide = NewRgn();
    GetClip(ancien);
    SetClip(vide);
    TEAutoView(false, te);                       /* pas de défilement pendant l'insertion */
    TESetSelect(32767, 32767, te);
    TEStyleInsert((Ptr)t, n, h, te);
    TEAutoView(true, te);
    SetClip(ancien);
    DisposeRgn(ancien);
    DisposeRgn(vide);
}

/* Place le haut de la vue à « cible » pixels du début, sans dessiner ; un
 * seul dessin suivra (InvalRect). */
static void champ_positionner(Champ *ch, short cible)
{
    TEHandle te = ch->te;
    short m = barre_calcul(ch);
    if (cible > m) cible = m;
    if (cible < 0) cible = 0;
    (**te).destRect.top = (**te).viewRect.top - cible;
    (**te).destRect.bottom = (**te).destRect.top + 10000;
    suspendre();
    SetControlMaximum(ch->barre, m);
    SetControlViewSize(ch->barre, (**te).viewRect.bottom - (**te).viewRect.top);
    SetControlValue(ch->barre, cible);
    reprendre(onglet() == ch->onglet ? &ch->cadre : NULL);
}

static void hist_positionner(short cible) { champ_positionner(&gC[cHist], cible); }

static Boolean gHistConv;          /* l'historique montre la conversation (pas l'aide) */

static void mesure(const char *quoi, long octets, unsigned long t0)
{
    char m[100];
    strcpy(m, quoi);
    nombre(m + strlen(m), (unsigned long)octets / 1024);
    strcat(m, " Ko : ");
    nombre(m + strlen(m), (journal_us() - t0) / 1000);
    strcat(m, " ms.");
    journal(m);
}

/* Affiche la conversation ouverte (ou l'aide) ; vers_dernier : montre le
 * début du dernier tour de parole. Une seule mise en page (au lieu de trois). */
static void hist_afficher(Boolean vers_dernier)
{
    Champ *ch = &gC[cHist];
    TEHandle te = ch->te;
    FmtRendu r;
    StScrpHandle h;
    const char *src = L(AIDE, AIDE_EN);
    size_t n = g_langue == LANGUE_EN ? sizeof AIDE_EN - 1 : sizeof AIDE - 1;
    unsigned long t0 = journal_us();
    gHistConv = false;
    if (gConv.nom[0] && gConv.u8) { src = gConv.u8; n = (size_t)gConv.n; gHistConv = true; }
    SetPort((GrafPtr)gFen);
    if (fmt_rendre(src, n, gP.nom, FMT_MAX_AFFICHE,
                   L("(Début masqué : conversation trop longue pour l'affichage. "
                     "Le fichier complet est dans le dossier Plume Conversations.)",
                     "(Beginning hidden: conversation too long to display. "
                     "The complete file is in the Plume Conversations folder.)"), &r)) {
        etat(L("Mémoire insuffisante pour afficher la conversation.", "Not enough memory to display the conversation."));
        return;
    }
    TESetText((Ptr)"", 0, te);
    h = styles_de(r.runs, r.nruns);
    if (h) {
        hist_inserer(te, r.texte, r.n, h);
        DisposeHandle((Handle)h);
    }
    {
        RgnHandle ancien = NewRgn(), vide = NewRgn();
        GetClip(ancien); SetClip(vide);
        TESetSelect(0, 0, te);
        SetClip(ancien); DisposeRgn(ancien); DisposeRgn(vide);
    }
    hist_positionner(vers_dernier && r.debut_dernier >= 0 ? haut_de(te, r.debut_dernier) : 0);
    if (gHistConv && r.n > 2048) mesure("Affichage de ", r.n, t0);
    journal_memoire();
    fmt_liberer(&r);
}

/* Ajoute un tour de parole (UTF-8, « ## nom » compris) à la fin de
 * l'affichage : seul le nouveau texte est mis en page. */
static void hist_ajouter(const char *u8, size_t n)
{
    Champ *ch = &gC[cHist];
    TEHandle te = ch->te;
    FmtRendu r;
    StScrpHandle h;
    unsigned char *t;
    FmtRun *runs;
    long avant = (**te).teLength, pre, k;
    short d0 = (**te).selStart, d1 = (**te).selEnd;
    unsigned long t0 = journal_us();
    SetPort((GrafPtr)gFen);
    if (!gHistConv || fmt_rendre(u8, n, gP.nom, 0, NULL, &r)) { hist_afficher(true); return; }
    if (avant + r.n + 2 > FMT_MAX_AFFICHE) { fmt_liberer(&r); hist_afficher(true); return; }
    pre = avant > 0 ? 2 : 0;                     /* ligne vide avant le nouveau tour */
    t = (unsigned char *)malloc((size_t)(r.n + pre));
    runs = (FmtRun *)malloc((size_t)(r.nruns + 1) * sizeof(FmtRun));
    if (!t || !runs) { free(t); free(runs); fmt_liberer(&r); hist_afficher(true); return; }
    t[0] = t[1] = '\r';
    memcpy(t + pre, r.texte, (size_t)r.n);
    runs[0].debut = 0; runs[0].style = ST_TEXTE;
    for (k = 0; k < r.nruns; k++) { runs[k + 1].debut = r.runs[k].debut + pre; runs[k + 1].style = r.runs[k].style; }
    h = styles_de(pre ? runs : runs + 1, pre ? r.nruns + 1 : r.nruns);
    if (h) {
        RgnHandle ancien = NewRgn(), vide = NewRgn();
        hist_inserer(te, t, r.n + pre, h);
        DisposeHandle((Handle)h);
        GetClip(ancien); SetClip(vide);
        TESetSelect(d0, d1, te);                 /* la sélection de l'utilisateur reste */
        SetClip(ancien); DisposeRgn(ancien); DisposeRgn(vide);
    }
    hist_positionner(haut_de(te, avant + pre));
    mesure("Ajout à l'affichage de ", r.n, t0);
    free(t); free(runs);
    fmt_liberer(&r);
}

/* --- Liste des conversations -------------------------------------------- */

static short hauteur_ligne(void)
{
    FontInfo fi;
    TextFont(kFontIDGeneva); TextSize(gP.taille); TextFace(0);
    GetFontInfo(&fi);
    return fi.ascent + fi.descent + fi.leading;
}

static void liste_police(void)
{
    TextFont(kFontIDGeneva); TextSize(gP.taille); TextFace(0);
}

static const char *nom_onglet(short o)               /* 1 à NB_ONGLETS, dans la langue choisie */
{
    static const char *const fr[NB_ONGLETS] = { "Chat", "Traduction", "Reformuler", "Web", "Images" };
    static const char *const en[NB_ONGLETS] = { "Chat", "Translation", "Rewrite", "Web", "Images" };
    return o < 1 || o > NB_ONGLETS ? "" : L(fr[o - 1], en[o - 1]);
}

/* d24 : la fenêtre porte le nom de son onglet (« Plume Web »), et celui de la
 * conversation dans le Chat, écrit comme dans PlumeWeb : « Plume Chat:nom » */
static void titre_fenetre(void)
{
    unsigned char t[256];
    char u[120];
    strcpy(u, "Plume "); strcat(u, nom_onglet(onglet()));
    if (onglet() == ongletChat && gConv.nom[0]) {
        strcat(u, ":");
        nom_affiche(gConv.nom, u + strlen(u), sizeof u - strlen(u));
    }
    pstr(u, t);
    SetWTitle(gFen, t);
}

static int trouver(const unsigned char *nom)
{
    int i;
    for (i = 0; i < gNConvs; i++) if (memes(gConvs[i].nom, nom)) return i;
    return -1;
}

/* Curseur proportionnel de la liste : vue exprimée en lignes */
static void liste_vue(void)
{
    short h, c;
    if (!gListe || !(**gListe).vScroll) return;
    h = (**gListe).rView.bottom - (**gListe).rView.top;
    c = (**gListe).cellSize.v;
    SetControlViewSize((**gListe).vScroll, c > 0 ? h / c : 1);
}

static void liste_remplir(void)
{
    Cell c;
    int i, sel = -1;
    Boolean visible = onglet() == ongletChat;
    if (!gListe) return;
    SetPort((GrafPtr)gFen);
    liste_police();
    LSetDrawingMode(false, gListe);
    if ((**gListe).dataBounds.bottom > 0) LDelRow(0, 0, gListe);
    if (gNConvs > 0) LAddRow((short)gNConvs, 0, gListe);
    for (i = 0; i < gNConvs; i++) {
        c.h = 0; c.v = (short)i;
        LSetCell(gConvs[i].nom + 1, (short)fmt_racine(gConvs[i].nom + 1, gConvs[i].nom[0]), c, gListe);
        if (gConv.nom[0] && memes(gConvs[i].nom, gConv.nom)) sel = i;
    }
    if (sel >= 0) { c.h = 0; c.v = (short)sel; LSetSelect(true, c, gListe); }
    LSetDrawingMode(visible, gListe);
    liste_vue();
    if (visible) {
        if (sel >= 0) LAutoScroll(gListe);
        InvalRect(&gListeCadre);
    }
}

static void conv_fermer(void)
{
    free(gConv.u8);
    gConv.u8 = NULL; gConv.n = 0; gConv.nom[0] = 0; gConv.date = 0;
}

static void conv_ouvrir_nom(const unsigned char *nom, Boolean silencieux)
{
    char *u;
    long n;
    unsigned long d;
    OSErr e = conv_lire(nom, &u, &n, &d);
    if (e) {
        if (!silencieux) alerte_u8(rAlerteErreur, L("Cette conversation n'a pas pu être lue.", "This conversation could not be read."),
                                   e == memFullErr ? L("Mémoire insuffisante.", "Not enough memory.") : L("Erreur du disque.", "Disk error."));
        return;
    }
    free(gConv.u8);
    gConv.u8 = u; gConv.n = n; gConv.date = d;
    memcpy(gConv.nom, nom, nom[0] + 1);
    hist_afficher(true);
    titre_fenetre();
    liste_remplir();
    if (api_attend_reponse(gConv.u8, (size_t)gConv.n, gP.nom))
        etat(L("Dernier message resté sans réponse : Envoyer (champ vide) le transmet à Claude.",
               "Last message has no reply yet: Send (with an empty field) passes it to Claude."));
    else
        etat(L("Lecture seule : rien n'est envoyé tant que vous n'écrivez pas en bas.",
               "Reading only: nothing is sent until you write at the bottom."));
}

/* Relit le dossier (validation des fichiers nouveaux ou modifiés). */
static void conv_rafraichir(void)
{
    ConvInfo *l;
    int n, ign, i;
    if (!gDossierOK || conv_scanner(&l, &n, &ign)) return;
    free(gConvs);
    gConvs = l; gNConvs = n;
    if (gConv.nom[0]) {
        i = trouver(gConv.nom);
        if (i < 0) {
            if (gReqType != RQ_CHAT && gReqType != RQ_RESUME) {
                conv_fermer();
                hist_afficher(false);
                titre_fenetre();
                etat(L("La conversation ouverte a été renommée ou déplacée.", "The open conversation was renamed or moved."));
            }
        } else if (gConvs[i].date != gConv.date && gReq.etat != REQ_EN_COURS) {
            unsigned char nom[32];
            memcpy(nom, gConv.nom, sizeof nom);
            conv_ouvrir_nom(nom, true);          /* modifiée ailleurs : relue */
            return;
        }
    }
    liste_remplir();
}

static Boolean chat_occupe(void)
{
    return gReq.etat == REQ_EN_COURS && (gReqType == RQ_CHAT || gReqType == RQ_RESUME);
}

static void occupe(void)
{
    etat(L("Une demande est en cours : attendez la réponse, ou Cmd-. pour l'annuler.",
           "A request is in progress: wait for the reply, or Cmd-. to cancel it."));
    SysBeep(1);
}

static void nouvelle_conversation(void)
{
    Cell c = { 0, 0 };
    if (chat_occupe()) { occupe(); return; }
    conv_fermer();
    if (gListe && LGetSelect(true, &c, gListe)) { SetPort((GrafPtr)gFen); liste_police(); LSetSelect(false, c, gListe); }
    hist_afficher(false);
    titre_fenetre();
    focus(gC[cSaisie].te);
    etat(L("Nouvelle conversation : écrivez votre premier message en bas.", "New conversation: write your first message at the bottom."));
}

static void liste_clic(Point pt, EventRecord *ev)
{
    Cell c = { 0, 0 };
    SetPort((GrafPtr)gFen);
    liste_police();
    if (chat_occupe()) {                       /* la réponse doit arriver dans la bonne conversation */
        if (PtInRect(pt, &(**gListe).rView)) { occupe(); return; }
        LClick(pt, ev->modifiers, gListe);     /* défilement seulement */
        liste_remplir();
        return;
    }
    LClick(pt, ev->modifiers, gListe);
    if (LGetSelect(true, &c, gListe)) {
        if (c.v < gNConvs && !memes(gConvs[c.v].nom, gConv.nom)) conv_ouvrir_nom(gConvs[c.v].nom, false);
    } else liste_remplir();                    /* clic dans le vide : la sélection revient */
}

/* Ajoute « ## qui » et le texte à la fin de la conversation (mémoire + disque). */
static OSErr ajouter_tour(const char *qui, const char *t, size_t n, Boolean afficher)
{
    size_t fin = 0, sn, qn = strlen(qui), lg;
    char *b;
    OSErr e;
    while (fin < 2 && (long)fin < gConv.n && gConv.u8[gConv.n - 1 - fin] == '\n') fin++;
    sn = gConv.n > 0 ? 2 - fin : 0;              /* une ligne vide entre deux tours */
    lg = sn + 3 + qn + 1 + n + 1;
    b = (char *)malloc(lg + 1);
    if (!b) return memFullErr;
    memcpy(b, "\n\n", sn);
    memcpy(b + sn, "## ", 3);
    memcpy(b + sn + 3, qui, qn);
    b[sn + 3 + qn] = '\n';
    memcpy(b + sn + 4 + qn, t, n);
    b[lg - 1] = '\n';
    e = conv_ajouter(gConv.nom, b, (long)lg, &gConv.date);
    if (!e) {
        char *q = (char *)realloc(gConv.u8, (size_t)gConv.n + lg + 1);
        if (!q) e = memFullErr;
        else {
            memcpy(q + gConv.n, b, lg);
            gConv.n += (long)lg;
            q[gConv.n] = 0;
            gConv.u8 = q;
            if (afficher) hist_ajouter(b + sn, lg - sn);
        }
    }
    free(b);
    return e;
}

/* --- Requêtes ------------------------------------------------------------ */

static void bouton_titre(ControlHandle b, const char *u8)
{
    unsigned char t[64];
    pstr(u8, t);
    SetControlTitle(b, t);
}

static Boolean dialogue_prefs(void);
static void appliquer_langue(void);
static Boolean gTestDemande;
static void tester_connexion(void);

static Boolean cle_ok(void)
{
    if (gP.cle[0]) return true;
    gTestDemande = false;
    dialogue_prefs();
    if (gP.langue != g_langue) appliquer_langue();
    if (gTestDemande) { tester_connexion(); return false; }
    return gP.cle[0] != 0;
}

static char gReqModele[64];                     /* modèle de la demande en cours (coût) */

static Boolean lancer(char *corps, size_t n, int type, ControlHandle btn, const char *titre,
                      const char *modele)
{
    strncpy(gReqModele, modele, sizeof gReqModele - 1);
    if (!corps) { etat(L("Mémoire insuffisante.", "Not enough memory.")); return false; }
    req_demarrer(&gReq, gP.cle, corps, n);       /* corps confié à la requête */
    if (gReq.etat == REQ_ERREUR) {
        alerte(rAlerteErreur, gReq.erreur, NULL);
        etat(L("Échec.", "Failed."));
        req_liberer(&gReq);
        return false;
    }
    gReqType = type;
    gReqDebut = TickCount();
    gDerniereSec = 0;
    gBtnReq = btn;
    strcpy(gTitreReq, titre);
    if (btn) bouton_titre(btn, L("Annuler", "Cancel"));
    etat(gReq.etape);
    return true;
}

static void rendre_attente(void)
{
    if (gAttente) {                              /* le message revient dans le champ de saisie */
        unsigned char *mr = (unsigned char *)malloc(gAttenteN + 1);
        if (mr) {
            size_t n = utf8_vers_mr(gAttente, gAttenteN, mr, gAttenteN + 1);
            SetPort((GrafPtr)gFen);
            te_texte(&gC[cSaisie], mr, n);
            free(mr);
        }
        free(gAttente);
        gAttente = NULL; gAttenteN = 0;
    }
}

static void annuler(void)
{
    int type = gReqType;
    req_liberer(&gReq);
    gReqType = RQ_AUCUNE;
    if (gBtnReq) bouton_titre(gBtnReq, gTitreReq);
    gBtnReq = NULL;
    if (type == RQ_RESUME) rendre_attente();
    journal("Demande annulée.");
    etat(type == RQ_CHAT ? L("Annulé. Votre message reste dans la conversation : "
                             "Envoyer (champ vide) le renvoie.",
                             "Cancelled. Your message stays in the conversation: "
                             "Send (with an empty field) sends it again.")
                         : L("Annulé.", "Cancelled."));
}

static char *date_du_jour(char *d)
{
    unsigned long s;
    DateTimeRec t;
    GetDateTime(&s);
    SecondsToDate(s, &t);
    if (t.year < 2000) return NULL;
    nombre(d, (unsigned long)t.year);
    d[4] = '-'; d[5] = (char)('0' + t.month / 10); d[6] = (char)('0' + t.month % 10);
    d[7] = '-'; d[8] = (char)('0' + t.day / 10);   d[9] = (char)('0' + t.day % 10);
    d[10] = 0;
    return d;
}

static void demander_reponse(void)
{
    char date[16], ctx[1800];
    size_t n;
    char *corps;
    Boolean web = gCaseWeb && GetControlValue(gCaseWeb);
    mr_vers_utf8(gP.contexte, strlen((const char *)gP.contexte), ctx, sizeof ctx);
    corps = api_corps_chat(web ? gP.modele_web : gP.modele, gP.nom, date_du_jour(date),
                           ctx, web, gConv.u8, (size_t)gConv.n, &n);
    if (!corps) { etat(L("Rien de nouveau à envoyer.", "Nothing new to send.")); return; }
    journal_n(web ? "Chat avec recherche web (Sonnet), octets :" : "Chat, octets envoyés :", gConv.n);
    gReqWeb = web;
    lancer(corps, n, RQ_CHAT, gBtnEnvoyer, L("Envoyer", "Send"), web ? gP.modele_web : gP.modele);
}

static void envoyer(void)
{
    TEHandle te = gC[cSaisie].te;
    long lg = (**te).teLength;
    CharsHandle h;
    char *msg;
    size_t mn, d = 0;
    OSErr e;

    if (gReq.etat == REQ_EN_COURS) { if (gBtnReq == gBtnEnvoyer) annuler(); else occupe(); return; }
    if (!gDossierOK) { etat(L("Dossier des conversations indisponible (voir le journal).",
                              "Conversations folder unavailable (see the log).")); return; }
    if (!cle_ok()) return;
    if (lg == 0) {
        if (gConv.nom[0] && api_attend_reponse(gConv.u8, (size_t)gConv.n, gP.nom)) { demander_reponse(); return; }
        etat(L("Écrivez votre message dans le champ du bas, puis Envoyer.", "Write your message in the bottom field, then Send."));
        focus(te);
        return;
    }
    h = TEGetText(te);
    msg = (char *)malloc(MR_VERS_UTF8_MAX(lg) + 1);
    if (!msg) { etat(L("Mémoire insuffisante.", "Not enough memory.")); return; }
    HLock((Handle)h);
    mn = mr_vers_utf8((const unsigned char *)*h, (size_t)lg, msg, MR_VERS_UTF8_MAX(lg) + 1);
    HUnlock((Handle)h);
    while (mn > 0 && (msg[mn - 1] == '\n' || msg[mn - 1] == ' ' || msg[mn - 1] == '\t')) mn--;
    while (d < mn && msg[d] == '\n') d++;
    if (d) { memmove(msg, msg + d, mn - d); mn -= d; }
    msg[mn] = 0;
    if (mn == 0) { free(msg); etat(L("Écrivez votre message dans le champ du bas, puis Envoyer.", "Write your message in the bottom field, then Send.")); return; }

    if (!gConv.nom[0]) {                         /* nouvelle conversation : nom tiré du message */
        unsigned char rac[32];
        size_t rl;
        HLock((Handle)h);
        rl = fmt_titre((const unsigned char *)*h, (size_t)lg, rac, 27);
        HUnlock((Handle)h);
        e = conv_creer(rac, rl, 1, "", 0, gConv.nom);
        if (e) { free(msg); erreur_fichier(e); return; }
        free(gConv.u8);
        gConv.u8 = (char *)calloc(1, 1);
        gConv.n = 0;
        titre_fenetre();
    }
    if (gConv.n > 0 && gConv.n + (long)mn > FMT_LIMITE_FICHIER) {
        /* conversation longue : résumé d'abord, puis la suite « nom_02 » */
        size_t n;
        char *corps = api_corps_resume(gP.modele, gP.nom, gConv.u8, (size_t)gConv.n, &n);
        free(gAttente);
        gAttente = msg; gAttenteN = mn;
        SetPort((GrafPtr)gFen);
        te_texte(&gC[cSaisie], (const unsigned char *)"", 0);
        journal("Chat : conversation longue, résumé demandé.");
        if (lancer(corps, n, RQ_RESUME, gBtnEnvoyer, L("Envoyer", "Send"), gP.modele))
            etat(L("Conversation longue : Claude la résume pour ouvrir la suite...", "Long conversation: Claude is summarizing it to open the sequel..."));
        else rendre_attente();
        return;
    }
    e = ajouter_tour(gP.nom, msg, mn, true);
    free(msg);
    if (e) { erreur_fichier(e); return; }
    SetPort((GrafPtr)gFen);
    te_texte(&gC[cSaisie], (const unsigned char *)"", 0);
    conv_rafraichir();
    demander_reponse();
}

/* Le résumé est arrivé : nouveau fichier « nom_NN », puis le message en attente. */
static void ouvrir_suite(char *res, size_t rn)
{
    unsigned char ancien[32], rac[32];
    char titre[100], *contenu;
    size_t sl, tn, cn;
    int suite;
    OSErr e;
    memcpy(ancien, gConv.nom, sizeof ancien);
    sl = fmt_racine(ancien + 1, ancien[0]);
    memcpy(rac, ancien + 1, sl);
    strcpy(titre, L("### Résumé de « ", "### Summary of “"));
    tn = strlen(titre);
    tn += mr_vers_utf8(ancien + 1, sl, titre + tn, sizeof titre - tn - 8);
    strcpy(titre + tn, L(" »\n\n", "”\n\n"));
    tn += strlen(titre + tn);
    suite = fmt_suite(rac, &sl) + 1;
    cn = tn + rn + 1;
    contenu = (char *)malloc(cn + 1);
    if (!contenu) { free(res); rendre_attente(); etat(L("Mémoire insuffisante.", "Not enough memory.")); return; }
    memcpy(contenu, titre, tn);
    memcpy(contenu + tn, res, rn);
    contenu[cn - 1] = '\n';
    free(res);
    e = conv_creer(rac, sl, suite, contenu, (long)cn, gConv.nom);
    if (e) {
        free(contenu);
        memcpy(gConv.nom, ancien, sizeof ancien);
        rendre_attente();
        erreur_fichier(e);
        return;
    }
    free(gConv.u8);
    gConv.u8 = contenu; gConv.n = (long)cn; contenu[cn] = 0;
    e = ajouter_tour(gP.nom, gAttente, gAttenteN, false);
    if (e) { rendre_attente(); erreur_fichier(e); }
    else { free(gAttente); gAttente = NULL; gAttenteN = 0; }
    conv_rafraichir();
    hist_afficher(true);
    titre_fenetre();
    journal("Chat : suite ouverte.");
    if (!e) demander_reponse();
}

static void traduire(void)
{
    char *corps, ctx[1800], trad[1800];
    size_t n;
    CharsHandle h;
    TEHandle te = gC[cTradSrc].te;
    long lg = (**te).teLength;

    if (gReq.etat == REQ_EN_COURS) { if (gBtnReq == gBtnTraduire) annuler(); else occupe(); return; }
    if (lg == 0) { etat(L("Rien à traduire : tapez ou collez un texte à gauche.", "Nothing to translate: type or paste a text on the left.")); return; }
    if (!cle_ok()) return;
    mr_vers_utf8(gP.contexte, strlen((const char *)gP.contexte), ctx, sizeof ctx);
    mr_vers_utf8(gP.traduction, strlen((const char *)gP.traduction), trad, sizeof trad);
    h = TEGetText(te);
    HLock((Handle)h);
    corps = api_corps_traduction(gP.modele, gP.source, gP.cible, ctx, trad,
                                 (const unsigned char *)*h, (size_t)lg, &n);
    HUnlock((Handle)h);
    journal("Traduction demandée.");
    lancer(corps, n, RQ_TRAD, gBtnTraduire, L("Traduire", "Translate"), gP.modele);
}

static void reformuler(void)
{
    char *corps, ctx[1800];
    size_t n;
    CharsHandle h;
    TEHandle te = gC[cRefSrc].te;
    long lg = (**te).teLength;

    if (gReq.etat == REQ_EN_COURS) { if (gBtnReq == gBtnReform) annuler(); else occupe(); return; }
    if (lg == 0) { etat(L("Rien à reformuler : tapez ou collez un texte à gauche.", "Nothing to rewrite: type or paste a text on the left.")); return; }
    if (!cle_ok()) return;
    mr_vers_utf8(gP.contexte, strlen((const char *)gP.contexte), ctx, sizeof ctx);
    h = TEGetText(te);
    HLock((Handle)h);
    corps = api_corps_reformuler(gP.modele, gP.mode, ctx, (const unsigned char *)*h, (size_t)lg, &n);
    HUnlock((Handle)h);
    journal("Reformulation demandée.");
    lancer(corps, n, RQ_REFORM, gBtnReform, L("Reformuler", "Rewrite"), gP.modele);
}

/* Test de connexion, mené dans la fenêtre principale */
static void tester_connexion(void)
{
    char *corps;
    size_t n;
    ControlHandle b = onglet() == ongletChat ? gBtnEnvoyer :
                      onglet() == ongletReform ? gBtnReform : gBtnTraduire;
    if (gReq.etat == REQ_EN_COURS || !gP.cle[0]) return;
    corps = api_corps_test(gP.modele, &n);
    journal("Test de connexion demandé.");
    lancer(corps, n, RQ_TEST, b, b == gBtnEnvoyer ? L("Envoyer", "Send") : b == gBtnReform ? L("Reformuler", "Rewrite") : L("Traduire", "Translate"),
           gP.modele);
}

/* --- Prix estimé de chaque demande (jetons facturés, champ « usage ») ------
 * Pas de cumul : la même clé sert sur plusieurs Mac, un total local
 * serait faux. Seul le solde de la Console fait foi. */

static long gDernierCout;                       /* millionièmes de dollar */

/* millionièmes de dollar -> « 0,0004 $ » (moins d'un centime) ou « 1,23 $ » ;
 * en anglais « $0.0004 », « $1.23 » */
static void argent(char *d, long u)
{
    char t[16];
    long v;
    int k;
    if (u < 0) { *d++ = '-'; u = -u; }
    if (g_langue == LANGUE_EN) *d++ = '$';
    if (u < 10000) {                             /* moins d'un centime : 4 décimales */
        v = (u + 50) / 100;
        strcpy(d, L("0,", "0."));
        for (k = 3; k >= 0; k--) { t[k] = (char)('0' + v % 10); v /= 10; }
        t[4] = 0;
        strcat(d, t);
    } else {
        v = (u + 5000) / 10000;                  /* centimes */
        nombre(d, (unsigned long)(v / 100));
        strcat(d, L(",", "."));
        t[0] = (char)('0' + (v % 100) / 10); t[1] = (char)('0' + v % 10); t[2] = 0;
        strcat(d, t);
    }
    if (g_langue != LANGUE_EN) strcat(d, " $");
}

/* « en 3 s ; ≈ 0,0004 $ » */
static void suffixe_cout(char *m, unsigned long sec)
{
    nombre(m + strlen(m), sec);
    strcat(m, L(" s ; \xE2\x89\x88 ", " s; \xE2\x89\x88 "));
    argent(m + strlen(m), gDernierCout);
}

static void fin_requete(EtatReq e)
{
    unsigned long sec = (TickCount() - gReqDebut) / 60;
    int type = gReqType, tronque = 0, ok = -1;
    unsigned char err[256], *tmr = NULL;
    char *tu8 = NULL, m[160];
    size_t n = 0;

    gReqType = RQ_AUCUNE;
    if (gBtnReq) bouton_titre(gBtnReq, gTitreReq);
    gBtnReq = NULL;
    if (sec < 1) sec = 1;
    err[0] = 0;
    if (e == REQ_FINIE) {                         /* lecture de la réponse, puis la requête est libérée */
        if (type == RQ_CHAT || type == RQ_RESUME)
            ok = api_lire_reponse_u8(gReq.corps, gReq.corps_n, gReq.statut, &tu8, &n, &tronque, err, sizeof err);
        else
            ok = api_lire_reponse(gReq.corps, gReq.corps_n, gReq.statut, &tmr, &n, &tronque, err, sizeof err);
    } else {
        strcpy((char *)err, (const char *)gReq.erreur);
    }
    req_liberer(&gReq);
    SetPort((GrafPtr)gFen);

    if (ok == 0) gDernierCout = (long)api_cout_microdollars(gReqModele, &api_usage);
    if (ok != 0) {
        alerte(rAlerteErreur, err, NULL);
        switch (type) {
        case RQ_TEST:   etat(L("Échec du test de connexion.", "Connection test failed.")); break;
        case RQ_TRAD:   etat(L("Échec de la traduction.", "Translation failed.")); break;
        case RQ_REFORM: etat(L("Échec de la reformulation.", "Rewriting failed.")); break;
        case RQ_CHAT:   etat(L("Échec. Votre message reste dans la conversation : "
                               "Envoyer (champ vide) le renvoie.",
                               "Failed. Your message stays in the conversation: "
                               "Send (with an empty field) sends it again.")); break;
        case RQ_RESUME: rendre_attente(); etat(L("Échec du résumé : votre message est revenu dans le champ.",
                                                 "Summary failed: your message is back in the field.")); break;
        }
        return;
    }
    switch (type) {
    case RQ_TEST:
        free(tmr);
        journal("Test réussi.");
        etat(L("Connexion réussie : Claude a répondu.", "Connection works: Claude replied."));
        break;
    case RQ_TRAD: case RQ_REFORM:
        te_texte(&gC[type == RQ_TRAD ? cTradDst : cRefDst], tmr, n);
        free(tmr);
        strcpy(m, type == RQ_TRAD ? L("Traduit en ", "Translated in ") : L("Reformulé en ", "Rewritten in "));
        suffixe_cout(m, sec);
        if (tronque) strcat(m, L(" - texte trop long : réponse coupée.", " - text too long: reply cut."));
        etat(m);
        break;
    case RQ_CHAT: {
        OSErr er = ajouter_tour("Claude", tu8, n, true);
        free(tu8);
        conv_rafraichir();
        if (er) { erreur_fichier(er); break; }
        journal("Chat : réponse reçue.");
        if (gReqWeb) {                     /* recherche faite : la case se décoche d'elle-même */
            gReqWeb = false;
            SetControlValue(gCaseWeb, 0);
            InvalRect(&(**gNoteChat).contrlRect);
        }
        strcpy(m, L("Claude a répondu en ", "Claude replied in "));
        suffixe_cout(m, sec);
        if (tronque) strcat(m, L(" - réponse coupée (trop longue).", " - reply cut (too long)."));
        etat(m);
        break;
    }
    case RQ_RESUME:
        ouvrir_suite(tu8, n);
        break;
    }
}

/* Appelée à chaque tour de boucle pendant une requête. */
static void suivre_requete(void)
{
    EtatReq e = req_pomper(&gReq);
    unsigned long sec = (TickCount() - gReqDebut) / 60;
    char m[160];
    static const char *derniere = NULL;

    if (e == REQ_EN_COURS) {
        if (sec != gDerniereSec || gReq.etape != derniere) {   /* ligne d'état : étape + secondes */
            strcpy(m, gReq.etape);
            strcat(m, " ");
            nombre(m + strlen(m), sec);
            strcat(m, " s");
            etat(m);
            gDerniereSec = sec;
            derniere = gReq.etape;
        }
        return;
    }
    fin_requete(e);
}

/* --- Disposition de la fenêtre ----------------------------------------- */

/* Nouvelle zone d'affichage d'un champ, en gardant son défilement. */
static void zone_champ(Champ *ch, const Rect *cadre)
{
    TEHandle te = ch->te;
    Rect v = *cadre;
    short decalage = (**te).viewRect.top - (**te).destRect.top;
    ch->cadre = *cadre;
    if (!ch->ligne) v.right -= BARRE - 1;        /* la barre recouvre le cadre en haut, à droite, en bas */
    InsetRect(&v, 4, 3);
    (**te).viewRect = v;
    (**te).destRect = v;
    OffsetRect(&(**te).destRect, 0, -decalage);
    (**te).destRect.bottom = (**te).destRect.top + 10000;
    TECalText(te);
    if (ch->ligne) { MoveControl(ch->barre, -100, -100); SizeControl(ch->barre, 0, 0); }   /* hors de vue */
    else {
        MoveControl(ch->barre, cadre->right - BARRE, cadre->top);
        SizeControl(ch->barre, BARRE, cadre->bottom - cadre->top);
    }
    MoveControl(gVolet[ch - gC], cadre->left, cadre->top);
    SizeControl(gVolet[ch - gC], cadre->right - cadre->left, cadre->bottom - cadre->top);
    barre_maj(ch);
}

static void placer_paire(int a, int b, short haut, const Rect *c)
{
    Rect r;
    short larg = (c->right - c->left - MARGE) / 2;
    SetRect(&r, c->left, haut, c->left + larg, c->bottom);
    zone_champ(&gC[a], &r);
    SetRect(&r, c->left + larg + MARGE, haut, c->right, c->bottom);
    zone_champ(&gC[b], &r);
}

static void placer(void)
{
    Rect r = gFen->portRect, c, z;
    short l = r.right - r.left, h = r.bottom - r.top, x0, hs;
    suspendre();

    MoveControl(gFond, 0, 0);
    SizeControl(gFond, l, h);
    MoveControl(gOnglets, 8, 8);
    SizeControl(gOnglets, l - 16, h - 8 - 28);
    gEtatR.left = MARGE; gEtatR.right = l - 20; gEtatR.top = h - 22; gEtatR.bottom = h - 6;
    c.top = 8 + 34; c.left = 8 + MARGE; c.right = l - 8 - MARGE; c.bottom = h - 28 - MARGE;
    {   /* panneaux des onglets : l'intérieur de l'onglet, tel que le thème le dessine
         * (moins un point, pour ne jamais toucher à son cadre) */
        Rect in;
        Size lu = 0;
        int k;
        if (GetControlData(gOnglets, 0, kControlTabContentRectTag, sizeof in, (Ptr)&in, &lu) || lu != sizeof in)
            SetRect(&in, 10, 8 + 31, l - 10, h - 28 - 2);
        gOngletInterieur = in;
        InsetRect(&in, 1, 1);
        for (k = ongletChat; k <= NB_ONGLETS; k++) {
            MoveControl(gPanneau[k], in.left, in.top);
            SizeControl(gPanneau[k], in.right - in.left, in.bottom - in.top);
        }
    }

    /* Traduction : largeurs prévues pour « Détection automatique » et « Italiano (Lei) ».
     * 1.0d21 : « De : » au bord gauche du champ de gauche, « Vers : » au bord
     * gauche du champ de droite (même calcul que placer_paire), quelle que
     * soit la largeur de la fenêtre ; Traduire à droite. */
    MoveControl(gPopSrc, c.left, c.top);            SizeControl(gPopSrc, 206, 20);
    x0 = c.left + (c.right - c.left - MARGE) / 2 + MARGE;
    MoveControl(gPopDst, x0, c.top);                SizeControl(gPopDst, 176, 20);
    MoveControl(gBtnTraduire, c.right - 92, c.top); SizeControl(gBtnTraduire, 92, 20);
    placer_paire(cTradSrc, cTradDst, c.top + 30, &c);

    /* Reformuler */
    MoveControl(gPopMode, c.left, c.top);           SizeControl(gPopMode, 220, 20);
    MoveControl(gBtnReform, c.right - 104, c.top);  SizeControl(gBtnReform, 104, 20);
    MoveControl(gNoteReform, c.left + 236, c.top + 3); SizeControl(gNoteReform, c.right - 104 - 8 - c.left - 236, 16);
    placer_paire(cRefSrc, cRefDst, c.top + 30, &c);

    /* Chat : liste à gauche ; historique et saisie à droite */
    MoveControl(gBtnNouvelle, c.left, c.top);       SizeControl(gBtnNouvelle, LARG_LISTE, 20);
    SetRect(&gListeCadre, c.left, c.top + 30, c.left + LARG_LISTE, c.bottom);
    MoveControl(gVoletListe, gListeCadre.left, gListeCadre.top);
    SizeControl(gVoletListe, LARG_LISTE, gListeCadre.bottom - gListeCadre.top);
    if (gListe) {
        Point cs;
        short lh = hauteur_ligne();
        LSize(LARG_LISTE - 17, gListeCadre.bottom - gListeCadre.top - 2, gListe);
        cs.h = LARG_LISTE - 17; cs.v = lh;
        LCellSize(cs, gListe);
        liste_vue();
    }
    x0 = c.left + LARG_LISTE + MARGE;
    MoveControl(gNoteChat, x0, c.top + 3);          SizeControl(gNoteChat, c.right - x0, 16);
    hs = 4 * hauteur_ligne() + 8;
    if (hs < 52) hs = 52;
    SetRect(&z, x0, c.top + 30, c.right, c.bottom - hs - 8);
    zone_champ(&gC[cHist], &z);
    SetRect(&z, x0, c.bottom - hs, c.right - 110 - 8, c.bottom);
    zone_champ(&gC[cSaisie], &z);
    MoveControl(gCaseWeb, c.right - 110, c.bottom - hs); SizeControl(gCaseWeb, 110, 18);
    MoveControl(gBtnEnvoyer, c.right - 110, c.bottom - 20); SizeControl(gBtnEnvoyer, 110, 20);

    /* Images : champ de recherche d'une ligne, puis la grille (images.c) */
    hs = (**gC[cImgCherche].te).lineHeight + 8;
    if (hs < 22) hs = 22;
    SetRect(&z, c.left, c.top, c.right - IMG_LARG_CHERCHER - 8, c.top + hs);
    zone_champ(&gC[cImgCherche], &z);
    img_placer(&c);

    /* Web : sources, champ d'adresse, Retour et Aller ; la page dessous (web.c) */
    hs = (**gC[cWebAdr].te).lineHeight + 8;
    if (hs < 22) hs = 22;
    SetRect(&z, c.left + WEB_LARG_GAUCHE + 8, c.top, c.right - WEB_LARG_DROITE - 8, c.top + hs);
    zone_champ(&gC[cWebAdr], &z);
    SetRect(&z, c.left, c.top + hs + 8, c.right, c.bottom);
    zone_champ(&gC[cWeb], &z);
    web_placer(&c);
    reprendre(&gFen->portRect);
}

static void montrer_onglet(void)
{
    short o = onglet(), k;
    SetPort((GrafPtr)gFen);
    suspendre();
    for (k = ongletChat; k <= NB_ONGLETS; k++) if (k != o) HideControl(gPanneau[k]);
    if (gListe) LSetDrawingMode(o == ongletChat, gListe);
    ShowControl(gPanneau[o]);
    focus(o == ongletChat ? gC[cSaisie].te : o == ongletReform ? gC[cRefSrc].te :
          o == ongletImages ? gC[cImgCherche].te : o == ongletWeb ? gC[cWebAdr].te : gC[cTradSrc].te);
    img_visible(o == ongletImages);              /* la ligne d'état revient à l'onglet montré */
    gP.onglet = o;
    titre_fenetre();
    reprendre(&(**gOnglets).contrlRect);
}

static void aller_onglet(short o)
{
    if (onglet() == o) return;
    SetControlValue(gOnglets, o);
    montrer_onglet();
}

static void dessiner(void)
{
    SetPort((GrafPtr)gFen);
    UpdateControls(gFen, gFen->visRgn);             /* fond, onglet, puis son contenu, dans l'ordre */
    fond_blanc();
    {   /* poignée de redimensionnement, sans les lignes de barres de défilement */
        RgnHandle ancien = NewRgn();
        Rect coin = gFen->portRect;
        coin.left = coin.right - 15; coin.top = coin.bottom - 15;
        GetClip(ancien);
        ClipRect(&coin);
        DrawGrowIcon(gFen);
        SetClip(ancien);
        DisposeRgn(ancien);
    }
    fond_blanc();
    gDejaDessine = true;
}

/* --- Panneaux dessinés par Plume ----------------------------------------- */

/* Fond de la fenêtre (tout sauf l'intérieur de l'onglet) et ligne d'état.
 * La rangée des onglets en fait partie : rien d'autre ne l'efface (sinon il
 * y reste le blanc du système, ou un ancien titre d'onglet). */
static pascal void dessin_fond(ControlHandle c, SInt16 part)
{
    RgnHandle fond = NewRgn(), zone = NewRgn();
    (void)part;
    fond_theme();
    RectRgn(fond, &(**c).contrlRect);
    RectRgn(zone, &gOngletInterieur);       /* la rangée des onglets est au fond : peinte ici */
    DiffRgn(fond, zone, fond);
    EraseRgn(fond);
    DisposeRgn(fond);
    DisposeRgn(zone);
    texte_theme(false);
    TextMode(srcOr);
    TextFont(kFontIDGeneva); TextSize(9); TextFace(0);
    MoveTo(gEtatR.left, gEtatR.bottom - 4);
    {   /* 1.0d18 : trop longue pour la fenêtre, la ligne finit par « … » */
        unsigned char t[256];
        BlockMoveData(gEtat, t, gEtat[0] + 1);
        TruncString((short)(gEtatR.right - gEtatR.left), t, truncEnd);
        DrawString(t);
    }
    fond_blanc();
}

/* Fond posé pour les contrôles incrustés dans le fond (l'onglet) */
static pascal void fond_arriere(ControlHandle c, ControlBackgroundPtr info)
{
    (void)c;
    SetThemeBackground(gActif ? kThemeBrushModelessDialogBackgroundActive
                              : kThemeBrushModelessDialogBackgroundInactive,
                       info->depth, info->colorDevice);
}

/* Panneau d'un onglet : efface tout l'intérieur avec le fond de l'onglet
 * (aucun reste d'un dessin précédent, après un agrandissement par exemple) */
static pascal void dessin_panneau(ControlHandle c, SInt16 part)
{
    SInt16 prof; Boolean coul;
    (void)part;
    ecran(&prof, &coul);
    SetUpControlBackground(gOnglets, prof, coul);
    EraseRect(&(**c).contrlRect);
    fond_blanc();
}

static pascal void dessin_champ(ControlHandle c, SInt16 part)
{
    Champ *ch = &gC[GetControlReference(c)];
    Rect in = ch->cadre;
    (void)part;
    fond_blanc();                                   /* zone de saisie : toujours blanche */
    FrameRect(&ch->cadre);
    InsetRect(&in, 1, 1);
    if (!ch->ligne) in.right = ch->cadre.right - BARRE;   /* la barre se dessine après, par-dessus */
    EraseRect(&in);
    TEUpdate(&(**ch->te).viewRect, ch->te);
}

static pascal void dessin_liste(ControlHandle c, SInt16 part)
{
    Rect in;
    (void)c; (void)part;
    if (!gListe) return;
    fond_blanc();
    FrameRect(&gListeCadre);
    in = (**gListe).rView;
    EraseRect(&in);
    liste_police();
    LUpdate(gFen->visRgn, gListe);
}

/* Nom lisible et date des connaissances du modèle (selon son identifiant) */
static const char *nom_modele(const char *id)
{
    if (strstr(id, "haiku-5-5"))  return "Haiku 5.5";
    if (strstr(id, "sonnet-5-5")) return "Sonnet 5.5";
    if (strstr(id, "opus-5-5"))   return "Opus 5.5";
    return id;
}

static const char *connaissances(const char *id)
{
    if (strstr(id, "-5-5")) return L("juin 2026", "June 2026");   /* « reliable knowledge cutoff » publié */
    return NULL;
}

static pascal void dessin_note(ControlHandle c, SInt16 part)
{
    Rect r = (**c).contrlRect;
    unsigned char p[256];
    char u[220];
    (void)part;
    if (c == gNoteReform) strcpy(u, L("Le texte reste dans sa langue d'origine.", "The text stays in its original language."));
    else {
        Boolean web = gCaseWeb && GetControlValue(gCaseWeb);
        const char *id = web ? gP.modele_web : gP.modele, *d = connaissances(id);
        strcpy(u, nom_modele(id));
        if (d) { strcat(u, L(" · connaissances jusqu'en ", " · knowledge up to ")); strcat(u, d); }
        else strcat(u, L(" · date des connaissances inconnue", " · knowledge date unknown"));
        strcat(u, web ? L(" · cherche sur Internet (prochain message)", " · searches the web (next message)")
                      : L(" · sans Internet", " · no web search"));
    }
    pstr(u, p);
    texte_theme(true);                           /* couleur discrète du thème, sur le fond de l'onglet */
    TextMode(srcOr);
    TextFont(kFontIDGeneva); TextSize(10); TextFace(0);
    MoveTo(r.left, r.top + 11);
    DrawString(p);
    fond_blanc();
}

/* --- Dialogue « Préférences et connexion » ----------------------------- */

static DialogPtr gDial;

static void dial_texte(short item, const unsigned char *p)
{
    DialogItemType t; Handle h; Rect r;
    GetDialogItem(gDial, item, &t, &h, &r);
    SetDialogItemText(h, p);
}

static void dial_lire(short item, char *dst, size_t cap)
{
    DialogItemType t; Handle h; Rect r;
    Str255 s;
    size_t n;
    GetDialogItem(gDial, item, &t, &h, &r);
    GetDialogItemText(h, s);
    n = s[0];
    while (n && s[n] <= ' ') n--;                          /* espaces, retours de fin (copier-coller) */
    {
        size_t d = 1;
        while (d <= n && s[d] <= ' ') d++;                 /* espaces de début */
        n = n - (d - 1);
        if (n >= cap) n = cap - 1;
        memcpy(dst, s + d, n);
    }
    dst[n] = 0;
}

/* Textes longs (plus de 255 caractères) : directement dans le texte de
 * l'élément, ou dans TextEdit si c'est le champ actif. */
static void dial_texte_long(short item, const unsigned char *mr)
{
    DialogItemType t; Handle h; Rect r;
    long n = (long)strlen((const char *)mr);
    GetDialogItem(gDial, item, &t, &h, &r);
    if (!h) return;
    SetHandleSize(h, n);
    if (MemError()) return;
    if (n) BlockMoveData(mr, *h, n);
}

static void dial_lire_long(short item, unsigned char *dst, size_t cap)
{
    DialogItemType t; Handle h; Rect r;
    DialogPeek dp = (DialogPeek)gDial;
    long n, k, o = 0;
    GetDialogItem(gDial, item, &t, &h, &r);
    if (dp->editField == item - 1 && dp->textH) {
        h = (Handle)(**dp->textH).hText;
        n = (**dp->textH).teLength;
    } else n = h ? GetHandleSize(h) : 0;
    if (n > PREFS_TEXTE_MAX) n = PREFS_TEXTE_MAX;
    if ((size_t)n >= cap) n = (long)cap - 1;
    for (k = 0; k < n; k++) {                    /* une seule ligne dans le fichier */
        unsigned char c = (unsigned char)(*h)[k];
        if (c == '\r' || c == '\n' || c == '\t') c = ' ';
        if (c == ' ' && (o == 0 || dst[o - 1] == ' ')) continue;
        dst[o++] = c;
    }
    while (o > 0 && dst[o - 1] == ' ') o--;
    dst[o] = 0;
}

static ControlHandle dial_controle(short item)
{
    DialogItemType t; Handle h; Rect r;
    GetDialogItem(gDial, item, &t, &h, &r);
    return (ControlHandle)h;
}

static pascal Boolean filtre_prefs(DialogPtr d, EventRecord *ev, DialogItemIndex *item)
{
    if (dialogue_texte(d, ev)) { *item = 0; return true; }      /* Cmd-X, C, V, A ; Ctrl-clic */
    return StdFilterProc(d, ev, item);
}

/* Renvoie vrai si l'utilisateur a validé. */
static Boolean dialogue_prefs(void)
{
    ModalFilterUPP filtre = NewModalFilterUPP(filtre_prefs);
    DialogItemIndex item = 0;
    unsigned char p[256];
    Boolean ok = false;

    gDial = GetNewDialog(g_langue == LANGUE_EN ? rDialPrefsEn : rDialPrefs, NULL, (WindowPtr)-1);
    if (!gDial) { SysBeep(1); return false; }
    SetDialogDefaultItem(gDial, dOK);
    SetDialogCancelItem(gDial, dAnnuler);
    SetDialogTracksCursor(gDial, true);
    p[0] = (unsigned char)strlen(gP.cle); memcpy(p + 1, gP.cle, p[0]); dial_texte(dCle, p);
    p[0] = (unsigned char)strlen(gP.modele); memcpy(p + 1, gP.modele, p[0]); dial_texte(dModele, p);
    dial_texte_long(dContexte, gP.contexte);
    dial_texte_long(dTraduction, gP.traduction);
    {   /* d24 : qui fait le chiffrement, ce Mac ou l'ordinateur hôte de l'émulateur */
        char u[200];
        strcpy(u, L("Chiffrement : ", "Encryption: "));
        reseau_qui(u + strlen(u), 160);
        pstr(u, p); dial_texte(dChiffre, p);
    }
    SetControlValue(dial_controle(dFrancais), gP.langue == LANGUE_FR);
    SetControlValue(dial_controle(dEnglish), gP.langue == LANGUE_EN);
    SelectDialogItemText(gDial, dCle, 0, 32767);
    ShowWindow(GetDialogWindow(gDial));
    InitCursor();

    for (;;) {
        ModalDialog(filtre, &item);
        if (item == dOK) { ok = true; break; }
        if (item == dAnnuler) break;
        if (item == dTester) { ok = true; gTestDemande = true; break; }   /* test dans la fenêtre */
        if (item == dFrancais || item == dEnglish) {
            SetControlValue(dial_controle(dFrancais), item == dFrancais);
            SetControlValue(dial_controle(dEnglish), item == dEnglish);
        }
    }
    if (ok) {
        dial_lire(dCle, gP.cle, sizeof gP.cle);
        dial_lire(dModele, gP.modele, sizeof gP.modele);
        if (!gP.modele[0]) strcpy(gP.modele, MODELE_DEFAUT);
        dial_lire_long(dContexte, gP.contexte, sizeof gP.contexte);
        dial_lire_long(dTraduction, gP.traduction, sizeof gP.traduction);
        gP.langue = GetControlValue(dial_controle(dEnglish)) ? LANGUE_EN : LANGUE_FR;
        prefs_ecrire(&gP);
    }
    DisposeDialog(gDial);
    gDial = NULL;
    DisposeModalFilterUPP(filtre);
    if (gFen) { SetPort((GrafPtr)gFen); }
    return ok;
}

/* --- Langue de l'interface ---------------------------------------------- */

static void creer_menus_barre(void);
static void textes_listes(void);
static void cocher_taille(void);

/* Applique gP.langue tout de suite : menus, boutons, onglets, aide, textes */
static void appliquer_langue(void)
{
    short k;
    g_langue = gP.langue;
    DeleteMenu(mPomme); DeleteMenu(mFichier); DeleteMenu(mEdition); DeleteMenu(mTaille);
    DisposeMenu(gMenuPomme); DisposeMenu(gMenuFichier); DisposeMenu(gMenuEdition); DisposeMenu(gMenuTaille);
    creer_menus_barre();
    cocher_taille();
    DrawMenuBar();
    textes_listes();
    SetPort((GrafPtr)gFen);
    suspendre();
    for (k = 0; k < NB_ONGLETS; k++) { /* noms des onglets (Appearance 1.0.1 et plus) */
        ControlTabInfoRec t;
        t.version = kControlTabInfoVersionZero;
        t.iconSuiteID = 0;
        pstr(nom_onglet((short)(k + 1)), t.name);
        SetControlData(gOnglets, (ControlPartCode)(k + 1), kControlTabInfoTag, sizeof t, (Ptr)&t);
    }
    bouton_titre(gPopSrc, L("De :", "From:"));
    bouton_titre(gPopDst, L("Vers :", "To:"));
    bouton_titre(gPopMode, L("Mode :", "Mode:"));
    bouton_titre(gBtnNouvelle, L("Nouvelle conversation", "New Conversation"));
    bouton_titre(gCaseWeb, L("Sur Internet", "Web search"));
    if (gBtnReq != gBtnTraduire) bouton_titre(gBtnTraduire, L("Traduire", "Translate"));
    if (gBtnReq != gBtnReform) bouton_titre(gBtnReform, L("Reformuler", "Rewrite"));
    if (gBtnReq != gBtnEnvoyer) bouton_titre(gBtnEnvoyer, L("Envoyer", "Send"));
    img_langue();
    web_langue();
    web_accueil();                        /* page d'accueil de l'onglet Web, si elle est montrée */
    if (!gHistConv) hist_afficher(true);  /* l'aide, dans la nouvelle langue */
    titre_fenetre();
    reprendre(&gFen->portRect);
    etat(L("Plume est maintenant en français.", "Plume is now in English."));
}

/* --- Menus --------------------------------------------------------------- */

static MenuHandle menu(short id, const char *titre_u8)
{
    unsigned char t[64];
    pstr(titre_u8, t);
    return NewMenu(id, t);
}

static void article(MenuHandle m, const char *u8)
{
    unsigned char t[256];
    pstr(u8, t);
    AppendMenu(m, P("\pX"));                     /* texte posé ensuite : pas d'interprétation de ;^!/ */
    SetMenuItemText(m, CountMenuItems(m), t);
}

static void article_cmd(MenuHandle m, const char *u8, char touche)
{
    article(m, u8);
    SetItemCmd(m, CountMenuItems(m), touche);
}

/* Barre des menus, dans la langue de l'interface (recréée si elle change) */
static void creer_menus_barre(void)
{
    unsigned char pomme[2] = { 1, 0x14 };
    gMenuPomme = NewMenu(mPomme, pomme);
    article(gMenuPomme, L("À propos de Plume…", "About Plume…"));
    AppendMenu(gMenuPomme, P("\p(-"));
    AppendResMenu(gMenuPomme, 'DRVR');
    InsertMenu(gMenuPomme, 0);

    gMenuFichier = menu(mFichier, L("Fichier", "File"));
    article_cmd(gMenuFichier, L("Nouvelle conversation", "New Conversation"), 'N');
    article(gMenuFichier, L("Ouvrir le dossier des conversations", "Open the Conversations Folder"));
    AppendMenu(gMenuFichier, P("\p(-"));
    article_cmd(gMenuFichier, L("Préférences et connexion…", "Preferences and Connection…"), ';');
    AppendMenu(gMenuFichier, P("\p(-"));
    article_cmd(gMenuFichier, L("Quitter", "Quit"), 'Q');
    InsertMenu(gMenuFichier, 0);

    gMenuEdition = menu(mEdition, L("Édition", "Edit"));
    article_cmd(gMenuEdition, L("Annuler", "Undo"), 'Z');
    AppendMenu(gMenuEdition, P("\p(-"));
    article_cmd(gMenuEdition, L("Couper", "Cut"), 'X');
    article_cmd(gMenuEdition, L("Copier", "Copy"), 'C');
    article_cmd(gMenuEdition, L("Coller", "Paste"), 'V');
    article(gMenuEdition, L("Effacer", "Clear"));
    AppendMenu(gMenuEdition, P("\p(-"));
    article_cmd(gMenuEdition, L("Tout sélectionner", "Select All"), 'A');
    DisableItem(gMenuEdition, iAnnuler);
    InsertMenu(gMenuEdition, 0);

    gMenuTaille = menu(mTaille, L("Taille", "Size"));
    article(gMenuTaille, L("9 points", "9 Point"));
    article(gMenuTaille, L("10 points", "10 Point"));
    article(gMenuTaille, L("12 points", "12 Point"));
    article(gMenuTaille, L("14 points", "14 Point"));
    InsertMenu(gMenuTaille, 0);
}

/* Textes des listes déroulantes qui dépendent de la langue (les noms des
 * langues, eux, restent dans leur propre langue) */
static void textes_listes(void)
{
    unsigned char t[64];
    int i;
    pstr(L(langue_nom[0], "Detect Language"), t);
    SetMenuItemText(gMenuSrc, 1, t);
    for (i = 0; i < NB_MODES; i++) {
        pstr(L(mode_nom[i], mode_nom_en[i]), t);
        SetMenuItemText(gMenuMode, (short)(i + 1), t);
    }
}

static void creer_menus(void)
{
    int i;
    creer_menus_barre();
    /* menus des listes déroulantes (hors barre des menus), gardés par les contrôles */
    gMenuSrc = menu(mSource, "De");
    gMenuDst = menu(mCible, "Vers");
    for (i = 0; i < NB_LANGUES; i++) {
        article(gMenuSrc, langue_nom[i]);
        if (i > 0) article(gMenuDst, langue_nom[i]);
    }
    gMenuMode = menu(mMode, "Mode");
    for (i = 0; i < NB_MODES; i++) article(gMenuMode, mode_nom[i]);
    textes_listes();
    InsertMenu(gMenuSrc, -1);
    InsertMenu(gMenuDst, -1);
    InsertMenu(gMenuMode, -1);
    DrawMenuBar();
}

static void activer(MenuHandle m, short it, Boolean oui)
{
    if (oui) EnableItem(m, it); else DisableItem(m, it);
}

/* Édition selon le champ actif (l'historique du chat est en lecture seule) */
static void menus_maj(void)
{
    Champ *ch = gFocus ? champ_te(gFocus) : NULL;
    Boolean ecrit = ch && !ch->lecture;
    Boolean sel = ch && (**gFocus).selStart < (**gFocus).selEnd;
    activer(gMenuEdition, iCouper, ecrit && sel);
    activer(gMenuEdition, iCopier, sel);
    activer(gMenuEdition, iColler, ecrit);
    activer(gMenuEdition, iEffacer, ecrit && sel);
    activer(gMenuEdition, iToutSel, ch != NULL);
    activer(gMenuFichier, iDossier, gDossierOK);
}

static void cocher_taille(void)
{
    static const short tailles[4] = { 9, 10, 12, 14 };
    int i;
    for (i = 0; i < 4; i++) CheckMenuItem(gMenuTaille, (short)(i + 1), gP.taille == tailles[i]);
}

static void changer_taille(short t)
{
    int i;
    gP.taille = t;
    cocher_taille();
    SetPort((GrafPtr)gFen);
    suspendre();
    for (i = 0; i < NB_CHAMPS; i++) te_police(&gC[i]);
    placer();
    hist_afficher(true);
    web_remontrer();                     /* page web : styles mesurés à la nouvelle taille */
    for (i = 0; i < NB_CHAMPS; i++) barre_maj(&gC[i]);
    reprendre(&gFen->portRect);
    prefs_ecrire(&gP);
}

static void quitter(void)
{
    Rect r = gFen->portRect;
    Point hg, bd;
    SetPort((GrafPtr)gFen);
    hg.h = r.left; hg.v = r.top; bd.h = r.right; bd.v = r.bottom;
    LocalToGlobal(&hg); LocalToGlobal(&bd);
    gP.haut = hg.v; gP.gauche = hg.h; gP.bas = bd.v; gP.droite = bd.h;
    r = (**GetMainDevice()).gdRect;               /* l'écran d'aujourd'hui : il a pu changer depuis le lancement */
    gP.ecran_l = r.right; gP.ecran_h = r.bottom;
    prefs_ecrire(&gP);
    gQuitter = true;
}

static void commande(long choix)
{
    short m = (short)(choix >> 16), it = (short)(choix & 0xFFFF);
    if (m == mPomme) {
        if (it == iAPropos) {
            char u[260];                         /* d26 : qui chiffre vraiment, comme dans les Préférences */
            strcpy(u, L("Chiffrement : ", "Encryption: "));
            reseau_qui(u + strlen(u), 100);
            strcat(u, L(". Modèle : celui de Préférences et connexion. Écrit avec Claude, 2026.",
                        ". Model: the one in Preferences and Connection. Written with Claude, 2026."));
            alerte_u8(rAlerteInfo, L("Plume " PLUME_VERSION " — chat, traduction, reformulation, web et images, "
                                     "avec Claude, pour Mac OS 9.",
                                     "Plume " PLUME_VERSION " — chat, translation, rewriting, web and images, "
                                     "with Claude, for Mac OS 9."), u);
        } else {
            Str255 nom;
            GetMenuItemText(gMenuPomme, it, nom);
            OpenDeskAcc(nom);
        }
    } else if (m == mFichier) {
        if (it == iNouvelle) { aller_onglet(ongletChat); nouvelle_conversation(); }
        else if (it == iDossier) { if (conv_montrer_dossier()) SysBeep(1); }
        else if (it == iPrefs) {
            gTestDemande = false;
            dialogue_prefs();
            InvalRect(&(**gNoteChat).contrlRect);   /* modèle ou recherche web changés */
            if (gP.langue != g_langue) appliquer_langue();
            if (gTestDemande) tester_connexion();
        }
        else if (it == iQuitter) quitter();
    } else if (m == mEdition) {
        if (!SystemEdit(it - 1) && gFocus) {
            Champ *ch = champ_te(gFocus);
            if (ch->lecture) {
                if (it == iCopier) copier_lecture(ch);
                else if (it == iToutSel) TESetSelect(0, 32767, gFocus);
            } else {
                switch (it) {
                case iCouper:  TECut(gFocus); ZeroScrap(); TEToScrap(); break;
                case iCopier:  TECopy(gFocus); ZeroScrap(); TEToScrap(); break;
                case iColler:
                    TEFromScrap();
                    if (TEGetScrapLength() + (**gFocus).teLength < TE_MAX) TEPaste(gFocus);
                    else SysBeep(1);
                    break;
                case iEffacer: TEDelete(gFocus); break;
                case iToutSel: TESetSelect(0, 32767, gFocus); break;
                }
                te_apres(ch);
            }
        }
    } else if (m == mTaille) {
        static const short tailles[4] = { 9, 10, 12, 14 };
        if (it >= 1 && it <= 4) changer_taille(tailles[it - 1]);
    }
    HiliteMenu(0);
}

/* --- Événements --------------------------------------------------------- */

static void action_onglet(void)
{
    switch (onglet()) {
    case ongletChat:   envoyer(); break;
    case ongletTrad:   traduire(); break;
    case ongletReform: reformuler(); break;
    case ongletWeb:    web_aller(); break;
    case ongletImages: img_lancer(); break;
    }
}

/* Caractère sous le point pt (pas la frontière la plus proche, que donne
 * TEGetOffset : un clic sur la moitié droite d'une lettre la désigne aussi) */
static long car_sous(TEHandle te, Point pt)
{
    short o = TEGetOffset(pt, te), n = (**te).teLength;
    Point p;
    if (n <= 0) return -1;
    p = TEGetPoint(o, te);
    /* à gauche de la frontière trouvée, ou au-dessus de sa ligne (clic après
     * la fin d'une ligne coupée) : c'est le caractère d'avant */
    if (o > 0 && (pt.h < p.h || pt.v < (**te).destRect.top + haut_de(te, o))) return o - 1;
    return o < n ? o : -1;
}

/* Adresse https:// (ou http://) sous le caractère c du chat ; aussi dans
 * « [texte](https://...) » écrit par Claude. u8 : l'adresse, UTF-8. */
static Boolean url_sous(TEHandle te, long c, char *u8, size_t cap)
{
    const unsigned char *t;
    long n = (**te).teLength, a, b, d, e;
    Boolean ok = false;
    if (c < 0 || c >= n) return false;
    HLock((Handle)(**te).hText);
    t = (const unsigned char *)*(**te).hText;
    for (a = c; a > 0 && t[a - 1] > ' ' && t[a - 1] != 0xCA; a--) ;   /* mot sous le clic (0xCA : insécable) */
    for (b = c; b < n && t[b] > ' ' && t[b] != 0xCA; b++) ;
    for (d = a; d + 8 <= b; d++)
        if (!memcmp(t + d, "https://", 8) || !memcmp(t + d, "http://", 7)) break;
    if (d + 8 <= b) {
        for (e = d; e < b && !strchr(")]>\"'", t[e]) && t[e] != 0xC8 && t[e] != 0xD3 && t[e] != 0xD5; e++) ;
        while (e > d && strchr(".,;:!?", t[e - 1])) e--;                 /* ponctuation de la phrase */
        if (e - d > 10 && e - d < 1000) {
            size_t m = mr_vers_utf8(t + d, (size_t)(e - d), u8, cap);
            u8[m] = 0;
            ok = true;
        }
    }
    HUnlock((Handle)(**te).hText);
    return ok;
}

/* Clic sans glisser : lien de la page web, ou adresse dans le chat */
static void suivre_lien(int i, long car)
{
    char u[1024];
    if (i == cWeb) { web_clic(car); return; }
    if (url_sous(gC[cHist].te, car, u, sizeof u)) {
        aller_onglet(ongletWeb);
        web_ouvrir(u);
    }
}

static Boolean gMain;                            /* curseur main montré (sur un lien) */

/* Ctrl-clic (bouton droit dans l'émulateur) dans un champ : ce qui s'applique là où l'on clique */
static void contexte_champ(int i, Point pt, Point ou)
{
    static const struct { char q; short article; } T[] = { { 'x', iCouper }, { 'c', iCopier }, { 'v', iColler }, { 'a', iToutSel } };
    TEHandle te = gC[i].te;
    char u[1100], q;
    long car = -1;
    Boolean lien = false, adresse = false;
    int k;
    focus(te);
    if (!gC[i].lecture) te_viser(te, pt);        /* texte à lire : la sélection reste, où que l'on clique */
    if (i == cHist || i == cWeb) {
        car = car_sous(te, pt);
        adresse = i == cWeb ? web_lien_adresse(car, u, sizeof u) : url_sous(te, car, u, sizeof u);
        lien = adresse || (i == cWeb && web_lien_sous(car));
    }
    menu_ctx_debut();
    menu_ctx_texte((**te).selEnd > (**te).selStart, !gC[i].lecture);
    menu_ctx_groupe();
    if (lien) menu_ctx_article('o', L("Ouvrir le lien", "Open Link"));
    if (adresse) menu_ctx_article('l', L("Copier l'adresse du lien", "Copy Link Address"));
    menu_ctx_tout((**te).teLength > 0);
    q = menu_ctx_choisir(ou);
    gMain = false;                               /* la flèche a été remise */
    if (q == 'o') suivre_lien(i, car);
    else if (q == 'l') presse_papiers(u);
    else for (k = 0; k < 4; k++) if (T[k].q == q) commande((long)mEdition << 16 | T[k].article);
}

static void clic_contenu(EventRecord *ev)
{
    Point pt = ev->where;
    ControlHandle c;
    ControlPartCode part;
    short o;
    int i;
    SetPort((GrafPtr)gFen);
    GlobalToLocal(&pt);
    o = onglet();

    for (i = 0; i < NB_CHAMPS; i++) {
        if (gC[i].onglet == o && PtInRect(pt, &(**gC[i].te).viewRect)) {
            long car = (i == cWeb || i == cHist) ? car_sous(gC[i].te, pt) : -1;
            if (ev->modifiers & controlKey) { contexte_champ(i, pt, ev->where); return; }
            focus(gC[i].te);
            TEClick(pt, (ev->modifiers & shiftKey) != 0, gC[i].te);
            barre_suit(&gC[i]);
            if (car >= 0 && !(ev->modifiers & shiftKey) && (**gC[i].te).selStart == (**gC[i].te).selEnd)
                suivre_lien(i, car);               /* sans glisser : le lien est suivi */
            return;
        }
    }
    if (o == ongletChat && gListe && PtInRect(pt, &gListeCadre)) { liste_clic(pt, ev); return; }
    if (o == ongletImages && img_clic_grille(pt, ev)) return;
    part = FindControl(pt, gFen, &c);
    if (!part || !c) return;
    if (c == gOnglets) {
        short avant = GetControlValue(gOnglets);
        suspendre();                      /* pas de dessin intermédiaire de l'ancien contenu */
        TrackControl(c, pt, NULL);
        reprendre(NULL);
        if (GetControlValue(gOnglets) != avant) montrer_onglet();
        else InvalRect(&(**gOnglets).contrlRect);
        return;
    }
    for (i = 0; i < NB_CHAMPS; i++)
        if (c == gC[i].barre) { TrackControl(c, pt, gActionBarre); return; }
    if (o == ongletWeb && web_controle(c, pt)) return;
    if (c == gPopSrc || c == gPopDst) {
        TrackControl(c, pt, (ControlActionUPP)-1);
        gP.source = GetControlValue(gPopSrc) - 1;
        gP.cible = GetControlValue(gPopDst);
        prefs_ecrire(&gP);
    } else if (c == gPopMode) {
        TrackControl(c, pt, (ControlActionUPP)-1);
        gP.mode = GetControlValue(gPopMode);
        prefs_ecrire(&gP);
    } else if (TrackControl(c, pt, NULL)) {
        if (c == gBtnTraduire) traduire();
        else if (c == gBtnReform) reformuler();
        else if (c == gBtnEnvoyer) envoyer();
        else if (c == gBtnNouvelle) nouvelle_conversation();
        else if (img_bouton(c)) ;
        else if (c == gCaseWeb) {
            Boolean web = !GetControlValue(gCaseWeb);
            SetControlValue(gCaseWeb, web);
            InvalRect(&(**gNoteChat).contrlRect);
            etat(web ? L("Le prochain message cherchera sur Internet (Sonnet : plus lent, plus cher), "
                         "puis la case se décochera.",
                         "The next message will search the web (Sonnet: slower, more expensive), "
                         "then the box will uncheck itself.")
                     : L("Sans Internet : Claude répond avec ce qu'il sait.",
                         "No web search: Claude answers from what it knows."));
        }
    }
}

/* L'autre champ du même onglet */
static TEHandle autre_champ(TEHandle te)
{
    if (te == gC[cTradSrc].te) return gC[cTradDst].te;
    if (te == gC[cTradDst].te) return gC[cTradSrc].te;
    if (te == gC[cRefSrc].te)  return gC[cRefDst].te;
    if (te == gC[cRefDst].te)  return gC[cRefSrc].te;
    if (te == gC[cHist].te)    return gC[cSaisie].te;
    if (te == gC[cImgCherche].te) return te;
    if (te == gC[cWebAdr].te)  return gC[cWeb].te;
    if (te == gC[cWeb].te)     return gC[cWebAdr].te;
    return gC[cHist].te;
}

static void touche(EventRecord *ev)
{
    char k = (char)(ev->message & charCodeMask);
    Champ *ch;
    if (ev->modifiers & cmdKey) {
        if (k == '\r' || k == 3) { action_onglet(); return; }
        if (k == '.') {
            if (gReq.etat == REQ_EN_COURS) annuler();
            else if (web_occupe() && (onglet() == ongletWeb || !img_occupe())) web_annuler();
            else if (img_occupe()) img_annuler();
            return;
        }
        if ((k == '[' || k == 0x1C) && onglet() == ongletWeb) { web_retour(); return; }   /* Cmd-[, Cmd-flèche gauche */
        menus_maj();
        commande(MenuKey(k));
        return;
    }
    if (k == 3) { action_onglet(); return; }      /* touche Entrée */
    if (!gFocus) return;
    if (k == '\t') { focus(autre_champ(gFocus)); return; }
    ch = champ_te(gFocus);
    if (ch->ligne && k == '\r') { action_onglet(); return; }   /* Retour : Chercher */
    if (k == 0x0B || k == 0x0C) {                 /* page précédente / suivante */
        action_barre(ch->barre, k == 0x0B ? kControlPageUpPart : kControlPageDownPart);
        return;
    }
    if (k == 0x01 || k == 0x04) {                 /* début / fin du texte */
        long p = (k == 0x01) ? 0 : (**gFocus).teLength;
        TESetSelect(p, p, gFocus);
        te_apres(ch);
        return;
    }
    if (ch->lecture) {                            /* historique : flèches ; une frappe va au champ du bas */
        if (k >= 0x1C && k <= 0x1F) { TEKey(k, gFocus); te_apres(ch); return; }
        if (ch == &gC[cWeb] && k == ' ') { action_barre(ch->barre, kControlPageDownPart); return; }   /* comme Lynx */
        if ((unsigned char)k < 0x20 && k != '\r') return;
        if (ch == &gC[cWeb]) {                    /* page web : une frappe commence une nouvelle adresse */
            ch = &gC[cWebAdr];
            focus(ch->te);
            TESetSelect(0, 32767, ch->te);
        } else {
            focus(gC[cSaisie].te);
            ch = &gC[cSaisie];
        }
        if (k == '\r') return;
    }
    if (k == 0x7F) {                              /* suppression vers l'avant (⌦) */
        if ((**gFocus).selStart == (**gFocus).selEnd) {
            if ((**gFocus).selEnd >= (**gFocus).teLength) return;
            TESetSelect((**gFocus).selStart, (**gFocus).selStart + 1, gFocus);
        }
        TEDelete(gFocus);
        te_apres(ch);
        return;
    }
    /* seuls les caractères visibles, Retour, Effacement et flèches vont au texte */
    if (!(k == '\r' || k == 8 || (k >= 0x1C && k <= 0x1F) || (unsigned char)k >= 0x20)) return;
    if ((**gFocus).teLength >= TE_MAX && k != 8 && (k < 0x1C || k > 0x1F)) {
        SysBeep(1); return;
    }
    TEKey(k, gFocus);
    te_apres(ch);
}

static void evenement(EventRecord *ev)
{
    WindowPtr w;
    short part;
    switch (ev->what) {
    case mouseDown:
        part = FindWindow(ev->where, &w);
        switch (part) {
        case inMenuBar: menus_maj(); commande(MenuSelect(ev->where)); break;
        case inSysWindow: SystemClick(ev, w); break;
        case inDrag: DragWindow(w, ev->where, &qd.screenBits.bounds); break;
        case inGoAway: if (TrackGoAway(w, ev->where)) quitter(); break;
        case inGrow: {
            Rect lim;
            long t;
            SetRect(&lim, LARGEUR_MIN, HAUTEUR_MIN, 4000, 4000);
            t = GrowWindow(w, ev->where, &lim);
            if (t) {
                SetPort((GrafPtr)w);
                SizeWindow(w, (short)(t & 0xFFFF), (short)(t >> 16), true);
                placer();                         /* sans dessin ; une seule passe ensuite */
            }
            break;
        }
        case inZoomIn: case inZoomOut:
            if (TrackBox(w, ev->where, part)) {
                SetPort((GrafPtr)w);
                ZoomWindow(w, part, true);
                placer();
            }
            break;
        case inContent:
            if (w != FrontWindow()) SelectWindow(w);
            else clic_contenu(ev);
            break;
        }
        break;
    case keyDown: case autoKey:
        touche(ev);
        break;
    case updateEvt:
        w = (WindowPtr)ev->message;
        BeginUpdate(w);
        if (w == gFen) dessiner();
        EndUpdate(w);
        break;
    case activateEvt:
        if ((WindowPtr)ev->message == gFen) {
            Boolean actif = (ev->modifiers & activeFlag) != 0;
            SetPort((GrafPtr)gFen);
            gActif = actif;                       /* couleurs du thème, actives ou non */
            if (!gDejaDessine) suspendre();       /* fenêtre pas encore dessinée : la mise à jour suivra */
            if (gFocus) { if (actif) TEActivate(gFocus); else TEDeactivate(gFocus); }
            if (gListe) { liste_police(); LActivate(actif, gListe); }
            if (actif) ActivateControl(gRacine); else DeactivateControl(gRacine);   /* redessine dans l'ordre */
            if (!gDejaDessine) reprendre(NULL);
        }
        break;
    case osEvt:
        if (((ev->message >> 24) & 0xFF) == suspendResumeMessage) {
            gAuPremierPlan = (ev->message & resumeFlag) != 0;
            if (gAuPremierPlan) {
                TEFromScrap();
                if (gFocus) TEActivate(gFocus);
                conv_rafraichir();               /* fichiers ajoutés ou renommés dans le Finder */
            } else { ZeroScrap(); TEToScrap(); if (gFocus) TEDeactivate(gFocus); }
        }
        break;
    case kHighLevelEvent:
        AEProcessAppleEvent(ev);
        break;
    }
}

static pascal OSErr ae_quitter(const AppleEvent *a, AppleEvent *b, long c)
{
    (void)a; (void)b; (void)c;
    quitter();
    return noErr;
}
static pascal OSErr ae_rien(const AppleEvent *a, AppleEvent *b, long c)
{
    (void)a; (void)b; (void)c;
    return noErr;
}

/* Fichiers déposés sur l'icône (ou ouverts depuis le Finder) : import */
static pascal OSErr ae_ouvrir(const AppleEvent *ae, AppleEvent *rep, long refcon)
{
    AEDescList docs;
    long n = 0, i;
    unsigned char dernier[32];
    int faits = 0;
    (void)rep; (void)refcon;
    dernier[0] = 0;
    if (AEGetParamDesc(ae, keyDirectObject, typeAEList, &docs)) return noErr;
    AECountItems(&docs, &n);
    for (i = 1; i <= n; i++) {
        FSSpec fs;
        AEKeyword kw;
        DescType ty;
        Size sz;
        unsigned char nom[32];
        OSErr r;
        if (AEGetNthPtr(&docs, i, typeFSS, &kw, &ty, &fs, sizeof fs, &sz)) continue;
        r = gDossierOK ? conv_importer(&fs, nom) : fnfErr;
        if (r == noErr) { memcpy(dernier, nom, sizeof nom); faits++; }
        else {
            char t[120];
            size_t o;
            strcpy(t, L("« ", "“"));
            o = strlen(t);
            o += mr_vers_utf8(fs.name + 1, fs.name[0], t + o, sizeof t - o - 30);
            strcpy(t + o, L(" » n'a pas été importé.", "” was not imported."));
            AEInteractWithUser(kAEDefaultTimeout, NULL, NULL);      /* Plume au premier plan */
            alerte_u8(rAlerteInfo, t, r == 1 ? L("Ce n'est pas un fichier texte.", "This is not a text file.") :
                                      r == 2 ? L("Fichier trop gros (plus de 128 Ko).", "File too large (over 128 KB).") :
                                               L("Le dossier Plume Conversations est inaccessible.", "The Plume Conversations folder cannot be reached."));
        }
    }
    AEDisposeDesc(&docs);
    if (faits) {
        conv_rafraichir();
        if (chat_occupe()) etat(L("Importé : la conversation est dans la liste.", "Imported: the conversation is in the list."));
        else {
            aller_onglet(ongletChat);
            conv_ouvrir_nom(dernier, false);
            if (faits > 1) etat(L("Conversations importées : elles sont dans la liste.", "Conversations imported: they are in the list."));
        }
        journal("Conversation importée.");
    }
    return noErr;
}

/* --- Onglet Images : ce dont images.c a besoin ------------------------- */

static void img_alerte(const char *l1, const char *l2) { alerte_u8(rAlerteErreur, l1, l2); }
static void img_taille_choisie(short t) { gP.images = t; prefs_ecrire(&gP); }   /* 1.0d22 */

/* Texte du champ de recherche, UTF-8, sur une ligne, sans blancs autour */
static size_t img_texte(char *u8, size_t cap)
{
    TEHandle te = gC[cImgCherche].te;
    unsigned char mr[256];
    long n = (**te).teLength, k, o = 0;
    if (n > 255) n = 255;
    for (k = 0; k < n; k++) {
        unsigned char c = (unsigned char)(*(**te).hText)[k];
        if (c < ' ') c = ' ';                         /* retour collé : espace */
        if (c == ' ' && (o == 0 || mr[o - 1] == ' ')) continue;
        mr[o++] = c;
    }
    while (o > 0 && mr[o - 1] == ' ') o--;
    return mr_vers_utf8(mr, (size_t)o, u8, cap);
}

/* --- Onglet Web : ce dont web.c a besoin -------------------------------- */

/* Texte d'un champ d'une ligne, UTF-8, sans blancs autour (1000 caractères au plus) */
static size_t rw_texte(char *u8, size_t cap)
{
    TEHandle te = gC[cWebAdr].te;
    static unsigned char mr[1001];
    long n = (**te).teLength, k, o = 0;
    if (n > 1000) n = 1000;
    for (k = 0; k < n; k++) {
        unsigned char c = (unsigned char)(*(**te).hText)[k];
        if (c < ' ') c = ' ';
        if (c == ' ' && (o == 0 || mr[o - 1] == ' ')) continue;
        mr[o++] = c;
    }
    while (o > 0 && mr[o - 1] == ' ') o--;
    return mr_vers_utf8(mr, (size_t)o, u8, cap);
}

static void rw_adresse(const char *u8)
{
    static unsigned char mr[1100];
    size_t n = utf8_vers_mr(u8, strlen(u8), mr, sizeof mr);
    te_texte(&gC[cWebAdr], mr, n);
}

/* Page à montrer : texte et styles insérés d'un coup, sans dessin ; un seul
 * dessin ensuite, déjà défilé de « defil » pixels (Retour) */
static void rw_afficher(const WebDoc *v, short defil)
{
    Champ *ch = &gC[cWeb];
    TEHandle te = ch->te;
    StScrpHandle h;
    unsigned long t0 = journal_us();
    SetPort((GrafPtr)gFen);
    TESetText((Ptr)"", 0, te);
    h = styles_de(v->runs, v->nr);
    if (h) {
        hist_inserer(te, v->t, v->n < TE_MAX ? v->n : TE_MAX, h);
        DisposeHandle((Handle)h);
    } else etat(L("Mémoire insuffisante pour montrer la page.", "Not enough memory to show the page."));
    {
        RgnHandle ancien = NewRgn(), vide = NewRgn();
        GetClip(ancien); SetClip(vide);
        TESetSelect(0, 0, te);
        SetClip(ancien); DisposeRgn(ancien); DisposeRgn(vide);
    }
    champ_positionner(ch, defil);
    if (v->n > 4096) mesure("Page web, mise en page de ", v->n, t0);
}

static short rw_defil(void)
{
    TEHandle te = gC[cWeb].te;
    return (**te).viewRect.top - (**te).destRect.top;
}

static void rw_images(void) { aller_onglet(ongletImages); }

/* Curseur : une main sur les liens de la page web, la flèche ailleurs */
static void curseur(void)
{
    static Point avant;
    Boolean sur = false;
    Point pt;
    if (gFen && gAuPremierPlan && FrontWindow() == gFen && onglet() == ongletWeb) {
        TEHandle te = gC[cWeb].te;
        SetPort((GrafPtr)gFen);
        GetMouse(&pt);
        if (pt.h == avant.h && pt.v == avant.v) return;   /* immobile : rien à recalculer */
        avant = pt;
        if (PtInRect(pt, &(**te).viewRect)) {
            long c = car_sous(te, pt);
            sur = c >= 0 && web_lien_sous(c);
        }
    }
    if (sur != gMain) {
        SetThemeCursor(sur ? kThemePointingHandCursor : kThemeArrowCursor);
        gMain = sur;
    }
}

/* --- Création de la fenêtre --------------------------------------------- */

static ControlHandle controle(Rect *r, const char *titre_u8, short val, short min, short max,
                              short proc)
{
    unsigned char t[128];
    pstr(titre_u8 ? titre_u8 : "", t);
    return NewControl(gFen, r, t, true, val, min, max, proc, 0);
}

static void bouton_defaut(ControlHandle b)
{
    Boolean def = true;
    SetControlData(b, kControlEntireControl, kControlPushButtonDefaultTag, sizeof def, (Ptr)&def);
}

static void creer_fenetre(void)
{
    static const short onglet_de[NB_CHAMPS] = { ongletTrad, ongletTrad, ongletReform, ongletReform,
                                                ongletChat, ongletChat, ongletImages, ongletWeb, ongletWeb };
    Rect r, zero = { 0, 0, 20, 20 };
    int i;
    SetRect(&r, gP.gauche, gP.haut, gP.droite, gP.bas);
    if (r.right - r.left < LARGEUR_MIN) r.right = r.left + LARGEUR_MIN;
    if (r.bottom - r.top < HAUTEUR_MIN) r.bottom = r.top + HAUTEUR_MIN;
    {   /* d26 : écran devenu plus petit ; puis, barre de titre hors d'atteinte : place par défaut */
        Rect ecran = qd.screenBits.bounds;
        if (fenetre_remettre(&r, &ecran, gP.ecran_l, gP.ecran_h, LARGEUR_MIN, HAUTEUR_MIN)) journal("Écran plus petit : fenêtre ramenée dedans.");
        if (r.left < ecran.left || r.top < ecran.top + 20 ||
            r.left > ecran.right - 100 || r.top > ecran.bottom - 60) OffsetRect(&r, 30 - r.left, 60 - r.top);
    }
    gFen = NewCWindow(NULL, &r, P("\pPlume"), false, zoomDocProc, (WindowPtr)-1, true, 0);
    SetPort((GrafPtr)gFen);
    CreateRootControl(gFen, &gRacine);

    {   /* fond de fenêtre : premier contrôle, dessiné avant tous les autres */
        ControlUserPaneDrawUPP d = NewControlUserPaneDrawUPP(dessin_fond);
        ControlUserPaneBackgroundUPP a = NewControlUserPaneBackgroundUPP(fond_arriere);
        gFond = controle(&zero, NULL, kControlSupportsEmbedding | kControlHasSpecialBackground,
                         0, 0, kControlUserPaneProc);
        SetControlData(gFond, kControlEntireControl, kControlUserPaneDrawProcTag, sizeof d, (Ptr)&d);
        SetControlData(gFond, kControlEntireControl, kControlUserPaneBackgroundProcTag, sizeof a, (Ptr)&a);
    }
    gOnglets = controle(&zero, NULL, g_langue == LANGUE_EN ? rOngletsEn : rOnglets, 0, 0, kControlTabLargeProc);
    EmbedControl(gOnglets, gFond);
    {
        ControlUserPaneDrawUPP d = NewControlUserPaneDrawUPP(dessin_panneau);
        for (i = ongletChat; i <= NB_ONGLETS; i++) {
            gPanneau[i] = controle(&zero, NULL, kControlSupportsEmbedding, 0, 0, kControlUserPaneProc);
            SetControlData(gPanneau[i], kControlEntireControl, kControlUserPaneDrawProcTag, sizeof d, (Ptr)&d);
            EmbedControl(gPanneau[i], gOnglets);
        }
    }
    /* largeur des titres des listes : celle du français, la plus longue */
    gPopSrc  = controle(&zero, L("De :", "From:"), popupTitleLeftJust, mSource, 46, kControlPopupButtonProc);  /* 1.0d21 : un blanc après « From: » */
    gPopDst  = controle(&zero, L("Vers :", "To:"), popupTitleLeftJust, mCible, 50, kControlPopupButtonProc);
    gBtnTraduire = controle(&zero, L("Traduire", "Translate"), 0, 0, 1, kControlPushButtonProc);
    gPopMode = controle(&zero, L("Mode :", "Mode:"), popupTitleLeftJust, mMode, 56, kControlPopupButtonProc);
    gBtnReform = controle(&zero, L("Reformuler", "Rewrite"), 0, 0, 1, kControlPushButtonProc);
    gBtnNouvelle = controle(&zero, L("Nouvelle conversation", "New Conversation"), 0, 0, 1, kControlPushButtonProc);
    gBtnEnvoyer = controle(&zero, L("Envoyer", "Send"), 0, 0, 1, kControlPushButtonProc);
    gCaseWeb = controle(&zero, L("Sur Internet", "Web search"), 0, 0, 1, kControlCheckBoxProc);
    bouton_defaut(gBtnTraduire);
    bouton_defaut(gBtnReform);
    bouton_defaut(gBtnEnvoyer);
    SetControlValue(gPopSrc, gP.source + 1);
    SetControlValue(gPopDst, gP.cible);
    SetControlValue(gPopMode, gP.mode);
    EmbedControl(gPopSrc, gPanneau[ongletTrad]);   EmbedControl(gPopDst, gPanneau[ongletTrad]);
    EmbedControl(gBtnTraduire, gPanneau[ongletTrad]);
    EmbedControl(gPopMode, gPanneau[ongletReform]); EmbedControl(gBtnReform, gPanneau[ongletReform]);
    EmbedControl(gBtnNouvelle, gPanneau[ongletChat]); EmbedControl(gBtnEnvoyer, gPanneau[ongletChat]);
    EmbedControl(gCaseWeb, gPanneau[ongletChat]);
    {
        ControlUserPaneDrawUPP note = NewControlUserPaneDrawUPP(dessin_note);
        gNoteReform = controle(&zero, NULL, 0, 0, 0, kControlUserPaneProc);
        gNoteChat = controle(&zero, NULL, 0, 0, 0, kControlUserPaneProc);
        SetControlData(gNoteReform, kControlEntireControl, kControlUserPaneDrawProcTag, sizeof note, (Ptr)&note);
        SetControlData(gNoteChat, kControlEntireControl, kControlUserPaneDrawProcTag, sizeof note, (Ptr)&note);
        EmbedControl(gNoteReform, gPanneau[ongletReform]);
        EmbedControl(gNoteChat, gPanneau[ongletChat]);
    }

    TextFont(kFontIDGeneva); TextSize(gP.taille); TextFace(0);
    {   /* volet de la liste : avant sa barre (créée par LNew), pour être dessiné dessous */
        ControlUserPaneDrawUPP d = NewControlUserPaneDrawUPP(dessin_liste);
        gVoletListe = controle(&zero, NULL, 0, 0, 0, kControlUserPaneProc);
        SetControlData(gVoletListe, kControlEntireControl, kControlUserPaneDrawProcTag, sizeof d, (Ptr)&d);
        EmbedControl(gVoletListe, gPanneau[ongletChat]);
    }
    for (i = 0; i < NB_CHAMPS; i++) {
        Champ *ch = &gC[i];
        static ControlUserPaneDrawUPP dc = NULL;
        if (!dc) dc = NewControlUserPaneDrawUPP(dessin_champ);
        ch->onglet = onglet_de[i];
        ch->lecture = (i == cHist || i == cWeb);
        ch->style = (i == cHist || i == cWeb);
        ch->ligne = (i == cImgCherche || i == cWebAdr);
        gVolet[i] = controle(&zero, NULL, 0, 0, 0, kControlUserPaneProc);   /* cadre + texte */
        SetControlReference(gVolet[i], i);
        SetControlData(gVolet[i], kControlEntireControl, kControlUserPaneDrawProcTag, sizeof dc, (Ptr)&dc);
        EmbedControl(gVolet[i], gPanneau[ch->onglet]);
        ch->barre = controle(&zero, NULL, 0, 0, 0, kControlScrollBarLiveProc);
        EmbedControl(ch->barre, gPanneau[ch->onglet]);
        ch->te = ch->style ? TEStyleNew(&zero, &zero) : TENew(&zero, &zero);
        te_police(ch);
        TEAutoView(true, ch->te);
        if (ch->ligne) (**ch->te).crOnly = -1;  /* pas de retour à la ligne : défile de côté */
    }
    gActionBarre = NewControlActionUPP(action_barre);
    {   /* onglet Images : boutons et grille, au-dessus du champ de recherche */
        ImgRappels r;
        r.etat = etat;
        r.alerte = img_alerte;
        r.texte = img_texte;
        r.taille = img_taille_choisie;
        img_creer(gFen, gPanneau[ongletImages], &r);
        img_taille(gP.images);
    }
    {   /* onglet Web : sources et boutons (web.c) ; la page est le champ cWeb */
        WebRappels w;
        w.etat = etat;
        w.texte = rw_texte;
        w.adresse = rw_adresse;
        w.afficher = rw_afficher;
        w.defil = rw_defil;
        w.images = rw_images;
        web_creer(gFen, gPanneau[ongletWeb], &w);
    }

    SetControlValue(gOnglets, gP.onglet);
    placer();
    web_accueil();
    {   /* liste des conversations (List Manager), une colonne */
        Rect v;
        ListBounds b;
        Point cs;
        SetRect(&v, gListeCadre.left + 1, gListeCadre.top + 1, gListeCadre.right - 16, gListeCadre.bottom - 1);
        SetRect(&b, 0, 0, 1, 0);
        cs.h = v.right - v.left; cs.v = hauteur_ligne();
        liste_police();
        gListe = LNew(&v, &b, cs, 0, gFen, true, false, false, true);
        if (gListe) {
            (**gListe).selFlags = lOnlyOne;
            if ((**gListe).vScroll) EmbedControl((**gListe).vScroll, gPanneau[ongletChat]);
        liste_vue();
        }
    }
    hist_afficher(false);
    montrer_onglet();
    ShowWindow(gFen);                       /* tout est en place : premier dessin propre */
    etat(onglet() == ongletChat ? L("Prêt. Choisissez une conversation à gauche, ou écrivez en bas.",
                                    "Ready. Choose a conversation on the left, or write at the bottom.")
                                : L("Prêt. Cmd-Entrée : lancer.", "Ready. Cmd-Return: start."));
}

int main(void)
{
    int i;
    EventRecord ev;

    /* pile agrandie de 128 Ko (chiffrement TLS) avant de fixer le tas ;
     * le journal mesure ce qui sert vraiment */
    SetApplLimit((Ptr)((char *)GetApplLimit() - 128L * 1024));
    MaxApplZone();
    for (i = 0; i < 12; i++) MoreMasters();
    journal_pile_peindre();
    InitGraf(&qd.thePort);
    InitFonts();
    InitWindows();
    InitMenus();
    TEInit();
    InitDialogs(NULL);
    InitCursor();
    FlushEvents(everyEvent, 0);
    RegisterAppearanceClient();

    AEInstallEventHandler(kCoreEventClass, kAEQuitApplication, NewAEEventHandlerUPP(ae_quitter), 0, false);
    AEInstallEventHandler(kCoreEventClass, kAEOpenApplication, NewAEEventHandlerUPP(ae_rien), 0, false);
    AEInstallEventHandler(kCoreEventClass, kAEOpenDocuments, NewAEEventHandlerUPP(ae_ouvrir), 0, false);
    AEInstallEventHandler(kCoreEventClass, kAEPrintDocuments, NewAEEventHandlerUPP(ae_rien), 0, false);

    prefs_lire(&gP);
    g_langue = gP.langue;                   /* avant les menus et la fenêtre */
    req_tls13 = gP.tls13;
    journal_complet = gP.journal;
    creer_menus();
    cocher_taille();
    TEFromScrap();

    journal_ouvrir();
    if (reseau_ouvrir()) {                  /* Open Transport et chiffrement : ../commun/reseau.c */
        alerte_u8(rAlerteErreur, L("Open Transport n'a pas pu démarrer.", "Open Transport could not start."),
                  L("Vérifiez que TCP/IP est configuré (tableau de bord TCP/IP).",
                    "Check that TCP/IP is configured (TCP/IP control panel)."));
        return 0;
    }
    {
        OSErr e = conv_init();
        gDossierOK = (e == noErr);
        if (e) journal_n("Dossier Plume Conversations impossible, erreur", e);
    }
    creer_fenetre();
    conv_rafraichir();
    if (!gDossierOK)
        alerte_u8(rAlerteErreur, L("Le dossier « Plume Conversations » n'a pas pu être créé.",
                                   "The “Plume Conversations” folder could not be created."),
                  L("Le chat est indisponible ; la traduction et la reformulation fonctionnent.",
                    "Chat is unavailable; translation and rewriting work."));
    if (!gP.cle[0])
        etat(L("Bienvenue : renseignez votre clé API dans Fichier > Préférences et connexion.",
               "Welcome: enter your API key in File > Preferences and Connection."));

    image_encodeur();                       /* JPEG des WebP téléchargés : AltiVec s'il calcule juste */
    glisser_ouvrir();                       /* d25 : tirer une image de l'onglet Images */

    while (!gQuitter) {
        /* Pendant une demande : si rien n'arrive, on cède le processeur un
         * soixantième de seconde (attente de Claude) au lieu de tourner à vide. */
        long attente = (gReq.etat == REQ_EN_COURS && gReqType) ? (gReq.actif ? 0 : 1)
                                                               : (long)GetCaretTime();
        if ((img_occupe() || web_occupe()) && attente > 1) attente = 1;
        if (img_actif() || web_actif()) attente = 0;
        if (gFen) { SetPort((GrafPtr)gFen); fond_blanc(); }   /* TextEdit efface en blanc */
        if (WaitNextEvent(everyEvent, &ev, attente, NULL)) evenement(&ev);
        else if (gFocus) TEIdle(gFocus);
        if (gReq.etat == REQ_EN_COURS && gReqType) {
            unsigned long t0 = TickCount();
            do suivre_requete();
            while (gReq.etat == REQ_EN_COURS && gReqType && gReq.actif && TickCount() - t0 < 2);
        }
        if (img_occupe()) {
            unsigned long t0 = TickCount();
            do img_tache();
            while (img_actif() && TickCount() - t0 < 2);
        }
        if (web_occupe()) {
            unsigned long t0 = TickCount();
            do web_tache();
            while (web_actif() && TickCount() - t0 < 2);
        }
        curseur();
    }
    journal_bilan();
    img_fin();
    web_fin();
    req_liberer(&gReq);
    reseau_fermer();
    journal("Fin normale.");
    return 0;
}
