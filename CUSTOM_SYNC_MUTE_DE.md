# DriftOS 0.0.7 – Custom Sync Mute

Basis: Original-Quellcode-Archiv DriftOS-main.zip vom 25.12.2026,
Commit 2868bec650ac4e466dbcd4f9692c910470b44012 (Version laut CMakeLists.txt: 0.0.7).
Dies ist eine private Anpassung, kein offizielles DriftOS-Release. Lizenz und
Original-Lizenzhinweise bleiben unverändert (AGPL-3.0-only für die Anwendung).

## Bedienung
- MUTE kurz drücken/loslassen (PAD MODE SELECT RESPONSE = IMMEDIATELY):
  Taste leuchtet dauerhaft. Bei laufendem Sequencer schaltet ein Pad den
  jeweiligen Track zum nächsten Pattern-Ende stumm oder wieder an.
- Erneute Pad-Betätigung vor dem Umschaltpunkt entfernt den ausstehenden
  Wechsel nur dieses Tracks. Während der Wartezeit blinkt das Track-Pad.
- MUTE gedrückt halten: Die MUTE-Taste blinkt, ein Pad schaltet den Track
  sofort stumm oder wieder an. Ein vorgemerkter Wechsel desselben Tracks
  wird dabei aufgehoben, andere vorgemerkte Tracks bleiben erhalten.
  Nach Loslassen gilt der zuvor aktive Pad-Modus.
- Ohne laufendes Pattern erfolgt die Umschaltung sofort.
- SOLO bleibt im MIXER (SHIFT + Tracknummer bzw. SOLO-Bedienfeld).
- SHIFT + MUTE + Pad, MUTE + TRACK und bestehende LED-Helligkeit,
  SOUND/STEPS sowie MUTE/SOLO MEMORY bleiben erhalten.
- Die bestehende DriftOS-Sequencerlogik führt geplante Mutes auch bei einem
  früheren quantisierten Pattern-Wechsel aus; STOP kann Vorgemerkte abbrechen.

## Prüfung
- Alle 9 geänderten C++-Übersetzungseinheiten inklusive Surface-Test mit
  g++ 14 / C++20 syntaktisch geprüft (GUI-Theme-Header regulär generiert).
- Reale ScenePatternSwitcher-Testdatei mit vendored Catch2 ausgeführt:
  6 Testfälle, 160 Assertions, alle bestanden. Enthält einen zusätzlichen
  Test zum gezielten Entfernen einer vorgemerkten Mute-Aktion.
- Layer-, Echtzeit- und spezifische Projekt-Linter: bestanden.
- Der ergänzte Surface-Integrationstest wurde syntaktisch geprüft, aber
  noch nicht als vollständiger Test auf der Audio-Engine ausgeführt.

## Build und Test am Gerät
**Dieses Archiv ist Quellcode, keine startfähige Firmware für den SP-16.**
Der ARMv7/armel-Compiler mit glibc-2.13-Sysroot, Docker und CMake waren in
der Prüfungsumgebung nicht verfügbar. Der Build ist daher noch offen.
Das mitgelieferte Original-Buildsystem benötigt zudem die gepinnte
Deck-Abhängigkeit, die es beim Build bezieht.

Vorgesehener Build unter Linux mit Docker (aus dem Quellcode-Verzeichnis):
```sh
docker build -t sp16-toolchain:v2-gcc13 toolchain
scripts/unit-build.sh sp16-toolchain:v2-gcc13 -j4
scripts/armel-check.sh sp16-toolchain:v2-gcc13 --smoke
```
Die ausführbare Datei wird bei erfolgreichem Build laut Originalskript unter
deliverables/unit-armel/driftos abgelegt. Alternativ kann die vorhandene
GitHub-Actions-CI im eigenen Fork den Unit-Build ausführen; das Artefakt
stick-package führt den gebauten Stand. Nicht als offizielles Release taggen:
Diese Quellcodekopie enthält keinen fertigen Launcher (boot/autoexec.bin).
Vor einem Test am Gerät zunächst Kompatibilität zum vorhandenen Bootloader
und USB-Layout prüfen. Den originalen USB-Stick vollständig sichern und
einen separaten Test-Stick verwenden. Keine Pioneer-Firmware flashen.

Für einen Test auf einem separaten Stick: Sequencer starten, kurze MUTE-
Betätigung testen, zwei Pads vormerken, eins erneut drücken, dann einen
vorgemerkten Track im gehaltenen Modus sofort umschalten. Überprüfen, dass
der andere Track erst an der Pattern-Grenze umschaltet. Unmute, gestoppten
Transport, beide MUTE/SOLO-Memory-Einstellungen und SOLO im Mixer prüfen.
