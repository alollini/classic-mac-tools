// fond.js - ce que PlumeWeb demande (HTTP, par plume_relais), fait dans Firefox.
// SPDX-License-Identifier: MIT. Copyright (c) 2026 alollini (Espace Lollini), avec Claude.
//
//   GET  /onglets?v=V&t=ID   la liste, une ligne par onglet ; 204 si elle n'a pas changé depuis V.
//                            t : l'onglet que Plume montre ; sa page aussi est surveillée
//   GET  /page/ID            la page réduite ; Content-Location : sa vraie adresse
//   POST /voir/ID            le même onglet devient celui de Firefox (il suit Plume, en arrière-plan)
//   POST /aller/ID   u=...   suivre un lien, aller à une adresse          -> la page
//   POST /clic/ID    n=12    cliquer l'élément 12 (page.js les numérote)  -> la page
//   POST /remplir/ID/F ...   champs du formulaire F, puis valider (page.js, remplir) -> la page
//   POST /retour/ID  /recharger/ID                                        -> la page
//   POST /fermer/ID   /nouveau u=...                                      -> rien / son numéro
//   GET  /image/ID/ADRESSE   l'image, avec les droits de Firefox ; WebP, AVIF, SVG -> JPEG ou PNG
// Tout ce qui change quelque chose est un POST. Seules les pages http et https existent pour Plume :
// les réglages de Firefox et de ses extensions n'apparaissent pas.
'use strict';
let port = null;
const dormir = ms => new Promise(r => setTimeout(r, ms));
const web = u => /^https?:\/\//i.test(u || '');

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
    if (methode === 'GET' && op === 'image') return await image(i, decodeURIComponent(reste), brut);
    const v = new URLSearchParams(corps);
    let avant = null;
    if (methode === 'GET' ? op !== 'page' : !['voir', 'aller', 'clic', 'remplir', 'retour', 'recharger', 'fermer', 'nouveau'].includes(op)) return await rendre(i, '404 Not Found');
    if (op === 'nouveau') return web(v.get('u')) ? await rendre(i, '200 OK', undefined, String((await browser.tabs.create({ url: v.get('u'), active: false })).id)) : await rendre(i, '400 Bad Request');
    const t = await browser.tabs.get(id);                          // onglet parti : exception, 404 plus bas
    if (!web(t.url) && op !== 'aller' && t.status !== 'loading') return await rendre(i, '403 Forbidden');
    if (op === 'fermer') { await browser.tabs.remove(id); return await rendre(i, '204 No Content'); }
    if (op === 'voir') { if (!t.active) await browser.tabs.update(id, { active: true }); }
    else if (op !== 'page') {
      avant = await parler(id, { op: 'etat' });
      if (op === 'aller') {
        if (!web(v.get('u'))) return await rendre(i, '400 Bad Request');
        const r = await parler(id, { op: 'suivre', u: v.get('u') });          // le lien de la page, s'il y est : ses scripts le voient
        if (!r || !r.fait) await browser.tabs.update(id, { url: v.get('u') });
      } else if (op === 'clic') await parler(id, { op: 'clic', n: +v.get('n') });
      else if (op === 'remplir') await parler(id, { op: 'remplir', f: +reste, v: [...v] });
      else if (op === 'retour') await browser.tabs.goBack(id).catch(() => 0);
      else await browser.tabs.reload(id);
      await dormir(90);                                             // le temps qu'une navigation se déclare
    }
    await rendre_page(i, id, avant && op !== 'page' ? avant : null);
  } catch (e) { console.warn('Plume :', op, e); await rendre(i, '404 Not Found'); }
}

const parler = (id, m) => browser.tabs.sendMessage(id, m, { frameId: 0 }).catch(() => null);

// La page dès qu'elle se tient : lue par Firefox et tranquille depuis 1/4 s, ou 2,5 s après le début.
// Les nouveautés d'après sont vues par /onglets.
async function rendre_page(i, id, avant) {
  const debut = Date.now();
  let e = null, vue = 0, rates = 0;
  while (Date.now() - debut < 15000) {
    const t = await browser.tabs.get(id);
    e = web(t.url) ? await parler(id, { op: 'etat' }) : null;
    if (!e && web(t.url) && t.status === 'complete' && !t.discarded)     // onglet ouvert avant l'extension
      await browser.tabs.executeScript(id, { file: 'page.js', runAt: 'document_start' }).catch(() => rates++);
    if (rates > 5) break;                                          // page d'erreur de Firefox : on n'y entre pas
    if (e && e.pret && !(avant && t.status === 'loading' && e.doc === avant.doc)) {
      vue = vue || Date.now();
      if (e.calme > 250 || Date.now() - vue > 2500) {
        const p = await parler(id, { op: 'page' });
        if (p) return await rendre(i, '200 OK', 'text/html; charset=utf-8', p.html, `Content-Location: ${new URL(p.url).href}\r\nETag: ${p.v}\r\n`);
      }
    }
    await dormir(40);
  }
  const t = await browser.tabs.get(id);
  await rendre(i, '200 OK', 'text/html; charset=utf-8', `<title>${ech(t.title)}</title><p><b>Firefox n'a pas pu lire cette page.</b></p><p>Le site est peut-être en panne, ou Firefox attend une réponse de votre part, dans sa fenêtre.</p>`
    + '<p><i>Firefox could not read this page. The site may be down, or Firefox may be waiting for an answer in its own window.</i></p>', `Content-Location: ${t.url}\r\nETag: 0\r\n`);
}

// Une ligne par onglet : numéro, 1 si Firefox le montre, version de la page (l'onglet t seulement), adresse, titre
async function onglets(i, q) {
  const l = (await browser.tabs.query({})).filter(t => !t.hidden && !t.incognito && web(t.url)).sort((a, b) => a.windowId - b.windowId || a.index - b.index);
  const t = +q.get('t'), v = t && l.some(x => x.id === t) ? await parler(t, { op: 'version' }) : null;
  const net = s => String(s || '').replace(/[\t\r\n]+/g, ' ');
  const s = l.map(x => [x.id, x.active ? 1 : 0, x.id === t && v ? v.v : 0, net(x.url).slice(0, 1000), net(x.title).slice(0, 200)].join('\t')).join('\n') + '\n';
  let h = 5381; for (let k = 0; k < s.length; k++) h = (h * 33 ^ s.charCodeAt(k)) >>> 0;
  h = h || 1;
  await (+q.get('v') === h ? rendre(i, '204 No Content') : rendre(i, '200 OK', undefined, `Plume 1\t${h}\n${s}`));
}

// Ce que les vieux Mac savent lire passe tel quel : l'image tirée sur le bureau est celle du site
async function image(i, u) {
  if (!web(u)) return rendre(i, '400 Bad Request');
  const r = await fetch(u, { credentials: 'include', cache: 'force-cache' });
  if (!r.ok) return rendre(i, '404 Not Found');
  const b = await r.blob(), o = new Uint8Array(await b.arrayBuffer());
  const type = o[0] === 0xFF && o[1] === 0xD8 ? 'image/jpeg' : o[0] === 0x89 && o[1] === 0x50 ? 'image/png' : o[0] === 0x47 && o[1] === 0x49 ? 'image/gif' : '';
  if (type && o.length < 6e6) return rendre(i, '200 OK', type, o);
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
brancher();
