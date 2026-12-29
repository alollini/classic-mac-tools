#!/usr/bin/python
# -*- coding: utf-8 -*-
# SPDX-License-Identifier: GPL-2.0-or-later
# Né dans Ptolemy-Ports (commit abfe250) ; domicile : classic-mac-tools, classic-propre/. Le dossier OpenGL qu'il cherche à côté de
# lui a OpenGLMemory et OpenGLUtility 1.2.4 de votre propre Mac OS 9 : jamais dans un dépôt.
# Classic propre, pour Tiger : les premiers secours de Classic. Dans son dossier système (System Folder) :
#   1. met de côté ce qui est abîmé (dossiers "(Disabled)", comme Extensions Manager ; rien n'est effacé) ;
#   2. ajoute ce qui manque à l'impression et à la 3D : la mise à jour de Classic (Update) écrit les fichiers d'Apple ;
#   3. démarre Classic ; si un composant l'arrête, le trouve et le met de côté.
# Il ne range pas : l'inutile est dit et reste à sa place ; le mettre de côté, c'est System Folder Cleaner (même liste).
# Relancé, il propose de tout remettre comme avant.
import MacOS, os, re, struct, sys, time, unicodedata

LAUNCHER = '/System/Library/CoreServices/Classic Startup.app'
TIGER = LAUNCHER + '/Contents/Resources/UniversalForks/' # ses fichiers pour Mac OS 9, sans leurs textes
E, C, S = 'Extensions', 'Control Panels', 'Startup Items'
OFF = ' (Disabled)'

BASE = ( # mis ou demandé par Classic lui-même
    'Apple Guide', 'AppleScript', 'CarbonLib', 'Classic RAVE', 'InputSprocket Classic', 'Network Setup Extension', 'Open Transport',
    'Open Transport ASLM Modules', 'Shared Library Manager PPC', 'Shared Library Manager', 'Text Encoding Converter',
    'Internet Config Extension', 'Appearance', 'General Controls', 'Internet', 'Keyboard')
USEFUL = ( # menus contextuels, images, sons, films
    'Contextual Menu Extension', 'QuickTime™', 'QuickTime™ PowerPlug', 'QuickTime™ Musical Instruments', 'QuickTime™ Settings',
    # 3D et jeux
    'QuickDraw™ 3D RAVE', 'OpenGLLibrary', 'OpenGLMemory', 'OpenGLUtility', 'DrawSprocketLib', 'InputSprocket Extension',
    # impression, tableaux de bord
    'LaserWriter 8', 'PrintingLib', 'Acrobat™ PDFWriter', 'File Exchange', 'Extensions Manager', 'Sound', 'Text', 'Numbers', 'Date & Time')
ALSO = (r'QuickDraw™ 3D|QuickTime|SoundSprocket|NetSprocket|ColorSync|Color Picker|Default Calibrator|SOMobjects|MRJ|'
        r'Print|Desktop Print|Global Guide')
