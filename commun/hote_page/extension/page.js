// page.js - dans chaque page : la lire telle que Firefox la connaît (scripts passés, styles calculés),
// n'en garder que ce qui se voit, et y faire ce que Plume demande (cliquer, remplir, valider).
// SPDX-License-Identifier: MIT. Copyright (c) 2026 alollini (Espace Lollini), avec Claude.
//
// La page rendue est du vieil HTML, que commun/web lit déjà. Un élément que Plume peut actionner porte
// un numéro, qui ne change pas tant que la page est là : une page lue il y a une minute se clique encore.
'use strict';
if (!window.plumeLa) {
window.plumeLa = true;
const doc = Math.random().toString(36).slice(2);
const el = [null], no = new WeakMap();                            // 0 : « hors formulaire »
const num = e => { let n = no.get(e); if (n === undefined) { n = el.push(new WeakRef(e)) - 1; no.set(e, n); } return n; };
const de = n => { const e = el[n] && el[n].deref(); return e && e.isConnected ? e : null; };
let cases = new Map(), sale = true, bouge = performance.now(), v = Math.floor(Math.random() * 1e6) * 100, dernier = '', quand = -1e9, no_cadre = 0;
new MutationObserver(() => { sale = true; bouge = performance.now(); }).observe(document,
  { subtree: true, childList: true, characterData: true, attributes: true, attributeFilter: ['class', 'style', 'hidden', 'src', 'open', 'aria-expanded', 'value'] });

const SAUTE = new Set('SCRIPT STYLE NOSCRIPT TEMPLATE CANVAS OBJECT AUDIO HEAD LINK META DATALIST OPTION COLGROUP NOFRAMES'.split(' '));
const ech = s => String(s).replace(/&/g, '&amp;').replace(/</g, '&lt;'), att = s => ech(s).replace(/"/g, '&quot;');
const net = s => String(s || '').replace(/\s+/g, ' ').trim();
const cadre = e => e.getBoundingClientRect();
let fond_page = '#ffffff', taille = 0, ancres = new Set(), dessins = 0, cote = '';        // cote : « 35. » dans le cadre 35 ; il précède les numéros

// --- Couleurs : celles que Firefox a calculées. Notre moteur ne garde que le fond et l'encre, et refuse l'illisible.
const teintes = new Map();
function rvb(t) {                                                  // « rgb(…) », « oklch(…) »... -> [r, v, b, opacité]
  let c = teintes.get(t);
  if (c) return c;
  const m = /^rgba?\((\d+), (\d+), (\d+)(?:, ([\d.]+))?\)$/.exec(t);
  if (m) c = [+m[1], +m[2], +m[3], m[4] === undefined ? 1 : +m[4]];
  else { const x = new OffscreenCanvas(1, 1).getContext('2d'); x.fillStyle = t; x.fillRect(0, 0, 1, 1); const d = x.getImageData(0, 0, 1, 1).data; c = [d[0], d[1], d[2], d[3] / 255]; }
  teintes.set(t, c); return c;
}
const hexa = c => '#' + c.slice(0, 3).map(x => Math.round(x).toString(16).padStart(2, '0')).join('');
function fond_de(c, dessous) {                                     // le fond d'un élément, posé sur celui de dessous
  let f = rvb(c.backgroundColor);
  if (f[3] < 0.15 && c.backgroundImage !== 'none' && !c.backgroundImage.includes('url(')) { const m = /rgba?\([^)]*\)/.exec(c.backgroundImage); if (m) f = rvb(m[0]); }   // dégradé : sa première couleur
  if (f[3] < 0.15) return dessous;
  const d = [1, 3, 5].map(k => parseInt(dessous.slice(k, k + 2), 16));
  return hexa(f.slice(0, 3).map((x, k) => x * f[3] + d[k] * (1 - f[3])));
}

function cache(e, c) {                                            // caché, ou réservé aux lecteurs d'écran
  if (c.display === 'none') return true;
  const hors = c.position === 'absolute' || c.position === 'fixed';
  if (c.opacity === '0' && hors) return true;                     // sinon : apparaît au défilement, donc à montrer
  if (!hors && c.overflowX !== 'hidden') return false;
  if (c.clip === 'rect(0px, 0px, 0px, 0px)' || /^inset\((50|100)%/.test(c.clipPath)) return true;
  const r = cadre(e);
  return (r.width <= 1 || r.height <= 1) && c.overflowX !== 'visible' || hors && r.width > 0 && (r.right + scrollX <= 0 || r.bottom + scrollY <= 0);
}

// Posé sous autre chose (du texte pour les moteurs de recherche, derrière le bandeau) : rien n'en dépasse
function couvert(e) {
  const r = cadre(e);
  if (r.width < 20 || r.height < 8 || r.top < 0 || r.bottom > innerHeight || e.querySelector('a,input,button,select,img')) return false;
  for (const x of [0.2, 0.5, 0.8]) for (const y of [0.25, 0.5, 0.75]) {
    const h = document.elementFromPoint(r.left + x * r.width, r.top + y * r.height);
    if (!h || e.contains(h) || h.contains(e)) return false;
    for (let p = h; p && p !== document.body; p = p.parentElement) if (getComputedStyle(p).position === 'fixed') return false;      // un avis passe devant tout, un moment
    if (h.tagName !== 'IMG' && rvb(getComputedStyle(h).backgroundColor)[3] < 0.9 && getComputedStyle(h).backgroundImage === 'none') return false;
  }
  return true;
}

const nom_de = e => net(e.innerText) || net(e.value && e.tagName === 'INPUT' ? e.value : '') || net(e.getAttribute('aria-label') || e.title || e.alt || (e.querySelector('img[alt],[aria-label],[title]') || { getAttribute: () => '' }).getAttribute('alt') || '');
const CROIX = /^[\u00D7\u2715\u2716\u2717\u2573\u2A2F]$/;            // la croix qui ferme un avis : un vrai bouton, « X », du côté où elle est
const bouton = (e, t) => {
  const s = `<input type=submit name=${num(e)}${e.disabled ? ' disabled' : ''} value="${att(CROIX.test(t) ? 'X' : t.slice(0, 60))}">`;
  return CROIX.test(t) && /left|right/.test(getComputedStyle(e).float) ? `<div style="float:${getComputedStyle(e).float};width:64px">${s}</div>` : s;
};

function champ(e, F) {
  const t = e.tagName, n = num(e), d = e.disabled ? ' disabled' : '', y = e.type;
  if (t === 'SELECT') {
    let o = `<select name=${n}${d}>`, k = 0;
    for (const x of e.options) o += `<option value=${k++}${x.selected ? ' selected' : ''}>${ech(net(x.text))}</option>`;
    return o + '</select>';
  }
  if (t === 'TEXTAREA' || e.isContentEditable) return `<textarea name=${n}${d} cols=50 rows=${Math.min(12, Math.max(3, e.rows || 6))} placeholder="${att(e.placeholder || '')}">${ech(t === 'TEXTAREA' ? e.value : e.innerText)}</textarea>`;
  if (y === 'checkbox' || y === 'radio') {
    let g = n;
    if (y === 'radio') for (let k = 0; k < el.length; k++) { const x = de(k); if (x && x.type === 'radio' && x.name === e.name && x.form === e.form) { g = k; break; } }
    else (cases.get(F) || cases.set(F, []).get(F)).push(n);
    return `<input type=${y} name=${y === 'radio' ? 'r' + g : n} value=${y === 'radio' ? n : 'on'}${e.checked ? ' checked' : ''}${d}>`;
  }
  if (y === 'file') return '<i>(fichier à joindre : dans Firefox)</i>';
  const l = Math.min(60, Math.max(4, Math.round(e.clientWidth / 9) || e.size));
  if (y === 'password') return `<input type=password name=${n}${d} size=${l} placeholder="${e.value ? 'rempli par Firefox' : att(e.placeholder)}">`;   // jamais sa valeur
  return `<input type=text name=${n}${d} size=${l} value="${att(e.value)}" placeholder="${att(e.placeholder || e.getAttribute('aria-label') || '')}">`;
}

// l, h : la place dans la page ; une grande image garde sa part de la colonne quand la fenêtre est plus étroite
function vignette(u, l, h, alt, S) {
  const part = S.r && S.r.width > 0 && l > 240 ? Math.round(100 * l / S.r.width) : 0;
  return `<img src="${att(u)}"${l > 2 && h > 2 ? ` width=${Math.round(l)} height=${Math.round(h)}` : ''}${part > 4 && part < 95 ? ` style="width:${part}%"` : ''}${S.flot || ''} alt="${att(net(alt))}">`;
}
function image(e, S) {
  let u = e.currentSrc || e.src || '';
  const d = e.dataset || {};
  if (!u || u.startsWith('data:')) u = d.src || d.lazySrc || d.original || (d.srcset || '').split(' ')[0] || '';
  if (!u || u.startsWith('data:')) return e.src && e.src.startsWith('data:image') && e.clientWidth > 11 ? dessin(e, S) : '';
  try { u = new URL(u, document.baseURI).href; } catch (x) { return ''; }
  const l = e.width || e.clientWidth, h = e.height || e.clientHeight;
  return l > 2 || !e.complete ? vignette(u, l, h, e.alt, S) : '';
}
// Dessin vectoriel écrit dans la page, ou image « data: » : demandé ensuite à cette page (fond.js, image)
function dessin(e, S) {
  const r = cadre(e);
  if (r.width < 11 || r.height < 11 || dessins >= 80) return '';
  dessins++;
  return vignette(`https://plume.invalid/dessin/${cote}${num(e)}`, r.width, r.height, e.getAttribute('aria-label') || e.alt || '', S);
}
function tracer(e) {                                              // le <svg> tel qu'on le voit : ses couleurs viennent souvent d'une feuille de style
  if (e.tagName === 'IMG') return e.src;
  const c = e.cloneNode(true), r = cadre(e), a = [e, ...e.querySelectorAll('*')].slice(0, 600), b = [c, ...c.querySelectorAll('*')];
  a.forEach((x, k) => {
    const s = getComputedStyle(x);
    for (const p of ['fill', 'stroke', 'stroke-width', 'opacity', 'display', 'fill-rule', 'stop-color']) b[k].style.setProperty(p, s.getPropertyValue(p));
    const u = x.tagName === 'use' && (x.getAttribute('href') || x.getAttribute('xlink:href') || ''), q = u && u[0] === '#' && document.getElementById(u.slice(1));
    if (q && !e.contains(q)) c.append(q.cloneNode(true));
  });
  c.setAttribute('xmlns', 'http://www.w3.org/2000/svg'); c.setAttribute('width', Math.round(r.width * 2)); c.setAttribute('height', Math.round(r.height * 2));
  if (!c.getAttribute('viewBox')) c.setAttribute('viewBox', `0 0 ${e.clientWidth || r.width} ${e.clientHeight || r.height}`);
  return new XMLSerializer().serializeToString(c);
}

// --- La place des choses. Firefox a déjà tout placé : on regarde où, et on l'écrit avec les moyens de 1999,
// des tableaux aux colonnes en pour cent. Le moteur de Plume les replie pour la largeur de sa fenêtre.
const en_ligne = d => /^(inline|contents|ruby)/.test(d);

// Un carrousel : ce qui dépasse d'une boîte qui coupe (« overflow: hidden ») ne se voit pas dans Firefox, ni ici
let hors = new WeakSet();
function clos(n) {
  for (let k = 0; k < 4 && n && n !== document.body && n.nodeType === 1; k++, n = n.parentElement) { const o = getComputedStyle(n).overflowX; if (o === 'hidden' || o === 'clip') { const r = cadre(n); return r.width > 100 ? r : null; } if (o !== 'visible') return null; }
  return null;
}

// Les enfants d'une boîte, par rangées de voisins : [[a], [b, c, d], [e]]. null : du texte qui coule, ou une simple pile
function rangees(l, flex, n) {
  const R = [];
  if (l.length < 2) return null;
  const pan = clos(n);
  let haut = null, vus = 0;
  for (const x of l) {
    if (x.nodeType === 3) { if (/\S/.test(x.data)) { if (!flex) return null; } continue; }
    if (x.nodeType !== 1 || SAUTE.has(x.tagName) || x.tagName === 'BR') continue;
    const c = getComputedStyle(x), r = cadre(x);
    if (c.display === 'none' || c.position === 'absolute' || c.position === 'fixed') continue;
    if (c.display === 'contents' || c.display === 'inline' && !/^(IMG|I?FRAME|FRAMESET)$/.test(x.tagName) && !flex) return null;
    if (r.width < 3 || r.height < 3 || cache(x, c)) continue;
    if (pan && (r.left >= pan.right - 3 || r.right <= pan.left + 3)) { hors.add(x); continue; }
    vus++;
    const o = { x, c, r };
    const m = haut && Math.min(haut.b, r.bottom) - Math.max(haut.h, r.top);
    if (haut && m > 0.4 * Math.min(haut.b - haut.h, r.height) && haut.l.every(y => r.left >= y.r.right - 3 || r.right <= y.r.left + 3)) {
      haut.l.push(o); haut.h = Math.min(haut.h, r.top); haut.b = Math.max(haut.b, r.bottom);
    } else R.push(haut = { l: [o], h: r.top, b: r.bottom });
  }
  if (!vus) for (const x of l) hors.delete(x);                    // rien ne resterait : tout garder
  if (vus < 2 || vus > 400 || R.every(x => x.l.length === 1)) return null;
  for (const x of R) x.l.sort((a, b) => a.r.left - b.r.left);
  return R;
}
// Petits voisins serrés (menu, étiquettes) : une ligne de texte, « Accueil | Mars | Lune »
function menu(g) {
  return g.every((o, k) => o.r.height <= 76 && o.r.width <= 260 && !o.x.querySelector('input:not([type=submit]):not([type=button]),select,textarea') && (!k || o.r.left - g[k - 1].r.right < 70)) && g.length > 1;
}
const memes = (a, b) => a.length === b.length && a.every((o, k) => Math.abs(o.r.left - b[k].r.left) < 6);

function poser_rangees(R, S) {
  let s = '', bas = null;
  const L = S.r.left, W = Math.max(1, S.r.width);
  for (let i = 0; i < R.length; i++) {
    const g = R[i].l;
    if (bas !== null && R[i].h - bas > 9) s += '<br>';
    bas = R[i].b;
    if (g.length === 1) { s += lire_noeud(g[0].x, S); continue; }
    if (menu(g) || g.length > 16) {
      let t = '', lien = false;
      for (const o of g) {
        const x = lire_noeud(o.x, { ...S, plat: true }).trim(), a = /<a /.test(x) && !/<(input|img)/.test(x) && x.length < 700;
        if (!x) continue;
        t += (t ? (a && lien ? ' | ' : ' &nbsp;') : '') + x; lien = a;
      }
      const vide = g[0].r.left - L, apres = L + W - g[g.length - 1].r.right;                    // au milieu, à droite : comme dans la page
      const cote = vide > 60 && Math.abs(vide - apres) < 40 + vide / 4 ? 'center' : vide > 120 && apres < vide / 3 ? 'right' : '';
      s += t ? cote ? `<div align=${cote}>${t}</div>` : `<div>${t}</div>` : '';
      continue;
    }
    // des colonnes ; les rangées suivantes aux mêmes abscisses vont dans le même tableau
    const bords = g.map((o, k) => k ? o.r.left : Math.min(o.r.left, L + W));
    const blanc = 100 * (bords[0] - L) / W;                         // la première commence plus loin : une colonne vide la tient
    s += '<table width="100%">';
    for (;; i++) {
      const h = R[i].l;
      s += '<tr>' + (blanc > 4 ? `<td width="${Math.round(blanc)}%"></td>` : '');
      const milieu = !/FRAME/.test(h[0].x.tagName) && h.every(o => Math.abs((o.r.top + o.r.bottom) / 2 - (R[i].h + R[i].b) / 2) < 6);
      h.forEach((o, k) => {
        const g0 = k ? bords[k] : blanc > 4 ? bords[0] : L, d0 = k + 1 < h.length ? bords[k + 1] : L + W, l = Math.max(1, d0 - g0);
        const f = fond_de(o.c, S.fond), T = { ...S, fond: f, align: 'left', r: { left: g0, width: Math.min(l, o.r.width + 24) } };
        s += `<td width="${Math.max(1, Math.round(100 * l / W))}%"${milieu ? ' valign=middle' : ''}${f !== S.fond ? ` bgcolor=${f}` : ''}>${lire_noeud(o.x, T).trim()}</td>`;
      });
      s += '</tr>';
      if (i + 1 < R.length && memes(R[i + 1].l, g)) { bas = R[i + 1].b; continue; }
      break;
    }
    s += '</table>';
  }
  return s;
}

// --- Un élément et ce qu'il contient. S, ce dont les enfants héritent : F formulaire, pre, plat (sur une ligne), clic,
//     fond, encre, corps, gras, ital, align, r (la boîte qui contient : gauche, largeur)
const corps_de = c => { const t = parseFloat(c.fontSize); return t >= 27 ? 6 : t >= 19 ? 4 : t <= 11.5 ? 1 : 3; };
const sens = a => /center/.test(a) ? 'center' : /right|end/.test(a) ? 'right' : a === 'justify' ? 'justify' : 'left';

function lire_noeud(n, S) {
  if (taille > 600000) return '';
  if (n.nodeType === 3) {
    if (S.encre === S.fond || S.invisible) return ' ';                            // écrit de la couleur du fond : pour les moteurs de recherche, pas pour nous
    const s = S.pre ? ech(n.data) : ech(n.data.replace(/[ \t\r\n\f]+/g, ' ')); taille += s.length; return s;
  }
  if (n.nodeType !== 1) return n.nodeType === 11 ? dedans(n, S, null) : '';
  const t = n.tagName.toUpperCase();
  if (SAUTE.has(t) || t === 'INPUT' && n.type === 'hidden' || hors.has(n)) return '';
  const c = getComputedStyle(n);
  const coche = t === 'INPUT' && (n.type === 'checkbox' || n.type === 'radio');         // souvent remplacée par un dessin : la vraie
  if (coche) {                                                    // sans légende visible, elle n'ouvre qu'un menu : non
    if (c.display === 'none' && !(n.labels && [...n.labels].some(x => x.getClientRects().length))) return '';
    if ((c.opacity === '0' || cadre(n).width <= 1) && !(n.labels && [...n.labels].some(x => net(x.innerText) && x.getClientRects().length))) return '';
  } else if (cache(n, c) || c.position === 'absolute' && couvert(n)) return '';
  const vu = c.visibility === 'visible';
  if (!vu && !n.childElementCount) return '';
  if (t === 'BR') return '<br>';
  if (t === 'HR') return '<hr>';
  if (t === 'IFRAME' || t === 'FRAME') return vu ? place_cadre(n) : '';
  const flotte = /left|right/.test(c.float) && !S.plat && S.r && cadre(n).width < 0.6 * S.r.width;
  if (t === 'IMG') return vu ? image(n, flotte ? { ...S, flot: ` align=${c.float}` } : S) : '';
  if (t === 'SVG') return vu ? dessin(n, S) : '';
  if (t === 'VIDEO') return n.poster ? vignette(n.poster, n.clientWidth, n.clientHeight, 'video', S) : '<i>(vidéo : dans Firefox)</i>';
  if (t === 'SELECT' || t === 'TEXTAREA' || t === 'INPUT' && !/^(submit|button|reset|image)$/.test(n.type)) return vu || coche ? champ(n, S.F) : '';
  if (n.isContentEditable && !(n.parentElement && n.parentElement.isContentEditable)) return champ(n, S.F);
  if (t === 'INPUT') return n.type === 'image' && n.src ? `<a href="plume:clic/${cote}${num(n)}">${vignette(n.src, n.width, n.height, n.alt, S)}</a>` : bouton(n, nom_de(n) || 'OK');

  const T = { ...S, flot: '', invisible: !vu }, lien = t === 'A' && n.hasAttribute('href') ? n.getAttribute('href') : null;
  let u = '';
  if (lien !== null) {
    const js = /^\s*(javascript:|#?\s*$|#!)/i.test(lien);
    u = js ? `plume:clic/${cote}${num(n)}` : lien[0] === '#' && !cote ? lien : String(n.href);
    if (js && CROIX.test(net(n.innerText))) return bouton(n, net(n.innerText));
    T.clic = true;
  } else if (!S.clic && (t === 'BUTTON' || t === 'SUMMARY' || /^(button|tab|menuitem|switch)$/.test(n.getAttribute('role') || ''))) {
    const q = nom_de(n);
    if (!n.querySelector('img,input,select,textarea,a[href]') && q.length <= 48) { if (q) return bouton(n, q); }
    u = `plume:clic/${cote}${num(n)}`; T.clic = true;
  } else if (!S.clic && c.cursor === 'pointer' && t !== 'LABEL' && !n.querySelector('a[href],button,input,select,textarea') && n.innerText && n.innerText.length < 100) {      // <div> ou <span> qui se clique
    if (CROIX.test(net(n.innerText))) return bouton(n, net(n.innerText));
    u = `plume:clic/${cote}${num(n)}`; T.clic = true;
  }

  // ce que l'élément change : fond, encre, corps, graisse, sens
  const bloc = !en_ligne(c.display), r = cadre(n), table = t === 'TABLE' && /table/.test(c.display), dans = /^table-(row|cell|header|footer|caption)/.test(c.display) && /^(TR|TD|TH|TBODY|THEAD|TFOOT|CAPTION)$/.test(t);
  T.fond = fond_de(c, S.fond); T.encre = hexa(rvb(c.color)); T.corps = corps_de(c); T.gras = +c.fontWeight >= 600; T.ital = c.fontStyle !== 'normal';
  const mono = /mono|courier|consol|menlo/i.test(c.fontFamily.split(',')[0]);
  T.mono = mono;
  if (bloc && !S.plat) { T.align = sens(c.textAlign); T.r = { left: r.left + parseFloat(c.paddingLeft), width: r.width - parseFloat(c.paddingLeft) - parseFloat(c.paddingRight) }; }
  if (c.whiteSpace.startsWith('pre') || c.whiteSpace === 'break-spaces') T.pre = t === 'PRE' || /\n/.test(n.textContent); else T.pre = false;
  if (t === 'FORM') T.F = num(n);

  let s = dedans(n, T, c);
  if (!/\S/.test(s) && dans && /^(TD|TH)$/.test(t)) return `<td${place_case(n, c, T, S)}></td>`;      // une case vide tient sa colonne
  if (!/\S/.test(s)) {
    const im = /url\("?([^")]+)"?\)/.exec(c.backgroundImage);      // boîte vide, mais une image en fond : un logo, une photo
    if (im && vu && r.width >= 16 && r.height >= 16 && r.width <= 1000 && /^(0% 0%|50% 50%|center|0px 0px)$/.test(c.backgroundPosition) && !im[1].startsWith('data:')) s = vignette(im[1], r.width, r.height, n.getAttribute('aria-label') || n.title || '', S);
    else if (lien !== null && nom_de(n)) s = ech(nom_de(n));
    else return s ? ' ' : '';
  }
  if (bloc && !T.pre) s = s.trim();
  // styles de caractères : seulement ce qui change
  if (T.mono && !S.mono && !T.pre) s = `<tt>${s}</tt>`;
  if (T.gras !== S.gras) s = T.gras ? `<b>${s}</b>` : `<span style="font-weight:400">${s}</span>`;
  if (T.ital !== S.ital) s = T.ital ? `<i>${s}</i>` : `<span style="font-style:normal">${s}</span>`;
  if (/line-through/.test(c.textDecorationLine)) s = `<s>${s}</s>`;
  const teinte = u ? T.encre !== '#0000ee' || S.fond !== '#ffffff' : T.encre !== S.encre;          // un lien ordinaire : le bleu du Mac
  if (T.corps !== S.corps || teinte) s = `<font${T.corps !== S.corps ? ` size=${T.corps}` : ''}${teinte ? ` color=${T.encre}` : ''}>${s}</font>`;
  if (u) s = `<a href="${att(u)}">${s}</a>`;
  if (n.id && ancres.has(n.id)) s = `<a name="${att(n.id)}"></a>` + s;

  if (t === 'TBODY' || t === 'THEAD' || t === 'TFOOT') { if (dans) return s; }
  if (t === 'CAPTION' && dans) return `<caption>${s}</caption>`;
  if (t === 'TR' && dans) return `<tr${T.fond !== S.fond ? ` bgcolor=${T.fond}` : ''}>${s}</tr>`;
  if ((t === 'TD' || t === 'TH') && dans) return `<td${place_case(n, c, T, S)}>${s}</td>`;
  if (table) {
    const d = n.rows.length && n.rows[0].cells[0], f = d && getComputedStyle(d);
    const g = Math.round(100 * r.width / S.r.width), seule = !flotte && S.r.width > 200 && r.left - S.r.left < 8 && g < 97;      // à gauche, plus étroite : elle pourra s'élargir un peu
    s = `<table width="${seule ? Math.max(5, g) : 100}%"${T.fond !== S.fond ? ` bgcolor=${T.fond}` : ''}${f && (parseFloat(f.borderBottomWidth) > 0 && f.borderBottomStyle !== 'none' || parseFloat(f.borderTopWidth) > 0 && f.borderTopStyle !== 'none') ? ' border=1' : ''}>${s}</table>`;
    if (flotte) return `<div style="float:${c.float};width:${Math.round(r.width)}px">${s}</div>`;
    const b = seule ? '' : boite(r, S, 0.97);
    return b ? `<div${b}>${s}</div>` : s;
  }
  if (t === 'FORM') s = `<form method=post action="plume:remplir/${cote}${num(n)}">${s}</form>`;
  if (!bloc || S.plat) return bloc ? ' ' + s + ' ' : s;
  if (t === 'PRE') s = `<pre>${s}</pre>`;
  if (t === 'LI' && c.display === 'list-item' && c.listStyleType !== 'none') return `<li>${s}</li>`;
  if ((t === 'UL' || t === 'OL') && c.display === 'block' && n.querySelector(':scope > li') && getComputedStyle(n.querySelector(':scope > li')).listStyleType !== 'none') return `<${t.toLowerCase()}>${s}</${t.toLowerCase()}>`;
  if (flotte && r.width >= 30) return `<div style="float:${c.float};width:${Math.round(r.width)}px">${T.fond !== S.fond ? `<div bgcolor=${T.fond}>${s}</div>` : s}</div>`;
  const a = (T.align !== S.align ? ` align=${T.align}` : '') + (T.fond !== S.fond ? ` bgcolor=${T.fond}` : '') + boite(r, S, 0.86);
  if (!a && /^<(div|table|ul|ol|form)[ >]/.test(s) && />$/.test(s) && une_boite(s)) return s;        // boîte dans une boîte : une seule
  return `<div${a}>${s}</div>`;
}
function une_boite(s) { return !/<\/(div|table|ul|ol|form)>\s*(<(?!\/)|[^<\s])/.test(s); }
// La case d'un vrai tableau : sa part de la largeur, son sens, son fond
function place_case(n, c, T, S) {
  const b = n.closest('table'), W = b ? cadre(b).width : 0, l = cadre(n).width, a = sens(c.textAlign);
  return (n.colSpan > 1 ? ` colspan=${n.colSpan}` : W > 0 ? ` width="${Math.max(1, Math.round(100 * l / W))}%"` : '') + (n.rowSpan > 1 ? ` rowspan=${n.rowSpan}` : '')
    + (a !== 'left' ? ` align=${a}` : S.align !== 'left' ? ' align=left' : '') + (/middle/.test(c.verticalAlign) ? ' valign=middle' : /bottom/.test(c.verticalAlign) ? ' valign=bottom' : '') + (T.fond !== S.fond ? ` bgcolor=${T.fond}` : '');
}
// Plus étroite que ce qui la contient : « data-b="gauche largeur" », en pour cent
function boite(r, S, seuil) {
  if (!S.r || S.r.width < 200 || r.width < 60 || r.width > seuil * S.r.width) return '';
  const g = Math.max(0, Math.round(100 * (r.left - S.r.left) / S.r.width));
  return ` data-b="${Math.min(95, g)} ${Math.max(5, Math.round(100 * r.width / S.r.width))}"`;
}
// Un cadre est une autre page : fond.js mettra la sienne ici. Les régies de publicité restent dehors.
function place_cadre(n) {
  const r = cadre(n);
  if (r.width < 60 || r.height < 20 || /doubleclick|googlesyndication|adnxs|taboola|outbrain|criteo|amazon-adsystem|adservice|rubicon|pubmatic|recaptcha/i.test(n.src || '')) return '';
  let f = -1; try { f = browser.runtime.getFrameId(n); } catch (x) { }
  return f > 0 ? `\u0002${f}\u0002` : '';
}

function dedans(n, S, c) {
  const o = n.nodeType === 1 && n.openOrClosedShadowRoot;         // composants web (Reddit, archive.org) : ce qui est montré
  const l = o ? o.childNodes : n.tagName === 'SLOT' && n.assignedNodes().length ? n.assignedNodes() : n.childNodes;
  const vrai = c && /^(TABLE|TBODY|THEAD|TFOOT|TR)$/.test(n.tagName) && /^table/.test(c.display);
  if (c && !S.pre && !S.plat && !vrai && l.length > 1) {
    const flex = /flex|grid/.test(c.display), R = rangees(l, flex, n);
    if (R) {
      let s = poser_rangees(R, S);
      for (const x of l) if (x.nodeType === 1 && /absolute|fixed/.test(getComputedStyle(x).position)) s += lire_noeud(x, S);     // posés par-dessus : après
      return s;
    }
  }
  let s = '', bas = null;
  for (const f of l) {
    if (vrai && f.nodeType === 3) continue;                        // les blancs entre deux rangées
    const x = lire_noeud(f, S);
    if (!x) continue;
    if (f.nodeType === 1 && !S.plat && !vrai && !S.pre && /\S/.test(x)) {          // l'espace entre deux blocs, s'il se voit
      const d = getComputedStyle(f);
      if (!en_ligne(d.display) && !/absolute|fixed/.test(d.position) && d.float === 'none') { const r = cadre(f), h = r.top + (parseFloat(d.paddingTop) || 0); if (bas !== null && h - bas > 9 && !/<br>$/.test(s)) s += '<br>'; bas = r.bottom - (parseFloat(d.paddingBottom) || 0); }
    } else if (f.nodeType === 3 && /\S/.test(f.data)) bas = null;
    s += x;
  }
  if (S.pre && n.tagName !== 'PRE' && c && !S.plat && !/<(div|pre|table)/.test(s) && !(n.closest && n.closest('pre'))) s = s.replace(/\n/g, '<br>');
  return s;
}

// Une boîte ouverte par-dessus la page (consentement, connexion) : en tête, sinon elle attendrait tout en bas, sans être vue
function devant(S) {
  let e = document.elementFromPoint(innerWidth / 2, innerHeight / 2), h = null;
  for (; e && e !== document.body; e = e.parentElement) if (e.tagName === 'DIALOG' || getComputedStyle(e).position === 'fixed') h = e;
  if (!h || !h.contains || h.innerText.length > 0.5 * document.body.innerText.length + 400) return '';
  const s = lire_noeud(h, S);
  if (!/\S/.test(s)) return '';
  hors.add(h);
  return s + '<hr>';
}

function lire(cadre_no) {
  const b = document.body;
  if (!b) return '';
  cote = cadre_no ? cadre_no + '.' : '';
  cases = new Map(); hors = new WeakSet(); taille = 0; dessins = 0; sale = false; quand = performance.now();
  for (const a of document.querySelectorAll('a[href^="#"]')) { const h = a.getAttribute('href').slice(1); if (h) try { ancres.add(decodeURIComponent(h)); } catch (x) { } }
  const c = getComputedStyle(b), fond = fond_page = fond_de(c, fond_de(getComputedStyle(document.documentElement), '#ffffff')), encre = hexa(rvb(c.color)), r = cadre(b);
  const S = { F: 0, pre: false, plat: false, clic: null, fond, encre, corps: 3, gras: false, ital: false, mono: false, align: 'left', flot: '', r: { left: r.left, width: r.width || innerWidth } };
  // Un formulaire autour de tout : les champs et les boutons qui n'en ont pas (ils ne servent qu'aux scripts)
  const s = `<form method=post action="plume:remplir/${cote}0">${devant(S)}${lire_noeud(b, S)}</form>`;
  return cadre_no ? `<div bgcolor=${fond}><font color=${encre}>${s}</font></div>` : `<title>${ech(net(document.title) || location.host)}</title><body data-ff=1 bgcolor=${fond} text=${encre}>${s}</body>`;
}
function page(cadre_no) { const h = lire(cadre_no); if (h !== dernier) { dernier = h; v++; } return { v, html: h, url: location.href, fond: fond_page }; }

// Un lien vers un autre cadre du site (« target=page ») se clique ; vers une fenêtre neuve, non : il s'ouvrira dans l'onglet
function ici(t) { if (!t || /^_(self|parent|top)$/i.test(t)) return true; for (let k = 0; k < top.length; k++) try { if (top[k].name === t) return true; } catch (x) { } return false; }
const dire = (e, ...n) => { for (const x of n) e.dispatchEvent(new Event(x, { bubbles: true })); };
function cliquer(e) {
  const o = { bubbles: true, cancelable: true, composed: true, view: window };
  e.dispatchEvent(new PointerEvent('pointerdown', o)); e.dispatchEvent(new MouseEvent('mousedown', o));
  e.dispatchEvent(new PointerEvent('pointerup', o)); e.dispatchEvent(new MouseEvent('mouseup', o));
  e.click();
}
function ecrire(e, s) {
  if (e.isContentEditable && !('value' in e)) {
    if (e.innerText.trim() === s.trim()) return false;
    e.focus(); getSelection().selectAllChildren(e); document.execCommand('insertText', false, s);
    if (e.innerText.trim() !== s.trim()) { e.textContent = s; e.dispatchEvent(new InputEvent('input', { bubbles: true, inputType: 'insertText', data: s })); }
    return true;
  }
  if (e.value.replace(/\r\n/g, '\n') === s) return false;
  const P = e.tagName === 'TEXTAREA' ? HTMLTextAreaElement : HTMLInputElement;
  e.focus(); Object.getOwnPropertyDescriptor(P.prototype, 'value').set.call(e, s); dire(e, 'input', 'change'); return true;
}
// l : les champs, comme un navigateur les enverrait, puis ce qui a été fait :
//   le nom d'un bouton : pressé ;  e=12 : touche Retour dans le champ 12 ;  x=1 : un choix a changé, sans valider
function remplir(F, l) {
  let b = null;
  const la = new Set();
  for (const [k, val] of l) {
    const e = de(k[0] === 'r' ? +val : +k);
    la.add(+k);
    if (!e || e.disabled) continue;
    if (e.tagName === 'SELECT') { if (e.selectedIndex !== +val) { e.selectedIndex = +val; dire(e, 'input', 'change'); } }
    else if (e.type === 'checkbox' || e.type === 'radio') { if (!e.checked) e.click(); }
    else if (e.tagName === 'TEXTAREA' || e.isContentEditable || e.tagName === 'INPUT' && !/^(submit|button|reset|image)$/.test(e.type)) {
      if (e.type === 'password' && !val) continue;                                          // vide ici : Firefox garde le sien
      ecrire(e, val.replace(/\r\n?/g, '\n'));
    } else b = e;
  }
  for (const n of cases.get(F) || []) { const e = de(n); if (e && e.checked && !la.has(n)) e.click(); }
  const n = l.find(x => x[0] === 'e'), t = n && de(+n[1]);
  if (b) return cliquer(b);
  if (!t) return;
  t.focus();
  const o = { key: 'Enter', code: 'Enter', keyCode: 13, which: 13, bubbles: true, cancelable: true, composed: true };
  const suite = t.dispatchEvent(new KeyboardEvent('keydown', o)) && t.dispatchEvent(new KeyboardEvent('keypress', o));
  if (suite && t.form) { const q = t.form.querySelector('button:not([type=button]):not([type=reset]),input[type=submit],input[type=image]'); t.form.requestSubmit(q && !q.disabled ? q : undefined); }
  t.dispatchEvent(new KeyboardEvent('keyup', o));
}

browser.runtime.onMessage.addListener(m => {
  switch (m.op) {
  case 'etat': return Promise.resolve({ doc, pret: document.readyState !== 'loading' && !!document.body, calme: performance.now() - bouge });
  case 'page': no_cadre = m.cadre || 0; return Promise.resolve(page(no_cadre));
  case 'version': if (dernier && sale && performance.now() - quand > 1500) page(no_cadre); return Promise.resolve({ v });
  case 'dessin': { const e = de(m.n); return Promise.resolve(e ? tracer(e) : null); }
  case 'suivre': {
    const u = m.u.split('#')[0];
    for (const a of document.links) if (a.href.split('#')[0] === u && ici(a.target) && !a.hasAttribute('download') && a.getClientRects().length) { cliquer(a); return Promise.resolve({ fait: true }); }
    return Promise.resolve({ fait: false });
  }
  case 'clic': { const e = de(m.n); if (e) cliquer(e); return Promise.resolve({ fait: !!e }); }
  case 'remplir': remplir(m.f, m.v); return Promise.resolve({ fait: true });
  }
});
}
undefined;
