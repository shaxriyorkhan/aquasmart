/* AquaSmart service worker: ilova qobig'i oflayn ishlaydi, ob-havo tarmoqdan (bo'lmasa keshdan) olinadi */
const VER = "aquasmart-v4-1";
const SHELL = ["./", "./index.html", "./manifest.webmanifest", "./icons/icon-192.png", "./icons/icon-512.png", "./icons/maskable-512.png", "./icons/apple-touch-icon.png"];

self.addEventListener("install", e => {
  e.waitUntil(caches.open(VER).then(c => c.addAll(SHELL)).then(() => self.skipWaiting()));
});

self.addEventListener("activate", e => {
  e.waitUntil(caches.keys().then(ks => Promise.all(ks.filter(k => k !== VER).map(k => caches.delete(k)))).then(() => self.clients.claim()));
});

self.addEventListener("fetch", e => {
  const req = e.request;
  if (req.method !== "GET") return;
  const url = new URL(req.url);

  /* ob-havo: avval tarmoq, bo'lmasa oxirgi saqlangan javob */
  if (url.hostname === "api.open-meteo.com") {
    e.respondWith(fetch(req).then(r => { const cp = r.clone(); caches.open(VER).then(c => c.put(req, cp)); return r; }).catch(() => caches.match(req)));
    return;
  }

  /* shriftlar: keshdan, yo'q bo'lsa tarmoqdan olib saqlash */
  if (url.hostname === "fonts.googleapis.com" || url.hostname === "fonts.gstatic.com") {
    e.respondWith(caches.match(req).then(m => m || fetch(req).then(r => { const cp = r.clone(); caches.open(VER).then(c => c.put(req, cp)); return r; })));
    return;
  }

  if (url.origin !== location.origin) return;

  /* sahifa: avval tarmoq (yangilanish tez yetib keladi), internet bo'lmasa kesh */
  if (req.mode === "navigate") {
    e.respondWith(fetch(req).then(r => { const cp = r.clone(); caches.open(VER).then(c => c.put("./index.html", cp)); return r; }).catch(() => caches.match("./index.html")));
    return;
  }

  /* boshqa fayllar: kesh, keyin tarmoq */
  e.respondWith(caches.match(req).then(m => m || fetch(req).then(r => { if (r.ok) { const cp = r.clone(); caches.open(VER).then(c => c.put(req, cp)); } return r; })));
});