# Une version ne se dit que si elle casse quelque chose : plus vieux que Mac OS 9.0, laissé par un ancien jeu (cleaner.c, least)
OLD = {'QuickDraw™ 3D RAVE': '1.6', 'DrawSprocketLib': '1.7', 'InputSprocket Extension': '1.7'}
# >>> nettoyeur/known.h, recopié par outils/liste_classic.py : ne rien changer ici
# la lettre simple de chaque lettre MacRoman, de 80 à FF (point : elle ne compte pas)
SIMPLE = 'aacenouaaaaaaceeeeiiiinooooouuuu..............eo.......................... aaooo--""\'\'..yy...........aeaeeiiiioo.ouuu...........'
KNOWN = ( # au choix ; nom entier ; type et créateur ; débuts de noms ; pourquoi
    (0, 0, '    NVDA', '', 'pilote une carte graphique'),
    (0, 0, 'shlbtnsl', '', 'pilote une carte graphique'),
    (0, 0, '    ATIM', '', 'pilote une carte graphique'),
    (0, 0, '', 'ati |accelerateur 3d|accelerateur graphique|accelerateur video|'
        'gestionnaire de ressources ati|gestionnaire mpp ati|mise a jour gestionnaires ati|'
        'openglrendererati|nvidia|3dfx|voodoo|apple qd3d hw|graphics accelerator', 'pilote une carte graphique'),
    (0, 0, '    usbd', '', 'USB et FireWire : il n\'y en a pas ici'),
    (0, 0, '    dvfw', '', 'USB et FireWire : il n\'y en a pas ici'),
    (0, 0, '    fw  ', '', 'USB et FireWire : il n\'y en a pas ici'),
    (0, 0, '', 'usb |usbapple|modulemoniteurappleusb|localiseur de logiciels usb|serialshimlib|'
        'hid library|enetshimlib|firewire|activateur firewire|gestion firewire|'
        'quicktime firewire', 'USB et FireWire : il n\'y en a pas ici'),
    (0, 0, '', 'apple enet|airport|apple airport', 'pilote la prise réseau d\'un vrai Mac'),
    (0, 0, '', 'tokentalk|token ring|mactcp token|a/rose', 'pilote la prise réseau d\'un vrai Mac'),
    (0, 0, '    ircp', '', 'modem, infrarouge : il n\'y en a pas ici'),
    (0, 1, '', 'modem|remote access|infrared|infrarouge', 'modem, infrarouge : il n\'y en a pas ici'),
    (0, 0, '', 'modem interne|internal v.90|internal 56k|imac modem|pc card modem|'
        'powerbook g3 modem|dialassist|remote only|remote seul|opentpt modem|opentpt remote|'
        'irda|irlan|irtalk|apple ir |stfinit|stf |global village|geoport|express modem|'
        'apple telecom', 'modem, infrarouge : il n\'y en a pas ici'),
    (0, 0, 'INITpsap', '', 'pilote un vrai lecteur de CD ou de DVD'),
    (0, 0, '', 'apple cd/dvd|gestionnaire cd/dvd|dvd |iomega|gestionnaire iomega', 'pilote un vrai lecteur de CD ou de DVD'),
    (0, 0, 'INITaaud', '', 'pilote la puce de son d\'un vrai Mac'),
    (0, 0, '    wnkl', '', 'met un vrai Mac en veille'),
    (0, 0, '', 'energy saver|economies d\'energie', 'met un vrai Mac en veille'),
    (0, 0, '', 'trackpad|powerbook|pc card|password security|autoremounter|button disabler', 'pour les PowerBook'),
    (0, 0, 'appetims', '', 'règle l\'horloge : celle de l\'ordinateur sert'),
    (0, 0, '', 'time synchronizer|synchronisation d\'horloge', 'règle l\'horloge : celle de l\'ordinateur sert'),
    (0, 0, 'INITpbc2', '', 'partage une vieille imprimante branchée au Mac'),
    (0, 0, '', 'printer share|partage d\'imprimantes', 'partage une vieille imprimante branchée au Mac'),
    (0, 0, '', 'software update|mise a jour de logiciels|horaire mise a jour|moteur mise a jour', 'interroge Apple, qui ne répond plus'),
    (1, 0, '', 'fbc index|find by content|indexation automatique|recherche par contenu', 'indexe les disques pour Sherlock : à vous de voir'),
    (1, 0, '', 'speech|macintalk|speakable', 'voix : à vous de voir'),
    (1, 0, '', 'location manager|reglages de mobilite|extension reglages de mobilite', 'changements de lieu : à vous de voir'),
    (1, 0, '', 'multi-user|multiple users|utilisateurs multiples|demarrage multi', 'plusieurs utilisateurs : à vous de voir'),
    (0, 1, '', 'openglengine|openglrenderer', 'OpenGL : ici, c\'est celui de Tiger'),
    (0, 0, '', 'appleshare|file sharing|extension partage de fichiers|biblio. partage|'
        'partage de fichiers|appletalk|tcp|memory|memoire|startup disk|demarrage|monitors|'
        'moniteurs|sound manager|gestionnaire audio|mouse|souris', 'Tiger s\'en charge'),
)
# <<<
APPLE = { # un fichier vide, de version 0.1, que la mise à jour de Classic remplace par celui de Tiger, neuf
    'LaserWriter 8': (E, 'PRER', 'vgrd'), 'PrintingLib': (E, 'shlb', 'vgrd'), 'OpenGLLibrary': (E, 'shlb', 'opgl'),
    'QuickDraw™ 3D RAVE': (E, 'shlb', 'QD3D'), 'QuickTime™': (E, 'INIT', '\x8cnd6'),
    'QuickTime™ PowerPlug': (E, 'INIT', '\x8cnd8'), 'Extensions Manager': (C, 'APPC', '8INI'), 'Internet': (C, 'APPC', 'parv')}


