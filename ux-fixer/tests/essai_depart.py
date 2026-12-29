#!/usr/bin/env python3
# essai_depart.py : le début en 68k des deux codes d'UX fixer (d13, src/depart68k.c), tels qu'ils sont livrés, sur un 68040 émulé (Unicorn).
#   - Power Mac, 8.5 ou plus : on arrive au PowerPC, pile et registres intacts, sans un seul appel à Mac OS que Gestalt ;
#   - 68k (Basilisk II, 8.1), ou Power Mac trop vieux, ou système sans Gestalt 'sysa' : jamais au PowerPC (c'est lui qui figeait Mac OS) ;
#     le code revient à l'appelant, pile et registres rendus, et n'a écrit que dans la pile et à la place des icônes de démarrage ;
#   - le tableau de bord appelé avec tous ses messages, comme sous 8.1 : il ne répond qu'au premier (initDev).
#     python3 -I ux-fixer/tests/essai_depart.py <INIT.bin> <cdev.bin>      (les ressources entières ; verifier.py les range)
import struct, sys
from unicorn import Uc, UcError, UC_ARCH_M68K, UC_MODE_BIG_ENDIAN, UC_HOOK_INTR, UC_HOOK_MEM_WRITE
from unicorn import m68k_const as K
CODE, DIALOGUE, TEXTE, RETOUR, PILE = 0x10000, 0x5000, 0x6000, 0x7F00, 0x9F000
D = [getattr(K, 'UC_M68K_REG_D%d' % i) for i in range(8)]; A = [getattr(K, 'UC_M68K_REG_A%d' % i) for i in range(8)]
TAILLE = {0xA86E: 4, 0xAA00: 4, 0xA86F: 4, 0xA87D: 4, 0xA827: 6, 0xA98D: 18, 0xA98E: 16, 0xA98F: 8}       # octets d'arguments, ôtés de la pile par Mac OS
echecs = 0
def verifier(ok, quoi):
    global echecs
    print('%s : %s' % ('ok' if ok else 'ÉCHEC', quoi)); echecs += not ok

def jouer(code, gestalt, arguments=b'', couleur=True, ecran=(540, 960)):
    """rend (où : 'ppc', 'retour' ou une faute ; appels ; pile finale moins pile d'entrée ; registres gardés ; écritures hors de la pile)"""
    uc = Uc(UC_ARCH_M68K, UC_MODE_BIG_ENDIAN); uc.ctl_set_cpu_model(K.UC_CPU_M68K_M68040); uc.mem_map(0, 0x100000)
    uc.mem_write(CODE, code); fin = CODE + code.index(b'\xAA\xFE\x07'); uc.mem_write(TEXTE, struct.pack('>I', TEXTE + 16) + bytes(12) + b'\x04Text')
    sp = PILE - len(arguments); uc.mem_write(sp, arguments); sp -= 4; uc.mem_write(sp, struct.pack('>I', RETOUR)); uc.mem_write(RETOUR, b'\x4E\x71\x4E\x71')
    gardes = {r: 0x11111111 * (i + 1) for i, r in enumerate(D[3:] + A[2:7])}
    for r, v in gardes.items(): uc.reg_write(r, v)
    uc.reg_write(A[7], sp); appels, ecrits, etat = [], [], {'ou': None}
    pop = lambda n: (lambda s: (uc.reg_write(A[7], s + n), bytes(uc.mem_read(s, n)))[1])(uc.reg_read(A[7]))
    def ecrit(u, acces, adr, n, v, x):
        if not PILE - 0x2000 <= adr < PILE: ecrits.append((adr, n))
    def piege(u, numero, x):
        pc = uc.reg_read(K.UC_M68K_REG_PC); t = struct.unpack('>H', uc.mem_read(pc, 2))[0]
        if pc == fin or pc == RETOUR or t >> 12 != 0xA: etat['ou'] = 'ppc' if pc == fin else 'instruction %04X à %X' % (t, pc - CODE); uc.emu_stop(); return
        uc.reg_write(K.UC_M68K_REG_PC, pc + 2)
        if t == 0xA1AD:                                        # _Gestalt
            q = struct.pack('>I', uc.reg_read(D[0])); v = gestalt.get(q); uc.reg_write(D[0], 0 if v is not None else 0xFFFFEA51); uc.reg_write(A[0], v or 0); return
        appels.append(t)
        if t in (0xA029, 0xA02A): uc.reg_write(D[0], 0)        # HLock, HUnlock
        elif t == 0xA81F: pop(6); uc.mem_write(uc.reg_read(A[7]), struct.pack('>I', TEXTE))          # Get1Resource
        elif t == 0xABC9:                                      # PlotIconID : l'icône, et où
            etat['icone'] = struct.unpack('>hhhI', pop(10)); r = etat['icone'][3]; etat['rect'] = struct.unpack('>4h', uc.mem_read(r, 8)); uc.mem_write(uc.reg_read(A[7]), b'\0\0')
        elif t == 0xA86E:                                      # InitGraf : 0(A5) = adresse de thePort ; screenBits.bounds est 116 octets avant
            g = struct.unpack('>I', pop(4))[0]; uc.mem_write(uc.reg_read(A[5]), struct.pack('>I', g)); uc.mem_write(g - 116, struct.pack('>4h', 0, 0, *ecran)); ecrits.append(('qd', g))
        elif t == 0xA98D:                                      # GetDialogItem
            r, h, ty, n, d = struct.unpack('>IIIhI', pop(18)); uc.mem_write(ty, b'\0\x88'); uc.mem_write(h, struct.pack('>I', 0x9000 + n)); etat.setdefault('lu', []).append(n)
        elif t == 0xA827: n, d = struct.unpack('>hI', pop(6)); etat.setdefault('caches', []).append(n)
        elif t == 0xA98F: s, h = struct.unpack('>II', pop(8)); etat['texte'] = (h - 0x9000, bytes(uc.mem_read(s + 1, 4)))
        elif t in TAILLE: pop(TAILLE[t])
        else: etat['ou'] = 'appel inconnu %04X' % t; uc.emu_stop(); return
        for r in D[:3] + A[:2]:                                # Mac OS les perd
            if t not in (0xA029, 0xA02A): uc.reg_write(r, 0xDEADBEEF)
    uc.hook_add(UC_HOOK_INTR, piege); uc.hook_add(UC_HOOK_MEM_WRITE, ecrit)
    try:
        pc = CODE
        for _ in range(400):                                   # chaque appel à Mac OS arrête l'émulation : on repart d'où il a laissé
            uc.emu_start(pc, RETOUR, count=5000); pc = uc.reg_read(K.UC_M68K_REG_PC)
            if etat['ou'] or pc == RETOUR: break
    except UcError as e: etat['ou'] = etat['ou'] or 'faute : %s' % e
    if not etat['ou'] and pc == RETOUR: etat['ou'] = 'retour'
    etat.update(appels=appels, pile=uc.reg_read(A[7]) - sp, gardes=all(uc.reg_read(r) == v for r, v in gardes.items()), ecrits=ecrits, icones=bytes(uc.mem_read(0x928, 8)))
    return etat

