#!/usr/bin/env python3
# Vérifie l'archive publiée « downloads/UX fixer dN.sit » :
#   - le tableau de bord est exactement ce que fait outils/faire_tdb.py avec
#     les deux fragments qu'il contient (ressources, attributs, Lisez-moi) ;
#   - INIT et cdev sont des codes accélérés PowerPC bien formés ;
#   - les fragments n'appellent qu'InterfaceLib, et seulement les fonctions
#     prévues (une fonction de CarbonLib ou de Mac OS 9.1 empêcherait le
#     démarrage sur 9.0.4) ;
#   - DITL et STR# ont autant d'éléments que les enum du code C.
#   python3 -I ux-fixer/tests/verifier.py <archive.sit> <dossier extrait par unar -k visible> [dossier]
# Avec un troisième argument, y range INIT.pef et cdev.pef, pour essai_init.py.
import os, re, struct, sys

ICI = os.path.dirname(os.path.abspath(__file__))
RACINE = os.path.join(ICI, '..', '..')
sys.path.insert(0, os.path.join(RACINE, 'ux-fixer', 'outils'))
sys.path.insert(0, os.path.join(RACINE, 'outils'))
import faire_tdb as tdb, paquet_sit as ps

echecs = 0
def verifier(ok, quoi):
    global echecs
    print('%s : %s' % ('ok' if ok else 'ÉCHEC', quoi))
    if not ok: echecs += 1

# Fonctions permises (InterfaceLib, Mac OS 8.5 à 9.2.2) ; NewGestaltValue
# demande 8.5, toutes les autres existent depuis 7.5 au moins.
PERMISES = set('''
    CallUniversalProc DetachResource DiffRgn DisposeRgn EmptyRgn Get1Resource
    NMInstall NewPtrSysClear DisposePtr GetScriptManagerVariable
    GetCurrentProcess GetGrayRgn GetKeys GetMouse GetPort GetProcessInformation
    GetToolTrapAddress GetWMgrPort GetZone Gestalt HLock LMGetWindowList MoveWindow FrontWindow
    FindWindow LocalToGlobal EqualRgn GetPenState SetPenState PenNormal GetCWMgrPort
    GetClip SetClip BlockMove NewPtrSys Button StackSpace GetFrontProcess NewGWorld DisposeGWorld GetGWorldPixMap LockPixels UnlockPixels OpenCPort CloseCPort ShieldCursor HideCursor ShowCursor CopyBits CopyRgn UnionRgn OffsetRgn ClipRect GetGDevice GetMainDevice ValidRgn EqualRgn Gestalt
    NewGestaltValue NewRgn NewRoutineDescriptor SectRgn SelectWindow SetPort
    SetToolTrapAddress SetZone StillDown SystemZone TickCount WaitNextEvent
    DialogCopy DialogCut DialogDelete DialogPaste GetDialogItem GetDialogItemText
    NumToString SetControlValue SetDialogItemText GetIndString
    FindFolder FSMakeFSSpec FSpCreate FSpOpenDF FSRead FSWrite FSClose SetEOF
    AECoerceDesc AECreateAppleEvent AECreateDesc AECreateList AEDisposeDesc AEPutParamDesc AEPutParamPtr AESend
    GetNextProcess SetFrontProcess WakeUpProcess VInstall FlushEvents GetOSEvent InitCursor
    CalcVis PaintOne SendBehind HiliteWindow HiliteControl GetWTitle RectRgn
    GetGWorld SetGWorld GetPixBaseAddr RGBBackColor RGBForeColor EraseRect MoveTo DrawString StringWidth
    TextFace TextFont TextMode TextSize
    AEInstallEventHandler GlobalToLocal InsetRect PtInRect
    FSpRename GetControlValue GetScriptManagerVariable PBGetCatInfoSync SetControlTitle
    AppendMenu DeleteMenu DisposeMenu GetScrap InsertMenu NewMenu PopUpMenuSelect
    TEFromScrap TEGetOffset TESetSelect TEToScrap ZeroScrap
    EqualRect EraseRgn FillCRect GetBackColor GetForeColor GetWVariant InvalRgn LoadResource SectRect
'''.split())

