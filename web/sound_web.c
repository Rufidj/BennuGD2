/* Sonido en el navegador: sustituye a libbgsound.c (SDL_mixer) en la version web.

   Con SDL_mixer la mezcla se hacia en WASM, en el hilo principal (ScriptProcessorNode): cualquier fotograma o carga larga
   cortaba el audio. Aqui lo reproduce el propio navegador:
     - musica: un elemento <audio> (el navegador decodifica y reproduce por su cuenta), conectado a WebAudio para los fundidos;
     - efectos: WebAudio (AudioBuffer + AudioBufferSourceNode), 32 canales con volumen y panoramica.
   Los cambios de volumen y los fundidos son automatizaciones de WebAudio: los aplica el hilo de audio, no el del juego.
   Misma API que libbgsound.h, asi que libmod_sound (lo que usan los juegos) no cambia. */
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <emscripten.h>
#include "libbgsound.h"

static int audio_initialized = 0;

/* ------------------------------------------------------------------------------------------------------------------------ */
/* JavaScript                                                                                                                 */
/* ------------------------------------------------------------------------------------------------------------------------ */

EM_JS(int, bgdsnd_abrir, (int canales), {
    if (Module.bgdSnd) return 1;
    var AC = window.AudioContext || window.webkitAudioContext;
    if (!AC) { console.warn('sonido: el navegador no tiene WebAudio'); return 0; }
    var S = Module.bgdSnd = { ctx: new AC({ latencyHint: 'interactive' }), sonidos: [null], musicas: [null], canales: [], reservados: 0,
                              mus: null, musId: 0, musVol: 1, musVueltas: 0, musParando: 0, musFundiendo: 0 };
    S.master = S.ctx.createGain(); S.master.connect(S.ctx.destination);
    /* el navegador no deja sonar hasta que el usuario toca algo */
    S.despertar = function() {
        if (S.ctx.state == 'suspended') S.ctx.resume();
        /* la musica que el navegador no dejo empezar (sin interaccion del usuario) arranca ahora */
        if (S.musQuiere && S.mus && S.mus.paused) S.mus.play().catch(function() {});
    };
    window.addEventListener('keydown', S.despertar, true); window.addEventListener('pointerdown', S.despertar, true);
    window.addEventListener('touchstart', S.despertar, true);
    S.despertar();
    S.suave = function(param, v) { var t = S.ctx.currentTime; param.cancelScheduledValues(t); param.setTargetAtTime(v, t, 0.012); };
    S.nuevoCanal = function() {
        /* entrada a 2 canales (un efecto mono se reparte a los dos altavoces) -> izquierda/derecha -> volumen -> fundido */
        var c = { fuente: null, sonido: 0, sonando: false, pausado: false, offset: 0, inicio: 0, vueltas: 0, fin: 0, vol: 128,
                  izq: 255, der: 255, grupo: -1, empezado: 0, fundido: 0, caduca: null, pendiente: null };
        c.entrada = S.ctx.createGain(); c.entrada.channelCount = 2; c.entrada.channelCountMode = 'explicit'; c.entrada.channelInterpretation = 'speakers';
        c.div = S.ctx.createChannelSplitter(2); c.gI = S.ctx.createGain(); c.gD = S.ctx.createGain(); c.une = S.ctx.createChannelMerger(2);
        c.volumen = S.ctx.createGain(); c.fade = S.ctx.createGain();
        c.entrada.connect(c.div); c.div.connect(c.gI, 0); c.div.connect(c.gD, 1); c.gI.connect(c.une, 0, 0); c.gD.connect(c.une, 0, 1);
        c.une.connect(c.volumen); c.volumen.connect(c.fade); c.fade.connect(S.master);
        return c;
    };
    for (var i = 0; i < canales; i++) S.canales.push(S.nuevoCanal());
    console.log('sonido: WebAudio a ' + S.ctx.sampleRate + ' Hz, ' + canales + ' canales');
    return 1;
});

