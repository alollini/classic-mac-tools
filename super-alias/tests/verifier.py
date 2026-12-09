#!/usr/bin/env python3
# Vérifie l'archive publiée « downloads/Super alias dN.sit » :
#   - l'application est exactement ce que fait outils/faire_super_alias.py
#     (ressources), et son code est un fragment PowerPC qui n'appelle
#     qu'InterfaceLib, et seulement les fonctions prévues (une fonction de
#     CarbonLib ou de Mac OS 9.1 l'empêcherait de partir sur 9.0.4) ;
#   - dialogues lus comme le Dialog Manager, textes comme les enum du C ;
#   - icônes 32 bits bien formées (ICN# dans l'icns : Mac OS 9.0.4 l'exige).
#   python3 -I super-alias/tests/verifier.py <archive.sit> <dossier extrait par unar -k visible>
import os, re, struct, sys

ICI = os.path.dirname(os.path.abspath(__file__))
RACINE = os.path.join(ICI, '..', '..')
sys.path.insert(0, os.path.join(RACINE, 'super-alias', 'outils'))
sys.path.insert(0, os.path.join(RACINE, 'outils'))
import faire_super_alias as fsa, paquet_sit as ps
from kit_icones import derle_icns

echecs = 0
def verifier(ok, quoi):
    global echecs
    print('%s : %s' % ('ok' if ok else 'ÉCHEC', quoi))
    if not ok: echecs += 1

# InterfaceLib, présentes depuis System 7 / 7.5 ; PBVolumeMount avec fiche
# AFPX demande AppleShare 3.7 (Mac OS 8 et plus). OpenDriver, PBControl* et
# SystemTask : la sonde de d3 (pilote .IPP de MacTCP). Les dernières viennent de
# la bibliothèque C de Retro68.
PERMISES = set('''
    AddResource CloseResFile Count1Resources Count1Types CurResFile DialogCopy DialogCut
    DialogPaste DisposeDialog DisposePtr FSClose FSMakeFSSpec FSRead FSWrite FSpCreate
    FSpCreateResFile FSpDelete FSpGetFInfo FSpOpenDF FSpOpenResFile FSpSetFInfo FindFolder
    FlushEvents FlushVol FreeMem Gestalt Get1IndResource Get1IndType Get1Resource GetCursor
    GetDialogItem GetDialogItemText GetEOF GetHandleSize GetIndString GetMouse GetNewDialog
    GetProcessInformation GetResInfo HLock HUnlock HandToHand InitCursor InitDialogs InitFonts
    InitGraf InitMenus InitWindows MaxApplZone Microseconds ModalDialog NewHandle NewPtr
    NewRoutineDescriptor NoteAlert NumToString OpenDriver PBCatMoveSync PBControlAsync PBControlSync
    PBHGetVInfoSync PBVolumeMount SystemTask
    ParamText ResError SelectDialogItemText SetCursor SetDialogCancelItem SetDialogDefaultItem
    SetDialogItemText SetDialogTracksCursor StopAlert TEInit TESetSelect TickCount
    UpdateResFile UseResFile
    ExitToShell GetFPos SetFPos GetVRefNum
'''.split())

def fourche_appledouble(chemin):
    b = open(chemin, 'rb').read()
    n = struct.unpack('>H', b[24:26])[0]
    for k in range(n):
        eid, off, ln = struct.unpack('>III', b[26 + 12 * k:38 + 12 * k])
        if eid == 2: return b[off:off + ln]
    return b''

def lire_fourche(rf):
    """{(type, id): données}"""
    do, mo = struct.unpack('>II', rf[:8])
    carte = rf[mo:]
    tl = struct.unpack('>H', carte[24:26])[0]
    res = {}
    for k in range(struct.unpack('>H', carte[tl:tl + 2])[0] + 1):
        t, n1, ro = struct.unpack('>4sHH', carte[tl + 2 + 8 * k:tl + 10 + 8 * k])
        for j in range(n1 + 1):
            i, _, ad = struct.unpack('>hHI', carte[tl + ro + 12 * j:tl + ro + 12 * j + 8])
            off = ad & 0xFFFFFF
            ln = struct.unpack('>I', rf[do + off:do + off + 4])[0]
            res[(t, i)] = rf[do + off + 4:do + off + 4 + ln]
    return res

def pef_infos(pef):
    """(main défini, init défini, {bibliothèque: [symboles]})"""
    for i in range(struct.unpack('>H', pef[32:34])[0]):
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

def ditl_lu(d):
    """Éléments lus comme le Dialog Manager : texte complété à une longueur paire."""
    n, p, el = struct.unpack('>h', d[:2])[0] + 1, 2, []
    for _ in range(n):
        if p + 14 > len(d): return None
        rect, genre, ln = struct.unpack('>4h', d[p + 4:p + 12]), d[p + 12], d[p + 13]
        el.append((rect, genre & 0x7F, not genre & 0x80, d[p + 14:p + 14 + ln].decode('mac_roman')))
        p += 14 + ln + (ln & 1)
    return el if p == len(d) else None

def enum_compte(chemin, premier, dernier):
    s = open(chemin, encoding='utf-8').read()
    debut = s.index(premier)
    bloc = re.sub(r'/\*.*?\*/', '', s[debut:s.index('}', s.index(dernier, debut)) + 1], flags=re.S)
    noms = re.findall(r'\b([A-Za-z_]\w*)\s*(?:=\s*\d+\s*)?[,}]', bloc)
    return noms.index(dernier) + 1

