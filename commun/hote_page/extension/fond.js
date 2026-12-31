// fond.js - ce que PlumeWeb demande (HTTP, par plume_relais), fait dans Firefox.
// SPDX-License-Identifier: MIT. Copyright (c) 2026 alollini (Espace Lollini), avec Claude.
//
//   GET  /onglets?g=2&v=V&t=ID   la liste, une ligne par onglet ou par groupe ; 204 si elle n'a pas
//                            changé depuis V. t : l'onglet que Plume montre ; sa page aussi est surveillée
//   GET  /page/ID            la page réduite ; Content-Location : sa vraie adresse
//   POST /voir/ID            le même onglet devient celui de Firefox (il suit Plume, en arrière-plan)
//   POST /aller/ID   u=...   suivre un lien, aller à une adresse          -> la page
//   POST /clic/ID    n=12    cliquer l'élément 12 (page.js les numérote ; 35.12 : dans le cadre 35) -> la page
//   POST /remplir/ID/F ...   champs du formulaire F, puis valider (page.js, remplir) -> la page
//   POST /retour/ID  /recharger/ID                                        -> la page
//   POST /ouvrir     u=...   nouvel onglet, que Plume montre              -> la page ; X-Onglet : son numéro
//   POST /fermer/ID  /dupliquer/ID  /nouveau u=... (en arrière-plan)      -> rien
//   GET  /image/ID/ADRESSE   l'image, avec les droits de Firefox ; WebP, AVIF, SVG -> JPEG ou PNG
// Tout ce qui change quelque chose est un POST. Seules les pages http et https existent pour Plume :
// les réglages de Firefox et de ses extensions n'apparaissent pas.
// Plume ne ferme jamais une fenêtre de Firefox : au dernier onglet, un onglet vide prend d'abord sa place.
'use strict';
let port = null;
const dormir = ms => new Promise(r => setTimeout(r, ms));
const web = u => /^https?:\/\//i.test(u || '');
// Un onglet endormi d'une vue scindée, après un redémarrage, dit « about:blank » (Firefox 153) : son titre, lui, est bon
const montrable = t => !t.hidden && !t.incognito && (web(t.url) || t.discarded && t.url === 'about:blank' && !!t.title);
const cadres = new Map();                                          // onglet -> les cadres qui sont dans sa page
const viser = n => { const p = String(n).split('.'); return p.length > 1 ? [+p[0], +p[1]] : [0, +p[0]]; };      // « 35.12 » -> [35, 12]

function brancher() {
  port = browser.runtime.connectNative('plume_relais');
  port.onMessage.addListener(m => { const k = m.indexOf(' '); demande(m.slice(0, k), atob(m.slice(k + 1))); });
  port.onDisconnect.addListener(p => { console.warn('Plume : relais absent', p.error); port = null; setTimeout(brancher, 15000); });
}

async function gzip(o) { return new Uint8Array(await new Response(new Blob([o]).stream().pipeThrough(new CompressionStream('gzip'))).arrayBuffer()); }
function base64(o) {
  if (o.toBase64) return o.toBase64();
  let s = ''; for (let k = 0; k < o.length; k += 8190) s += btoa(String.fromCharCode(...o.subarray(k, k + 8190)));
  return s;
}
async function rendre(i, statut, type = 'text/plain; charset=utf-8', corps = '', plus = '') {
  let o = typeof corps === 'string' ? new TextEncoder().encode(corps) : corps;
  if (typeof corps === 'string' && o.length > 300) { o = await gzip(o); plus += 'Content-Encoding: gzip\r\n'; }
  const t = new TextEncoder().encode(`HTTP/1.1 ${statut}\r\nContent-Type: ${type}\r\nContent-Length: ${o.length}\r\n${plus}\r\n`);
  const r = new Uint8Array(t.length + o.length); r.set(t); r.set(o, t.length);
  if (port) port.postMessage(i + ' ' + base64(r));
}
const ech = s => String(s).replace(/&/g, '&amp;').replace(/</g, '&lt;');

