/* Chat de voz en el navegador: mismo codec y mismos paquetes que voice.c (Opus 16 kHz, 20 ms, 40 bytes), asi que web y PC se
   oyen entre si. El microfono y el altavoz van por WebAudio (un AudioWorklet propio) en vez de SDL: SDL en Emscripten solo
   admite un dispositivo de salida y ya lo usa SDL_mixer. El microfono exige pagina segura (https o localhost). */
#include <stdint.h>
#include <string.h>
#include <SDL.h>
#include <emscripten.h>
#include <opus.h>
#include "bgddl.h"
#include "libmod_net.h"

#define VOZ_HZ      16000
#define VOZ_FRAME   320
#define VOZ_SLOTS   8

static OpusEncoder *enc = NULL;
static OpusDecoder *dec[VOZ_SLOTS];
static Uint32 ultimo[VOZ_SLOTS];
static int volumen = 100, nivel = 0, hang = 0, puerta = 12;

EM_JS(int, bgdvoz_abrir, (), {
    if (Module.bgdVoz) return 3;
    var AC = window.AudioContext || window.webkitAudioContext;
    if (!AC) return 0;
    var v = Module.bgdVoz = { mic: [], ctx: new AC(), nodo: null, flujo: null, fuera: false, tx: 0, rx: 0 };
    if (!v.ctx.audioWorklet) { console.warn('voz: el navegador solo la permite en paginas seguras (https o localhost)'); v.ctx.close(); Module.bgdVoz = null; return 0; }
    /* el worklet trabaja al ritmo del altavoz y convierte desde/hacia 16 kHz; cola por hablante con 60 ms de colchon */
    var codigo = `
    class BgdVoz extends AudioWorkletProcessor {
      constructor() {
        super();
        this.h = []; for (let i = 0; i < 8; i++) this.h.push({ b: new Float32Array(3840), rd: 0, n: 0, f: 0, on: false });
        this.paso = 16000 / sampleRate; this.t = 0; this.suma = 0; this.cuantas = 0; this.m = new Int16Array(320); this.nm = 0;
        this.port.onmessage = e => { const h = this.h[e.data.s], p = e.data.pcm; if (h.n + p.length > 3840) { h.n = 0; h.rd = 0; h.on = false; }
          for (let i = 0; i < p.length; i++) h.b[(h.rd + h.n + i) % 3840] = p[i] / 32768; h.n += p.length; };
      }
      process(ent, sal) {
        const o = sal[0][0], e = ent[0] && ent[0][0];
        o.fill(0);
        for (const h of this.h) {
          if (!h.on) { if (h.n >= 960) { h.on = true; h.f = 0; } else continue; }
          for (let i = 0; i < o.length; i++) {
            if (h.n < 2) { h.on = false; h.n = 0; break; }
            const a = h.b[h.rd], b = h.b[(h.rd + 1) % 3840];
            o[i] += a + (b - a) * h.f;
            h.f += this.paso; while (h.f >= 1) { h.f -= 1; h.rd = (h.rd + 1) % 3840; h.n--; }
          }
        }
        for (let i = 0; i < o.length; i++) o[i] = Math.max(-1, Math.min(1, o[i]));
        for (let c = 1; c < sal[0].length; c++) sal[0][c].set(o);
        if (e) for (let i = 0; i < e.length; i++) {
          this.suma += e[i]; this.cuantas++; this.t += this.paso;
          if (this.t >= 1) {
            this.t -= 1; this.m[this.nm++] = Math.max(-32768, Math.min(32767, this.suma / this.cuantas * 32767)); this.suma = 0; this.cuantas = 0;
            if (this.nm == 320) { this.port.postMessage(this.m.slice()); this.nm = 0; }
          }
        }
        return true;
      }
    }
    registerProcessor('bgd-voz', BgdVoz);`;
    /* el navegador no deja sonar hasta que el usuario toca algo */
    v.despertar = function() { if (v.ctx.state == 'suspended') v.ctx.resume(); };
    window.addEventListener('keydown', v.despertar, true); window.addEventListener('pointerdown', v.despertar, true);
    v.despertar();
    var url = URL.createObjectURL(new Blob([codigo], { type: 'text/javascript' }));
    v.ctx.audioWorklet.addModule(url).then(function() {
        URL.revokeObjectURL(url);
        if (v.fuera) return;
        v.nodo = new AudioWorkletNode(v.ctx, 'bgd-voz', { numberOfInputs: 1, numberOfOutputs: 1, outputChannelCount: [2] });
        v.nodo.port.onmessage = function(e) { v.mic.push(e.data); if (v.mic.length > 12) v.mic.length = 0; };
        v.nodo.connect(v.ctx.destination);
        if (!navigator.mediaDevices) { console.warn('voz: sin microfono (pagina no segura)'); return; }
        return navigator.mediaDevices.getUserMedia({ audio: { echoCancellation: true, noiseSuppression: true, autoGainControl: true } }).then(function(f) {
            if (v.fuera) { f.getTracks().forEach(function(t) { t.stop(); }); return; }
            v.flujo = f; v.ctx.createMediaStreamSource(f).connect(v.nodo); console.log('voz: microfono abierto');
        });
    }).catch(function(e) { console.warn('voz: ' + e.name + ' ' + e.message); });
    return 3;
});