def say(s=''):
    print s
    report.append(s)


def row(what, name, version, why=''):
    say(('  %s%s %-6s %s' % (what + ' ' * (12 - len(what.decode('utf-8'))),
                             name + ' ' * (32 - len(name.decode('utf-8'))), version, why)).rstrip())


def ask(s):
    sys.stdout.write(s)
    sys.stdout.flush()
    return sys.stdin.readline().strip().lower()


# --- les fichiers de Mac OS 9 -------------------------------------------------------------------------------------------

def resources(path):
    try:
        return open(path + '/rsrc', 'rb').read()
    except IOError:
        return ''


def broken(path, name): # sans ressources, ou sans tous ses textes : perdus dans une copie
    return not os.path.isdir(path) and len(resources(path)) <= len(resources(TIGER + name))


def version(path): # le texte court de la ressource 'vers' 1
    r = resources(path)
    if len(r) < 46:
        return ''
    data, m = struct.unpack('>LL', r[:8])
    types = m + struct.unpack('>H', r[m + 24:m + 26])[0]
    for i in range(struct.unpack('>H', r[types:types + 2])[0] + 1):
        kind, n, first = struct.unpack('>4sHH', r[types + 2 + 8 * i:types + 10 + 8 * i])
        for at in range(types + first, types + first + 12 * (n + 1), 12):
            if kind == 'vers' and r[at:at + 2] == '\0\1':
                v = r[data + (struct.unpack('>L', r[at + 4:at + 8])[0] & 0xffffff) + 4:]
                return v[7:7 + ord(v[6])].decode('mac_roman').encode('utf-8')
    return ''


def older(v, least): # '1.7.7' est plus vieux que '1.7' ? Une version illisible ne l'est pas
    a, b = [[int(x) for x in re.findall(r'\d+', y)[:3]] for y in (re.match(r'[\d.]*', v).group(), least)]
    return a and a < b


def useless(path, name): # known.h : (au choix, pourquoi), ou rien. Un nom de Tiger est décomposé, et son « : » est un « / »
    n = unicodedata.normalize('NFC', name.decode('utf-8')).encode('mac_roman', 'replace').replace(':', '/').lower()
    n = ''.join([c < '\x80' and c or SIMPLE[ord(c) - 128].replace('.', '') for c in n])
    try:
        creator, kind = MacOS.GetCreatorAndType(path)
    except MacOS.Error: # un dossier
        creator = kind = ''
    for choice, whole, tc, names, why in KNOWN:
        if tc and (tc[4:] == creator and tc[:4] in ('    ', kind)) or \
                names and [x for x in names.split('|') if whole and n == x or not whole and n.startswith(x)]:
            return choice, why


def placeholder(path, kind, creator):
    v = struct.pack('>LBBBBh', 14, 0, 0x10, 0x80, 0, 0) + '\0030.1\0030.1'
    m = '\0' * 24 + struct.pack('>hhh4shhhhLL', 28, 50, 0, 'vers', 0, 10, 1, -1, 0, 0)
    open(path, 'w').close()
    open(path + '/rsrc', 'wb').write(struct.pack('>LLLL', 256, 256 + len(v), len(v), len(m)) + '\0' * 240 + v + m)
    MacOS.SetCreatorAndType(path, creator, kind)


# --- mettre de côté, ramener ; le tout est noté dans Preferences ----------------------------------------------------------