EM_JS(void, bgdsnd_cerrar, (), {
    var S = Module.bgdSnd; if (!S) return;
    if (S.mus) { S.mus.pause(); S.mus.removeAttribute('src'); }
    window.removeEventListener('keydown', S.despertar, true); window.removeEventListener('pointerdown', S.despertar, true);
    window.removeEventListener('touchstart', S.despertar, true);
    /* suspender, no cerrar: al salir aun pueden llegar llamadas de temporizadores y un contexto cerrado lanza excepciones */
    S.canales.forEach(function(c, i) { S.parar && S.parar(i); });
    S.ctx.suspend().catch(function() {}); Module.bgdSnd = null;
});

/* ---- efectos ---- */

EM_JS(int, bgdsnd_cargar_sonido, (const uint8_t *datos, int n), {
    var S = Module.bgdSnd; if (!S) return 0;
    var id = S.sonidos.length, s = { buf: null, vol: 128, listo: false, malo: false };
    S.sonidos.push(s);
    var copia = HEAPU8.slice(datos, datos + n).buffer;
    var hecho = function(b) {
        s.buf = b; s.listo = true;
        S.canales.forEach(function(c, ch) { if (c.pendiente && c.pendiente.id == id) { var p = c.pendiente; c.pendiente = null; S.tocar(id, p.vueltas, ch, p.ms, p.fadeMs); } });
    };
    var fallo = function(e) { s.malo = true; console.warn('sonido: no se puede decodificar el efecto ' + id + ': ' + e); };
    var p = S.ctx.decodeAudioData(copia, hecho, fallo); if (p && p.catch) p.catch(fallo);
    return id;
});

EM_JS(void, bgdsnd_preparar_tocar, (), {
    var S = Module.bgdSnd;
    S.parar = function(ch, sinFin) {
        var c = S.canales[ch]; if (!c) return;
        c.pendiente = null; if (c.caduca) { clearTimeout(c.caduca); c.caduca = null; }
        if (c.fuente) { c.fuente.onended = null; try { c.fuente.stop(); } catch (e) {} c.fuente.disconnect(); c.fuente = null; }
        c.sonando = false; c.pausado = false; c.fundido = 0;
    };
    /* vueltas: -1 sin fin, 0 una vez, n = n+1 veces (como SDL_mixer). ms > 0: corta a los ms. fadeMs > 0: entra fundiendo */
    S.tocar = function(id, vueltas, ch, ms, fadeMs, offset) {
        var s = S.sonidos[id], c = S.canales[ch]; if (!s || !c) return -1;
        S.parar(ch);
        c.sonido = id; c.vueltas = vueltas; c.sonando = true; c.empezado = performance.now();
        if (!s.listo) { if (!s.malo) c.pendiente = { id: id, vueltas: vueltas, ms: ms, fadeMs: fadeMs }; else c.sonando = false; return ch; }
        var f = S.ctx.createBufferSource(), t = S.ctx.currentTime, dur = s.buf.duration;
        f.buffer = s.buf; f.connect(c.entrada);
        S.suave(c.volumen.gain, (c.vol / 128) * (s.vol / 128));
        c.fade.gain.cancelScheduledValues(t);
        if (fadeMs > 0) { c.fade.gain.setValueAtTime(0, t); c.fade.gain.linearRampToValueAtTime(1, t + fadeMs / 1000); c.fundido = 1; setTimeout(function() { if (c.fuente === f) c.fundido = 0; }, fadeMs); }
        else c.fade.gain.setValueAtTime(1, t);
        var off = offset || 0, fin = 0;
        if (vueltas != 0) { f.loop = true; if (vueltas > 0) fin = (vueltas + 1) * dur - off; }
        if (ms > 0 && (!fin || ms / 1000 < fin)) fin = ms / 1000;
        f.start(t, off % dur); if (fin > 0) f.stop(t + fin);
        c.inicio = t - off; c.fuente = f;
        f.onended = function() { if (c.fuente === f) { c.fuente = null; c.sonando = false; c.fundido = 0; } };
        return ch;
    };
    S.libre = function() {
        for (var i = S.reservados; i < S.canales.length; i++) { var c = S.canales[i]; if (!c.sonando && !c.pausado) return i; }
        return -1;
    };
    S.lista = function(ch) { if (ch < 0) { var r = []; for (var i = 0; i < S.canales.length; i++) r.push(i); return r; } return S.canales[ch] ? [ch] : []; };
});

