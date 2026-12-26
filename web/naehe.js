/* Haltestellen in der Nähe: fragt den Browser nach dem Standort und rechnet die Entfernungen selbst aus.
   Der Standort verlässt den Browser nicht. daten: Inhalt von haltestellen.json */
window.haltestellenInDerNaehe = function (daten, anzahl) {
  return new Promise(function (ok, fehler) {
    if (!navigator.geolocation || !window.isSecureContext) { fehler({ code: 2 }); return; }
    navigator.geolocation.getCurrentPosition(function (p) { ok(p.coords); }, fehler, { enableHighAccuracy: true, timeout: 20000, maximumAge: 60000 });
  }).then(function (c) {
    var rad = Math.PI / 180, kx = 111320 * Math.cos(c.latitude * rad), out = [];
    daten.halte.forEach(function (h) {
      if (h[4] == null) { return; }
      var dx = (h[5] / 1e5 - c.longitude) * kx, dy = (h[4] / 1e5 - c.latitude) * 111320;
      out.push({ m: Math.sqrt(dx * dx + dy * dy), h: h });
    });
    out.sort(function (a, b) { return a.m - b.m; });
    return out.slice(0, anzahl || 10).filter(function (x) { return x.m < 20000; }).map(function (x) {
      var linien = [];
      for (var i = 0; i < x.h[3].length; i += 4) { var n = daten.linien[x.h[3][i]][0]; if (linien.indexOf(n) < 0) { linien.push(n); } }
      return { id: x.h[0], name: x.h[1], place: x.h[2], meter: Math.max(10, Math.round(x.m / 10) * 10),
        lines: linien.slice(0, 6).join(', ') + (linien.length > 6 ? ' …' : '') };
    });
  });
};
window.naeheFehler = function (e, en) {
  return e && e.code === 1 ? (en ? 'Location access was denied. You can allow it in the browser settings for this page.' : 'Der Zugriff auf den Standort wurde abgelehnt. Du kannst ihn in den Browser-Einstellungen für diese Seite erlauben.')
    : e && (e.code === 2 || e.code === 3) ? (en ? 'Your location could not be determined. Is location turned on?' : 'Der Standort ließ sich nicht bestimmen. Ist die Standortfunktion eingeschaltet?')
    : (en ? 'The list of stops could not be loaded.' : 'Die Haltestellenliste ließ sich nicht laden.');
};
window.entfernung = function (m, en) { return m < 1000 ? m + ' m' : (m / 1000).toFixed(1).replace('.', en ? '.' : ',') + ' km'; };
