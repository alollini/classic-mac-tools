/* super_alias.c - « Super alias » pour Mac OS 9 (PowerPC).
 * Sans fiche : dialogue qui crée l'icône, c'est-à-dire une copie de cette
 * application avec la fiche chiffrée ('UXsr' 128) et l'icône réseau.
 * Avec fiche : monte le volume AppleShare par TCP/IP, puis quitte.
 * La clé qui ouvre les fiches reste sur ce Mac (dossier Préférences) : une
 * icône copiée ailleurs ne livre rien.
 * d3 : avant AppleShare, une connexion d'essai de 15 s au plus ; serveur
 * éteint ou adresse fausse, le message vient vite.
 * d4 : si l'essai joint le serveur mais qu'AppleShare le dit absent, le
 * message parle du ping qu'AppleShare fait d'abord (voir le Lisez-moi). */
#include <stddef.h>
#include <string.h>
#include "interfaces.h"
#include "coffre.h"

enum { iCreer = 1, iAnnuler, iTxtIP, iIP, iTxtNom, iNom, iTxtMdp, iMdp, iTxtVol, iVolume, iChoisir, iAide };
enum { DLG = 128, ALERTE = 129, TEXTES = 128, ICONE_COPIE = 129, FICHE = 128 };
enum {                                  /* STR# 128, même ordre que outils/faire_super_alias.py */
    S_CLE = 1, S_SUFFIXE, S_CHOISI, S_CREE, S_IP, S_VOLUME, S_CLE_ECRITURE, S_CREATION,
    S_CLASSIC, S_CLE_ABSENTE, S_AUTRE_MAC, S_ABIME, S_REFUSE, S_SERVEUR, S_CLAIR, S_ERREUR, S_NUMERO,
    S_PING
};
enum {                                  /* réponses d'AppleShare (Technotes NW 510, TN1111) */
    E_REFUSE = -5023, E_SERVEUR = -5016, E_UAM = -5002, E_DEJA = -5062
};
enum { D_PLACE = 0x0100, D_ICONE = 0x0400, D_BNDL = 0x2000 };     /* drapeaux du Finder */
#define DISQUE_SYSTEME (-32768)

static Sha alea;                        /* réserve d'entropie : horloges, frappe, souris */
static unsigned char mdp[65];           /* le mot de passe ; le champ n'en montre que des puces */
static const unsigned char vide[1] = { 0 };
static short appli;                     /* fichier de ressources de l'application */

/* --- hasard ----------------------------------------------------------------- */
static void Brasser(const void *p, size_t n) { sha_ajout(&alea, p, n); }

static void Instant(void)
{
    UnsignedWide t;
    Microseconds(&t);
    Brasser(&t, sizeof t);
}

/* Premières graines, puis le bruit des durées (processeur, émulateur, hôte).
 * La frappe et la souris dans le dialogue en ajoutent bien plus. */
static void Semer(void)
{
    unsigned long t;
    Point p;
    volatile long tas[64] = { 0 };
    long i, j;
    GetDateTime(&t); Brasser(&t, sizeof t);
    t = TickCount(); Brasser(&t, sizeof t);
    t = (unsigned long)FreeMem(); Brasser(&t, sizeof t);
    GetMouse(&p); Brasser(&p, sizeof p);
    for (i = 0; i < 2048; i++) {
        Instant();
        for (j = 0; j < (i & 15) + 8; j++) tas[(i * 7 + j * 13) & 63] += i ^ j;
    }
}

/* n octets (32 au plus) tirés de la réserve, qui continue ensuite */
static void Tirer(uint8_t *out, size_t n, const char *quoi)
{
    Sha s;
    uint8_t d[32];
    Instant();
    s = alea;
    sha_ajout(&s, quoi, strlen(quoi));
    sha_fin(&s, d);
    memcpy(out, d, n);
    Brasser(quoi, strlen(quoi));
    effacer(d, sizeof d);
}

