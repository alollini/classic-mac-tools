#!/usr/bin/env python3
# essai.py FIREFOX RELAIS : l'extension et le relais, essayés par un vrai Firefox caché (Linux), sans Mac.
#   FIREFOX : son programme ; RELAIS : relais.c compilé. Profil neuf, extension chargée « temporairement » après
#   coup, comme le fait un utilisateur (Marionette, port 2828) ; le port 7070 doit être libre.
import gzip, html, http.client, http.server, json, os, re, socket, subprocess, sys, tempfile, threading, time, urllib.parse as U
ici = os.path.dirname(os.path.abspath(__file__)); firefox, relais = map(os.path.abspath, sys.argv[1:3]); mauvais = 0
class Site(http.server.BaseHTTPRequestHandler):
    def log_message(s, *a): pass
    def do_GET(s):
        d = open(ici + ('/page.html' if s.path == '/' else s.path), 'rb').read() if s.path in ('/', '/mise.html') else b'<title>Deux</title><h1>Page ' + s.path.encode() + b'</h1>'
        if s.path == '/cadres': d = b'<title>Cadres</title><frameset cols="30%,70%"><frame src="/menu"><frame src="/fond" name="page"></frameset>'
        if s.path == '/menu': d = b'<title>m</title><body bgcolor=yellow><a href="/suite" target="page">Suite</a><button onclick="this.textContent=\'appui\'">Dans le cadre</button>'
        t = 'text/html'
        if s.path == '/i.svg': d, t = b'<svg xmlns="http://www.w3.org/2000/svg" width="40" height="30"><circle r="9" cx="20" cy="15"/></svg>', 'image/svg+xml'
        s.send_response(200); s.send_header('Content-Type', t); s.send_header('Content-Length', str(len(d))); s.end_headers(); s.wfile.write(d)
site = http.server.ThreadingHTTPServer(('127.0.0.1', 0), Site); threading.Thread(target=site.serve_forever, daemon=True).start()
base = 'http://127.0.0.1:%d/' % site.server_port
UA = {'User-Agent': 'PlumeWeb/essai'}; tour = 2
def req(m, ch, corps=None, h=UA):
    c = http.client.HTTPConnection('127.0.0.1', 7070, timeout=30); c.request(m, ch, corps, h); r = c.getresponse(); d = r.read()
    return r.status, dict(r.getheaders()), gzip.decompress(d) if r.getheader('Content-Encoding') == 'gzip' else d
def verifier(nom, vrai, detail=''):
    global mauvais
    mauvais += not vrai; print('  %-58s %s' % (nom, 'bon' if vrai else 'MAUVAIS ' + str(detail)[:300]))