async function demande(i, brut) {
  const f = brut.indexOf('\r\n\r\n'), [methode, chemin] = brut.slice(0, brut.indexOf('\r')).split(' '), corps = brut.slice(f + 4);
  const u = new URL(chemin, 'http://plume'), [, op, id0, reste] = /^\/([a-z]+)(?:\/(\d+))?(?:\/(.*))?$/.exec(u.pathname) || [], id = +id0;
  try {
    if (methode === 'GET' && op === 'onglets') return await onglets(i, u.searchParams);
    if (methode === 'GET' && op === 'image') return await image(i, id, decodeURIComponent(reste));
    const v = new URLSearchParams(corps);
    if (methode === 'GET' ? op !== 'page' : !['voir', 'aller', 'clic', 'remplir', 'retour', 'recharger', 'fermer', 'dupliquer', 'nouveau', 'ouvrir'].includes(op)) return await rendre(i, '404 Not Found');
    if (op === 'nouveau' || op === 'ouvrir') {
      if (!web(v.get('u'))) return await rendre(i, '400 Bad Request');
      const o = await browser.tabs.create({ url: v.get('u'), active: op === 'ouvrir' });
      return op === 'ouvrir' ? await rendre_page(i, o.id, null, `X-Onglet: ${o.id}\r\n`) : await rendre(i, '204 No Content');
    }
    const t = await browser.tabs.get(id);                          // onglet parti : exception, 404 plus bas
    if (!montrable(t) && op !== 'aller' && t.status !== 'loading') return await rendre(i, '403 Forbidden');
    if (op === 'fermer') {
      if ((await browser.tabs.query({ windowId: t.windowId })).length === 1) await browser.tabs.create({ windowId: t.windowId });
      await browser.tabs.remove(id); cadres.delete(id);
      return await rendre(i, '204 No Content');
    }
    if (op === 'dupliquer') { await browser.tabs.duplicate(id, { active: false, index: t.index + 1 }); return await rendre(i, '204 No Content'); }
    let avant = null, f = 0;
    if (op === 'voir') { if (!t.active || t.discarded) await browser.tabs.update(id, { active: true }); }
    else if (op !== 'page') {
      if (op === 'clic') f = viser(v.get('n'))[0]; else if (op === 'remplir') f = viser(reste)[0];
      avant = await parler(id, { op: 'etat' }, f);
      if (op === 'aller') {
        const u = v.get('u');
        if (!web(u)) return await rendre(i, '400 Bad Request');
        let fait = false;                                          // le lien de la page, s'il y est : ses scripts le voient
        for (const k of [0, ...cadres.get(id) || []]) { const e = k ? await parler(id, { op: 'etat' }, k) : avant, r = await parler(id, { op: 'suivre', u }, k); if (r && r.fait) { fait = true; f = k; avant = e; break; } }
        if (!fait) await browser.tabs.update(id, { url: u });
      } else if (op === 'clic') await parler(id, { op: 'clic', n: viser(v.get('n'))[1] }, f);
      else if (op === 'remplir') await parler(id, { op: 'remplir', f: viser(reste)[1], v: [...v] }, f);
      else if (op === 'retour') await browser.tabs.goBack(id).catch(() => 0);
      else await browser.tabs.reload(id);
      await dormir(90);                                             // le temps qu'une navigation se déclare
      if (f && avant) for (let k = 0; k < 40; k++) {                 // un cadre qui change de page : attendre la nouvelle
        const e = await parler(id, { op: 'etat' }, f);
        if (e && e.pret && (e.doc !== avant.doc ? e.calme > 150 : k > 8)) break;
        await dormir(50);
      }
    }
    await rendre_page(i, id, f ? null : avant);
  } catch (e) { console.warn('Plume :', op, e); await rendre(i, '404 Not Found'); }
}

const parler = (id, m, f = 0) => browser.tabs.sendMessage(id, m, { frameId: f }).catch(() => null);

// La page et, à leur place, celles de ses cadres (trois étages au plus)
async function page_entiere(id) {
  const p = await parler(id, { op: 'page' }), l = [];
  if (!p) return null;
  const garnir = async (h, etage) => {
    const m = h.split('\u0002');
    for (let k = 1; k < m.length; k += 2) {
      const f = +m[k];
      let q = null;
      if (etage < 3 && l.length < 30) for (let e = 0; e < 12; e++) {
        const x = await parler(id, { op: 'etat' }, f);
        if (x && x.pret) { q = await parler(id, { op: 'page', cadre: f }, f); break; }
        await dormir(60);
      }
      if (q) { l.push(f); p.v += q.v; m[k - 1] = m[k - 1].replace(/<td([^>]*)>$/, `<td$1 bgcolor=${q.fond}>`); }      // la colonne entière prend le fond de son cadre
      m[k] = q ? await garnir(q.html, etage + 1) : '';
    }
    return m.join('');
  };
  p.html = await garnir(p.html, 0);
  cadres.set(id, l);
  return p;
}

// La page dès qu'elle se tient : lue par Firefox et tranquille depuis 1/4 s, ou 2,5 s après le début.
// Les nouveautés d'après sont vues par /onglets.
async function rendre_page(i, id, avant, plus = '') {
  const debut = Date.now();
  let e = null, vue = 0, rates = 0;
  while (Date.now() - debut < 15000) {
    const t = await browser.tabs.get(id);
    e = web(t.url) ? await parler(id, { op: 'etat' }) : null;
    if (!e && web(t.url) && t.status === 'complete' && !t.discarded)     // onglet ouvert avant l'extension
      await browser.tabs.executeScript(id, { file: 'page.js', runAt: 'document_start', allFrames: true }).catch(() => rates++);
    if (rates > 5) break;                                          // page d'erreur de Firefox : on n'y entre pas
    if (e && e.pret && !(avant && t.status === 'loading' && e.doc === avant.doc)) {
      vue = vue || Date.now();
      if (e.calme > 250 || Date.now() - vue > 2500) {
        const p = await page_entiere(id);
        if (p) return await rendre(i, '200 OK', 'text/html; charset=utf-8', p.html, `Content-Location: ${new URL(p.url).href}\r\nETag: ${p.v}\r\n${plus}`);
      }
    }
    await dormir(40);
  }
  const t = await browser.tabs.get(id);
  await rendre(i, '200 OK', 'text/html; charset=utf-8', `<title>${ech(t.title)}</title><p><b>Firefox n'a pas pu lire cette page.</b></p><p>Le site est peut-être en panne, ou Firefox attend une réponse de votre part, dans sa fenêtre.</p>`
    + '<p><i>Firefox could not read this page. The site may be down, or Firefox may be waiting for an answer in its own window.</i></p>', `Content-Location: ${t.url}\r\nETag: 0\r\n${plus}`);
}

