// Service worker do Microclima: instalação, notificações e página offline.
//
// A API nunca passa pelo cache: dado de sensor velho mostrado como atual seria
// pior do que uma tela dizendo que não há conexão.
const CACHE = 'microclima-v2';
const CASCA = ['/', '/estilo.css', '/app.js', '/manifest.webmanifest', '/icones/icone.svg', '/icones/icone-192.png'];

self.addEventListener('install', (e) => {
  e.waitUntil(caches.open(CACHE).then((c) => c.addAll(CASCA)).then(() => self.skipWaiting()));
});

self.addEventListener('activate', (e) => {
  e.waitUntil(caches.keys()
    .then((nomes) => Promise.all(nomes.filter((n) => n !== CACHE).map((n) => caches.delete(n))))
    .then(() => self.clients.claim()));
});

self.addEventListener('fetch', (e) => {
  const url = new URL(e.request.url);
  if (e.request.method !== 'GET' || url.origin !== self.location.origin || url.pathname.startsWith('/api/')) return;
  // Rede primeiro: a versão nova do app chega sem o usuário limpar nada.
  // O cache só responde quando não há rede.
  e.respondWith(fetch(e.request).then((r) => {
    if (r.ok) { const copia = r.clone(); caches.open(CACHE).then((c) => c.put(e.request, copia)); }
    return r;
  }).catch(() => caches.match(e.request).then((r) => r ?? caches.match('/'))));
});

self.addEventListener('push', (e) => {
  let n = {};
  try { n = e.data?.json() ?? {}; } catch { n = { corpo: e.data?.text() }; }
  e.waitUntil(self.registration.showNotification(n.titulo || 'Microclima', {
    body: n.corpo || '',
    tag: n.etiqueta || 'microclima',   // mesma etiqueta: a nova substitui a antiga
    renotify: true,
    icon: '/icones/icone-192.png',
    badge: '/icones/selo-96.png',
    data: { url: '/#/alertas' },
  }));
});

self.addEventListener('notificationclick', (e) => {
  e.notification.close();
  const destino = e.notification.data?.url || '/';
  e.waitUntil(self.clients.matchAll({ type: 'window', includeUncontrolled: true }).then((janelas) => {
    for (const j of janelas) if ('focus' in j) { j.navigate?.(destino); return j.focus(); }
    return self.clients.openWindow(destino);
  }));
});