EM_JS(void, bgdvoz_cerrar, (), {
    var v = Module.bgdVoz; if (!v) return;
    v.fuera = true; Module.bgdVoz = null;
    window.removeEventListener('keydown', v.despertar, true); window.removeEventListener('pointerdown', v.despertar, true);
    if (v.flujo) v.flujo.getTracks().forEach(function(t) { t.stop(); });
    v.ctx.close();
});

/* copia en destino la trama de microfono mas antigua; 0 si no hay */
EM_JS(int, bgdvoz_leer, (short *destino), {
    var v = Module.bgdVoz; if (!v || !v.mic.length) return 0;
    HEAP16.set(v.mic.shift(), destino >> 1); return 1;
});

EM_JS(void, bgdvoz_sonar, (int s, const short *pcm, int n), {
    var v = Module.bgdVoz; if (!v || !v.nodo) return;
    v.nodo.port.postMessage({ s: s, pcm: HEAP16.slice(pcm >> 1, (pcm >> 1) + n) });
});

int64_t libmod_net_voice_start( INSTANCE *my, int64_t *params ) {
    int err, s, r;
    if ( enc ) return 1;
    r = bgdvoz_abrir();
    if ( !r ) return 0;
    enc = opus_encoder_create( VOZ_HZ, 1, OPUS_APPLICATION_VOIP, &err );
    if ( !enc ) { bgdvoz_cerrar(); return 0; }
    opus_encoder_ctl( enc, OPUS_SET_BITRATE( 16000 ) );
    opus_encoder_ctl( enc, OPUS_SET_VBR( 0 ) );
    opus_encoder_ctl( enc, OPUS_SET_COMPLEXITY( 5 ) );
    opus_encoder_ctl( enc, OPUS_SET_SIGNAL( OPUS_SIGNAL_VOICE ) );
    opus_encoder_ctl( enc, OPUS_SET_INBAND_FEC( 0 ) );
    for ( s = 0; s < VOZ_SLOTS; s++ ) { dec[s] = opus_decoder_create( VOZ_HZ, 1, &err ); ultimo[s] = 0; }
    return r;
}

int64_t libmod_net_voice_stop( INSTANCE *my, int64_t *params ) {
    int s;
    bgdvoz_cerrar();
    if ( enc ) { opus_encoder_destroy( enc ); enc = NULL; }
    for ( s = 0; s < VOZ_SLOTS; s++ ) if ( dec[s] ) { opus_decoder_destroy( dec[s] ); dec[s] = NULL; }
    return 0;
}

int64_t libmod_net_voice_encode( INSTANCE *my, int64_t *params ) {
    short pcm[VOZ_FRAME]; int i, pico = 0, modo = ( int ) params[2], r, enviar;
    unsigned char *dst = ( unsigned char * )( intptr_t ) params[0];
    if ( !enc || !bgdvoz_leer( pcm ) ) return 0;
    for ( i = 0; i < VOZ_FRAME; i++ ) { int a = pcm[i] < 0 ? -pcm[i] : pcm[i]; if ( a > pico ) pico = a; }
    nivel = pico * 100 / 12000; if ( nivel > 100 ) nivel = 100;
    enviar = ( modo == 1 );
    if ( modo == 2 ) { if ( nivel >= puerta ) hang = 15; if ( hang > 0 ) { enviar = 1; hang--; } }
    if ( !enviar ) return -1;
    r = opus_encode( enc, pcm, VOZ_FRAME, dst, ( int ) params[1] );
    return r > 0 ? r : -1;
}

int64_t libmod_net_voice_decode( INSTANCE *my, int64_t *params ) {
    int s = ( int ) params[0], len = ( int ) params[2], n, i; short pcm[VOZ_FRAME];
    if ( !enc || s < 0 || s >= VOZ_SLOTS || !dec[s] ) return 0;
    n = opus_decode( dec[s], len > 0 ? ( const unsigned char * )( intptr_t ) params[1] : NULL, len, pcm, VOZ_FRAME, 0 );
    if ( n <= 0 ) return 0;
    for ( i = 0; i < n; i++ ) { int v = pcm[i] * volumen / 100; pcm[i] = ( short )( v > 32767 ? 32767 : v < -32768 ? -32768 : v ); }
    bgdvoz_sonar( s, pcm, n );
    ultimo[s] = SDL_GetTicks();
    return n;
}

int64_t libmod_net_voice_speaking( INSTANCE *my, int64_t *params ) {
    int s = ( int ) params[0];
    if ( s < 0 || s >= VOZ_SLOTS || !ultimo[s] ) return 0;
    return ( SDL_GetTicks() - ultimo[s] ) < 350 ? 1 : 0;
}
int64_t libmod_net_voice_level( INSTANCE *my, int64_t *params ) { return nivel; }
int64_t libmod_net_voice_volume( INSTANCE *my, int64_t *params ) { volumen = ( int ) params[0]; if ( volumen < 0 ) volumen = 0; if ( volumen > 400 ) volumen = 400; return 0; }
int64_t libmod_net_voice_gate( INSTANCE *my, int64_t *params ) { puerta = ( int ) params[0]; return 0; }
