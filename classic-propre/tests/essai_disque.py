# -*- coding: utf-8 -*-
# essai_disque.py : Classic propre en entier, sous le vrai Python 2, sur un faux Tiger : un dossier système en vrais fichiers, leurs
# fourches de ressources rangées par numéro de fichier dans /fourches, un faux Classic (ps, open, kill) qui démarre en 5 secondes ou
# reste bloqué si l'extension désignée est là, et une horloge qui avance toute seule. Lancé par essai.sh ; liste des noms : inventée.
import __builtin__, os, shutil, struct, sys, unicodedata
import MacOS, time

SYS, OUVRIR, fautes = '/System Folder/', open, []
horloge, classic, bloque, reponses, sortie = [1000.0], [None], [None], [], []

def fourche(p): return '/fourches/%d' % os.stat(p).st_ino
def ouvrir(p, mode='r'):
    if p.endswith('/rsrc'):
        try: return OUVRIR(fourche(p[:-5]), mode)
        except OSError, e: raise IOError(str(e))
    return OUVRIR(p, mode)
def dormir(s): horloge[0] += s
def coince(): return bloque[0] and os.path.exists(SYS + 'Extensions/' + bloque[0])
class Lignes(list):
    def read(self): return ''.join(self)
def popen(c):
    if 'osascript' in c: return Lignes([SYS + '\n'])
    if classic[0] is None: return Lignes()
    age = horloge[0] - classic[0]
    l = ['  42 0:%05.2f /System/x/Classic Startup.app/Contents/Resources/TruBlueEnvironment\n' % (coince() and min(age, 3) or age)]
    if coince() or age < 5: l.append('  41 0:00.10 /System/x/Classic Startup.app/Contents/MacOS/Classic Startup\n')
    return Lignes(l)
def system(c):
    if c.startswith('open '): classic[0] = horloge[0]
    elif 'to quit' in c or c.startswith('kill'): classic[0] = None
    else: raise SystemError(c)
    return 0

def vers(v):
    d = struct.pack('>LBBBBh', 7 + 2 * len(v) + 2 - 1, 0, 0x10, 0x80, 0, 0) + chr(len(v)) + v + chr(len(v)) + v
    m = '\0' * 24 + struct.pack('>hhh4shhhhLL', 28, 50, 0, 'vers', 0, 10, 1, -1, 0, 0)
    return struct.pack('>LLLL', 256, 256 + len(d), len(d), len(m)) + '\0' * 240 + d + m
def poser(ou, nom, v, tc='INITxxxx'):
    p = SYS + ou + '/' + unicodedata.normalize('NFD', nom.decode('utf-8')).encode('utf-8')
    OUVRIR(p, 'w').close(); OUVRIR(fourche(p), 'wb').write(vers(v)); MacOS.types[os.stat(p).st_ino] = (tc[4:], tc[:4])
def arbre():
    return dict([(os.path.join(d, f), 1) for d, _, fs in os.walk(SYS) for f in fs if 'Preferences' not in d])
def disque(*en_plus):
    for d in (SYS, '/fourches', '/Volumes'):
        os.path.isdir(d) and shutil.rmtree(d)
    for d in ('Extensions', 'Control Panels', 'Startup Items', 'Preferences'): os.makedirs(SYS + d)
    os.makedirs('/fourches'); os.makedirs('/Volumes/Unix/debug')
    E, C = 'Extensions', 'Control Panels'
    for x in ((E, 'LaserWriter 8', '8.7.3', 'PRERvgrd'), (E, 'PrintingLib', '8.7.3', 'shlbvgrd'), (E, 'OpenGLLibrary', '1.2.5', 'shlbopgl'),
              (E, 'QuickDraw™ 3D RAVE', '1.8.1', 'shlbQD3D'), (E, 'QuickTime™', '6.0.3'), (E, 'QuickTime™ PowerPlug', '6.0.3'),
              (C, 'Extensions Manager', '4.0.8', 'APPC8INI'), (C, 'Internet', '1.0.4', 'APPCparv'), (E, 'OpenGLMemory', '1.2.4'),
              (E, 'OpenGLUtility', '1.2.4'), (C, 'Sound', '8.5.6'), (E, 'QuickTime FireWire DV Enabler', '2.3', 'ndrvdvfw'),
              (E, 'QuickTime FireWire DV Support', '2.3', 'INITdvfw'), (E, 'USBAppleMonitorModule', '2.1'), (E, 'Une extension', '1.0'),
              (E, 'Speech Manager', '2.0'), (E, 'Économies d’énergie', '1.0'), (E, 'Theater Mode', '2.0.3')) + en_plus: poser(*x)

