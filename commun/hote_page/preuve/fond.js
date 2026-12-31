const port = browser.runtime.connectNative('plume_relais');
port.onMessage.addListener(async m => {
  let r;
  try {
    if (m.op === 'onglets') r = (await browser.tabs.query({})).map(t => ({id: t.id, titre: t.title, url: t.url, actif: t.active, etat: t.status}));
    else if (m.op === 'ouvrir') r = (await browser.tabs.create({url: m.url, active: false})).id;
    else if (m.op === 'fermer') r = await browser.tabs.remove(m.id);
    else r = await browser.tabs.sendMessage(m.id, m);
  } catch (e) { r = {erreur: String(e)}; }
  port.postMessage({n: m.n, r});
});
