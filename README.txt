modsnigas - FiveM b3095 UI-Prototyp
===================================

Dateien im Projektordner
- modsnigas.exe   Injector (startet als Administrator)
- modsnigas.dll   Menue-DLL (wird in den FiveM-Spielprozess injiziert)

WICHTIG
Dieser Build ist nur eine Oberflaeche. Alle Optionen (Aim, ESP, Self, Vehicle,
Settings, Safety) sind leere Platzhalter und aendern das Spiel nicht. Es wird
kein Speicher des Spiels gelesen oder geschrieben und kein Anti-Cheat umgangen.
Nur das Menue selbst wird gezeichnet.

Benutzung
1. FiveM starten und auf einem Server sein.
2. modsnigas.exe starten (Windows fragt nach Administratorrechten).
3. Auf "Inject" klicken. Unten rechts erscheint "Injected".
   Im Spiel erscheint kurz unten rechts "here we are".
4. In FiveM mit INSERT das Menue ein- und ausblenden.
5. Menue verschieben: oben in der Titelleiste ("drag to move") ziehen.
6. Aim > Silent Aim einschalten: In der Bildmitte erscheint der FOV-Kreis.
   Der FOV-Slider macht den Kreis groesser und kleiner.
7. ESP: Die Farbfelder aendern die Farben. Unter den Optionen zeigt eine
   kleine Vorschau Skeleton, Head Circle, Tracer und Box in den Farben.
   Die Vorschau ist nur eine Zeichnung im Menue, keine echten Spieler.

HINWEIS (20.12.2026)
Beim Test mit FiveM Build 3889 hat FiveMs Anti-Cheat das Spiel kurz nach dem
Injizieren mit "Early-exit trap" beendet. Das Menue laeuft in einem normalen
DirectX-11-Testfenster. In FiveM ist es so nicht nutzbar.

Der Injector sucht den Spielprozess mit dem Namen FiveM_bXXXX_GTAProcess.exe
(z. B. FiveM_b3095_GTAProcess.exe oder FiveM_b3889_GTAProcess.exe). Nur wenn
er keinen findet, nimmt er FiveM.exe.

Fehler
- "FiveM game process is not running": FiveM zuerst starten und auf einen
  Server gehen.
- Logdatei: %TEMP%\modsnigas_log.txt (zeigt, ob die DLL im Spiel geladen wurde).
- "modsnigas.dll was not found": exe und dll im selben Ordner halten.
- Injection fehlgeschlagen: Injector als Administrator starten. Manche Server
  oder Setups blockieren Injection.

Projekt
- src/injector/        C++ Injector (Win32 GUI, Manifest requireAdministrator)
- src/dll/             C++ DLL (ImGui + D3D11 Overlay, Menue, leere Stubs)
- third_party/imgui/   ImGui 1.93.1
- CMakeLists.txt       Build-Skript
- build/               Build-Output

Bauen
Visual Studio 2022:
  cmake -S . -B build -A x64
  cmake --build build --config Release

MinGW (w64devkit):
  cmake -S . -B build -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Release
  cmake --build build

Die fertigen Dateien werden nach dem Build automatisch als modsnigas.exe und
modsnigas.dll in den Projektordner kopiert.