def fourche_appledouble(chemin):
    b = open(chemin, 'rb').read()
    n = struct.unpack('>H', b[24:26])[0]
    for k in range(n):
        eid, off, ln = struct.unpack('>III', b[26 + 12 * k:38 + 12 * k])
        if eid == 2: return b[off:off + ln]
    return b''

def lire_fourche(rf):
    """{(type, id): (attributs, données)}"""
    do, mo = struct.unpack('>II', rf[:8])
    carte = rf[mo:]
    tl, nl = struct.unpack('>HH', carte[24:28])
    nt = struct.unpack('>H', carte[tl:tl + 2])[0] + 1
    res = {}
    for k in range(nt):
        t, n1, ro = struct.unpack('>4sHH', carte[tl + 2 + 8 * k:tl + 10 + 8 * k])
        for j in range(n1 + 1):
            i, no, ad = struct.unpack('>hHI', carte[tl + ro + 12 * j:tl + ro + 12 * j + 8])
            off = ad & 0xFFFFFF
            ln = struct.unpack('>I', rf[do + off:do + off + 4])[0]
            res[(t, i)] = (ad >> 24, rf[do + off + 4:do + off + 4 + ln])
    return res

def pef_infos(pef):
    """(main défini, init défini, {bibliothèque: [symboles]})"""
    nsec = struct.unpack('>H', pef[32:34])[0]
    for i in range(nsec):
        h = pef[40 + i * 28:40 + (i + 1) * 28]
        if h[24] != 4: continue
        L = pef[struct.unpack('>I', h[20:24])[0]:]
        main_s, _, init_s = struct.unpack('>iii', L[:12])
        nlibs, nsyms = struct.unpack('>II', L[24:32])
        so = struct.unpack('>I', L[40:44])[0]
        base = 56 + nlibs * 24
        def chaine(o): return L[so + o:].split(b'\0')[0].decode('mac_roman')
        syms = [chaine(struct.unpack('>I', L[base + 4 * k:base + 4 * k + 4])[0] & 0xFFFFFF) for k in range(nsyms)]
        libs = {}
        for k in range(nlibs):
            e = L[56 + 24 * k:56 + 24 * (k + 1)]
            nimp, first = struct.unpack('>II', e[12:20])
            libs[chaine(struct.unpack('>I', e[:4])[0])] = syms[first:first + nimp]
        return main_s >= 0, init_s >= 0, libs
    return False, False, {}

def en_place(pef):
    """Comme CFM pour une ressource accélérée : données installées sur place
    (dans le bloc de la ressource), relocations appliquées. None si bon, sinon
    la raison. d2 aurait échoué ici : zéros des données non rangés."""
    n = struct.unpack('>H', pef[32:34])[0]
    tetes = [struct.unpack('>iIIIIIBBBB', pef[40 + 28 * i:68 + 28 * i]) for i in range(n)]
    genres = [h[6] for h in tetes]
    if sorted(genres) != [0, 1, 4]: return 'sections inattendues %s' % genres
    c, dn, ch = genres.index(0), genres.index(1), genres.index(4)
    hd = tetes[dn]
    if not hd[2] == hd[3] == hd[4]: return 'zéros des données non rangés (total %d, rangés %d)' % (hd[2], hd[4])
    if any(h[5] % 16 for h in tetes): return 'section pas à un multiple de 16 octets'
    d = bytearray(pef[hd[5]:hd[5] + hd[4]])
    L = pef[tetes[ch][5]:]
    main_s, main_o = struct.unpack('>iI', L[:8])
    nlibs, nsyms, nrel, reloff = struct.unpack('>IIII', L[24:40])
    sec, _, nb, prem = struct.unpack('>HHII', L[56 + 24 * nlibs + 4 * nsyms:68 + 24 * nlibs + 4 * nsyms])
    if nrel != 1 or sec != dn: return 'relocations ailleurs que dans les données'
    ins = struct.unpack('>%dH' % nb, L[reloff + prem:reloff + prem + 2 * nb])
    pos, k = 0, 0
    def ajouter(v):
        if not 0 <= pos <= len(d) - 4: raise ValueError('relocation hors des données (octet %d)' % pos)
        struct.pack_into('>I', d, pos, (struct.unpack_from('>I', d, pos)[0] + v) & 0xFFFFFFFF)
    try:
        while k < len(ins):                     # les seules que MakePEF écrit
            w = ins[k]
            if w >> 10 == 0x28:                 # SetPosition
                pos = (w & 0x3FF) << 16 | ins[k + 1]; k += 2
            elif w >> 10 == 0x29:               # LgByImport
                i = (w & 0x3FF) << 16 | ins[k + 1]; k += 2
                if i >= nsyms: return 'import %d inexistant' % i
                ajouter(0x30000000 + 16 * i); pos += 4
            elif w >> 9 in (0x20, 0x21):        # BySectC, BySectD
                for _ in range((w & 0x1FF) + 1):
                    ajouter(0x10000000 if w >> 9 == 0x20 else 0x20000000); pos += 4
                k += 1
            else: return 'relocation 0x%04X non prévue' % w
    except ValueError as e:
        return str(e)
    if main_s != dn or main_o + 8 > len(d): return 'point d\'entrée hors des données'
    tv, toc = struct.unpack_from('>II', d, main_o)
    if not 0x10000000 <= tv < 0x10000000 + tetes[c][2]: return 'point d\'entrée hors du code'
    if not 0x20000000 <= toc < 0x20000000 + hd[2]: return 'TOC hors des données'
    return None