def note(a, b):
    done.append((a, b))
    open(memo, 'w').write(''.join(['%s\t%s\n' % x for x in done]))


def free(path):
    k, p = 1, path
    while os.path.exists(p):
        k += 1
        p = '%s %d' % (path, k)
    return p


def move(a, b):
    if not os.path.isdir(os.path.dirname(b)):
        os.mkdir(os.path.dirname(b))
    b = free(b)
    os.rename(a, b)
    note(a, b)
    return b


def aside(where, name):
    off[where, name] = move(os.path.join(system, where, name), os.path.join(system, where + OFF, name))


def back(where, name):
    move(off.get((where, name)) or os.path.join(system, where + OFF, name), os.path.join(system, where, name))


# --- démarrer Classic et le regarder faire --------------------------------------------------------------------------------

def classic(): # (sa fenêtre de démarrage est là, temps de processeur de Mac OS 9), les numéros
    window, spent, pids = 0, None, []
    for l in os.popen('ps axww -o pid,time,command'):
        if 'Classic Startup.app/' in l:
            pid, t = l.split()[:2]
            pids.append(int(pid))
            if 'TruBlue' in l:
                spent = int(t.split(':')[-2]) * 60 + float(t.split(':')[-1])
            else:
                window = 1
    return window, spent, pids


def stop():
    window, spent, pids = classic()
    if spent is not None and not window:
        os.system("""osascript -e 'tell application "Classic Support" to quit' >/dev/null 2>&1""")
        for i in range(15):
            time.sleep(1)
            if not classic()[2]:
                return
    for pid in classic()[2]:
        os.system('kill -9 %d 2>/dev/null' % pid)
        time.sleep(2)


def start(what):
    stop()
    print '  Essai : %s...' % what
    os.system('open "%s"' % LAUNCHER)
    r, told, began, moved, last = '', 0, time.time(), time.time(), 0
    while not r:
        time.sleep(1)
        now = time.time()
        window, spent, pids = classic()
        if spent is None:
            if now - began > 30 or last:
                r = 'Classic quitte pendant son démarrage'
            continue
        if spent > last + .5:
            last, moved = spent, now
        if not window:
            time.sleep(8)
            r = classic()[1] is None and 'Classic quitte juste après son démarrage' or OK
            if r == OK:
                limit[0] = min(60, 15 + 3 * spent)
        elif spent < 2 and now - began > 10: # il attend votre clic
            if not told:
                print '    Dans la fenêtre de Classic, cliquez sur « Update » (Mettre à jour).'
            told, moved = 1, now
        elif spent > limit[0]:
            r = 'Classic tourne en rond, sans finir son démarrage'
        elif now - moved > 60:
            r = 'Classic attend, sans finir son démarrage'
    say('  %s%s' % (what + ' ' * max(1, 46 - len(what.decode('utf-8'))), r))
    up[:] = [r == OK]
    return r == OK


def bring(items, bad=0): # ces composants reviennent ; on cherche par moitiés ceux qui arrêtent Classic, ils restent de côté
    if not items:
        return 1
    if not bad:
        for x in items:
            back(*x)
        if start('avec %s%s' % (items[0][1], len(items) > 1 and ' et %d autres' % (len(items) - 1) or '')):
            return 1
        stop()
        for x in items:
            aside(*x)
    if len(items) == 1:
        say('  -> %s arrête Classic : mis de côté' % items[0][1])
        return 0
    half = len(items) / 2
    good = bring(items[:half])
    bring(items[half:], good)
    return 0


OK = 'démarre bien'
report, done, off, up, limit = [], [], {}, [], [60]
system = os.popen("osascript -e 'POSIX path of (path to system folder from Classic domain)' 2>/dev/null").read().strip()
if not os.path.isdir(system + E):
    system = '/System Folder/'
print '\n\nCLASSIC PROPRE\n'
if not os.path.isdir(system + E):
    sys.exit("Le dossier système de Mac OS 9 n'est pas trouvé : choisissez-le dans Préférences Système, Classic.")