/* --- textes ------------------------------------------------------------------ */
static void Ajouter(unsigned char *s, const unsigned char *t)
{
    unsigned n = t[0];
    if (s[0] + n > 255) n = 255 - s[0];
    memcpy(s + 1 + s[0], t + 1, n);
    s[0] = (unsigned char)(s[0] + n);
}

/* message n de STR# 128, « * » remplacé par x */
static void Composer(unsigned char *out, short n, const unsigned char *x)
{
    Str255 s;
    short i;
    GetIndString(s, TEXTES, n);
    out[0] = 0;
    for (i = 1; i <= s[0]; i++) {
        if (s[i] == '*' && x) Ajouter(out, x);
        else if (out[0] < 255) out[++out[0]] = s[i];
    }
}

static void Montrer(const unsigned char *s, Boolean stop)
{
    ParamText(s, vide, vide, vide);
    InitCursor();
    if (stop) StopAlert(ALERTE, NULL); else NoteAlert(ALERTE, NULL);
}

static void Dire(short n, const unsigned char *x, Boolean stop)
{
    Str255 s;
    Composer(s, n, x);
    Montrer(s, stop);
}

static Boolean Reseau(OSErr e)          /* Open Transport, ou la sonde (codes MacTCP) */
{
    return (e <= -3150 && e >= -3299) || (e <= -23000 && e >= -23048);
}

static Boolean joint;                   /* la connexion d'essai a joint le serveur (d4) */

static void Erreur(OSErr e, const uint8_t ip[4])
{
    Str255 x, s, num;
    short n = e == E_REFUSE ? S_REFUSE : e == E_UAM ? S_CLAIR
            : (e == E_SERVEUR && joint) ? S_PING       /* TCP répond, AppleShare non : son ping */
            : (e == E_SERVEUR || Reseau(e)) ? S_SERVEUR : S_ERREUR;
    NumToString(e, num);
    if (n == S_SERVEUR || n == S_PING) ip_ecrire(ip, x); else memcpy(x, num, num[0] + 1u);
    Composer(s, n, x);
    if (n != S_ERREUR) { Composer(x, S_NUMERO, num); Ajouter(s, x); }   /* d2 : le numéro, pour comprendre */
    Montrer(s, true);
}

/* --- clé de ce Mac : 32 octets dans Préférences:Super alias clé --------------- */
static Boolean Cle(uint8_t cle[32], Boolean creer)
{
    FSSpec fs;
    Str255 nom;
    short v, ref;
    long d, n = 32, taille = 0;
    OSErr e;
    if (FindFolder(DISQUE_SYSTEME, kPreferencesFolderType, true, &v, &d)) return false;
    GetIndString(nom, TEXTES, S_CLE);
    e = FSMakeFSSpec(v, d, nom, &fs);
    if (e == fnfErr && creer) {                 /* première icône sur ce Mac : clé tirée au hasard */
        Tirer(cle, 32, "cle");
        if ((e = FSpCreate(&fs, 'UXky', 'UXky', smSystemScript)) == noErr) {
            if ((e = FSpOpenDF(&fs, fsRdWrPerm, &ref)) == noErr) {
                e = FSWrite(ref, &n, cle);
                FSClose(ref);
            }
            if (e || n != 32) FSpDelete(&fs);   /* pas de clé à moitié écrite */
        }
        if (e || n != 32) { effacer(cle, 32); return false; }
        FlushVol(NULL, fs.vRefNum);
        return true;
    }
    if (e || FSpOpenDF(&fs, fsRdPerm, &ref)) return false;
    GetEOF(ref, &taille);
    e = taille == 32 ? FSRead(ref, &n, cle) : eofErr;   /* jamais remplacée : les icônes faites en dépendent */
    FSClose(ref);
    return !e && n == 32;
}