def icns_elements(d):
    assert d[:4] == b'icns' and struct.unpack('>I', d[4:8])[0] == len(d)
    el, p = {}, 8
    while p < len(d):
        t, ln = d[p:p + 4], struct.unpack('>I', d[p + 4:p + 8])[0]
        el[t] = d[p + 8:p + ln]; p += ln
    return el

archive, extrait = sys.argv[1], sys.argv[2]
v = re.search(r'Super alias (d\d+)\.sit$', archive).group(1)
verifier(v == fsa.VERSION, 'nom de l\'archive = version de faire_super_alias.py (%s)' % v)
dossier = os.path.join(extrait, 'Super alias %s' % v)
code = open(os.path.join(dossier, 'Super alias'), 'rb').read()
rf = fourche_appledouble(os.path.join(dossier, 'Super alias.rsrc'))   # unar -k visible : AppleDouble
res = lire_fourche(rf)

verifier(rf == fsa.fourche(fsa.ressources()), 'fourche identique à ce que fait faire_super_alias.py')
verifier(code[:12] == b'Joy!peffpwpc', 'fourche de données : fragment PEF PowerPC')
main, init, libs = pef_infos(code)
verifier(main and not init, 'point d\'entrée main, pas de routine d\'initialisation CFM')
verifier(set(libs) == {'InterfaceLib'}, 'bibliothèques %s' % sorted(libs))
hors = sorted(set(sum(libs.values(), [])) - PERMISES)
verifier(not hors, 'fonctions importées toutes prévues%s' % ((' (hors liste : %s)' % hors) if hors else ''))

c = res[(b'cfrg', 0)]
membre = c[32:]
verifier(struct.unpack('>I', c[8:12])[0] == 1 and struct.unpack('>I', c[28:32])[0] == 1 and membre[:4] == b'pwpc'
         and membre[22:24] == b'\x01\x01' and membre[24:32] == bytes(8)
         and membre[43:43 + membre[42]] == b'Super alias' and struct.unpack('>H', membre[40:42])[0] == len(membre),
         'cfrg : un fragment PowerPC, application, toute la fourche de données')
verifier(struct.unpack('>HII', res[(b'SIZE', -1)]) == (0x5880, 384 * 1024, 256 * 1024), 'SIZE : 384 Ko, 256 Ko au moins')

verifier(ditl_lu(res[(b'DITL', 128)]) == list(fsa.DIALOGUE), 'DITL 128 lu comme le Dialog Manager')
verifier(ditl_lu(res[(b'DITL', 129)]) == list(fsa.ALERTE), 'DITL 129 (alertes) lu comme le Dialog Manager')
src = os.path.join(RACINE, 'super-alias', 'src', 'super_alias.c')
n_ditl = len(fsa.DIALOGUE)
verifier(n_ditl == enum_compte(src, 'iCreer', 'iAide'), 'DITL : %d éléments, comme l\'enum de super_alias.c' % n_ditl)
n_str = struct.unpack('>H', res[(b'STR#', 128)][:2])[0]
verifier(n_str == enum_compte(src, 'S_CLE', 'S_NUMERO'), 'STR# : %d textes, comme l\'enum de super_alias.c' % n_str)
verifier(all(t.count('*') <= 1 for t in fsa.TEXTES), 'au plus un « * » à remplacer par texte')
verifier(struct.unpack('>h', res[(b'DLOG', 128)][18:20])[0] == 128 and struct.unpack('>h', res[(b'ALRT', 129)][8:10])[0] == 129,
         'DLOG 128 -> DITL 128, ALRT 129 -> DITL 129')
verifier(res[(b'BNDL', 128)][:4] == b'UXsa' and res[(b'FREF', 128)][:4] == b'APPL' and (b'UXsa', 0) in res,
         'BNDL, FREF APPL et ressource propriétaire UXsa')

for ident, quoi in ((128, 'application (avec la clé)'), (129, 'icône créée')):
    el = icns_elements(res[(b'icns', ident)])
    ok = set(el) == {b'ICN#', b'il32', b'l8mk', b'ics#', b'is32', b's8mk'}
    ok = ok and len(el[b'ICN#']) == 256 and len(el[b'ics#']) == 64 and len(el[b'l8mk']) == 1024 and len(el[b's8mk']) == 256
    for t, n in ((b'il32', 1024), (b'is32', 256)):
        p = 0
        for _ in range(3):
            dec, lu = derle_icns(el[t][p:], n)
            ok = ok and len(dec) == n
            p += lu
        ok = ok and p == len(el[t])
    doux = sum(1 for a in el[b'l8mk'] if 0 < a < 255)
    verifier(ok and doux > 20, 'icns %d (%s) : ICN#, il32, l8mk, ics#, is32, s8mk ; %d pixels de bord adoucis' % (ident, quoi, doux))

nom_lm = 'Super alias %s - Lisez-moi.txt' % v
lm = open(os.path.join(dossier, nom_lm), 'rb').read()
verifier(lm == ps.texte_mac(os.path.join(RACINE, 'super-alias', 'doc', nom_lm)), 'Lisez-moi identique (MacRoman, CR)')
print('ÉCHEC' if echecs else 'tout est bon')
sys.exit(1 if echecs else 0)