EM_JS(int, bgdsnd_tocar, (int id, int vueltas, int ch, int ms, int fadeMs), {
    var S = Module.bgdSnd; if (!S || !S.sonidos[id]) return -1;
    if (ch < 0) ch = S.libre(); if (ch < 0 || ch >= S.canales.length) return -1;
    return S.tocar(id, vueltas, ch, ms, fadeMs);
});

EM_JS(int, bgdsnd_canal, (int op, int ch, int a, int b), {
    var S = Module.bgdSnd; if (!S) return -1;
    var cs = S.lista(ch), r = 0, t = S.ctx.currentTime;
    switch (op) {
    case 0: /* parar */ cs.forEach(function(i) { S.parar(i); }); return 0;
    case 1: /* pausar */
        cs.forEach(function(i) { var c = S.canales[i]; if (c.fuente && c.sonando) {
            var s = S.sonidos[c.sonido], d = s.buf.duration; c.offset = (t - c.inicio) % d; var v = c.vueltas;
            S.parar(i); c.pausado = true; c.vueltas = v; } }); return 0;
    case 2: /* seguir */
        cs.forEach(function(i) { var c = S.canales[i]; if (c.pausado) { c.pausado = false; S.tocar(c.sonido, c.vueltas, i, 0, 0, c.offset); } }); return 0;
    case 3: /* sonando? */ cs.forEach(function(i) { if (S.canales[i].sonando) r++; }); return ch < 0 ? r : (r ? 1 : 0);
    case 4: /* pausado? */ cs.forEach(function(i) { if (S.canales[i].pausado) r++; }); return ch < 0 ? r : (r ? 1 : 0);
    case 5: /* volumen (a < 0: solo consultar). Devuelve el anterior (de la media si son todos) */
        cs.forEach(function(i) { var c = S.canales[i]; r += c.vol; if (a >= 0) { c.vol = Math.min(128, a); var s = S.sonidos[c.sonido]; S.suave(c.volumen.gain, (c.vol / 128) * (s ? s.vol / 128 : 1)); } });
        return cs.length ? Math.round(r / cs.length) : 0;
    case 6: /* panoramica: a = izquierda, b = derecha (0..255) */
        cs.forEach(function(i) { var c = S.canales[i]; c.izq = a; c.der = b; S.suave(c.gI.gain, a / 255); S.suave(c.gD.gain, b / 255); }); return 1;
    case 7: /* fundido de salida en a ms */
        cs.forEach(function(i) { var c = S.canales[i]; if (!c.fuente) return; var f = c.fuente;
            c.fade.gain.cancelScheduledValues(t); c.fade.gain.setValueAtTime(c.fade.gain.value, t); c.fade.gain.linearRampToValueAtTime(0, t + a / 1000);
            c.fundido = 2; f.stop(t + a / 1000); r++; }); return r;
    case 8: /* fundiendo? 0 no, 1 entrando, 2 saliendo */ return S.canales[ch] ? S.canales[ch].fundido : 0;
    case 9: /* caducar a los a ms (a < 0: quitar) */
        cs.forEach(function(i) { var c = S.canales[i]; if (c.caduca) clearTimeout(c.caduca); c.caduca = a < 0 ? null : setTimeout(function() { c.caduca = null; S.parar(i); }, a); r++; }); return r;
    case 10: /* posicion: a = angulo (grados, 0 delante, 90 derecha), b = distancia (0..255) */
        cs.forEach(function(i) { var c = S.canales[i], ang = a * Math.PI / 180, cerca = 1 - Math.min(255, Math.max(0, b)) / 255;
            var dr = (Math.sin(ang) + 1) / 2; c.izq = 255 * Math.sqrt(1 - dr) * cerca; c.der = 255 * Math.sqrt(dr) * cerca;
            S.suave(c.gI.gain, c.izq / 255); S.suave(c.gD.gain, c.der / 255); }); return 1;
    case 11: /* invertir estereo */
        cs.forEach(function(i) { var c = S.canales[i]; if (a) { var x = c.izq; c.izq = c.der; c.der = x; S.suave(c.gI.gain, c.izq / 255); S.suave(c.gD.gain, c.der / 255); } }); return 1;
    case 12: /* grupo: a = etiqueta */ cs.forEach(function(i) { S.canales[i].grupo = a; }); return 1;
    }
    return -1;
});