/* --- la sonde (d3) ------------------------------------------------------------
 * Serveur éteint, adresse fausse : TCP renvoie sa demande une minute ou plus,
 * et AppleShare attend avec lui. D'abord donc une connexion d'essai au port
 * du serveur, par l'interface MacTCP (Open Transport la traduit), abandonnée
 * au bout de SONDE secondes ; un serveur allumé répond en quelques
 * millisecondes, et l'essai est aussitôt coupé.
 * Rend noErr pour « allez-y » : serveur joint, ou sonde impossible ici (pas
 * de pilote, mémoire) ; AppleShare tranche alors, comme en d2. */
enum { SONDE = 15, MARGE = 2 };         /* secondes ; 35 au plus voulues, lancement compris */
static TCPiopb ouvre;                   /* statiques : un appel en cours ne vise jamais la pile */
static char reception[8192];            /* exigé par TCPCreate ; rien n'y arrive */
#ifndef SA_SIM                          /* disposition de MacTCP.h, vérifiée à la compilation */
typedef char verif_tcp[sizeof(TCPiopb) == 102 && offsetof(TCPiopb, ioResult) == 16
    && offsetof(TCPiopb, ioCRefNum) == 24 && offsetof(TCPiopb, csCode) == 26
    && offsetof(TCPiopb, tcpStream) == 28 && offsetof(TCPiopb, csParam.create.rcvBuffLen) == 36
    && offsetof(TCPiopb, csParam.open.commandTimeoutValue) == 35
    && offsetof(TCPiopb, csParam.open.remoteHost) == 36
    && offsetof(TCPiopb, csParam.open.remotePort) == 40 ? 1 : -1];
#endif

static OSErr Attendre(unsigned long ticks)      /* rend l'état de l'ouverture : > 0, en cours */
{
    volatile OSErr *etat = &ouvre.ioResult;     /* écrit par le pilote, hors du programme */
    unsigned long t = TickCount();
    while (*etat > 0 && TickCount() - t < ticks) SystemTask();
    return *etat;
}

static OSErr Sonder(const Fiche *f)
{
    static const unsigned char ipp[] = { 4, '.', 'I', 'P', 'P' };
    TCPiopb pb;
    short ref;
    OSErr e;
    joint = false;
    if (OpenDriver(ipp, &ref)) return noErr;
    memset(&pb, 0, sizeof pb);
    pb.ioCRefNum = ref;
    pb.csCode = TCPCreate;
    pb.csParam.create.rcvBuff = reception;
    pb.csParam.create.rcvBuffLen = sizeof reception;
    if (PBControlSync((ParmBlkPtr)&pb)) return noErr;
    memset(&ouvre, 0, sizeof ouvre);
    ouvre.ioCRefNum = ref;
    ouvre.csCode = TCPActiveOpen;
    ouvre.tcpStream = pb.tcpStream;
    ouvre.csParam.open.ulpTimeoutValue = SONDE;
    ouvre.csParam.open.ulpTimeoutAction = 1;            /* 1 : abandonner (Technote NW 550) */
    ouvre.csParam.open.validityFlags = timeoutValue | timeoutAction;
    ouvre.csParam.open.commandTimeoutValue = SONDE;
    ouvre.csParam.open.remoteHost = (ip_addr)f->ip[0] << 24 | (ip_addr)f->ip[1] << 16
                                  | (ip_addr)f->ip[2] << 8 | f->ip[3];
    ouvre.csParam.open.remotePort = f->port;
    e = PBControlAsync((ParmBlkPtr)&ouvre);
    if (!e && (e = Attendre(60UL * (SONDE + MARGE))) > 0)
        e = commandTimeout;                 /* toujours rien : délai dépassé */
    joint = !e;
    pb.csCode = TCPRelease;                 /* coupe l'essai (TCPAbort compris) et rend le flux */
    PBControlSync((ParmBlkPtr)&pb);
    Attendre(60);                           /* l'ouverture abandonnée se termine */
    /* Personne au bout (délai, refus, destination morte) : on s'arrête là.
     * Mémoire, ou pilote qui refuse l'appel lui-même : AppleShare tranchera. */
    return e <= -23000 && e >= -23048 && e != insufficientResources ? e : noErr;
}

