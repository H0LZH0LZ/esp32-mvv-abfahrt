/* Demo: beantwortet die Anfragen der Einstellungsseite im Browser (statt firmware/web.cpp) */
(function () {
  window.DEMO = true;
  var real = window.fetch, t0 = Date.now(), sim = new TafelSim(), nets = ['FRITZ!Box Demo'], appass = 0, scanAt = 0, findAt = 0, query = '';
  var stops = JSON.parse(JSON.stringify(DEMO_STOPS)), log = [];
  var found = [['FRITZ!Box Demo', -52, 0], ['Werkstatt', -64, 0], ['Gast', -83, 1]];
  var ALL = [['de:09162:2', 'Marienplatz'], ['de:09162:1', 'Sendlinger Tor'], ['de:09162:6', 'Hauptbahnhof (U, Tram)'], ['de:09162:100', 'München Hbf'],
    ['de:09162:5', 'Ostbahnhof'], ['de:09162:70', 'Münchner Freiheit'], ['de:09162:10', 'Pasing'], ['de:09162:1110', 'Giesing'],
    ['de:09178:2680', 'Freising', 'Freising'], ['de:09184:2590', 'Gräfelfing', 'Gräfelfing'], ['de:09184:2580', 'Lochham', 'Gräfelfing']];
  function say(t) { log.push(new Date().toTimeString().slice(0, 8) + '  ' + t); }
  function net() { sim.net(nets[0] || '', !nets.length); }
  function config() { var p = {}; sim.keys().forEach(function (k) { p[k] = sim.param(k); }); return { p: p }; }
  var ready = sim.ready.then(function () { net(); sim.stops(stops); say('Demo mit Beispieldaten gestartet / demo started with sample data'); });
  function answer(path, q, d) {
    switch (path) {
      case '/api/config': d.forEach(function (v, k) { sim.set(k, v); }); return config();
      case '/api/defaults': sim.keys().forEach(function (k) { if (k !== 'lang') { sim.set(k, sim.param(k)[3]); } }); return config();
      case '/api/stops':
        if (d.has('list')) { stops = JSON.parse(d.get('list')); sim.stops(stops); }
        return { stops: stops, cur: sim.current() };
      case '/api/find':
        if (q.has('q')) { query = q.get('q').toLowerCase(); findAt = Date.now(); say('Suche: ' + query); }
        if (Date.now() - findAt < 600) { return { running: 1 }; }
        return { running: 0, failed: 0, stops: ALL.filter(function (s) { return (s[1] + ' ' + (s[2] || 'München')).toLowerCase().indexOf(query) >= 0; })
          .map(function (s) { return { id: s[0], name: s[1], place: s[2] || 'München' }; }) };
      case '/api/key': sim.press(d.get('k'), d.get('long') === '1'); return { r: 'ok' };
      case '/api/status':
        var on = nets.length > 0, i = sim.info();
        return { online: +on, ssid: nets[0] || '', ip: on ? '192.168.178.42' : '', rssi: on ? -52 : 0, ap: +!on, appass: appass, source: 'Demo',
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
      return new Response(JSON.stringify(answer(u.pathname, u.searchParams, (opt && opt.body) || new URLSearchParams())), { headers: { 'Content-Type': 'application/json' } });
    });
  };
})();
