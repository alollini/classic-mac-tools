#!/usr/bin/env python3
# essai_inventaire.py : l'inventaire (inventaire.py) sur un Dossier Système inventé, le même sous cinq formes, sans rien d'Apple :
# dossier en AppleDouble, volume HFS (hfsutils), avec une table de partitions, dans un .zip, image « .smi » serrée par ADC, dossier .sparsebundle.
#   apt install hfsutils ; python3 -I outils/essai_inventaire.py
# Les vrais disques, eux, ont été lus le 29 déc. 2026 (HFS, HFS+, iso, Tiger) ; les 26 pièces communes au .sit et à l'iso, lues par unar
# d'un côté et par nous de l'autre, ont les mêmes empreintes.
import os, plistlib, struct, subprocess, sys, tempfile, zipfile
ici = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, ici)
import inventaire as inv, porte68k
fautes = 0
def voir(ok, quoi):
    global fautes; fautes += not ok; print('ok :' if ok else 'FAUTE :', quoi)
def vers(bcd, texte, langue=0): return struct.pack('>HBBH', bcd, 0x80, 0, langue) + bytes([len(texte)]) + texte.encode() + b'\x0fc Apple Computer'
def piece(lieu, nom, tc, bcd, plus=(), data=b'', langue=0):
    r = [(b'vers', 1, None, 0, vers(bcd, 'x', langue))] + list(plus); return lieu, nom, tc, data, porte68k.ecrire(r)
GROS = (b'gros', 1, None, 0, bytes(1100000))
PIECES = [piece('', 'System', b'zsysMACS', 0x0900, [GROS]), piece('', 'System Resources', b'zsyrMACS', 0x0904),
          piece('Extensions', 'DrawSprocketLib', b'shlbcfrg', 0x0172, data=b'code' * 30000), piece('Extensions', 'CarbonLib', b'INITcbon', 0x0125),
          piece('Extensions', 'OpenGLLibrary', b'shlbopgl', 0x0125), piece('Extensions', 'USB Support', b'exptusbd', 0x0120),
          piece('Control Panels', 'Memory', b'APPCmmry', 0x0811, [(b'nVIR', 1, None, 0, b'x' * 428)]), piece('Control Panels', 'Sound', b'APPCsoun', 0x0813)]
ATTENDU = {'DrawSprocketLib': 'bon', 'CarbonLib': 'plus vieux', 'OpenGLLibrary': 'plus récent', 'USB Support': 'inutile', 'Memory': 'VIRUS', 'Sound': 'bon'}
def juger(source):
    """{nom: état} et ce qui manque, d'après le tableau même"""
    s = subprocess.run([sys.executable, '-I', os.path.join(ici, 'inventaire.py'), source], capture_output=True, encoding='utf-8')
    if s.returncode: print(s.stderr); return {}, {}, ''
    etats = {n: l[:11].strip() for l in s.stdout.splitlines() for n in ATTENDU if l[12:44].strip() == n}
    return etats, {l[12:44].strip() for l in s.stdout.splitlines() if l.startswith('absent ')}, s.stdout
def macbin(p, t):
    f = os.path.join(t, 'p.bin'); lieu, nom, tc, d, r = p
    q = inv.Piece([nom.encode()], tc, 0, (len(d), len(r)), lambda g: r if g else d); open(f, 'wb').write(inv.macbinary(q)); return f