def ditl_lu(d):
    """Éléments lus comme le Dialog Manager (Inside Macintosh) : texte complété
    à une longueur paire. None si la ressource ne se lit pas jusqu'au bout."""
    n, p, el = struct.unpack('>h', d[:2])[0] + 1, 2, []
    for _ in range(n):
        if p + 14 > len(d): return None
        rect, genre, ln = struct.unpack('>4h', d[p + 4:p + 12]), d[p + 12], d[p + 13]
        t = d[p + 14:p + 14 + ln]
        el.append((rect, genre & 0x7F, not genre & 0x80, t if genre & 0x7F == tdb.COMMANDE else t.decode('mac_roman')))
        p += 14 + ln + (ln & 1)
    return el if p == len(d) else None

def enum_compte(chemin, premier, dernier):
    s = open(chemin, encoding='utf-8').read()
    debut = s.index(premier)
    bloc = re.sub(r'/\*.*?\*/', '', s[debut:s.index('}', s.index(dernier, debut)) + 1], flags=re.S)
    noms = re.findall(r'\b([A-Za-z_]\w*)\s*(?:=\s*\d+\s*)?[,}]', bloc)
    return noms.index(dernier) + 1

archive, extrait = sys.argv[1], sys.argv[2]
v = re.search(r'UX fixer (d\d+)\.sit$', archive).group(1)
verifier(v == tdb.VERSION, 'nom de l\'archive = version de faire_tdb.py (%s)' % v)
dossier = os.path.join(extrait, 'UX fixer %s' % v)
rf = fourche_appledouble(os.path.join(dossier, 'UX fixer.rsrc'))   # unar -k visible : AppleDouble
res = lire_fourche(rf)

