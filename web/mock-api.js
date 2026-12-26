/* Demo: beantwortet die Anfragen der Einstellungsseite im Browser (statt firmware/web.cpp) */
(function () {
  window.DEMO = true;
  var real = window.fetch, t0 = Date.now(), sim = new TafelSim(), nets = ['FRITZ!Box Demo'], appass = 0, host = 'mvv-abfahrt', scanAt = 0, query = '';
  var stops = JSON.parse(JSON.stringify(DEMO_STOPS)), log = [];
  var found = [['FRITZ!Box Demo', -52, 0], ['Werkstatt', -64, 0], ['Gast', -83, 1]];
  // Alle MVV-Haltestellen mit ihren Linien (web/haltestellen.json), geladen erst bei der ersten Suche
  var haltestellen = null, hits = null;
  function data() {
    return haltestellen || (haltestellen = real.call(window, 'haltestellen.json').then(function (r) { if (!r.ok) { throw 0; } return r.json(); }).then(function (d) {
      d.text = d.halte.map(function (h) { return [plain(h[1]), plain(h[2])]; });
      return d;
    }).catch(function (e) { haltestellen = null; throw e; }));
  }
  function plain(s) {
    return s.toLowerCase().replace(/ä/g, 'ae').replace(/ö/g, 'oe').replace(/ü/g, 'ue').replace(/ß/g, 'ss')
      .replace(/hauptbahnhof/g, 'hbf').replace(/strasse|str\./g, 'str').replace(/[^a-z0-9]+/g, ' ').trim();
  }
  // Alle Wörter müssen in Name oder Ort vorkommen; ganzer Name vor Namensanfang vor Rest, München bevorzugt
  function find(d) {
    var l = match(d, plain(query)), short = plain(query).replace(/\b(bahnhof|bf)\b/g, '').trim();
    return l.length ? l : match(d, short);   // „Weßling Bahnhof“ heißt beim MVV nur „Weßling“
  }
  function match(d, q) {
    var words = q.split(' '), out = [];
    if (!q) { return []; }
    d.text.forEach(function (t, i) {
      var all = ' ' + t[1] + ' ' + t[0];
      if (!words.every(function (w) { return all.indexOf(w) >= 0; })) { return; }
      var score = t[0] === q || t[1] + ' ' + t[0] === q ? 0 : t[0].indexOf(q) === 0 ? 1 : (' ' + t[0]).indexOf(' ' + q) >= 0 ? 2 : t[0].indexOf(q) >= 0 ? 3 : 4;
      out.push([score * 2 + (t[1] === 'muenchen' ? 0 : 3), -d.halte[i][3].length, i]);
    });
    out.sort(function (a, b) { return a[0] - b[0] || a[1] - b[1] || a[2] - b[2]; });
    return out.slice(0, 12).map(function (o) { var h = d.halte[o[2]]; return { id: h[0], name: h[1], place: h[2] }; });
  }
  window.NEAR = function () { return data().then(function (d) { return haltestellenInDerNaehe(d, 10); }); };
  function services(id) {
    return data().then(function (d) {
      var h = d.halte.filter(function (x) { return x[0] === id; })[0], l = [];
      for (var i = 0; h && i < h[3].length; i += 4) { var n = d.linien[h[3][i]]; l.push([n[0], n[1], d.ziele[h[3][i + 1]], h[3][i + 2], h[3][i + 3]]); }
      if (l.length) { sim.services(id, l); }
    }).catch(function () {});
  }
  function say(t) { log.push(new Date().toTimeString().slice(0, 8) + '  ' + t); }
  function net() { sim.net(nets[0] || '', !nets.length); }
  function config() { var p = {}; sim.keys().forEach(function (k) { p[k] = sim.param(k); }); return { p: p }; }
  var ready = sim.ready.then(function () { net(); sim.stops(stops); say('Demo mit Beispieldaten gestartet / demo started with sample data'); });
  function answer(path, q, d) {
    switch (path) {
      case '/api/config': d.forEach(function (v, k) { sim.set(k, v); }); return config();
      case '/api/defaults': sim.keys().forEach(function (k) { if (k !== 'lang') { sim.set(k, sim.param(k)[3]); } }); return config();
      case '/api/stops':
        if (d.has('list')) {
          var old = stops.map(function (x) { return x.id; });
          stops = JSON.parse(d.get('list'));
          // erst die Linien laden, dann anzeigen
          return Promise.all(stops.filter(function (x) { return old.indexOf(x.id) < 0; }).map(function (x) { return services(x.id); }))
            .then(function () { sim.stops(stops); return { stops: stops, cur: sim.current() }; });
        }
        return { stops: stops, cur: sim.current() };
      case '/api/find':
        if (q.has('q')) {
          query = q.get('q'); hits = null; say('Suche: ' + query);
          data().then(function (d) { hits = { running: 0, failed: 0, stops: find(d) }; say(hits.stops.length + ' Treffer'); })
            .catch(function () { hits = { running: 0, failed: 1, stops: [] }; });
        }
        return hits || { running: 1 };
      case '/api/key': sim.press(d.get('k'), d.get('long') === '1'); return { r: 'ok' };
      case '/api/status':
        var on = nets.length > 0, i = sim.info();
        return { base: host, host: host + '-1', boards: [], online: +on, ssid: nets[0] || '', ip: on ? '192.168.178.42' : '', rssi: on ? -52 : 0, ap: +!on, appass: appass, source: 'Demo',
          stop: stops.length ? stops[sim.current()].name : '', age: i.age, deps: i.deps, live: i.live, dark: i.dark, http: 200, bytes: 0, took: 0, fails: 0, retry: 0,
          fps: 30, heap: 150, psram: 7600, up: Math.round((Date.now() - t0) / 1000), v: 'Demo', time: new Date().toTimeString().slice(0, 5), nets: nets };
      case '/api/scan':
        if (!q.has('poll')) { scanAt = Date.now(); }
        return Date.now() - scanAt < 1500 ? { running: 1 } : { running: 0, networks: found.map(function (f) { return { ssid: f[0], rssi: f[1], open: f[2] }; }) };
      case '/api/wifi':
        var s = d.get('ssid');
        if (nets.indexOf(s) < 0) { if (nets.length >= 8) { return { r: 'full' }; } nets.push(s); }
        net(); return { r: 'ok' };
      case '/api/wifi/delete': nets = nets.filter(function (n) { return n !== d.get('ssid'); }); net(); return { r: 'ok' };
      case '/api/host': if (!/^[a-z0-9]([a-z0-9-]{0,30}[a-z0-9])?$/i.test(d.get('name'))) return { r: 'badname' }; host = d.get('name').toLowerCase(); return { r: 'ok' };
      case '/api/appass': appass = d.get('pw') ? 1 : 0; return { r: 'ok' };
      case '/api/factory': setTimeout(function () { location.reload(); }, 800); return { r: 'ok' };
    }
    return { r: 'ok' };
  }
  window.fetch = function (url, opt) {
    if (String(url).indexOf('/api/') !== 0) { return real.apply(this, arguments); }
    return ready.then(function () {
      var u = new URL(url, 'http://x');
      if (u.pathname === '/api/frame') { return new Response(sim.frame()); }
      if (u.pathname === '/api/log') { return new Response(log.join('\n')); }
      return Promise.resolve(answer(u.pathname, u.searchParams, (opt && opt.body) || new URLSearchParams())).then(function (a) {
        return new Response(JSON.stringify(a), { headers: { 'Content-Type': 'application/json' } });
      });
    });
  };
})();
