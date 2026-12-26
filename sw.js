// the page itself: network first (an updated app arrives at the next visit), cache when offline; other files: cache first.
// The app works offline after the first visit (the fonts fall back to system fonts)
const V = 'exospace-mobile-rev131';
const FILES = ["./","./index.html","./ear.html","./n1n2.html","./manifest.webmanifest","./icon.svg","./icon-180.png","./icon-192.png","./icon-512.png"];
self.addEventListener('install', (e) => { e.waitUntil(caches.open(V).then((c) => c.addAll(FILES).then(() => Promise.all(["./asmr.html"].map((f) => c.add(f).catch(() => null))))).then(() => self.skipWaiting())); });
self.addEventListener('activate', (e) => { e.waitUntil(caches.keys().then((ks) => Promise.all(ks.filter((k) => k !== V).map((k) => caches.delete(k)))).then(() => self.clients.claim())); });
self.addEventListener('fetch', (e) => {
  if (e.request.method !== 'GET') return;
  if (e.request.mode === 'navigate') {
    const pn = new URL(e.request.url).pathname, page = ['ear.html', 'n1n2.html', 'asmr.html', 'about.html', 'menya.html'].map((f) => './' + f).find((f) => pn.endsWith(f.slice(1))) || './index.html';   // each page under its own name
    // no-cache: ask the server every time (GitHub Pages lets browsers keep the page for 10 minutes, so an update
    // could take that long to show); unchanged pages come back as a quick 304
    e.respondWith(fetch(e.request.url, { cache: 'no-cache', credentials: 'same-origin' }).then((r) => { if (r.ok) { const cp = r.clone(); caches.open(V).then((c) => c.put(page, cp)); } return r; })
      .catch(() => caches.match(page)));
    return;
  }
  e.respondWith(caches.match(e.request).then((hit) => hit || fetch(e.request).then((r) => {
    if (r.ok && new URL(e.request.url).origin === location.origin) { const cp = r.clone(); caches.open(V).then((c) => c.put(e.request, cp)); }
    return r;
  })));
});