/* --- montage ----------------------------------------------------------------- */
static Boolean Connue(OSErr e)                  /* réponse claire : pas de second essai */
{
    return e == E_REFUSE || e == E_SERVEUR || e == E_UAM || e == E_DEJA || e == userCanceledErr || Reseau(e);
}

/* Sonde, puis sans dialogue d'abord (nos messages, clairs) ; avec dialogue
 * ensuite si AppleShare en a besoin. dialogue = 1 : directement avec (Choisir…). */
static OSErr Connecter(const Fiche *f, short *v, int dialogue)
{
    uint8_t o[AFPX_MAX];
    ParamBlockRec pb;
    CursHandle montre = GetCursor(watchCursor);
    OSErr e;
    if (montre) SetCursor(*montre);
    e = Sonder(f);                              /* d3 : personne au bout, réponse en 17 s au plus */
    if (!e) for (; dialogue < 2; dialogue++) {
        afpx(f, dialogue, o);
        memset(&pb, 0, sizeof pb);
        pb.ioParam.ioBuffer = (Ptr)o;
        e = PBVolumeMount(&pb);
        *v = pb.ioParam.ioVRefNum;
        if (!e || Connue(e)) break;
    }
    effacer(o, sizeof o);
    InitCursor();
    return e;
}

/* --- dialogue ---------------------------------------------------------------- */
static void Lire(DialogPtr d, short i, unsigned char *s)
{
    short t; Handle h; Rect r;
    GetDialogItem(d, i, &t, &h, &r);
    GetDialogItemText(h, s);
}

static void Mettre(DialogPtr d, short i, const unsigned char *s)
{
    short t; Handle h; Rect r;
    GetDialogItem(d, i, &t, &h, &r);
    SetDialogItemText(h, s);
}

static void Prendre(unsigned char *d, const unsigned char *s, unsigned max)
{
    d[0] = (unsigned char)(s[0] < max ? s[0] : max);
    memcpy(d + 1, s + 1, d[0]);
}

static Boolean Remplir(DialogPtr d, Fiche *f, Boolean volume)
{
    Str255 s;
    memset(f, 0, sizeof *f);
    Lire(d, iIP, s);
    if (ip_lire(s, f->ip, &f->port)) {
        Dire(S_IP, NULL, false);
        SelectDialogItemText(d, iIP, 0, 32767);
        return false;
    }
    Lire(d, iNom, s); Prendre(f->nom, s, 63);
    Prendre(f->mdp, mdp, 64);
    Lire(d, iVolume, s); Prendre(f->volume, s, 31);
    if (volume && !f->volume[0]) {
        Dire(S_VOLUME, NULL, false);
        SelectDialogItemText(d, iVolume, 0, 32767);
        return false;
    }
    return true;
}

static short Champ(DialogPtr d) { return ((DialogPeek)d)->editField + 1; }

/* Champ du mot de passe : le vrai texte va dans mdp, le champ reçoit « • ».
 * Le point d'insertion reste au bout, sauf tout sélectionné (remplacé). */
static Boolean Masquer(DialogPtr d, EventRecord *ev, unsigned char c)
{
    TEHandle te = ((DialogPeek)d)->textH;
    short n = (**te).teLength;
    Boolean tout = n > 0 && (**te).selStart == 0 && (**te).selEnd == n;
    if (c == 9) return false;                           /* Tab : champ suivant */
    if (c != 8 && (c < 32 || c == 127)) return true;    /* flèches, suppression avant : rien */
    if (tout) mdp[0] = 0; else TESetSelect(n, n, te);
    if (c == 8) { if (!tout && mdp[0]) mdp[0]--; return false; }
    if (mdp[0] >= 64) return true;                      /* 64 : limite de DHX */
    mdp[++mdp[0]] = c;
    ev->message = (ev->message & ~charCodeMask) | 0xA5; /* « • » en MacRoman */
    return false;
}