EM_JS(int, bgdsnd_grupo, (int op, int tag, int ms), {
    var S = Module.bgdSnd; if (!S) return -1;
    var cs = []; S.canales.forEach(function(c, i) { if (tag == -1 || c.grupo == tag) cs.push(i); });
    switch (op) {
    case 0: /* libre */ for (var k = 0; k < cs.length; k++) { var c = S.canales[cs[k]]; if (!c.sonando && !c.pausado) return cs[k]; } return -1;
    case 1: /* cuantos */ return cs.length;
    case 2: /* el mas antiguo sonando */ case 3: /* el mas nuevo */
        var mejor = -1, t = 0; cs.forEach(function(i) { var c = S.canales[i]; if (!c.sonando) return;
            if (mejor < 0 || (op == 2 ? c.empezado < t : c.empezado > t)) { mejor = i; t = c.empezado; } }); return mejor;
    case 4: /* parar */ cs.forEach(function(i) { S.parar(i); }); return 0;
    case 5: /* fundido de salida */ var n = 0; cs.forEach(function(i) { if (S.canales[i].sonando) { bgdsnd_canal_js(7, i, ms); n++; } }); return n;
    }
    return -1;
    function bgdsnd_canal_js(o, ch, a) { var c = S.canales[ch], t = S.ctx.currentTime; if (!c.fuente) return;
        c.fade.gain.cancelScheduledValues(t); c.fade.gain.setValueAtTime(c.fade.gain.value, t); c.fade.gain.linearRampToValueAtTime(0, t + a / 1000); c.fundido = 2; c.fuente.stop(t + a / 1000); }
});

EM_JS(int, bgdsnd_reservar, (int n), {
    var S = Module.bgdSnd; if (!S) return 0;
    S.reservados = Math.max(0, Math.min(n, S.canales.length)); return S.reservados;
});

EM_JS(int, bgdsnd_volumen_sonido, (int id, int vol), {
    var S = Module.bgdSnd; if (!S || !S.sonidos[id]) return -1;
    var s = S.sonidos[id], antes = s.vol; if (vol >= 0) s.vol = Math.min(128, vol);
    S.canales.forEach(function(c) { if (c.sonido == id && c.sonando) S.suave(c.volumen.gain, (c.vol / 128) * (s.vol / 128)); });
    return antes;
});

EM_JS(void, bgdsnd_quitar_sonido, (int id), {
    var S = Module.bgdSnd; if (!S || !S.sonidos[id]) return;
    S.canales.forEach(function(c, i) { if (c.sonido == id) S.parar(i); });
    S.sonidos[id] = null;
});

EM_JS(void, bgdsnd_volumen_general, (int vol), {
    var S = Module.bgdSnd; if (S) S.suave(S.master.gain, Math.max(0, Math.min(128, vol)) / 128);
});

/* ---- musica ---- */

EM_JS(int, bgdsnd_cargar_musica, (const uint8_t *datos, int n, const char *nombre), {
    var S = Module.bgdSnd; if (!S) return 0;
    var ext = UTF8ToString(nombre).toLowerCase().split('.').pop();
    var tipo = { ogg: 'audio/ogg', oga: 'audio/ogg', opus: 'audio/ogg', mp3: 'audio/mpeg', wav: 'audio/wav', flac: 'audio/flac', m4a: 'audio/mp4', aac: 'audio/aac', webm: 'audio/webm' }[ext] || 'audio/ogg';
    var url = URL.createObjectURL(new Blob([HEAPU8.slice(datos, datos + n)], { type: tipo }));
    S.musicas.push({ url: url, tipo: ext.toUpperCase() });
    return S.musicas.length - 1;
});

