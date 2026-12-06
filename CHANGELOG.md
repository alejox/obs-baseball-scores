# Changelog

Each `## <version>` section becomes the description of that release, and the plugin's updater shows
its items before installing (the Spanish ones when OBS is in Spanish, the English ones otherwise).

## 0.2.0

### Español

- **Nuevo:** dock «Béisbol · Repeticiones» (Ver → Paneles). Adelanta o atrasa jugada por jugada: el Diamante en vivo vuelve a lanzar ese batazo desde home, la Zona de strike muestra los lanzamientos de ese turno y el Relato y la Probabilidad de victoria conectados vuelven a ese momento, con el marcador, las bases, los outs y el conteo de entonces.
- Botones: primera jugada, anterior, **repetir**, siguiente y **VIVO** para volver al partido. Cada jugada de la lista se repite con un clic, y en la línea de innings (con las carreras marcadas) un clic repite la jugada más cercana.
- Filtros Todas, Carreras, Hits y Ponches; velocidad de la bola (lenta, normal, rápida).
- **Repetir las carreras automáticamente:** cuando entra una carrera, las fuentes repiten la jugada y a los 12 segundos vuelven al vivo.
- Marca «REPETICIÓN · ▲ 5» en las fuentes mientras se repite (se puede apagar).
- Atajos de teclado para primera, anterior, repetir, siguiente y vivo en Ajustes → Atajos.
- Botón «Apoyar en Ko-fi» en el dock: el plugin sigue siendo gratis y completo.
- El Diamante en vivo ya no se salta el vuelo de un batazo nuevo cuando el proveedor de datos repite el número de la jugada.

### English

- **New:** "Baseball · Replays" dock (View → Docks). Step forward or back play by play: the Live field flies that ball out of home plate again, the Strike zone shows that plate appearance's pitches, and the linked Play-by-play and Win probability go back to that moment, with the score, bases, outs and count as they stood.
- Buttons: first play, previous, **replay**, next and **LIVE** to return to the game. Any play in the list replays with a click, and on the innings line (runs marked) a click replays the nearest play.
- All, Runs, Hits and Strikeouts filters; ball speed (slow, normal, fast).
- **Replay runs automatically:** when a run scores, the sources replay the play and go back to live after 12 seconds.
- "REPLAY · ▲ 5" mark on the sources while replaying (can be turned off).
- Hotkeys for first, previous, replay, next and live in Settings → Hotkeys.
- "Support on Ko-fi" button in the dock: the plugin stays free and complete.
- The Live field no longer skips a new ball's flight when the data provider repeats a play's number.

## 0.1.0

### Español

- **Primera versión.** Partidos de béisbol en vivo en OBS: MLB, NCAA, Clásico Mundial, Serie del Caribe y Juegos Olímpicos, más «🔴 En vivo ahora (todas las ligas)».
- **9 fuentes:** Marcador (6 diseños, con la entrada), Diamante en vivo (vista desde arriba o en perspectiva, con bases, outs, conteo y la bola saliendo de home), Zona de strike (cada lanzamiento con tipo y velocidad), Relato en vivo en español, Pizarra por entradas (C-H-E), Estadísticas del partido, Probabilidad de victoria, Tabla de posiciones y Resultados de la jornada.
- **Fuentes conectadas:** al cambiar el partido en una fuente cambian todas las conectadas.
- Se actualiza solo y muestra las novedades de cada versión.

### English

- **First release.** Live baseball games in OBS: MLB, NCAA, World Baseball Classic, Caribbean Series and the Olympics, plus "🔴 Live now (all leagues)".
- **9 sources:** Scoreboard (6 designs, with the inning), Live field (top-down or stadium perspective, with bases, outs, count and the ball leaving home plate), Strike zone (each pitch with type and speed), Live play-by-play, Line score (R-H-E), Game stats, Win probability, Standings and Today's results.
- **Linked sources:** change the game in one source and every linked one follows.
- Updates itself and shows what each version brings.
