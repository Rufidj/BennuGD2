# BennuGD2 en el navegador (experimental)

    web/build_opus.sh <opus-1.5.2>     # una vez: Opus para el chat de voz -> vendor/opus/wasm
    web/build.sh                       # compila con Emscripten (~/emsdk) en build/wasm/
    bgdc juego.prg && cp juego.dcb build/wasm/bin/
    cd build/wasm/bin && python3 -m http.server 8765 --bind 127.0.0.1
    # abrir http://127.0.0.1:8765/bgdi.html?game=juego.dcb
    node web/probar.mjs URL captura.png 15      # prueba en Chrome sin ventana (node >= 22)

Proyecto CMake aparte: no usa ni toca los CMake de las demas plataformas.
Parametros de la pagina: `game=fichero.dcb` (un dcb suelto) o `juego=carpeta` (con manifest.json), `args=...`
(argumentos para el programa, separados por espacios) y `auto=1` (sin el boton "Clic para jugar"; para pruebas).

Modulos: gfx, input, misc, sound, debug, net (version propia `net_web.c`) y 3d (Jolt, sin hilos).
libmod_video es de pega (funciones vacias), Theora tambien; ads e iap fuera.
La partida (SDL_GetPrefPath) se guarda en el navegador (IndexedDB). La pantalla completa la pone la pagina.

Hosting estatico (GitHub Pages): `web/preparar_pages.sh` deja el sitio en `build/pages/` (sin online).

KartsJuego: `tools/empaquetar_web.sh` en el juego y abrir `bgdi.html?juego=karts`.

## Online

El navegador no tiene UDP ni TCP: `net_web.c` los lleva por WebSocket hasta `servidor.py` (solo Python estandar),
que sirve la pagina y hace de puente. Las partidas web y las de PC se ven entre si.

    python3 web/servidor.py --puerto 8766 --ip 127.0.0.1 --lan --buzon-local     # pruebas en esta maquina
    # abrir http://127.0.0.1:8766/bgdi.html?juego=karts

Opciones: `--escucha 0.0.0.0` (aceptar de fuera), `--ip` (IP publica; sin ella usa STUN), `--lan` (permite destinos
privados), `--buzon-local` (codigos de sala en memoria, sin ntfy.sh), `--dir`, `--puerto-virtual`, `--verboso`.
`python3 -m http.server` sirve el juego pero sin online. Detras de https hace falta un proxy que de wss.

Probado en una sola maquina: web-web con codigo de sala (batalla) y PC-web en los dos sentidos (carrera, IP directa).
Chat de voz: `voice_web.c` (WebAudio + Opus, mismos paquetes que en PC). El navegador solo da el microfono en paginas
seguras: `localhost` o https. Fuera de esta maquina: `servidor.py --cert cert.pem --clave clave.pem`.
Probado PC-web en los dos sentidos con microfonos simulados.

Sin probar: internet, ntfy.sh real, STUN del puente, 3-4 jugadores, carrera hasta resultados, anfitrion en pestana
en segundo plano, microfono y altavoz reales, Firefox.

Pendiente: descarga sin comprimir (221 MB), carreras a 43-58 fps (con la web de anfitrion o cliente el error de los karts remotos sigue en ~2 m), videos de la ciudad,
Firefox, mando.