EM_JS(void, bgdsnd_preparar_musica, (), {
    var S = Module.bgdSnd;
    S.elemento = function() {
        if (S.mus) return S.mus;
        var a = S.mus = new Audio(); a.preload = 'auto';
        S.musNodo = S.ctx.createMediaElementSource(a); S.musGain = S.ctx.createGain(); S.musFade = S.ctx.createGain();
        S.musNodo.connect(S.musGain); S.musGain.connect(S.musFade); S.musFade.connect(S.master);
        S.musGain.gain.value = S.musVol;
        a.addEventListener('ended', function() {
            if (S.musVueltas > 0) { S.musVueltas--; a.currentTime = 0; a.play().catch(function() {}); } else S.musQuiere = false;
        });
        return a;
    };
    /* vueltas: -1 sin fin, 0 o 1 una vez, n = n veces (como Mix_PlayMusic) */
    S.musica = function(id, vueltas, fadeMs, pos) {
        var m = S.musicas[id]; if (!m) return -1;
        var a = S.elemento(), t = S.ctx.currentTime;
        if (S.musParando) { clearTimeout(S.musParando); S.musParando = 0; }
        a.pause(); if (S.musId != id || a.src != m.url) a.src = m.url;
        S.musId = id; a.loop = vueltas < 0; S.musVueltas = vueltas > 1 ? vueltas - 1 : 0;
        try { a.currentTime = pos || 0; } catch (e) {}
        S.musFade.gain.cancelScheduledValues(t);
        if (fadeMs > 0) { S.musFade.gain.setValueAtTime(0, t); S.musFade.gain.linearRampToValueAtTime(1, t + fadeMs / 1000); S.musFundiendo = 1;
                          setTimeout(function() { if (S.musFundiendo == 1) S.musFundiendo = 0; }, fadeMs); }
        else { S.musFade.gain.setValueAtTime(1, t); S.musFundiendo = 0; }
        S.musQuiere = true; S.despertar();
        a.play().catch(function(e) { if (e.name == 'NotAllowedError') console.log('musica: empezara al pulsar una tecla o hacer clic');
                                     else if (e.name != 'AbortError') console.warn('musica: ' + e.name + ' ' + e.message); });
        return 0;
    };
});

EM_JS(int, bgdsnd_musica, (int id, int vueltas, int fadeMs, double pos), {
    var S = Module.bgdSnd; if (!S) return -1;
    return S.musica(id, vueltas, fadeMs, pos);
});

/* op: 0 parar, 1 pausar, 2 seguir, 3 sonando?, 4 pausada?, 5 fundido de salida (a ms), 6 fundiendo?, 7 volumen (a < 0: consultar),
       8 al principio, 9 ir a (seg en x), 10 posicion, 11 duracion */
EM_JS(double, bgdsnd_musica_op, (int op, int a, double x), {
    var S = Module.bgdSnd; if (!S) return -1;
    var m = S.mus, t = S.ctx.currentTime;
    switch (op) {
    case 0: S.musQuiere = false; if (m) { m.pause(); try { m.currentTime = 0; } catch (e) {} } S.musVueltas = 0; S.musFundiendo = 0; return 0;
    case 1: S.musQuiere = false; if (m) m.pause(); return 0;
    case 2: if (m && m.src) { S.musQuiere = true; S.despertar(); m.play().catch(function() {}); } return 0;
    case 3: return m && !m.paused && !m.ended ? 1 : 0;
    case 4: return m && m.paused && m.currentTime > 0 && !m.ended ? 1 : 0;
    case 5:
        if (!m || m.paused) return 0;
        S.musFade.gain.cancelScheduledValues(t); S.musFade.gain.setValueAtTime(S.musFade.gain.value, t); S.musFade.gain.linearRampToValueAtTime(0, t + a / 1000);
        S.musFundiendo = 2; if (S.musParando) clearTimeout(S.musParando);
        S.musQuiere = false; S.musParando = setTimeout(function() { S.musParando = 0; S.musFundiendo = 0; m.pause(); S.musVueltas = 0; }, a);
        return 1;
    case 6: return S.musFundiendo;
    case 7: var antes = Math.round(S.musVol * 128); if (a >= 0) { S.musVol = Math.min(128, a) / 128; if (S.musGain) S.suave(S.musGain.gain, S.musVol); } return antes;
    case 8: if (m) try { m.currentTime = 0; } catch (e) {} return 0;
    case 9: if (m) try { m.currentTime = x; } catch (e) {} return 0;
    case 10: return m ? m.currentTime : -1;
    case 11: return m && isFinite(m.duration) ? m.duration : -1;
    }
    return -1;
});

