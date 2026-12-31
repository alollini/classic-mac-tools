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
let cases = new Map(), sale = true, bouge = performance.now(), v = 0, dernier = '', quand = -1e9;
new MutationObserver(() => { sale = true; bouge = performance.now(); }).observe(document,
  { subtree: true, childList: true, characterData: true, attributes: true, attributeFilter: ['class', 'style', 'hidden', 'src', 'open', 'aria-expanded', 'value'] });

const SAUTE = new Set('SCRIPT STYLE NOSCRIPT TEMPLATE SVG CANVAS IFRAME OBJECT AUDIO HEAD LINK META DATALIST OPTION'.split(' '));
const INTACT = new Set('B STRONG I EM U S CODE KBD SUB SUP BIG SMALL PRE H1 H2 H3 H4 H5 H6 DL DT DD BLOCKQUOTE TABLE TR TD TH CAPTION'.split(' '));
const ech = s => String(s).replace(/&/g, '&amp;').replace(/</g, '&lt;'), att = s => ech(s).replace(/"/g, '&quot;');
const net = s => String(s || '').replace(/\s+/g, ' ').trim();
const cadre = e => e.getBoundingClientRect();
let taille = 0, ancres = new Set();

function cache(e, c) {                                            // caché, ou réservé aux lecteurs d'écran
  if (c.display === 'none') return true;
  const hors = c.position === 'absolute' || c.position === 'fixed';
  if (c.opacity === '0' && hors) return true;                     // sinon : apparaît au défilement, donc à montrer
  if (!hors && c.overflowX !== 'hidden') return false;
  if (c.clip === 'rect(0px, 0px, 0px, 0px)' || /^inset\((50|100)%/.test(c.clipPath)) return true;
  const r = cadre(e);
  return (r.width <= 1 || r.height <= 1) && c.overflowX !== 'visible' || hors && r.width > 0 && (r.right <= 0 || r.bottom + scrollY <= 0);
}

const nom_de = e => net(e.innerText) || net(e.value && e.tagName === 'INPUT' ? e.value : '') || net(e.getAttribute('aria-label') || e.title || e.alt || (e.querySelector('img[alt],[aria-label],[title]') || { getAttribute: () => '' }).getAttribute('alt') || '');
const bouton = (e, t) => `<input type=submit name=${num(e)}${e.disabled ? ' disabled' : ''} value="${att(t.slice(0, 60))}">`;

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
  if (y === 'password') return `<input type=password name=${n}${d} size=20 placeholder="${e.value ? 'rempli par Firefox' : att(e.placeholder)}">`;   // jamais sa valeur
  return `<input type=text name=${n}${d} size=${Math.min(60, Math.max(6, Math.round(e.clientWidth / 8) || e.size))} value="${att(e.value)}" placeholder="${att(e.placeholder || e.getAttribute('aria-label') || '')}">`;
}

function image(e) {
  let u = e.currentSrc || e.src || '';
  const d = e.dataset || {};
  if (!u || u.startsWith('data:')) u = d.src || d.lazySrc || d.original || (d.srcset || '').split(' ')[0] || '';
  if (!u || u.startsWith('data:')) return '';
  try { u = new URL(u, document.baseURI).href; } catch (x) { return ''; }
  const l = e.width || e.clientWidth, h = e.height || e.clientHeight;
  return l > 2 || !e.complete ? `<img src="${att(u)}"${l > 2 && h > 2 ? ` width=${l} height=${h}` : ''} alt="${att(net(e.alt))}">` : '';
}

// Des éléments posés l'un à côté de l'autre (menu, barre) : « Accueil | Mars | Lune », et non une pile
function en_rang(e, c) {
  if (e.childElementCount < 2 || e.childElementCount > 40) return false;
  const flex = /flex$/.test(c.display) && c.flexDirection.startsWith('row');
  if (!flex && !/^(UL|OL|NAV|DIV|P)$/.test(e.tagName)) return false;
  if (!flex) for (const f of e.childNodes) if (f.nodeType === 3 && /[^\s|·•\/>,]/.test(f.data)) return false;      // une phrase, avec des liens dedans
  let y = null, n = 0;
  for (const f of e.children) {
    const r = cadre(f);
    if (r.width < 2 || r.height < 2) continue;
    if (r.height > 120 || r.height > 64 && r.width > 220) return false;                  // des blocs, pas un menu
    const m = r.top + r.height / 2;
    if (y !== null && Math.abs(m - y) > 14) { if (!flex || c.flexWrap === 'nowrap') return false; }
    else n++;
    y = m;
    if (!flex && /^(block|list-item)$/.test(getComputedStyle(f).display) && getComputedStyle(f).float === 'none') return false;
  }
  return n > 1;
}

function lire_noeud(n, F, pre, plat, clic) {
  if (taille > 600000) return '';
  if (n.nodeType === 3) { const s = pre ? ech(n.data) : ech(n.data.replace(/[ \t\r\n\f]+/g, ' ')); taille += s.length; return s; }
  if (n.nodeType !== 1 && n.nodeType !== 11) return '';
  const t = (n.tagName || '').toUpperCase();
  if (SAUTE.has(t) || t === 'INPUT' && n.type === 'hidden') return '';
  let c = null;
  if (n.nodeType === 1) {
    c = getComputedStyle(n);
    const coche = t === 'INPUT' && (n.type === 'checkbox' || n.type === 'radio');         // souvent remplacée par un dessin : la vraie
    if (coche) {                                                  // sans légende visible, elle n'ouvre qu'un menu : non
      if (c.display === 'none' && !(n.labels && [...n.labels].some(x => x.getClientRects().length))) return '';
      if ((c.opacity === '0' || cadre(n).width <= 1) && !(n.labels && [...n.labels].some(x => net(x.innerText) && x.getClientRects().length))) return '';
    } else if (cache(n, c)) return '';
    const vu = c.visibility === 'visible';
    if (!vu && !n.childElementCount) return '';
    if (t === 'BR') return '<br>';
    if (t === 'HR') return '<hr>';
    if (t === 'IMG') return vu ? image(n) : '';
    if (t === 'VIDEO') return n.poster ? `<img src="${att(n.poster)}" width=${n.clientWidth} height=${n.clientHeight} alt="video">` : '<i>(vidéo : dans Firefox)</i>';
    if (t === 'SELECT' || t === 'TEXTAREA' || t === 'INPUT' && !/^(submit|button|reset|image)$/.test(n.type)) return vu || coche ? champ(n, F) : '';
    if (n.isContentEditable && !(n.parentElement && n.parentElement.isContentEditable)) return champ(n, F);
    if (t === 'INPUT') return bouton(n, nom_de(n) || 'OK');
    const lien = t === 'A' && n.hasAttribute('href') ? n.getAttribute('href') : null;
    if (lien === null && !clic && (t === 'BUTTON' || t === 'SUMMARY' || /^(button|tab|menuitem|switch)$/.test(n.getAttribute('role') || ''))) {
      const q = nom_de(n);
      if (!n.querySelector('img,input,select,textarea,a[href]') && q.length <= 48) return q ? bouton(n, q) : '';
      clic = n;
    } else if (lien === null && !clic && c.cursor === 'pointer' && t !== 'LABEL' && !n.querySelector('a[href],button,input,select,textarea') && n.innerText && n.innerText.length < 100) clic = n;   // <div> qui se clique
    else clic = null;
    if (lien !== null) {
      const js = /^\s*(javascript:|#?\s*$|#!)/i.test(lien);
      const u = js ? 'plume:clic/' + num(n) : lien[0] === '#' ? lien : String(n.href);
      if (lien[0] === '#' && !js) ancres.add(decodeURI(lien.slice(1)));
      const d = dedans(n, F, pre, plat, true, c) || ech(nom_de(n));
      return d.trim() ? `<a href="${att(u)}">${d}</a>` : '';
    }
  }
  let s = dedans(n, F, pre, plat, clic, c);
  if (!c) return s;
  if (!/\S/.test(s)) return t === 'TD' || t === 'TH' ? `<td${etendue(n)}></td>` : s ? ' ' : '';      // une case vide tient sa colonne
  if (!pre && !/^(inline|contents|ruby)/.test(c.display)) s = s.trim();
  if (clic === n) s = `<a href="plume:clic/${num(n)}">${s}</a>`;
  if (n.id && ancres.has(n.id)) s = `<a name="${att(n.id)}"></a>` + s;
  if (t === 'FORM') { return `<form method=post action="plume:remplir/${num(n)}">${s}</form>`; }
  if (INTACT.has(t) && !(plat && /^(H|DL|DT|DD|T|C|BL|PRE)/.test(t) && t !== 'CODE')) return `<${t.toLowerCase()}${etendue(n)}>${s}</${t.toLowerCase()}>`;
  const bloc = !/^(inline|contents|ruby)/.test(c.display);
  if (!bloc || plat) { if (+c.fontWeight >= 600 && n.parentElement && +getComputedStyle(n.parentElement).fontWeight < 600) s = `<b>${s}</b>`; return bloc ? ' ' + s + ' ' : s; }
  if ((t === 'UL' || t === 'OL' || t === 'LI') && c.listStyleType !== 'none' && c.display !== 'flex') return `<${t.toLowerCase()}>${s}</${t.toLowerCase()}>`;
  if (t === 'P') return c.textAlign === 'center' ? `<p align=center>${s}</p>` : `<p>${s}</p>`;
  if (/^<(div|p|table|ul|form)[ >]/.test(s) && c.textAlign !== 'center' && />$/.test(s) && !/<\/(div|p|table|ul|form)>\s*<(?!\/)|<\/(div|p|table|ul|form)>\s*[^<\s]/.test(s)) return s;        // boîte dans une boîte : une seule
  return c.textAlign === 'center' ? `<div align=center>${s}</div>` : `<div>${s}</div>`;
}
const etendue = n => n.tagName === 'TD' || n.tagName === 'TH' ? (n.colSpan > 1 ? ` colspan=${n.colSpan}` : '') + (n.rowSpan > 1 ? ` rowspan=${n.rowSpan}` : '') : '';

function dedans(n, F, pre, plat, clic, c) {
  if (c && !pre && /^(pre|break-spaces)/.test(c.whiteSpace || '')) pre = n.tagName === 'PRE' || /\n/.test(n.textContent);
  if (n.tagName === 'FORM') F = num(n);
  const o = n.nodeType === 1 && n.openOrClosedShadowRoot;         // composants web (Reddit, archive.org) : ce qui est montré
  const l = o ? o.childNodes : n.tagName === 'SLOT' && n.assignedNodes().length ? n.assignedNodes() : n.childNodes;
  if (c && !o && !pre && !plat && en_rang(n, c)) {
    let s = '', lien = false;
    for (const f of l) {
      const x = lire_noeud(f, F, pre, true, clic);
      if (!/\S/.test(x)) continue;
      const a = /<a |<a>/.test(x) && x.length < 600;
      s += (s ? (a && lien ? ' | ' : ' &nbsp;') : '') + x.trim(); lien = a;
    }
    return s;
  }
  let s = '';
  for (const f of l) s += lire_noeud(f, F, pre, plat, clic);
  if (pre && n.tagName !== 'PRE' && c && n.nodeType === 1 && !plat && !/<(div|p|pre)/.test(s)) s = s.replace(/\n/g, '<br>');
  return s;
}

function lire() {
  if (!document.body) return '';
  cases = new Map(); taille = 0; sale = false; quand = performance.now();
  for (const a of document.querySelectorAll('a[href^="#"]')) { const h = a.getAttribute('href').slice(1); if (h) try { ancres.add(decodeURIComponent(h)); } catch (x) { } }
  // Un formulaire autour de tout : les champs et les boutons qui n'en ont pas (ils ne servent qu'aux scripts)
  return `<title>${ech(net(document.title) || location.host)}</title><form method=post action="plume:remplir/0">${lire_noeud(document.body, 0, false, false, null)}</form>`;
}
function page() { const h = lire(); if (h !== dernier) { dernier = h; v++; } return { v, html: h, url: location.href }; }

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
  case 'page': return Promise.resolve(page());
  case 'version': if (v && sale && performance.now() - quand > 1500) page(); return Promise.resolve({ v });
  case 'suivre': {
    const u = m.u.split('#')[0];
    for (const a of document.links) if (a.href.split('#')[0] === u && (!a.target || a.target === '_self') && !a.hasAttribute('download') && a.getClientRects().length) { cliquer(a); return Promise.resolve({ fait: true }); }
    return Promise.resolve({ fait: false });
  }
  case 'clic': { const e = de(m.n); if (e) cliquer(e); return Promise.resolve({ fait: !!e }); }
  case 'remplir': remplir(m.f, m.v); return Promise.resolve({ fait: true });
  }
});
}
undefined;
