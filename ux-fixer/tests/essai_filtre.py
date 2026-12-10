#!/usr/bin/env python3
# Essai du relais 68k de jGNEFilter (ux-fixer/src/init.c, tableau RELAIS),
# exécuté tel quel par un 68040 émulé (Unicorn, moteur de QEMU) :
#  - le relais passe l'événement (A1) à notre filtre, ici remplacé par une
#    routine 68k qui fait comme Mixed Mode : elle lit le paramètre, abîme
#    D0-D2/A0-A1 et dépile le paramètre en revenant (convention Pascal) ;
#  - puis il rend tous les registres et passe la main au filtre précédent,
#    la pile exactement comme à l'entrée ; sans filtre précédent, il revient
#    à GetNextEvent.
# Usage : python3 -I ux-fixer/tests/essai_filtre.py
import os, re, struct, sys

try:
    from unicorn import Uc, UcError, UC_ARCH_M68K, UC_MODE_BIG_ENDIAN
    from unicorn import m68k_const as K
except ImportError:
    print('ÉCHEC : module unicorn absent (pip install unicorn)')
    sys.exit(1)

RACINE = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..')
src = open(os.path.join(RACINE, 'src', 'init.c'), encoding='utf-8').read()
corps = re.search(r'RELAIS\[18\] = \{(.*?)\};', src, re.S).group(1)
corps = re.sub(r'/\*.*?\*/', '', corps, flags=re.S)
mots = [int(x, 0) for x in re.findall(r'0x[0-9A-Fa-f]+|\b0\b', corps)]

echecs = 0
def verifier(ok, quoi):
    global echecs
    print('%s : %s' % ('ok' if ok else 'ÉCHEC', quoi))
    if not ok:
        echecs += 1

verifier(len(mots) == 18, 'RELAIS : 18 mots (14 de code, 2 adresses)')

RELAIS, FILTRE, NOTE, EVENEMENT, PRECEDENT, RETOUR, PILE = \
    0x1000, 0x2000, 0x3000, 0x6000, 0x4000, 0x5000, 0x8000
# « Mixed Mode + Filtre » : note le paramètre, abîme les registres libres,
# revient en dépilant le paramètre (rtd #4).
FAUX_FILTRE = bytes.fromhex('21EF00043000' '70FF' '72FF' '74FF' '2040' '2240' '4E740004')
REGS = {K.UC_M68K_REG_D0: 0x11111111, K.UC_M68K_REG_D1: 0x22222222,
        K.UC_M68K_REG_D2: 0x33333333, K.UC_M68K_REG_D3: 0x44444444,
        K.UC_M68K_REG_D7: 0x77777777, K.UC_M68K_REG_A0: 0x0000A0A0,
        K.UC_M68K_REG_A1: EVENEMENT, K.UC_M68K_REG_A2: 0x0000A2A2,
        K.UC_M68K_REG_A5: 0x0000A5A5, K.UC_M68K_REG_A6: 0x0000A6A6}

def essai(precedent):
    uc = Uc(UC_ARCH_M68K, UC_MODE_BIG_ENDIAN)
    uc.ctl_set_cpu_model(K.UC_CPU_M68K_M68040)
    uc.mem_map(0, 0x10000)
    m = list(mots)
    m[14:16] = [FILTRE >> 16, FILTRE & 0xFFFF]
    m[16:18] = [precedent >> 16, precedent & 0xFFFF]
    uc.mem_write(RELAIS, struct.pack('>18H', *m))
    uc.mem_write(FILTRE, FAUX_FILTRE)
    uc.mem_write(NOTE, b'\0\0\0\0')
    # pile d'entrée : le mot résultat de GetNextEvent, puis l'adresse de retour
    sp = PILE - 2
    uc.mem_write(sp, struct.pack('>H', 0x0100))
    sp -= 4
    uc.mem_write(sp, struct.pack('>I', RETOUR))
    for r, v in REGS.items():
        uc.reg_write(r, v)
    uc.reg_write(K.UC_M68K_REG_A7, sp)
    fin = precedent if precedent else RETOUR
    try:
        uc.emu_start(RELAIS, fin, count=100)
    except UcError as e:                     # code faux : le 68040 s'égare
        print('  (le 68040 s\'arrête : %s)' % e)
    pc = uc.reg_read(K.UC_M68K_REG_PC)
    a7 = uc.reg_read(K.UC_M68K_REG_A7)
    note = struct.unpack('>I', bytes(uc.mem_read(NOTE, 4)))[0]
    regs_ok = all(uc.reg_read(r) == v for r, v in REGS.items())
    resultat = struct.unpack('>H', bytes(uc.mem_read(PILE - 2, 2)))[0]
    return pc, a7, note, regs_ok, resultat, sp

pc, a7, note, regs_ok, res, sp = essai(PRECEDENT)
verifier(note == EVENEMENT, 'le filtre reçoit l\'événement (A1) en paramètre')
verifier(pc == PRECEDENT, 'puis la main passe au filtre précédent')
verifier(a7 == sp and regs_ok and res == 0x0100,
         'avec la pile et tous les registres comme à l\'entrée')
pc, a7, note, regs_ok, res, sp = essai(0)
verifier(note == EVENEMENT and pc == RETOUR and a7 == sp + 4 and regs_ok and res == 0x0100,
         'sans filtre précédent : retour à GetNextEvent, registres et résultat intacts')

print('relais 68k : %d échec(s)' % echecs if echecs else 'relais 68k : conforme (68040 émulé)')
sys.exit(1 if echecs else 0)
