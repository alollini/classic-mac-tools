from mesure import *
r = R(); print('onglets au départ', r(op='onglets'))
S = sys.argv[1:]
print('%-34s %6s %7s %7s %6s %5s %6s %6s' % ('site', 'charge', 'brut Ko', 'rendu', 'gzip', 'élém', 'extr.', 'total'))
for i, u in enumerate(S):
    t = time.time(); k = r(op='ouvrir', url=u); e = None
    while time.time() - t < 30:
        o = [x for x in r(op='onglets') if x['id'] == k][0]
        if o['etat'] == 'complete' and o['url'] != 'about:blank': break
        time.sleep(.2)
    ch = time.time() - t; time.sleep(1.5); p = r(op='page', id=k); ms = r.ms
    if 'html' not in p: print(u, 'ÉCHEC', p, o['url']); continue
    h = p['html'].encode(); open('res/%02d.html' % i, 'wb').write(b'<html><head><meta charset=utf-8><title>' + o['titre'].encode() + b'</title></head><body>' + h + b'</body></html>')
    print('%-34s %5.1fs %7d %7.1f %6.1f %5d %5.0fms %5.0fms' % (u[8:42], ch, p['brut'] // 1024, len(h) / 1024, len(gzip.compress(h, 1)) / 1024, p['elements'], p['ms'], ms), 'robot' if p['robot'] else '', 'caché' if p['cache'] else 'VISIBLE', o['titre'][:40])
    if i > 1: r(op='fermer', id=k)