memo = system + 'Preferences/Classic propre.txt'
print 'Dossier : %s\nQuittez vos programmes Mac OS 9 avant de continuer.\n' % system
if os.path.exists(memo):
    done = [tuple(l.rstrip('\n').split('\t')) for l in open(memo)]
    if ask('Entrée : trier encore. R puis Entrée : tout remettre comme avant. ') == 'r':
        stop()
        done.reverse()
        for a, b in done:
            if os.path.exists(b) and (OFF in a or not os.path.exists(a)):
                os.rename(b, free(a))
        os.remove(memo)
        sys.exit('Tout est remis comme avant.')
else:
    ask('Entrée : commencer. ')
stop()

say('CLASSIC PROPRE, ' + time.strftime('%d/%m/%Y %H:%M'))
useful, others, idle = [], [], []
for where in E, C, S:
    say('\n' + where)
    for name in os.path.isdir(system + where + OFF) and os.listdir(system + where + OFF) or []:
        if (name in BASE or name in USEFUL) and not os.path.exists(os.path.join(system, where, name)) \
                and not broken(os.path.join(system, where + OFF, name), name):
            back(where, name)
            row('ramené', name, version(os.path.join(system, where, name)))
    for name in os.listdir(system + where):
        path = os.path.join(system, where, name)
        if name[0] == '.' or name.startswith('Icon'):
            continue
        v, known = version(path), useless(path, name)
        mine = name in BASE or name in USEFUL
        if broken(path, name):
            aside(where, name)
            row('ABÎMÉ', name, v, "une copie lui a fait perdre ses ressources : mis de côté")
        elif mine or not known and re.match(ALSO, name):
            row('gardé', name, v, older(v, OLD.get(name, '0')) and 'trop ancien, laissé par un vieux jeu : il faut %s au moins' % OLD[name] or '')
            name in BASE or useful.append((where, name))
        elif where != S:
            others.append((where, name))
            row(known and (known[0] and 'au choix' or 'inutile') or 'à essayer', name, v, known and known[1] or '')
            known and (known[0] or idle.append(name))
say('\nAjoutés')
for name, (where, kind, creator) in APPLE.items():
    path = os.path.join(system, where, name)
    if not os.path.exists(path):
        placeholder(path, kind, creator)
        note(os.path.join(system, where + OFF, name), path)
        useful.append((where, name))
        row('ajouté', name, '', 'neuf, par la mise à jour de Classic')
for name in 'OpenGLMemory', 'OpenGLUtility':
    path, ours = os.path.join(system, E, name), os.path.join(os.path.dirname(os.path.abspath(sys.argv[0])), 'OpenGL', name)
    if not os.path.exists(path) and os.path.exists(ours):
        os.system('ditto --rsrc "%s" "%s"' % (ours, path))
        note(os.path.join(system, E + OFF, name), path)
        useful.append((E, name))
        row('ajouté', name, '', 'de votre MacOS_9.2.2.sit')

say('\nEssais')
for x in others:
    aside(*x)
if start('les composants utiles'):
    bring(others)
else:
    stop()
    for x in useful:
        aside(*x)
    if start('le strict nécessaire'):
        bring(useful, 1)
        bring(others)
    else:
        say('  La cause est ailleurs que dans les extensions et les tableaux de bord : tout revient.')
        stop()
        for x in useful + others:
            back(*x)
        up[:] = [1]
up[0] or start('sans ce qui arrête Classic')
say('\nCe que ce programme ne fait pas : mettre l\'inutile de côté. Il l\'essaie, et le laisse s\'il n\'arrête pas Classic.')
if idle:
    say('  Inutiles ici : %s.' % ', '.join(idle))
    say('  Pour les mettre de côté : System Folder Cleaner, dans Classic (même liste).')
say('\nTout remettre comme avant : lancez encore ce programme, puis R.')
for v in os.listdir('/Volumes'):
    if os.path.isdir('/Volumes/%s/debug' % v):
        name = time.strftime('Classic-propre-%m%d%H%M.txt')
        open('/Volumes/%s/debug/%s' % (v, name), 'w').write('\n'.join(report) + '\n')
        print 'Compte rendu : %s, dossier debug, %s' % (v, name)
