# AC Baseball Scores

Plugin nativo para OBS Studio que muestra **un partido de béisbol en vivo**: el marcador con los escudos, el diamante con cada batazo, la zona de strike con cada lanzamiento, el relato en español, la pizarra por entradas, las estadísticas, la probabilidad de victoria y la tabla de posiciones. Pensado para directos de reacción: tu audiencia sigue el partido con datos, sin transmitir la imagen.

[English](README.en.md)

## Funciones

- **Liga → Partido**: MLB, NCAA Baseball, Clásico Mundial de Béisbol, Serie del Caribe y Juegos Olímpicos.
- **En vivo ahora**: «🔴 En vivo ahora (todas las ligas)» lista solo los partidos que se están jugando, con su liga. Los que están entre entradas o detenidos por lluvia siguen en la lista.
- **Partido fijo o automático**: elige un partido, o «Automático» para mostrar el que está en vivo.
- **9 fuentes**, cada una por separado en «Fuentes → +»:
  - **Béisbol · Marcador**: 6 diseños (Clásico, Estadio, Choque, Tarjeta, Flotante y Limpio) con la entrada: «▲ 5», «▼ 9», «MITAD 7», «FINAL».
  - **Béisbol · Diamante en vivo**: cada batazo donde cayó (hits, jonrones, outs y errores con colores distintos), el último con su etiqueta y la bola saliendo de home (alta en los elevados, rasante en los rodados); bases ocupadas, outs, conteo y bateador. Vista desde arriba o en perspectiva de estadio.
  - **Béisbol · Zona de strike**: cada lanzamiento del turno numerado en la zona, con su tipo («Recta de 4 costuras», «Slider»…), velocidad en mph y km/h y si fue bola, strike, foul o en juego.
  - **Béisbol · Relato en vivo**: cada jugada en español («¡JONRÓN de Ohtani al jardín derecho-central (130 m)! Anota T. Hernández.»).
  - **Béisbol · Pizarra por entradas**: carreras por entrada, C-H-E y el récord de cada equipo.
  - **Béisbol · Estadísticas del partido**: promedio, hits, impulsadas, jonrones, bases por bolas, ponches, dejados en base y errores.
  - **Béisbol · Probabilidad de victoria**: la gráfica de todo el partido; si la liga no la publica, la diferencia de carreras.
  - **Béisbol · Tabla de posiciones**: la liga del partido, con sus dos equipos resaltados.
  - **Béisbol · Resultados de la jornada**: los partidos del día en la liga.
- **Dock de repeticiones** (**Ver → Paneles → Béisbol · Repeticiones**): vuelve a cualquier turno al bate y el Diamante en vivo repite la bola en juego, la Zona de strike muestra sus lanzamientos uno por uno, y el Relato y la Probabilidad de victoria vuelven a ese momento con su marcador, bases y outs. Botones primera, anterior, repetir, siguiente y «VIVO»; línea del partido con las carreras por entrada (clic para repetir); filtros Todas, Carreras, Hits y Ponches; velocidad; repetición automática de cada carrera (vuelve al vivo a los 12 s); marca «REPETICIÓN · ▲ 5» opcional; atajos de teclado en **Ajustes → Atajos**; y el botón para apoyar en Ko-fi.
- **Fuentes conectadas**: con la casilla «Conectar con las demás fuentes de béisbol», al cambiar el partido en una fuente cambian todas.
- **Se actualiza solo**: al abrir OBS revisa si hay versión nueva, muestra sus novedades y la instala al reiniciar.

## Instalación

Descarga el archivo de tu sistema desde [Releases](https://github.com/alejox/obs-baseball-scores/releases) y sigue `INSTALL.txt`:

- **Windows**: cierra OBS y extrae la carpeta `obs-baseball-scores` en `C:\ProgramData\obs-studio\plugins\`.
- **macOS** (Apple Silicon, macOS 13+): cierra OBS y copia `obs-baseball-scores.plugin` en `~/Library/Application Support/obs-studio/plugins/`. No está notarizado: si macOS lo bloquea, ejecuta `xattr -dr com.apple.quarantine ~/Library/Application\ Support/obs-studio/plugins/obs-baseball-scores.plugin`.
- **Linux**: `tar -xzf obs-baseball-scores-*-linux-x86_64.tar.gz -C ~/.config/obs-studio/plugins`

Luego en OBS: **Fuentes → + → Béisbol · …**.

## Datos

Marcadores, jugadas, lanzamientos, escudos y fotos vienen de la API pública de ESPN. No necesita clave ni cuenta. Es una API no oficial: si cambia, el plugin puede dejar de leer partidos hasta una actualización. El diamante muestra dónde cayó cada batazo registrado; el vuelo de la bola es una animación, no su trayectoria real. Las ligas de invierno (dominicana, venezolana) no tienen partidos en esta fuente.

## Compilar

```bash
cmake --preset linux-x86_64        # o windows-x64 / macos
cmake --build --preset linux-x86_64
```

Tests del núcleo (sin OBS ni Qt):

```bash
cmake -S tests -B build_tests
cmake --build build_tests
ctest --test-dir build_tests --output-on-failure
```

## Publicar una versión

1. Agrega la sección `## <versión>` a `CHANGELOG.md` (con `### Español` y `### English`).
2. Sube la versión en `buildspec.json` y súbelo a `main`. El workflow **Release** compila Windows, macOS y Linux y publica la Release `v<versión>`.

¿Te sirve? [Invítame un café en Ko-fi](https://ko-fi.com/alejoxcode).

Licencia GPL-2.0, como OBS Studio.
