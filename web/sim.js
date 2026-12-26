/* Abfahrtstafel im Browser: derselbe Zeichencode wie auf dem Board (WebAssembly), mit Beispieldaten.
   window.TAFEL_WASM (base64) setzt tools/gen_pages.py davor. */
window.TafelSim = function () {
  var self = this, ex = null, idx = {};
  function mem() { return new Uint8Array(ex.memory.buffer); }
  function str(p) { var m = mem(), e = p; while (m[e]) { e++; } return new TextDecoder().decode(m.subarray(p, e)); }
  function put() {
    var b = new TextEncoder().encode(Array.prototype.map.call(arguments, function (s) { return String(s || '').slice(0, 150); }).join('\0') + '\0\0');
    mem().set(b.subarray(0, 1000), ex.text());
  }
  var now = function () { return Math.floor(Date.now() / 1000); }, ms = function () { return performance.now() >>> 0; };
  self.keys = function () { return Object.keys(idx); };
  self.param = function (k) { var i = idx[k]; return [ex.get(i), ex.limit(i, 0), ex.limit(i, 1), ex.limit(i, 2)]; };
  self.set = function (k, v) { if (k in idx) { ex.set(idx[k], v | 0); } };
  self.net = function (ssid, ap) { put(ssid); ex.netinfo(ssid ? 1 : 0, ap ? 1 : 0); };
  self.stops = function (l) { ex.stopsNew(); l.forEach(function (s) { put(s.id, s.name, s.lines, s.dirs); ex.stopAdd(s.modes, s.walk); }); ex.stopsSet(); };
  /* Linien einer Haltestelle: [[Linie, Verkehrsmittel, Ziel, Takt in Minuten, Gleis], …], Abfahrtsminute je Fahrtziel fest gewürfelt */
  self.services = function (id, list) {
    put(id); ex.demoNew();
    list.forEach(function (s) {
      var h = 7, t = id + s[0] + s[2];
      for (var i = 0; i < t.length; i++) { h = (h * 31 + t.charCodeAt(i)) >>> 0; }
      put(id, s[0], s[2], s[4]); ex.demoLine(s[1], s[3], h % s[3]);
    });
  };
  self.press = function (key, long) { ex.button(key === 'boot' ? 1 : 0, long ? 1 : 0, now(), ms()); };
  self.current = function () { return ex.current(); };
  self.info = function () { return { deps: ex.count(), live: ex.live(), age: ex.age(now()), dark: ex.dark(now(), ms()) }; };
  self.frame = function () { var n = ex.render(now(), ms()), p = ex.pixels(); return mem().slice(p, p + n); };
  self.ready = Promise.resolve().then(function () {
    var bytes = Uint8Array.from(atob(window.TAFEL_WASM), function (c) { return c.charCodeAt(0); });
    return WebAssembly.instantiate(bytes, {});
  }).then(function (r) {
    ex = r.instance.exports;
    if (ex._initialize) { ex._initialize(); }
    for (var i = 0; i < ex.params(); i++) { idx[str(ex.key(i))] = i; }
    return self;
  });
};
/* Bilddaten (Anzahl, RGB565) auf ein Canvas 320x170 malen */
window.drawFrame = function (cv, d) {
  var g = cv.getContext('2d'), im = g.createImageData(320, 170), px = new Uint32Array(im.data.buffer), o = 0;
  for (var i = 0; i + 2 < d.length; i += 3) {
    var c = d[i + 1] | d[i + 2] << 8, r = c >> 11, q = c >> 5 & 63, b = c & 31;
    var v = (255 << 24 | (b << 3 | b >> 2) << 16 | (q << 2 | q >> 4) << 8 | r << 3 | r >> 2) >>> 0;
    for (var n = d[i]; n-- && o < px.length;) { px[o++] = v; }
  }
  g.putImageData(im, 0, 0);
};
window.DEMO_STOPS = [
  { id: 'de:09162:2', name: 'Marienplatz', modes: 31, lines: '', dirs: '', walk: 0 },
  { id: 'de:09162:1', name: 'Sendlinger Tor', modes: 31, lines: '', dirs: '', walk: 4 },
  { id: 'de:09178:2680', name: 'Freising', modes: 31, lines: '', dirs: '', walk: 0 }];