tmp = tempfile.mkdtemp(prefix='plume-essai-'); profil = tmp + '/profil'; maison = tmp + '/maison'
os.makedirs(profil); os.makedirs(maison + '/.mozilla/native-messaging-hosts')
open(profil + '/user.js', 'w').write('user_pref("browser.shell.checkDefaultBrowser",false);user_pref("browser.aboutwelcome.enabled",false);user_pref("network.proxy.type",0);user_pref("datareporting.policy.dataSubmissionEnabled",false);\n')
json.dump(dict(name='plume_relais', description='Plume', path=relais, type='stdio', allowed_extensions=['plume@alollini']), open(maison + '/.mozilla/native-messaging-hosts/plume_relais.json', 'w'))
p = subprocess.Popen([firefox, '--marionette', '--remote-allow-system-access', '--profile', profil, '--no-remote', base, base + 'deux.html'], env=dict(os.environ, HOME=maison, MOZ_HEADLESS='1'), stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
try:
    for _ in range(80):
        try: m = socket.create_connection(('127.0.0.1', 2828)); break
        except OSError: time.sleep(.5)
    f = m.makefile('rwb')
    def lire():
        l = b''
        while (c := f.read(1)) != b':': l += c
        return json.loads(f.read(int(l)))
    lire()
    for k, (nom, a) in enumerate((('WebDriver:NewSession', {}), ('Addon:Install', dict(path=os.path.dirname(ici) + '/extension', temporary=True)))):
        d = json.dumps([0, k + 1, nom, a]).encode(); f.write(b'%d:' % len(d) + d); f.flush(); r = lire()
        if r[2]: sys.exit('Firefox refuse : %s' % r[2])
    for _ in range(60):
        try: s, h, d = req('GET', '/onglets'); break
        except OSError: time.sleep(.5)
    L = [x.split('\t') for x in d.decode().split('\n')[1:] if x]; print('Onglets')
    verifier('les deux onglets ouverts avant l\'extension sont là', [x[3] for x in L] == [base, base + 'deux.html'], L)
    v = d.split(b'\n')[0].split(b'\t')[1].decode(); verifier('liste inchangée : 204', req('GET', '/onglets?v=' + v)[0] == 204)
    print('Portes fermées')
    for nom, hh in (('sans User-Agent', {}), ('un navigateur', {'User-Agent': 'Mozilla/5.0'}), ('une page Web (Origin)', {**UA, 'Origin': 'http://x'}), ('une page Web (Sec-Fetch)', {**UA, 'Sec-Fetch-Site': 'cross-site'}), ('un autre nom de machine', {**UA, 'Host': 'mechant.example:7070'})):
        verifier(nom + ' : 403', req('GET', '/onglets', None, hh)[0] == 403)
    verifier('OPTIONS : 403', req('OPTIONS', '/onglets')[0] == 403)
    verifier('un GET qui agirait : 404', req('GET', '/fermer/' + L[0][0])[0] == 404)
    verifier('adresse interdite (about:config) : 400', req('POST', '/aller/' + L[0][0], 'u=about%3Aconfig')[0] == 400)
    verifier('onglet inconnu : 404', req('POST', '/voir/9999', '')[0] == 404)
    i = L[0][0]
    def va(op, **c): s, h, d = req('POST', op.replace('#', i), U.urlencode(c)); return d.decode()
    def entre(p): return html.unescape(re.sub(r'<[^>]+>', '\n', p))
    nu = lambda p: re.sub(r'</?font[^>]*>', '', p)                 # les couleurs : essayées plus bas
    page = nu(va('/voir/#')); print('Lecture')
    verifier('menu en ligne : A | B', re.search(r'Bas</a> \| <a [^>]*>Deux</a> \| <a [^>]*>JS</a>', page), page)
    verifier('phrase intacte', 'Une phrase avec <a href="%sa">un lien</a> et <a href="%sb">un autre</a>, sans' % (base, base) in page, page)
    verifier('rien de caché', 'RESERVE' not in page and 'MENU FERME' not in page)
    verifier('mot de passe rempli par Firefox : jamais envoyé', 'SECRET' not in page and 'rempli par Firefox' in page)
    verifier('case dessinée : la vraie est montrée', re.search(r'<input type=checkbox name=\d+ value=on>\s*Case dessinée', page), page)
    verifier('case vide du tableau, <pre>, ancre', re.search(r'<td[^>]*></td>', page) and 'un\n  deux' in page and '<a name="bas">' in page, page)
    N = lambda motif: re.search(motif, page).group(1)
    formes = [(m.group(1), m.start()) for m in re.finditer(r'<form method=post action="plume:remplir/(\d+)">', page)]; F = formes[1][0]; print('Gestes')
    # tous les champs partent à chaque geste, comme le fait PlumeWeb
    s, t, e = N(r'<select name=(\d+)>'), N(r'name=(\d+)[^>]*placeholder="champ sans'), N(r'<textarea name=(\d+)[^>]*>texte riche')
    zero = {s: 0, t: '', e: 'texte riche'}
    def essai(nom, attendu, op, **c): r = va(op, **({**zero, **c} if op.endswith('/0') else c)); verifier(nom, attendu in entre(r), entre(r)[:400]); return r
    b = N(r'name=(\d+) value="Compter"'); essai('bouton', 'compte 1', '/remplir/#/0', **{b: 'Compter'}); essai('le même bouton, numéro inchangé', 'compte 2', '/remplir/#/0', **{b: 'Compter'})
    essai('lien javascript:', 'lien js', '/clic/#', n=N(r'plume:clic/(\d+)">JS')); essai('<div> qui se clique', 'div', '/clic/#', n=N(r'plume:clic/(\d+)">Un div'))
    c = N(r'<input type=checkbox name=(\d+) value=on>\s*Filtrer'); essai('case cochée : dite aussitôt', 'case true', '/remplir/#/0', **{c: 'on', 'x': 1}); essai('case décochée', 'case false', '/remplir/#/0', x=1)
    essai('liste', 'choix b', '/remplir/#/0', **{s: 1, 'x': 1})
    essai('Retour dans un champ sans formulaire', 'entrée étoile', '/remplir/#/0', **{t: 'étoile', s: 1, 'e': t})
    P = page[formes[1][1]:]; q = lambda m: re.search(m, P).group(1)
    nom, mdp, r2, lg, ok = q(r'<input type=text name=(\d+)'), q(r'<input type=password name=(\d+)'), re.search(r'name=(r\d+) value=(\d+)>\s*deux', P), q(r'<textarea name=(\d+)'), q(r'name=(\d+) value="Valider"')
    essai('formulaire, bouton pressé', 'envoi nom=Ariane 6&mdp=SECRET&r=2&long=une ligne&b=ok', '/remplir/#/' + F, **{nom: 'Ariane 6', mdp: '', r2.group(1): r2.group(2), lg: 'une\r\nligne', ok: 'Valider'})
    essai('formulaire, touche Retour', 'envoi nom=Gaia&mdp=autre', '/remplir/#/' + F, **{nom: 'Gaia', mdp: 'autre', 'e': nom})
    r = va('/remplir/#/0', **{e: 'nouveau texte', 'x': 1}); verifier('texte riche', '>nouveau texte</textarea>' in r, r)
    v0 = [x.split('\t') for x in req('GET', '/onglets?t=' + i)[2].decode().split('\n') if x.startswith(i + '\t')][0][2]
    va('/clic/#', n=N(r'name=(\d+) value="Plus tard"')); time.sleep(3)
    v1 = [x.split('\t') for x in req('GET', '/onglets?t=' + i)[2].decode().split('\n') if x.startswith(i + '\t')][0][2]; time.sleep(2)
    verifier('page changée plus tard : son numéro aussi', v0 != v1, (v0, v1)); verifier('... et la page le montre', 'plus tard' in entre(req('GET', '/page/' + i)[2].decode()))
    print('Navigation'); s, h, d = req('POST', '/aller/' + i, U.urlencode(dict(u=base + 'deux.html'))); verifier('lien', h.get('Content-Location') == base + 'deux.html' and b'Deux' in d, h)
    s, h, d = req('POST', '/retour/' + i, ''); verifier('retour', h.get('Content-Location') == base and b'Banc Plume' in d, h)
    s, h, d = req('GET', '/image/%s/%s' % (i, U.quote(base + 'i.svg', ''))); verifier('SVG -> PNG', h.get('Content-Type') == 'image/png' and d[:4] == b'\x89PNG', h)
    print('Couleurs et places'); req('POST', '/aller/' + i, U.urlencode(dict(u=base + 'mise.html'))); g = va('/voir/#')
    verifier('fond et encre de la page', '<body data-ff=1 bgcolor=#102030 text=#f0f0f0>' in g, g)
    verifier('fond et encre d\'un bloc', re.search(r'bgcolor=#ffff88[^>]*><font color=#aa0000>.*Avis', g), g)
    verifier('texte de la couleur du fond, invisible, ou dessous : non', not re.search('MEME COULEUR|INVISIBLE|DESSOUS', g), g)
    verifier('trois colonnes 25, 50, 25 %', re.search(r'<td width="25%"[^>]*>.*?gauche.*?<td width="50%"[^>]*>.*?milieu.*?<td width="25%"[^>]*>.*?droite', g, re.S), g)
    verifier('carrousel : la vue du moment seulement', 'vue 1' in g and 'vue 2' not in g, g)
    verifier('la boîte par-dessus passe en tête', 0 < g.find('Consentement') < g.find('gauche'), g)
    x = re.search(r'float:right;width:64px"><input type=submit name=(\d+) value="X">', g); verifier('la croix de l\'avis : un bouton, à droite', x, g)
    verifier('... qui le ferme', x and 'Avis' not in va('/remplir/#/0', **{x.group(1): 'X'}))
    verifier('liste de 500 choix : entière', g.count('<option') == 500, g.count('<option'))
    verifier('le bouton du bas, balises croisées', 'value="RECHERCHER"' in g, g)
    print('Cadres'); req('POST', '/aller/' + i, U.urlencode(dict(u=base + 'cadres'))); g = nu(va('/voir/#'))
    verifier('les deux cadres, côte à côte, chacun sur son fond', re.search(r'<td width="30%"[^>]*>.*?#ffff00.*?Suite.*?<td width="70%".*?Page /fond', g, re.S), g)
    x = re.search(r'name=(\d+\.\d+) value="Dans le cadre"', g) or re.search(r'name=(\d+) value="Dans le cadre"', g); f0 = re.search(r'plume:remplir/(\d+\.0)"', g)
    verifier('un bouton dans un cadre', x and f0 and 'appui' in va('/remplir/#/' + f0.group(1), **{x.group(1): 'x'}), g)
    g = nu(va('/aller/#', u=base + 'suite')); verifier('un lien vers l\'autre cadre : seul lui change', 'Page /suite' in g and 'Suite</a>' in g, g)
    print('Onglets et groupes')
    def chrome(js):
        global tour
        for nom, a in (('Marionette:SetContext', dict(value='chrome')), ('WebDriver:ExecuteScript', dict(script=js, args=[])), ('Marionette:SetContext', dict(value='content'))):
            tour += 1; d = json.dumps([0, tour, nom, a]).encode(); f.write(b'%d:' % len(d) + d); f.flush(); q = lire(); z = q if 'Execute' in nom else locals().get('z')
        return z[2] or z[3]['value']
    onglets = lambda: [x.split('\t') for x in req('GET', '/onglets?g=2')[2].decode().split('\n')[1:] if x]
    chrome("gBrowser.addTabGroup([gBrowser.tabs[1]], {label: 'Timbres'})"); L = onglets(); G = [x for x in L if x[0] == '0']
    verifier('un groupe : son nom, puis les siens', len(G) == 1 and G[0][2] == 'Timbres' and L[L.index(G[0]) + 1][3] == G[0][1], L)
    verifier('un vieux PlumeWeb (b7) : la liste sans les groupes', req('GET', '/onglets')[2].startswith(b'Plume 1\t') and b'Timbres' not in req('GET', '/onglets')[2])
    s, h, d = req('POST', '/ouvrir', U.urlencode(dict(u=base + 'ouvert'))); n = h.get('X-Onglet', ''); verifier('ouvrir : la page, et son numéro', b'/ouvert' in d and n.isdigit(), h)
    a = len(onglets()); s, h, d = req('POST', '/dupliquer/' + n, ''); time.sleep(1); verifier('dupliquer', s == 204 and len(onglets()) == a + 1)
    for x in onglets():
        if x[0] != '0': req('POST', '/fermer/' + x[0], '')
    time.sleep(1); verifier('le dernier onglet fermé : la fenêtre de Firefox reste', chrome('return [...Services.wm.getEnumerator("navigator:browser")].length') == 1 and p.poll() is None)
    req('POST', '/ouvrir', U.urlencode(dict(u=base + 'encore')))
    n = (req('POST', '/nouveau', U.urlencode(dict(u=base + 'trois'))), time.sleep(1)) and [x[0] for x in onglets() if x[4].endswith('/trois')][0]; verifier('nouvel onglet, derrière ; lu quand on y va', '/trois' in req('POST', '/voir/' + n, '')[2].decode())
    req('POST', '/fermer/' + n, ''); verifier('fermé', n + '\t' not in req('GET', '/onglets')[2].decode())
finally:
    p.terminate(); p.wait(20)
time.sleep(1)
try: socket.create_connection(('127.0.0.1', 7070), 2); verifier('le relais part avec Firefox', False)
except OSError: verifier('le relais part avec Firefox', True)
print('TOUT EST BON' if not mauvais else '%d MAUVAIS' % mauvais); sys.exit(mauvais > 0)
