/* libmod_net en el navegador: sustituye a net.c. Un navegador no puede abrir UDP ni TCP, asi que todo pasa por WebSocket a un
   puente (web/servidor.py) que presta a cada jugador un socket UDP de verdad: la API (y el .prg) no cambian y se juega tambien
   contra la version de PC. No hay modo servidor TCP. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <emscripten.h>
#include "net.h"

/* abre ws(s)://.../red?consulta y espera el primer mensaje de texto del puente. Devuelve un numero de conexion o 0 */
EM_ASYNC_JS(int, bgdws_abrir, (const char *consulta, char *saludo, int max), {
    var base = Module.bgdRed || ((location.protocol == 'https:' ? 'wss://' : 'ws://') + location.host + '/red');
    var tabla = Module.bgdWS || (Module.bgdWS = { n: 0, c: {} });
    var s = { q: [], cerrado: false };
    try { s.ws = new WebSocket(base + '?' + UTF8ToString(consulta)); } catch (e) { return 0; }
    s.ws.binaryType = 'arraybuffer';
    var texto = await new Promise(function(listo) {
        var t = setTimeout(function() { listo(null); }, 6000);
        s.ws.onmessage = function(e) {
            if (typeof e.data == 'string') { clearTimeout(t); listo(e.data); }
            else s.q.push(new Uint8Array(e.data));
        };
        s.ws.onclose = s.ws.onerror = function() { s.cerrado = true; clearTimeout(t); listo(null); };
    });
    if (texto === null) { console.warn('red: no hay puente en ' + base); try { s.ws.close(); } catch (e) {} return 0; }
    var id = ++tabla.n; tabla.c[id] = s;
    stringToUTF8(texto, saludo, max);
    return id;
});

EM_JS(int, bgdws_enviar, (int id, const void *p, int n), {
    var s = Module.bgdWS && Module.bgdWS.c[id];
    if (!s || s.cerrado || s.ws.readyState != 1) return -1;
    if (s.ws.bufferedAmount > 262144) return n;                 /* atascado: se pierde, como un datagrama */
    s.ws.send(HEAPU8.slice(p, p + n));
    return n;
});

/* un mensaje entero (datagrama): bytes copiados, 0 si no hay, -1 si la conexion se ha cerrado */
EM_JS(int, bgdws_mensaje, (int id, void *p, int max), {
    var s = Module.bgdWS && Module.bgdWS.c[id];
    if (!s) return -1;
    var m = s.q.shift();
    if (!m) return s.cerrado ? -1 : 0;
    var n = Math.min(m.length, max); HEAPU8.set(m.subarray(0, n), p);
    return n;
});

/* flujo (TCP): hasta max bytes; 0 = cerrado y vaciado, -1 = de momento nada */
EM_JS(int, bgdws_flujo, (int id, void *p, int max), {
    var s = Module.bgdWS && Module.bgdWS.c[id];
    if (!s) return 0;
    var n = 0;
    while (s.q.length && n < max) {
        var m = s.q[0], k = Math.min(m.length, max - n);
        HEAPU8.set(m.subarray(0, k), p + n); n += k;
        if (k == m.length) s.q.shift(); else s.q[0] = m.subarray(k);
    }
    return n ? n : (s.cerrado ? 0 : -1);
});

EM_JS(int, bgdws_pendiente, (int id), {
    var s = Module.bgdWS && Module.bgdWS.c[id];
    if (!s) return -1;
    var n = 0; s.q.forEach(function(m) { n += m.length; });
    return n ? n : (s.cerrado ? -1 : 0);
});

EM_JS(void, bgdws_cerrar, (int id), {
    var s = Module.bgdWS && Module.bgdWS.c[id];
    if (s) { try { s.ws.close(); } catch (e) {} delete Module.bgdWS.c[id]; }
});

int net_init() { return 0; }
void net_exit() {}

/* ------------------------------------------------------------------------- UDP */
typedef struct { int id; char publica[64]; char virtual_[48]; char fromip[48]; int fromport; } _udp;
static char mi_virtual[48] = "";

void *net_udp_open(int port) {
    char consulta[64], saludo[160] = "";
    _udp *u = (_udp *)calloc(1, sizeof(_udp));
    if (!u) return NULL;
    snprintf(consulta, sizeof consulta, "tipo=udp&puerto=%d", port);
    u->id = bgdws_abrir(consulta, saludo, sizeof saludo);
    if (!u->id || sscanf(saludo, "HOLA %63s %47s", u->publica, u->virtual_) != 2) { if (u->id) bgdws_cerrar(u->id); free(u); return NULL; }
    strcpy(mi_virtual, u->virtual_);
    return u;
}