EM_JS(void, bgdsnd_quitar_musica, (int id), {
    var S = Module.bgdSnd; if (!S || !S.musicas[id]) return;
    if (S.musId == id && S.mus) { S.mus.pause(); S.mus.removeAttribute('src'); S.mus.load(); S.musId = 0; }
    URL.revokeObjectURL(S.musicas[id].url); S.musicas[id] = null;
});

/* ------------------------------------------------------------------------------------------------------------------------ */
/* C: la API de libbgsound.h                                                                                                 */
/* ------------------------------------------------------------------------------------------------------------------------ */

/* lee un fichero entero con las rutinas de BennuGD (mismas rutas y paquetes que el resto del motor) */
static uint8_t * leer_todo( const char * filename, int * n ) {
    file * fp = file_open( filename, "rb" );
    if ( !fp ) return NULL;
    long sz = file_size( fp );
    uint8_t * buf = ( sz > 0 ) ? malloc( sz ) : NULL;
    if ( buf && file_read( fp, buf, ( int ) sz ) != sz ) { free( buf ); buf = NULL; }
    file_close( fp );
    *n = ( int ) sz;
    return buf;
}

int bg_sound_init( int freq, int mode, int channels ) {
    if ( audio_initialized ) return 0;
    if ( channels <= 0 || channels > 32 ) channels = 32;
    if ( !bgdsnd_abrir( channels ) ) return -1;
    bgdsnd_preparar_tocar();
    bgdsnd_preparar_musica();
    audio_initialized = 1;
    return 0;
}

void bg_sound_quit() {
    if ( !audio_initialized ) return;
    bgdsnd_cerrar();
    audio_initialized = 0;
}

int bg_sound_is_initialized() { return audio_initialized; }
void bg_sound_system_init() {}
void bg_sound_system_finalize() { bg_sound_quit(); }

/* Musica */

int64_t bg_sound_load_music( const char * filename ) {
    int n; uint8_t * d;
    if ( !audio_initialized || !( d = leer_todo( filename, &n ) ) ) return 0;
    int id = bgdsnd_cargar_musica( d, n, filename );
    free( d );
    return id;
}