static pascal Boolean Filtre(DialogPtr d, EventRecord *ev, short *item)
{
    unsigned char c;
    Brasser(ev, sizeof *ev);
    Instant();
    *item = 0;                                          /* touche avalée : aucun élément */
    if (ev->what != keyDown && ev->what != autoKey) return false;
    c = (unsigned char)(ev->message & charCodeMask);
    if (c == 13 || c == 3) { *item = iCreer; return true; }
    if (c == 27 || ((ev->modifiers & cmdKey) && (c == '.' || c == 'q' || c == 'Q'))) { *item = iAnnuler; return true; }
    if (ev->modifiers & cmdKey) {                       /* pas de copier-coller du mot de passe */
        if (Champ(d) != iMdp) {
            if (c == 'x' || c == 'X') DialogCut(d);
            else if (c == 'c' || c == 'C') DialogCopy(d);
            else if (c == 'v' || c == 'V') DialogPaste(d);
        }
        return true;
    }
    return Champ(d) == iMdp && Masquer(d, ev, c);
}

/* Choisir… : volume vide, AppleShare se connecte et montre la liste du
 * serveur. Directement avec dialogue : sans, AppleShare ne peut pas montrer
 * sa liste, et d1 prenait sa réponse pour « serveur muet ». */
static void Choisir(DialogPtr d)
{
    Fiche f;
    HParamBlockRec pb;
    Str255 nom, t;
    short v;
    OSErr e;
    if (!Remplir(d, &f, false)) return;
    f.volume[0] = 0;
    e = Connecter(&f, &v, 1);           /* d2 : la liste d'AppleShare demande son dialogue */
    if (!e) {
        memset(&pb, 0, sizeof pb);
        pb.volumeParam.ioNamePtr = nom;
        pb.volumeParam.ioVRefNum = v;
        if (PBHGetVInfoSync(&pb) == noErr) {
            Mettre(d, iVolume, nom);
            Composer(t, S_CHOISI, nom);
            Mettre(d, iAide, t);
        }
    } else if (e != userCanceledErr) Erreur(e, f.ip);
    effacer(&f, sizeof f);
}

/* --- l'icône : copie de cette application + fiche + icône réseau ------------- */
static OSErr CopierCode(FSSpec *de, FSSpec *vers)    /* fourche de données (PEF) */
{
    enum { MORCEAU = 16384 };
    Ptr t = NewPtr(MORCEAU);
    short a, b;
    long n;
    OSErr e, w = noErr;
    if (!t) return memFullErr;
    e = FSpOpenDF(de, fsRdPerm, &a);
    if (!e) {
        e = FSpOpenDF(vers, fsRdWrPerm, &b);
        if (!e) {
            do {
                n = MORCEAU;
                e = FSRead(a, &n, t);
                if (n > 0) w = FSWrite(b, &n, t);
            } while (!e && !w);
            if (e == eofErr) e = noErr;
            if (w) e = w;
            FSClose(b);
        }
        FSClose(a);
    }
    DisposePtr(t);
    return e;
}

static OSErr CopierRessources(short de, short vers)
{
    short i, j, id, nt, nr;
    ResType t, t2;
    Str255 nom;
    Handle h;
    OSErr e = noErr;
    UseResFile(de);
    nt = Count1Types();                     /* comptés dans l'original, avant d'écrire la copie */
    for (i = 1; i <= nt && !e; i++) {
        UseResFile(de);
        Get1IndType(&t, i);
        nr = Count1Resources(t);
        for (j = 1; j <= nr && !e; j++) {
            UseResFile(de);
            h = Get1IndResource(t, j);
            if (!h) { e = ResError() ? ResError() : resNotFound; break; }
            GetResInfo(h, &id, &t2, nom);
            if (id == -16455 || t == 'UXsr') continue;  /* propres à chaque icône */
            if ((e = HandToHand(&h)) != noErr) break;
            UseResFile(vers);
            AddResource(h, t, id, nom);
            e = ResError();
        }
    }
    UseResFile(de);
    return e;
}