int net_udp_sendto(void *up, const char *ip, int port, const void *buf, size_t len) {
    _udp *u = (_udp *)up;
    unsigned char m[6 + 1500];
    unsigned a, b, c, d;
    if (!u || len > 1500 || sscanf(ip, "%u.%u.%u.%u", &a, &b, &c, &d) != 4 || a > 255 || b > 255 || c > 255 || d > 255) return -1;
    m[0] = a; m[1] = b; m[2] = c; m[3] = d; m[4] = port >> 8; m[5] = port & 255;
    memcpy(m + 6, buf, len);
    return bgdws_enviar(u->id, m, (int)len + 6) < 0 ? -1 : (int)len;
}

int net_udp_recv(void *up, void *buf, size_t len) {
    _udp *u = (_udp *)up;
    unsigned char m[6 + 1500];
    if (!u) return -1;
    int n = bgdws_mensaje(u->id, m, sizeof m);
    if (n <= 6) return n < 0 ? -1 : 0;
    snprintf(u->fromip, sizeof u->fromip, "%u.%u.%u.%u", m[0], m[1], m[2], m[3]);
    u->fromport = (m[4] << 8) | m[5];
    n -= 6; if ((size_t)n > len) n = (int)len;
    memcpy(buf, m + 6, n);
    return n;
}

const char *net_udp_from_ip(void *up) { _udp *u = (_udp *)up; return u ? u->fromip : ""; }
int net_udp_from_port(void *up) { _udp *u = (_udp *)up; return u ? u->fromport : 0; }
void net_udp_close(void *up) { _udp *u = (_udp *)up; if (u) { bgdws_cerrar(u->id); free(u); } }

/* la direccion publica la sabe el puente (es la suya) */
char *net_udp_stun(void *up, const char *server, int port) { (void)server; (void)port; _udp *u = (_udp *)up; return u ? strdup(u->publica) : NULL; }

/* "direccion local": la virtual dentro del puente, para dos jugadores web detras del mismo */
char *net_getlocaladdr(void) { return strdup(mi_virtual); }

/* ------------------------------------------------------------------------- TCP (solo cliente, y solo a lo que permita el puente) */
_net *net_open(enum net_mode mode, enum net_proto proto, char *addr, int port) {
    char consulta[300], saludo[32] = "";
    if (mode != NET_MODE_CLIENT || proto != NET_PROTO_TCP || !addr) { fprintf(stderr, "red: en web solo hay TCP cliente y UDP por net_udp_*\n"); return NULL; }
    snprintf(consulta, sizeof consulta, "tipo=tcp&host=%s&puerto=%d", addr, port);
    int id = bgdws_abrir(consulta, saludo, sizeof saludo);
    if (!id) return NULL;
    _net *n = (_net *)calloc(1, sizeof(_net));
    n->mode = mode; n->proto = proto; n->sock = id;
    return n;
}

int net_wait(List *socks, int timeout, List *events) {
    double fin = emscripten_get_now() + timeout;
    for (;;) {
        int hay = 0; void *ctx = NULL; _net *s;
        if (events) list_empty(events, NULL);
        while ((s = list_walk(socks, &ctx))) {
            s->is_new_connection = 0;
            if (bgdws_pendiente(s->sock) != 0) { hay++; if (events) list_insertItem(events, s); }
        }
        if (hay || (timeout != -1 && emscripten_get_now() >= fin)) return hay;
        emscripten_sleep(5);
    }
}

int net_send(_net *neth, const void *buf, size_t len) { return neth ? bgdws_enviar(neth->sock, buf, (int)len) : -1; }
int net_recv(_net *neth, void *buf, size_t len) { return neth ? bgdws_flujo(neth->sock, buf, (int)len) : -1; }
void net_close(_net *neth) { if (neth) { bgdws_cerrar(neth->sock); free(neth); } }
int net_getavailablebytes(_net *neth) { int n = neth ? bgdws_pendiente(neth->sock) : 0; return n > 0 ? n : 0; }
int net_getReceiveBufferSize(_net *neth) { (void)neth; return 65536; }
char *net_getremoteaddr(_net *neth) { (void)neth; return NULL; }
int net_is_new_connection(_net *neth) { return neth ? neth->is_new_connection : 0; }
int net_is_message_incoming(_net *neth) { return neth ? !neth->is_new_connection : 0; }