// « numéro \t actif \t version de sa page (l'onglet t seulement) \t groupe \t adresse \t titre » ; un groupe, avant ses
// onglets : « 0 \t numéro \t nom ». Les numéros de groupe de Firefox passent 32 bits : ramenés à 31.
async function onglets(i, q) {
  const l = (await browser.tabs.query({})).filter(montrable).sort((a, b) => a.windowId - b.windowId || a.index - b.index);
  const G = q.get('g') === '2' && browser.tabGroups ? await browser.tabGroups.query({}).catch(() => []) : [];
  const t = +q.get('t'), net = (s, n) => String(s || '').replace(/[\t\r\n]+/g, ' ').slice(0, n);
  let v = 0, s = '', dernier = 0;
  if (t && l.some(x => x.id === t)) for (const f of [0, ...cadres.get(t) || []]) { const x = await parler(t, { op: 'version' }, f); if (x) v += x.v; else if (!f) { v = 0; break; } }
  if (q.get('g') !== '2') s = l.filter(x => web(x.url)).map(x => [x.id, x.active ? 1 : 0, x.id === t ? v : 0, net(x.url, 1000), net(x.title, 200)].join('\t')).join('\n') + '\n';
  else for (const x of l) {
    const y = G.find(y => y.id === x.groupId), g = y ? y.id % 2147483647 || 1 : 0;
    if (g && g !== dernier) s += `0\t${g}\t${net(y.title, 100)}\n`;
    dernier = g;
    s += [x.id, x.active ? 1 : 0, x.id === t ? v : 0, g, web(x.url) ? net(x.url, 1000) : '', net(x.title, 200)].join('\t') + '\n';
  }
  let h = 5381; for (let k = 0; k < s.length; k++) h = (h * 33 ^ s.charCodeAt(k)) >>> 0;
  h = h || 1;
  await (+q.get('v') === h ? rendre(i, '204 No Content') : rendre(i, '200 OK', undefined, `Plume ${q.get('g') === '2' ? 2 : 1}\t${h}\n${s}`));
}

// Ce que les vieux Mac savent lire passe tel quel : l'image tirée sur le bureau est celle du site.
// Un GIF animé de 5 Mo (esa.int) : sa première image suffit
async function image(i, id, u) {
  if (!web(u)) return rendre(i, '400 Bad Request');
  const d = /^https:\/\/plume\.invalid\/dessin\/(.+)$/.exec(u);              // un dessin de la page (page.js, tracer)
  if (d) { const [f, n] = viser(d[1]), x = await parler(id, { op: 'dessin', n }, f); if (!x) return rendre(i, '404 Not Found'); u = x.startsWith('data:') ? x : 'data:image/svg+xml,' + encodeURIComponent(x); }
  const r = await fetch(u, { credentials: 'include', cache: 'force-cache' });
  if (!r.ok) return rendre(i, '404 Not Found');
  const b = await r.blob(), o = new Uint8Array(await b.arrayBuffer());
  const type = o[0] === 0xFF && o[1] === 0xD8 ? 'image/jpeg' : o[0] === 0x89 && o[1] === 0x50 ? 'image/png' : o[0] === 0x47 && o[1] === 0x49 ? 'image/gif' : '';
  if (type && o.length < (type === 'image/gif' ? 8e5 : 6e6)) return rendre(i, '200 OK', type, o);
  const im = new Image(), a = URL.createObjectURL(/svg/.test(r.headers.get('content-type') || '') ? new Blob([o], { type: 'image/svg+xml' }) : b);
  try {
    im.src = a; await im.decode();
    let l = im.naturalWidth || 300, h = im.naturalHeight || 150; const k = Math.min(1, 2400 / Math.max(l, h));
    const c = document.createElement('canvas'); c.width = Math.max(1, Math.round(l * k)); c.height = Math.max(1, Math.round(h * k));
    const x = c.getContext('2d', { willReadFrequently: true }); x.drawImage(im, 0, 0, c.width, c.height);
    const d = x.getImageData(0, 0, c.width, c.height).data; let clair = false; for (let p = 3; p < d.length; p += 4) if (d[p] < 250) { clair = true; break; }
    const t = clair ? 'image/png' : 'image/jpeg', n = await new Promise(f => c.toBlob(f, t, 0.9));
    await rendre(i, '200 OK', t, new Uint8Array(await n.arrayBuffer()));
  } finally { URL.revokeObjectURL(a); }
}
browser.tabs.onRemoved.addListener(id => cadres.delete(id));
brancher();