def lancer(*r):
    classic[0], reponses[:], sortie[:] = None, r, []
    class Ecran:
        def write(self, s): sortie.append(s)
        def flush(self): pass
    class Clavier:
        def readline(self): return reponses.pop(0) + '\n'
    garde = sys.stdout, sys.stdin, sys.argv
    sys.stdout, sys.stdin, sys.argv = Ecran(), Clavier(), ['Classic propre.command']
    try:
        try: execfile('Classic propre.command', {'__name__': '__main__'})
        except SystemExit, e: sortie.append(str(e))
    finally: sys.stdout, sys.stdin, sys.argv = garde
    return ''.join(sortie)
def voir(quoi, vrai):
    if not vrai: fautes.append(quoi); print '  FAUTE : ' + quoi
def ligne(t, nom): return ([l for l in t.split('\n') if ' %s ' % nom in l + ' ' and l.startswith('  ')] + [''])[0]

__builtin__.open, os.popen, os.system, time.sleep, time.time = ouvrir, popen, system, dormir, lambda: horloge[0]
DSP = ('Extensions', 'DrawSprocketLib', '1.7.7', 'shlbDSpr')

print '1. un disque sain : tout revient à sa place, trois inutiles et un quatrième au nom accentué sont dits, aucune version n\'est montrée du doigt'
disque(DSP); avant = arbre(); t = lancer(''); print t
voir('le dossier a changé', arbre() == avant)
voir('une version de référence', 'référence' not in t and 'trop ancien' not in t)
for n in 'QuickTime FireWire DV Enabler', 'QuickTime FireWire DV Support', 'USBAppleMonitorModule': voir(n, ligne(t, n).startswith('  inutile'))
voir('nom accentué', 'met un vrai Mac en veille' in t); voir('au choix', ligne(t, 'Speech Manager').startswith('  au choix'))
voir('ce qu\'il ne fait pas', 'Ce que ce programme ne fait pas' in t and 'System Folder Cleaner' in t and t.count('démarre bien') == 2)
voir('le compte rendu', len(os.listdir('/Volumes/Unix/debug')) == 1)

print '2. une extension arrête Classic ; puis une inutile : elle seule est mise de côté, et R remet tout'
for n in 'Theater Mode', 'USBAppleMonitorModule':
    disque(DSP); avant = arbre(); bloque[0] = n; t = lancer('')
    voir(n + ' pas trouvée', '-> %s arrête Classic' % n in t)
    apres = avant.copy(); del apres[SYS + 'Extensions/' + n]; apres[SYS + 'Extensions (Disabled)/' + n] = 1
    voir(n + ' : le reste a bougé', arbre() == apres)
    voir('R', 'Tout est remis' in lancer('r') and arbre() == avant)
bloque[0] = None

print '3. DrawSprocket 1.1, laissé par un vieux jeu : dit ; PrintingLib absente : demandée à Tiger ; une extension sans ressources : de côté'
disque(('Extensions', 'DrawSprocketLib', '1.1', 'shlbDSpr'), ('Extensions', 'Videe', '1.0'))
os.remove(SYS + 'Extensions/PrintingLib'); OUVRIR(fourche(SYS + 'Extensions/Videe'), 'w').close()
t = lancer('')
voir('trop ancien', 'il faut 1.7 au moins' in ligne(t, 'DrawSprocketLib')); voir('ajouté', ligne(t, 'PrintingLib').startswith('  ajouté'))
voir('abîmé', ligne(t, 'Videe').startswith('  ABÎMÉ') and os.path.exists(SYS + 'Extensions (Disabled)/Videe'))

print '4. la même réponse que le C du nettoyeur, nom par nom'
g = {}; s = OUVRIR('Classic propre.command').read(); exec s[:s.index('def say(')] + s[s.index('def useless('):s.index('def placeholder(')] in g
class Faux:
    Error = MacOS.Error
    def GetCreatorAndType(self, p): return p[4:], p[:4]
g['MacOS'], n = Faux(), 0
for l in OUVRIR('/noms/attendu').read().split('\n')[:-1]:
    nom, tc, attendu = l.split('\t'); r = g['useless'](tc, nom); n += 1
    voir('%s %s : %s, le C dit %s' % (nom, tc, r, attendu), (r and r[1] or '-') == attendu)
print '  %d noms' % n
print fautes and '%d FAUTES' % len(fautes) or 'Classic propre, disque : tout est bon'
sys.exit(fautes and 1 or 0)
