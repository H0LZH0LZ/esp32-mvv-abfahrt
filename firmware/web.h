// Weboberfläche des Geräts (webpage.h) und ihre Schnittstelle; ein eigener Task, der auch das WLAN betreut.
//
//   GET  /api/config        {"p":{"style":[Wert,min,max,Standard],…}}
//   POST /api/config        geänderte Felder, z. B. style=1&rows=5
//   POST /api/defaults      Anzeige-Einstellungen auf Standard (Haltestellen, WLAN und Sprache bleiben)
//   GET  /api/stops         {"stops":[{id,name,modes,lines,dirs,walk},…],"cur":0}
//   POST /api/stops         list: die ganze Liste als JSON-Feld, in der gewünschten Reihenfolge
//   GET  /api/find?q=…      Haltestellensuche starten, mit ?poll das Ergebnis abholen
//   POST /api/key           k=boot|key, long=0|1: Taste drücken
//   GET  /api/frame         Bild des Displays: Folge aus Anzahl (1 Byte) und RGB565 (2 Byte, niederwertiges zuerst)
//   GET  /api/status        WLAN, Datenquelle, Speicher
//   GET  /api/log           Protokoll als Text
//   POST /api/time          t: Uhrzeit des Browsers in ms, falls das Board keine aus dem Internet hat
//   GET  /api/scan          Netzsuche starten, mit ?poll das Ergebnis abholen
//   POST /api/wifi          ssid, pw: Netz speichern und verbinden
//   POST /api/wifi/delete   ssid
//   POST /api/appass        pw: Passwort des Setup-WLANs, leer = offen
//   POST /api/factory       alles löschen und neu starten
#pragma once
namespace web { void begin(); }