ok_rdes, ok68 = {}, {}
for (t, i, info, attrs) in ((b'INIT', tdb.ID_INIT, tdb.INFO_INIT, tdb.SYS_HEAP | tdb.LOCKED),
                            (b'cdev', tdb.ID, tdb.INFO_CDEV, tdb.LOCKED)):
    a, d = res.get((t, i), (0, b''))
    if len(sys.argv) > 3: open(os.path.join(sys.argv[3], t.decode() + '.bin'), 'wb').write(d)
    k = d.find(b'\xAA\xFE\x07')                       # d13 : le début en 68k (depart68k.c, essai_depart.py), puis le PowerPC
    verifier(k > 0 and k % 16 == 0, '%s : début en 68k, %d octets, un multiple de 16' % (t.decode(), k))
    ok68[t], d = d[:k], d[k:]
    tete = struct.unpack('>HBBIBBH', d[:12]) if len(d) > 32 else None
    rout = struct.unpack('>IBBHIII', d[12:32]) if len(d) > 32 else None
    verifier(tete == (0xAAFE, 7, 0, 0, 0, 0, 0) and rout == (info, 0, 1, 7, 32, 0, 0)
             and d[32:44] == b'Joy!peffpwpc',
             '%s %d : en-tête Mixed Mode (procInfo 0x%08X, PowerPC, à préparer) puis PEF' % (t.decode(), i, info))
    verifier(a & attrs == attrs, '%s %d : attributs 0x%02X' % (t.decode(), i, attrs))
    pef = d[32:]
    ok_rdes[t] = pef
    if len(sys.argv) > 3: open(os.path.join(sys.argv[3], t.decode() + '.pef'), 'wb').write(pef)
    raison = en_place(pef)
    verifier(raison is None, '%s : prêt à être préparé sur place par CFM (zéros rangés, relocations dans les données, entrée dans le code)%s'
             % (t.decode(), (' : ' + raison) if raison else ''))
    main, init, libs = pef_infos(pef)
    verifier(main and not init, '%s : point d\'entrée, pas de routine d\'initialisation CFM' % t.decode())
    verifier(set(libs) <= {'InterfaceLib'}, '%s : bibliothèques %s' % (t.decode(), sorted(libs)))
    hors = sorted(set(sum(libs.values(), [])) - PERMISES)
    verifier(not hors, '%s : fonctions importées toutes prévues%s' % (t.decode(), (' (hors liste : %s)' % hors) if hors else ''))

refait = tdb.fourche(tdb.ressources(ok_rdes.get(b'INIT', b''), ok_rdes.get(b'cdev', b''), ok68.get(b'INIT', b''), ok68.get(b'cdev', b'')))
verifier(refait == rf, 'fourche identique à ce que fait faire_tdb.py')

attendus = [(r, g, a, t) for r, g, a, t in tdb.ELEMENTS]
verifier(ditl_lu(res[(b'DITL', tdb.ID)][1]) == attendus,
         'DITL lu comme le Dialog Manager : chaque élément à sa place (d1 était décalé)')
n_ditl = struct.unpack('>h', res[(b'DITL', tdb.ID)][1][:2])[0] + 1
n_str = struct.unpack('>H', res[(b'STR#', tdb.ID)][1][:2])[0]
src = os.path.join(RACINE, 'ux-fixer', 'src')
verifier(n_ditl == enum_compte(os.path.join(src, 'panneau.c'), 'iPlein', 'iEntieres'),
         'DITL : %d éléments, comme l\'enum de panneau.c' % n_ditl)
verifier(n_str == enum_compte(os.path.join(src, 'ux_fixer.h'), 'S_FICHIER', 'S_CASES') + 10,
         'STR# : %d textes, comme l\'enum de ux_fixer.h (10 textes fixes, et celui du démarrage)' % n_str)
verifier(struct.unpack('>H', res[(b'STR#', tdb.ID + 1)][1][:2])[0] == n_str and all(sorted(re.findall(r'\^\d', a)) == sorted(re.findall(r'\^\d', b)) for a, b in zip(tdb.TEXTES, tdb.TEXTES_FR)),
         'STR# : autant de textes en français qu\'en anglais, avec les mêmes nombres dedans')
c, m = res[(b'CNTL', tdb.ID)][1], res[(b'MENU', tdb.ID)][1]
verifier(struct.unpack('>4h', c[:8]) == tdb.MENU_LANGUE and struct.unpack('>hhI', c[14:22]) == (tdb.ID, 1008, 0) and struct.unpack('>h', m[:2])[0] == tdb.ID and m[-1] == 0,
         'menu « Language » : la commande, son menu, sa place dans le DITL')

nom_lm = 'UX fixer %s - Read Me.txt' % v
lm = open(os.path.join(dossier, nom_lm), 'rb').read()
verifier(lm == ps.texte_ascii(os.path.join(RACINE, 'ux-fixer', 'doc', nom_lm)), 'Lisez-moi identique (ASCII, CR)')
print('ÉCHEC' if echecs else 'tout est bon')
sys.exit(1 if echecs else 0)