init, cdev = (open(f, 'rb').read() for f in sys.argv[1:3])
PPC, PPC81, M68, NU = {b'sysa': 2, b'sysv': 0x904}, {b'sysa': 2, b'sysv': 0x810}, {b'sysa': 1, b'sysv': 0x810, b'qd  ': 0x230, b'icon': 1}, {}
def arg(message, item=0): return struct.pack('>IIIhhhhI', DIALOGUE, 3, 0x7000, -4064, 5, item, message, 0xEEEEEEEE)
for nom, code, a in (('INIT', init, b''), ('cdev', cdev, arg(0))):
    for quoi, g in (('Mac OS 9.0.4', PPC), ('Mac OS 9.2.2', {b'sysa': 2, b'sysv': 0x922}), ('8.5, le plus vieux', {b'sysa': 2, b'sysv': 0x850})):
        e = jouer(code, g, a); verifier(e['ou'] == 'ppc' and e['pile'] == 0 and e['gardes'] and not e['appels'] and not e['ecrits'], '%s, Power Mac, %s : au PowerPC, rien de touché (%s)' % (nom, quoi, e['ou']))
for quoi, g in (('68k, 8.1 (Basilisk II)', M68), ('Power Mac, 8.1', {**PPC81, b'qd  ': 0x230, b'icon': 1}), ('68k sans couleurs', {b'sysa': 1, b'sysv': 0x755, b'icon': 1}), ('sans Gestalt', NU)):
    e = jouer(init, g); hors = [x for x in e['ecrits'] if x[0] != 'qd' and not (isinstance(x[0], int) and 0x928 <= x[0] < 0x930)]
    verifier(e['ou'] == 'retour' and e['pile'] == 4 and e['gardes'] and not hors, 'INIT, %s : revient, pile et registres rendus, rien d\'écrit ailleurs (%s, %s)' % (quoi, e['ou'], hors[:3]))
    if g: verifier(e.get('icone', (0,))[0] == -4048 and e['rect'] == (500, 8, 532, 40), 'INIT, %s : l\'icône barrée, en bas à gauche (%s)' % (quoi, e.get('rect')))
    else: verifier('icone' not in e and not e['ecrits'], 'INIT, %s : pas d\'icône, rien d\'autre' % quoi)
    v, hv = struct.unpack('>Hh', e['icones'][:4]), struct.unpack('>hH', e['icones'][4:])
    if g: verifier(v == (((500 << 1) ^ 0x1021), 500) and hv == (48, (48 << 1) ^ 0x1021), 'INIT, %s : la place de la suivante est laissée' % quoi)
    for m in range(-1, 15):
        e = jouer(cdev, g, arg(m))
        if e['ou'] != 'retour' or e['pile'] != 24 or not e['gardes'] or e['ecrits']: verifier(False, 'cdev, %s, message %d : %s' % (quoi, m, e))
        if m == 0:
            verifier(e['caches'] == [5 + i for i in range(1, 16) if i not in (12, 14)] and e['texte'] == (17, b'Text'), 'cdev, %s : cases cachées, le message à leur place' % quoi)
        elif e['appels']: verifier(False, 'cdev, %s, message %d : rien à faire, mais %s' % (quoi, m, e['appels']))
    verifier(True, 'cdev, %s : les 16 messages reviennent, pile et registres rendus' % quoi)
print('le début en 68k :', 'ÉCHEC' if echecs else 'tout est bon'); sys.exit(1 if echecs else 0)