int bg_sound_play_music( int64_t id, int loops )                                   { return ( audio_initialized && id ) ? bgdsnd_musica( ( int ) id, loops, 0, 0.0 ) : -1; }
int bg_sound_fade_music_in( int64_t id, int loops, int ms )                        { return ( audio_initialized && id ) ? bgdsnd_musica( ( int ) id, loops, ms, 0.0 ) : -1; }
int bg_sound_fade_music_in_pos( int64_t id, int loops, int ms, double position )   { return ( audio_initialized && id ) ? bgdsnd_musica( ( int ) id, loops, ms, position ) : -1; }
int bg_sound_fade_music_off( int ms )             { return audio_initialized ? ( int ) bgdsnd_musica_op( 5, ms, 0 ) : 0; }
int bg_sound_is_fading_music()                    { return audio_initialized ? ( int ) bgdsnd_musica_op( 6, 0, 0 ) : -1; }
int bg_sound_unload_music( int64_t id )           { if ( audio_initialized && id ) bgdsnd_quitar_musica( ( int ) id ); return 0; }
int bg_sound_stop_music( void )                   { if ( audio_initialized ) bgdsnd_musica_op( 0, 0, 0 ); return 0; }
int bg_sound_pause_music( void )                  { if ( audio_initialized ) bgdsnd_musica_op( 1, 0, 0 ); return 0; }
int bg_sound_is_paused_music( void )              { return audio_initialized ? ( int ) bgdsnd_musica_op( 4, 0, 0 ) : -1; }
int bg_sound_resume_music( void )                 { if ( audio_initialized ) bgdsnd_musica_op( 2, 0, 0 ); return 0; }
int bg_sound_is_playing_music( void )             { return audio_initialized ? ( int ) bgdsnd_musica_op( 3, 0, 0 ) : 0; }
int bg_sound_set_music_volume( int volume ) {
    if ( !audio_initialized ) return -1;
    if ( volume < 0 ) volume = 0;
    if ( volume > 128 ) volume = 128;
    bgdsnd_musica_op( 7, volume, 0 );
    return 0;
}
int bg_sound_get_music_volume( int64_t id )                 { return audio_initialized ? ( int ) bgdsnd_musica_op( 7, -1, 0 ) : -1; }
int bg_sound_music_rewind()                                 { if ( audio_initialized ) bgdsnd_musica_op( 8, 0, 0 ); return 0; }
int bg_sound_set_music_playback_position( double position ) { if ( !audio_initialized ) return -1; bgdsnd_musica_op( 9, 0, position ); return 0; }
double bg_sound_get_music_playback_position( int64_t id )   { return audio_initialized ? bgdsnd_musica_op( 10, 0, 0 ) : -1.0; }
double bg_sound_get_music_duration( int64_t id )            { return audio_initialized ? bgdsnd_musica_op( 11, 0, 0 ) : -1.0; }
double bg_sound_get_music_loop_start_time( int64_t id )     { return -1.0; }
double bg_sound_get_music_loop_end_time( int64_t id )       { return -1.0; }
double bg_sound_get_music_loop_length_time( int64_t id )    { return -1.0; }

/* Efectos */

int64_t bg_sound_load_sound( const char * filename ) {
    int n; uint8_t * d;
    if ( !audio_initialized || !( d = leer_todo( filename, &n ) ) ) return 0;
    int id = bgdsnd_cargar_sonido( d, n );
    free( d );
    return id;
}

int bg_sound_play_sound( int64_t id, int loops, int channel )                           { return ( audio_initialized && id ) ? bgdsnd_tocar( ( int ) id, loops, channel, 0, 0 ) : -1; }
int bg_sound_play_sound_timed( int64_t id, int loops, int channel, int ticks )          { return ( audio_initialized && id ) ? bgdsnd_tocar( ( int ) id, loops, channel, ticks, 0 ) : -1; }
int bg_sound_fade_sound_in( int64_t id, int loops, int ms, int channel )                { return ( audio_initialized && id ) ? bgdsnd_tocar( ( int ) id, loops, channel, 0, ms ) : -1; }
int bg_sound_fade_sound_in_timed( int64_t id, int loops, int ms, int channel, int ticks ) { return ( audio_initialized && id ) ? bgdsnd_tocar( ( int ) id, loops, channel, ticks, ms ) : -1; }
int bg_sound_is_fading_channel( int channel )        { return audio_initialized ? bgdsnd_canal( 8, channel, 0, 0 ) : -1; }
int bg_sound_unload_sound( int64_t id )              { if ( audio_initialized && id ) bgdsnd_quitar_sonido( ( int ) id ); return 0; }
int bg_sound_stop_sound( int channel )               { if ( audio_initialized ) bgdsnd_canal( 0, channel, 0, 0 ); return 0; }
int bg_sound_pause_sound( int channel )              { if ( audio_initialized ) bgdsnd_canal( 1, channel, 0, 0 ); return 0; }
int bg_sound_is_paused_sound( int channel )          { return audio_initialized ? bgdsnd_canal( 4, channel, 0, 0 ) : -1; }
int bg_sound_resume_sound( int channel )             { if ( audio_initialized ) bgdsnd_canal( 2, channel, 0, 0 ); return 0; }
int bg_sound_is_playing_sound( int channel )         { return audio_initialized ? bgdsnd_canal( 3, channel, 0, 0 ) : 0; }
int bg_sound_fade_channel_off( int channel, int ms ) { return audio_initialized ? bgdsnd_canal( 7, channel, ms, 0 ) : -1; }
int bg_sound_set_sound_volume( int64_t sample, int volume ) { return ( audio_initialized && sample ) ? bgdsnd_volumen_sonido( ( int ) sample, volume ) : -1; }
int bg_sound_set_channel_volume( int channel, int volume )  { return audio_initialized ? bgdsnd_canal( 5, channel, volume, 0 ) : -1; }