with tempfile.TemporaryDirectory() as t:
    dos = t + '/ad/System Folder'
    for lieu, nom, tc, d, r in PIECES:
        os.makedirs(os.path.join(dos, lieu), exist_ok=True); b = os.path.join(dos, lieu, nom); open(b, 'wb').write(d); e = 26 + 24
        open(os.path.join(dos, lieu, '._' + nom), 'wb').write(struct.pack('>II16xH', 0x51607, 0x20000, 2) + struct.pack('>6I', 9, e, 32, 2, e + 32, len(r)) + tc + bytes(24) + r)
    brut = t + '/vol.dsk'; open(brut, 'wb').write(bytes(8 << 20)); os.environ['HOME'] = t
    def h(*a): subprocess.run(a, check=True, stdout=subprocess.DEVNULL)
    h('hformat', '-l', 'Essai', brut); h('hmount', brut); h('hmkdir', ':System Folder'); h('hmkdir', ':System Folder:Extensions'); h('hmkdir', ':System Folder:Control Panels')
    for p in PIECES: h('hcopy', '-m', macbin(p, t), ':System Folder:' + (p[0] + ':' if p[0] else '') + p[1])
    h('humount'); vol = open(brut, 'rb').read()
    carte = b''.join(struct.pack('>2sHIII32s32s', b'PM', 0, 2, a, n, nom, genre).ljust(512, b'\0') for a, n, nom, genre in ((1, 63, b'Apple', b'Apple_partition_map'), (64, len(vol) // 512, b'Essai', b'Apple_HFS')))
    parts = t + '/partitions.iso'; open(parts, 'wb').write((b'ER' + bytes(510) + carte).ljust(64 * 512, b'\0') + vol)
    z = t + '/vol.dsk.zip'
    with zipfile.ZipFile(z, 'w', zipfile.ZIP_DEFLATED) as f: f.write(brut, 'vol.dsk')
    # une image d'Apple Disk Copy : un bloc sur deux brut, l'autre en ADC (une copie de soi pour les octets répétés), les vides non écrits
    def adc(b):
        r, i = bytearray(), 0
        while i < len(b):
            n = 1
            while i and n < 67 and i + n - 1 < len(b) and b[i + n - 1] == b[i - 1]: n += 1
            n -= 1
            if n >= 4: r += bytes([0x40 | n - 4, 0, 0]); i += n
            else: r += bytes([0x80, b[i]]); i += 1
        return bytes(r)
    x, blocs = bytearray(), []
    for k in range(0, len(vol), 65536):
        b = vol[k:k + 65536]
        if not any(b): blocs.append((k // 512 << 8, len(x), 0)); continue
        c, g = (b, 2) if k // 65536 % 2 else (adc(b), 0x83); blocs.append((k // 512 << 8 | g, len(x), len(c))); x += c
    blocs.append((len(vol) // 512 << 8 | 0xFF, 0, 0)); bcem = bytearray(128); struct.pack_into('>I', bcem, 68, len(vol) // 512); struct.pack_into('>I', bcem, 124, len(blocs))
    smi = t + '/essai.smi.bin'; os.rename(macbin(('', 'essai.smi', b'APPLoneb', bytes(x), porte68k.ecrire([(b'bcem', 128, None, 0, bytes(bcem) + b''.join(struct.pack('>3I', *b) for b in blocs))])), t), smi)
    sb = t + '/essai.sparsebundle'; os.makedirs(sb + '/bands'); plistlib.dump({'band-size': 1 << 20, 'size': len(vol) + (4 << 20)}, open(sb + '/Info.plist', 'wb'))
    for k in range(0, len(vol), 1 << 20):
        if any(vol[k:k + (1 << 20)]): open('%s/bands/%x' % (sb, k >> 20), 'wb').write(vol[k:k + (1 << 20)])
    tables = []
    for quoi, s in (('dossier en AppleDouble', t + '/ad'), ('volume HFS', brut), ('avec des partitions', parts), ('dans un .zip', z), ('image .smi en ADC', smi), ('.sparsebundle', sb)):
        etats, absents, texte = juger(s); voir(etats == ATTENDU and 'Mac OS 9.0.4' in texte, '%s : chaque pièce à sa place, 9.0.4 reconnu %s' % (quoi, '' if etats == ATTENDU else etats))
        voir('Color Picker' in absents and 'CFM-68K Runtime Enabler' not in absents and not absents & set(ATTENDU), '%s : ce qui manque, et rien d\'autre' % quoi)
        tables.append([l for l in texte.splitlines() if l[12:44].strip() in ATTENDU])
    voir(all(x == tables[0] for x in tables), 'les six tableaux sont les mêmes, empreintes comprises')
    sorti = t + '/sorti.bin'; r = subprocess.run([sys.executable, '-I', os.path.join(ici, 'inventaire.py'), '--sortir', 'System Folder:Extensions:DrawSprocketLib', brut, sorti]); q = PIECES[2]
    import paquet_sit
    voir(r.returncode == 0 and paquet_sit.lire_macbinary(sorti) == (q[3], q[4]), '--sortir : la pièce, ses deux fourches, à l\'octet')
    coupe = t + '/coupe.dsk'; open(coupe, 'wb').write(vol[:len(vol) // 3]); r = subprocess.run([sys.executable, '-I', os.path.join(ici, 'inventaire.py'), coupe], capture_output=True, encoding='utf-8')
    voir('Traceback' not in r.stderr, 'un disque coupé au tiers : dit, sans tomber (%s)' % (r.stderr.strip().splitlines() or [r.stdout.strip().splitlines()[-1]])[-1][:90])
    # --comparer (ORCHESTRE 014) : une référence saine, où CarbonLib et Memory sont bons, et un DrawSprocketLib de même version mais d'un autre code
    ref = t + '/REF'; os.makedirs(ref + '/sous'); avant = open(brut, 'rb').read()
    def volume(f, pieces):
        open(f, 'wb').write(bytes(8 << 20)); h('hformat', '-l', 'Ref', f); h('hmount', f); h('hmkdir', ':System Folder'); h('hmkdir', ':System Folder:Extensions'); h('hmkdir', ':System Folder:Control Panels')
        for p in pieces: h('hcopy', '-m', macbin(p, t), ':System Folder:' + (p[0] + ':' if p[0] else '') + p[1])
        h('humount')
    sains = [p for p in PIECES if p[1] not in ('CarbonLib', 'Memory', 'DrawSprocketLib', 'USB Support')] + [piece('Extensions', 'CarbonLib', b'INITcbon', 0x0160), piece('Control Panels', 'Memory', b'APPCmmry', 0x0811),
             piece('Extensions', 'DrawSprocketLib', b'shlbcfrg', 0x0172, data=b'CODE' * 30000), piece('Extensions', 'Color Picker', b'INITcpkr', 0x0221)]
    volume(ref + '/sous/Reference-9.0.4.dsk', sains); open(ref + '/casse.img', 'wb').write(b'rien')
    def comparer(*o): return subprocess.run([sys.executable, '-I', os.path.join(ici, 'inventaire.py'), '--comparer', brut, *o], capture_output=True, encoding='utf-8')
    r = comparer(ref); T = r.stdout; p = [T.find('\n%d. ' % k) for k in (1, 2, 3, 4)]; un, deux, trois, quatre = (T[x:y] for x, y in zip(p, p[1:] + [len(T)]))
    voir(r.returncode == 0 and 'Référence : Reference-9.0.4.dsk' in T and 'PASSÉ  casse.img' in T, '--comparer : la référence trouvée dans un sous-dossier, une image abîmée passée')
    voir('CarbonLib : 1.2.5' in deux and 'Reference-9.0.4.dsk : System Folder:Extensions:CarbonLib' in deux, '--comparer : plus vieux, et où prendre')
    voir('Memory' in deux and 'nVIR' in deux and 'Reference-9.0.4.dsk : System Folder:Control Panels:Memory' in deux, '--comparer : la pièce qui porte un virus, et où en prendre une saine')
    voir('DrawSprocketLib 1.7.2 : à prendre dans Reference-9.0.4.dsk' in trois and ' Sound :' not in T and ' Sound 8' not in T, '--comparer : même version, autre code ; une pièce saine n\'est pas citée')
    voir('MARQUE  nVIR' in quatre and 'OpenGLLibrary' not in T, '--comparer : le virus dit ; le plus récent n\'est pas à remplacer')
    os.remove(ref + '/sous/Reference-9.0.4.dsk'); voir('pas encore de disque' in comparer(ref).stdout, '--comparer : sans référence, la liste, et c\'est dit')
    voir(open(brut, 'rb').read() == avant, '--comparer : le disque n\'a pas changé d\'un octet'); voir(comparer(t + '/absent').returncode != 0, '--comparer : pas de dossier, c\'est dit')
print(fautes, 'fautes'); sys.exit(fautes > 0)
