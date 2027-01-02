// La page telle que Firefox la connaît (scripts passés, styles calculés) -> HTML réduit : ce qui se voit, rien d'autre
const GARDE = new Set('A B STRONG I EM U S CODE PRE KBD SMALL BR HR P H1 H2 H3 H4 H5 H6 UL OL LI DL DT DD BLOCKQUOTE TABLE TR TD TH FORM LABEL'.split(' '));
const SAUTE = new Set('SCRIPT STYLE NOSCRIPT TEMPLATE SVG CANVAS IFRAME OBJECT VIDEO AUDIO HEAD LINK META'.split(' '));
let nums = [];
const ech = s => s.replace(/&/g, '&amp;').replace(/</g, '&lt;'), att = s => ech(s).replace(/"/g, '&quot;');
function champ(e, o) {
  const k = nums.push(e) - 1, t = e.tagName, d = e.disabled ? ' disabled' : '';
  if (t === 'SELECT') { o.push(`<select data-p=${k}${d}>`); for (const x of e.options) o.push(`<option${x.selected ? ' selected' : ''}>${ech(x.text)}</option>`); o.push('</select>'); }
  else if (t === 'TEXTAREA') o.push(`<textarea data-p=${k}${d} rows=${e.rows}>${ech(e.value)}</textarea>`);
  else if (t === 'BUTTON') o.push(`<button data-p=${k}${d}>${ech(e.innerText.trim() || e.getAttribute('aria-label') || e.title || '')}</button>`);
  else o.push(`<input data-p=${k}${d} type=${e.type}${e.checked ? ' checked' : ''} size=${e.size} value="${e.type === 'password' ? '' : att(e.value)}" placeholder="${att(e.placeholder || '')}">`);
}
function suivre(n, o) {
  if (n.nodeType === 3) { if (n.data) o.push(ech(n.data)); return; }
  if (n.nodeType !== 1 && n.nodeType !== 11) return;
  const t = (n.tagName || '').toUpperCase();
  if (SAUTE.has(t) || t === 'INPUT' && n.type === 'hidden') return;
  let c = null, ouv = '';
  if (n.nodeType === 1) {
    c = getComputedStyle(n);
    if (c.display === 'none' || c.opacity === '0') return;
    const cache = c.visibility !== 'visible';
    if (t === 'IMG') { if (!cache && n.width > 2) o.push(`<img src="${att(n.currentSrc || n.src)}" width=${n.width} height=${n.height} alt="${att(n.alt)}">`); return; }
    if (t === 'INPUT' || t === 'SELECT' || t === 'TEXTAREA' || t === 'BUTTON') { if (!cache) champ(n, o); return; }
    if (cache && !n.children.length) return;
    const bloc = !/^(inline|contents|ruby)/.test(c.display);
    if (GARDE.has(t)) { ouv = t.toLowerCase(); o.push('<' + ouv + (t === 'A' && n.href ? ` data-p=${nums.push(n) - 1} href="${att(String(n.href))}"` : '') + '>'); }
    else if (bloc) { ouv = 'div'; o.push(c.textAlign === 'center' ? '<div align=center>' : '<div>'); }
  }
  const ombre = n.nodeType === 1 && n.openOrClosedShadowRoot;            // composants web (Reddit, archive.org) : ce qui est montré
  const enfants = ombre ? ombre.childNodes : t === 'SLOT' && n.assignedNodes().length ? n.assignedNodes() : n.childNodes;
  for (const f of enfants) suivre(f, o);
  if (ouv && ouv !== 'br' && ouv !== 'hr') o.push('</' + ouv + '>');
}
browser.runtime.onMessage.addListener(async m => {
  if (m.op === 'page') { const t0 = performance.now(); nums = []; const o = []; suivre(document.body, o);
    let h = o.join('').replace(/[ \t\r\n]+/g, ' '), v; do { v = h; h = h.replace(/<(div|b|i|em|strong|small|p|li|ul)[^>]*> ?<\/\1>/g, ''); } while (v !== h);
    return {ms: performance.now() - t0, html: h, elements: document.getElementsByTagName('*').length, brut: document.documentElement.outerHTML.length, robot: navigator.webdriver, cache: document.hidden}; }
  const e = nums[m.p]; if (!e || !e.isConnected) return {erreur: 'parti'};
  if (m.op === 'saisir') { const P = e.tagName === 'TEXTAREA' ? HTMLTextAreaElement : HTMLInputElement; Object.getOwnPropertyDescriptor(P.prototype, 'value').set.call(e, m.v);
    e.dispatchEvent(new Event('input', {bubbles: true})); e.dispatchEvent(new Event('change', {bubbles: true})); return {v: e.value}; }
  if (m.op === 'clic') { e.click(); return {}; }
});