/* Avanzadas */

int bg_sound_reserve_channels( int channels )                    { return audio_initialized ? bgdsnd_reservar( channels ) : -1; }
int bg_sound_set_panning( int channel, int left, int right )     { return audio_initialized ? bgdsnd_canal( 6, channel, left, right ) : -1; }
int bg_sound_set_position( int channel, int angle, int dist )    { return audio_initialized ? bgdsnd_canal( 10, channel, angle, dist ) : -1; }
int bg_sound_set_distance( int channel, int dist )               { return audio_initialized ? bgdsnd_canal( 10, channel, 0, dist ) : -1; }
int bg_sound_reverse_stereo( int channel, int flip )             { return audio_initialized ? bgdsnd_canal( 11, channel, flip, 0 ) : -1; }
int bg_sound_set_master_volume( int volume )                     { if ( !audio_initialized ) return -1; bgdsnd_volumen_general( volume ); return 0; }
int64_t bg_sound_expire_channel( int64_t channel, int64_t ticks ) { return audio_initialized ? bgdsnd_canal( 9, ( int ) channel, ( int ) ticks, 0 ) : -1; }

/* Grupos */

int64_t bg_sound_group_channel( int64_t channel, int tag ) { return audio_initialized ? bgdsnd_canal( 12, ( int ) channel, tag, 0 ) : 0; }
int64_t bg_sound_group_channels( int64_t from, int64_t to, int tag ) {
    if ( !audio_initialized ) return 0;
    for ( int64_t c = from; c <= to; c++ ) bgdsnd_canal( 12, ( int ) c, tag, 0 );
    return to - from + 1;
}
int64_t bg_sound_group_available( int tag ) { return audio_initialized ? bgdsnd_grupo( 0, tag, 0 ) : -1; }
int64_t bg_sound_group_count( int tag )     { return audio_initialized ? bgdsnd_grupo( 1, tag, 0 ) : 0; }
int64_t bg_sound_group_oldest( int tag )    { return audio_initialized ? bgdsnd_grupo( 2, tag, 0 ) : -1; }
int64_t bg_sound_group_newer( int tag )     { return audio_initialized ? bgdsnd_grupo( 3, tag, 0 ) : -1; }
int64_t bg_sound_group_stop( int tag )      { return audio_initialized ? bgdsnd_grupo( 4, tag, 0 ) : 0; }
int64_t bg_sound_group_fade_out( int tag, int ms ) { return audio_initialized ? bgdsnd_grupo( 5, tag, ms ) : 0; }

/* Decodificadores y etiquetas: los pone el navegador */

static const char * decodificadores[] = { "OGG", "MP3", "WAV", "FLAC" };
int bg_sound_get_num_music_decoders() { return 4; }
const char * bg_sound_get_music_decoder( int index ) { return ( index >= 0 && index < 4 ) ? decodificadores[index] : ""; }
int bg_sound_has_music_decoder( const char * name ) {
    for ( int i = 0; i < 4; i++ ) if ( name && !strcasecmp( name, decodificadores[i] ) ) return 1;
    return 0;
}
int bg_sound_get_music_type( int64_t id )                    { return 0; }
const char * bg_sound_get_music_title( int64_t id )          { return ""; }
const char * bg_sound_get_music_title_tag( int64_t id )      { return ""; }
const char * bg_sound_get_music_artist_tag( int64_t id )     { return ""; }
const char * bg_sound_get_music_album_tag( int64_t id )      { return ""; }
const char * bg_sound_get_music_copyright_tag( int64_t id )  { return ""; }

/* no se usa en la web (lo pedia SDL_mixer), pero esta en libbgsound.h */
SDL_RWops * SDL_RWFromBGDFP( file * fp ) { return NULL; }