/* Nom libre sur le bureau : « Partage alias », « Partage alias 2 »... */
static OSErr Place(const unsigned char *vol, short v, long d, FSSpec *fs)
{
    Str255 suffixe, num, n, nom;
    static const unsigned char espace[2] = { 1, ' ' };
    short k;
    OSErr e;
    GetIndString(suffixe, TEXTES, S_SUFFIXE);
    for (k = 1; k < 100; k++) {
        num[0] = 0;
        if (k > 1) { NumToString(k, n); Ajouter(num, espace); Ajouter(num, n); }
        memcpy(nom, vol, vol[0] + 1u);
        if (nom[0] + suffixe[0] + num[0] > 31) nom[0] = (unsigned char)(31 - suffixe[0] - num[0]);
        Ajouter(nom, suffixe);
        Ajouter(nom, num);
        e = FSMakeFSSpec(v, d, nom, fs);
        if (e == fnfErr) return noErr;
        if (e) return e;
    }
    return dupFNErr;
}

/* Faite dans « Temporary Items » (invisible), puis rangée sur le bureau :
 * le Finder la voit d'un coup, avec son icône. */
static OSErr Poser(const unsigned char *vol, const uint8_t sceau[SCEAU], FSSpec *fs)
{
    ProcessSerialNumber psn = { 0, kCurrentProcess };
    ProcessInfoRec pi;
    FSSpec moi, tmp;
    FInfo fi;
    CMovePBRec pb;
    short v, tv, moiRes = appli, copie = -1;
    long d, td;
    Handle h;
    OSErr e;

    memset(&pi, 0, sizeof pi);
    pi.processInfoLength = sizeof pi;
    pi.processAppSpec = &moi;
    if ((e = GetProcessInformation(&psn, &pi)) != noErr) return e;
    if ((e = FindFolder(DISQUE_SYSTEME, kDesktopFolderType, true, &v, &d)) != noErr) return e;
    if ((e = FindFolder(DISQUE_SYSTEME, kTemporaryFolderType, true, &tv, &td)) != noErr) return e;
    if ((e = Place(vol, v, d, fs)) != noErr) return e;
    if (FSMakeFSSpec(tv, td, fs->name, &tmp) == noErr) FSpDelete(&tmp);
    FSpCreateResFile(&tmp, 'UXsa', 'APPL', smSystemScript);
    if ((e = ResError()) != noErr) return e;

    e = CopierCode(&moi, &tmp);
    if (!e) {
        copie = FSpOpenResFile(&tmp, fsRdWrPerm);
        e = copie == -1 ? ResError() : CopierRessources(moiRes, copie);
    }
    if (!e) {                                           /* la fiche */
        h = NewHandle(SCEAU);
        if (!h) e = memFullErr;
        else {
            memcpy(*h, sceau, SCEAU);
            UseResFile(copie);
            AddResource(h, 'UXsr', FICHE, vide);
            e = ResError();
        }
    }
    if (!e) {                                           /* l'icône réseau, icône personnalisée */
        UseResFile(moiRes);
        h = Get1Resource('icns', ICONE_COPIE);
        if (!h || HandToHand(&h)) e = resNotFound;
        else {
            UseResFile(copie);
            AddResource(h, 'icns', -16455, vide);
            e = ResError();
        }
    }
    if (copie != -1) {
        UpdateResFile(copie);
        if (!e) e = ResError();
        CloseResFile(copie);
    }
    UseResFile(moiRes);
    if (!e && (e = FSpGetFInfo(&tmp, &fi)) == noErr) {
        fi.fdFlags = (unsigned short)((fi.fdFlags | D_BNDL | D_ICONE) & ~D_PLACE);
        e = FSpSetFInfo(&tmp, &fi);
    }
    if (!e) {                                           /* sur le bureau */
        memset(&pb, 0, sizeof pb);
        pb.ioNamePtr = tmp.name;
        pb.ioVRefNum = tmp.vRefNum;
        pb.ioDirID = tmp.parID;
        pb.ioNewDirID = d;
        e = PBCatMoveSync(&pb);
    }
    if (e) FSpDelete(&tmp);
    FlushVol(NULL, v);
    return e;
}

