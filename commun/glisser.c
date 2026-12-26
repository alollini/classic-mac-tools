/* glisser.c - voir glisser.h */
#include <AppleEvents.h>
#include <CodeFragments.h>
#include <Drag.h>
#include <Gestalt.h>
#include <Script.h>
#include <string.h>
#include "glisser.h"
#include "image_mac.h"
#include "../plume/src/journal.h"
#include "../plume/src/texte.h"          /* L(français, anglais) */

static struct {                          /* dans l'ordre de NOMS */
    pascal OSErr   (*NewDrag)(DragReference *);
    pascal OSErr   (*DisposeDrag)(DragReference);
    pascal OSErr   (*AddDragItemFlavor)(DragReference, ItemReference, FlavorType, const void *, Size, FlavorFlags);
    pascal OSErr   (*SetDragSendProc)(DragReference, DragSendDataUPP, void *);
    pascal OSErr   (*SetDragItemBounds)(DragReference, ItemReference, const Rect *);
    pascal OSErr   (*TrackDrag)(DragReference, const EventRecord *, RgnHandle);
    pascal OSErr   (*GetDropLocation)(DragReference, AEDesc *);
    pascal OSErr   (*SetDragItemFlavorData)(DragReference, ItemReference, FlavorType, const void *, Size, UInt32);
    pascal Boolean (*WaitMouseMoved)(Point);
} D;
static const char *const NOMS[] = { "\pNewDrag", "\pDisposeDrag", "\pAddDragItemFlavor", "\pSetDragSendProc", "\pSetDragItemBounds",
    "\pTrackDrag", "\pGetDropLocation", "\pSetDragItemFlavorData", "\pWaitMouseMoved" };
static Boolean present;

void glisser_ouvrir(void)
{
    CFragConnectionID lien;
    Ptr adr;
    Str255 err;
    long g = 0;
    unsigned k;
    void **f = (void **)&D;
    if (Gestalt(gestaltDragMgrAttr, &g) || !(g & (1L << gestaltDragMgrPresent))) { journal("Drag Manager absent."); return; }
    if (GetSharedLibrary((ConstStr63Param)"\pDragLib", kPowerPCCFragArch, kReferenceCFrag, &lien, &adr, err) &&
        GetSharedLibrary((ConstStr63Param)"\pInterfaceLib", kPowerPCCFragArch, kReferenceCFrag, &lien, &adr, err)) { journal("DragLib introuvable."); return; }
    for (k = 0; k < sizeof NOMS / sizeof NOMS[0]; k++) {
        CFragSymbolClass c;
        if (FindSymbol(lien, (ConstStr255Param)NOMS[k], &adr, &c) || !adr) { journal_n("DragLib : fonction absente, numero", (long)k); return; }
        f[k] = (void *)adr;                      /* descripteur de fonction PowerPC : un pointeur de fonction */
    }
    present = true;
}

Boolean glisser_commence(const EventRecord *ev) { return present && D.WaitMouseMoved(ev->where); }

/* --- Le lâcher ------------------------------------------------------------------------- */

static const GlisserImage *quoi;         /* l'image tirée : une à la fois */
static FSSpec pose;                      /* son fichier, là où elle est tombée */
static int    fait;
static OSErr  refus;

/* Le Finder réclame le fichier promis : il est créé dans le dossier où l'image est
 * tombée. Déjà là, elle est écrite tout de suite avec son icône : le Finder ne voit
 * jamais qu'un fichier fini. À télécharger : le fichier vide d'abord. */