static Boolean Creer(DialogPtr d)
{
    Fiche f;
    uint8_t cle[32], nonce[12], sceau[SCEAU];
    Str255 vol, n;
    FSSpec fs;
    OSErr e;
    if (!Remplir(d, &f, true)) return false;
    memcpy(vol, f.volume, f.volume[0] + 1u);
    if (!Cle(cle, true)) { effacer(&f, sizeof f); Dire(S_CLE_ECRITURE, NULL, true); return false; }
    Tirer(nonce, 12, "nonce");
    fiche_sceller(&f, cle, nonce, sceau);
    effacer(&f, sizeof f);
    effacer(cle, sizeof cle);
    e = Poser(vol, sceau, &fs);
    if (e) { NumToString(e, n); Dire(S_CREATION, n, true); return false; }
    Dire(S_CREE, fs.name, false);
    return true;
}

static void Createur(void)
{
    ModalFilterUPP filtre = NewModalFilterUPP(Filtre);
    DialogPtr d;
    short item;
    Semer();
    d = GetNewDialog(DLG, NULL, (WindowPtr)-1);
    if (!d) return;
    SetDialogDefaultItem(d, iCreer);
    SetDialogCancelItem(d, iAnnuler);
    SetDialogTracksCursor(d, true);
    SelectDialogItemText(d, iIP, 0, 32767);
    for (;;) {
        ModalDialog(filtre, &item);
        if (item == iAnnuler) break;
        if (item == iChoisir) Choisir(d);
        else if (item == iCreer && Creer(d)) break;
    }
    DisposeDialog(d);
    effacer(mdp, sizeof mdp);
}

/* --- double-clic sur une icône --------------------------------------------- */
static void Alias(Handle h)
{
    Fiche f;
    uint8_t cle[32];
    short v;
    int r;
    OSErr e;
    if (GetHandleSize(h) != SCEAU) { Dire(S_ABIME, NULL, true); return; }
    if (!Cle(cle, false)) { Dire(S_CLE_ABSENTE, NULL, true); return; }
    HLock(h);
    r = fiche_ouvrir((const uint8_t *)*h, cle, &f);
    HUnlock(h);
    effacer(cle, sizeof cle);
    if (r != OUVERT) { Dire(r == AUTRE_CLE ? S_AUTRE_MAC : S_ABIME, NULL, true); return; }
    e = Connecter(&f, &v, 0);
    if (e && e != E_DEJA && e != userCanceledErr) Erreur(e, f.ip);  /* déjà monté : rien à faire */
    effacer(&f, sizeof f);
}

int main(void)
{
    Handle fiche;
    long g;
    MaxApplZone();
    InitGraf(&qd.thePort);
    InitFonts();
    InitWindows();
    InitMenus();
    TEInit();
    InitDialogs(NULL);
    InitCursor();
    FlushEvents(everyEvent, 0);
    sha_debut(&alea);
    appli = CurResFile();
    if (Gestalt('bbox', &g) == noErr && (g & 1)) {      /* Classic : Mac OS X s'en charge */
        Dire(S_CLASSIC, NULL, true);
        return 0;
    }
    fiche = Get1Resource('UXsr', FICHE);
    if (fiche) Alias(fiche); else Createur();
    return 0;
}