static OSErr poser(DragReference drag)
{
    AEDesc lieu, d;
    FSSpec dos;
    CInfoPBRec pb;
    OSErr e;
    int v;
    if ((e = D.GetDropLocation(drag, &lieu)) != noErr) return e;
    e = AECoerceDesc(&lieu, typeFSS, &d);
    AEDisposeDesc(&lieu);
    if (e) return e;
    memcpy(&dos, *d.dataHandle, sizeof dos);
    AEDisposeDesc(&d);
    memset(&pb, 0, sizeof pb);
    pb.dirInfo.ioNamePtr = dos.name; pb.dirInfo.ioVRefNum = dos.vRefNum; pb.dirInfo.ioDrDirID = dos.parID;
    if ((e = PBGetCatInfoSync(&pb)) != noErr) return e;
    if (!(pb.dirInfo.ioFlAttrib & ioDirMask)) return dirNFErr;
    v = image_disque(dos.vRefNum, quoi->octets, NULL);           /* rien n'est téléchargé pour rien */
    if (v) return v == 1 ? vLckdErr : dskFulErr;
    pose.vRefNum = dos.vRefNum; pose.parID = pb.dirInfo.ioDrDirID;
    if (quoi->ecrire) {
        if ((e = quoi->ecrire(&pose)) != noErr) return e;
        fait = GLISSER_ECRITE;
    } else {
        if ((e = image_nom(quoi->nom, quoi->ext, pose.vRefNum, pose.parID, &pose)) != noErr) return e;
        if ((e = FSpCreate(&pose, '8BIM', quoi->type, smSystemScript)) != noErr) return e;
        fait = GLISSER_ATTENDUE;
    }
    return noErr;
}

static pascal OSErr envoyer(FlavorType type, void *ref, ItemReference item, DragReference drag)
{
    (void)ref;
    if (type != 'fssP') return badDragFlavorErr;
    if (!fait && (refus = poser(drag)) != noErr) return refus;   /* l'image revient à sa place */
    return D.SetDragItemFlavorData(drag, item, type, &pose, sizeof pose, 0);
}

int glisser_image(const GlisserImage *g, const EventRecord *ev, const Rect *r, FSSpec *ou, OSErr *err)
{
    static DragSendDataUPP envoi;
    PromiseHFSFlavor pr;
    DragReference drag;
    RgnHandle a, b;
    Rect c = *r;
    OSErr e;
    *err = noErr;
    if (!present || D.NewDrag(&drag)) return GLISSER_RIEN;
    if (!envoi) envoi = NewDragSendDataUPP(envoyer);
    quoi = g; fait = GLISSER_RIEN; refus = noErr;
    memset(&pr, 0, sizeof pr);
    pr.fileType = g->type; pr.fileCreator = '8BIM'; pr.fdFlags = 0; pr.promisedFlavor = 'fssP';
    e = D.AddDragItemFlavor(drag, 1, flavorTypePromiseHFS, &pr, sizeof pr, flavorNotSaved);
    if (!e) e = D.AddDragItemFlavor(drag, 1, 'fssP', NULL, 0, 0);
    if (!e) e = D.SetDragSendProc(drag, envoi, NULL);
    if (!e) e = D.SetDragItemBounds(drag, 1, &c);
    a = NewRgn(); b = NewRgn();                                  /* le contour de l'image suit la souris */
    RectRgn(a, &c); InsetRect(&c, 1, 1); RectRgn(b, &c); DiffRgn(a, b, a);
    if (!e) e = D.TrackDrag(drag, ev, a);
    DisposeRgn(a); DisposeRgn(b); D.DisposeDrag(drag);
    quoi = NULL;
    if (fait) { *ou = pose; return fait; }
    if (!refus && e != userCanceledErr && e != dragNotAcceptedErr) refus = e;
    if (refus) journal_n("Glisser : erreur", refus);
    *err = refus;
    return GLISSER_RIEN;
}

const char *glisser_refus(OSErr e)
{
    return e == vLckdErr || e == wPrErr ? L("Ce disque est verrouillé (lecture seule) : l'image n'y est pas enregistrée.", "This disk is locked (read-only): the picture is not saved there.")
         : e == dskFulErr ? L("Pas assez de place sur ce disque : l'image n'y est pas enregistrée.", "Not enough room on this disk: the picture is not saved there.")
                          : L("L'image n'a pas pu être enregistrée à cet endroit.", "The picture could not be saved there.");
}
