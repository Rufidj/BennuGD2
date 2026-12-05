#!/usr/bin/env python3
"""Servidor de la version web de BennuGD2: sirve los ficheros y hace de puente de red (solo biblioteca estandar).

  /red?tipo=udp&puerto=N            un socket UDP prestado al navegador (jugadores web y de PC se ven entre si)
  /red?tipo=tcp&host=ntfy.sh&...    solo el buzon de codigos de sala del juego

  python3 web/servidor.py                                        # solo este equipo: http://127.0.0.1:8765/bgdi.html
  python3 web/servidor.py --escucha 0.0.0.0 --lan                # tambien la red local
  python3 web/servidor.py --escucha 0.0.0.0                      # servidor en internet (abrir TCP del puerto y UDP)

WebSocket de un navegador a UDP es, por naturaleza, un puente hacia terceros: por eso hay limites (destinos, ritmo, tamano,
puertos) y las direcciones privadas solo se permiten con --lan.
"""
import argparse, asyncio, base64, hashlib, ipaddress, mimetypes, os, random, socket, ssl, struct, sys, time, urllib.parse

RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
BUZON = "ntfy.sh"
MAX_CLIENTES, MAX_POR_IP = 64, 12
MAX_PAQUETE, MAX_POR_SEGUNDO, MAX_DESTINOS, MAX_SIN_RESPUESTA = 512, 1500, 8, 400      # (un anfitrion con voz reenvia mucho)
args = None
virtuales, publicas, por_ip = {}, {}, {}
siguiente = [0]
buzon = {}


def aviso(*a):
    if args.verboso: print(*a, flush=True)


# ---------------------------------------------------------------- WebSocket
async def ws_leer(r):
    """(opcode, datos) del siguiente mensaje completo"""
    total, op = b"", None
    while True:
        a, b = await r.readexactly(2)
        n = b & 127
        if n == 126: n = struct.unpack(">H", await r.readexactly(2))[0]
        elif n == 127: n = struct.unpack(">Q", await r.readexactly(8))[0]
        if n > 65536 or len(total) > 65536 or not b & 128: raise ConnectionError("trama no valida")
        m = await r.readexactly(4)
        d = bytes(c ^ m[i & 3] for i, c in enumerate(await r.readexactly(n)))
        if a & 15 >= 8: return a & 15, d
        if a & 15: op = a & 15
        total += d
        if a & 128: return op, total


def ws_enviar(w, datos, op=2):
    if w.is_closing() or w.transport.get_write_buffer_size() > 262144: return
    n = len(datos)
    cab = bytes([128 | op, n]) if n < 126 else bytes([128 | op, 126]) + struct.pack(">H", n)
    w.write(cab + datos)


# ---------------------------------------------------------------- UDP
class Jugador(asyncio.DatagramProtocol):
    def __init__(self, w):
        self.w, self.t, self.publica, self.stun = w, None, None, None
        self.destinos, self.respondio, self.enviados = set(), set(), {}
        self.seg, self.n = 0, 0
        siguiente[0] += 1
        self.virtual = "100.64.%d.%d" % (siguiente[0] // 250 % 250, siguiente[0] % 250 + 1)

    def connection_made(self, t): self.t = t

    def datagram_received(self, d, origen):
        if self.stun and len(d) >= 20 and d[8:20] == self.stun[0]:
            i = 20
            while i + 4 <= len(d):
                tipo, l = struct.unpack(">HH", d[i:i + 4])
                if tipo == 0x20 and l >= 8:
                    p = struct.unpack(">H", d[i + 6:i + 8])[0] ^ 0x2112
                    ip = bytes(a ^ b for a, b in zip(d[i + 8:i + 12], b"\x21\x12\xa4\x42"))
                    if not self.stun[1].done(): self.stun[1].set_result((socket.inet_ntoa(ip), p))
                i += 4 + (l + 3 & ~3)
            return
        if len(d) <= MAX_PAQUETE: self.entregar(origen, d)

    def error_received(self, e): pass

    def entregar(self, origen, d):
        self.respondio.add(origen)
        ws_enviar(self.w, socket.inet_aton(origen[0]) + struct.pack(">H", origen[1]) + d)

    def enviar(self, ip, puerto, d):
        ahora = int(time.monotonic())
        if ahora != self.seg: self.seg, self.n = ahora, 0
        self.n += 1
        if self.n > MAX_POR_SEGUNDO or len(d) > MAX_PAQUETE: return
        # otro jugador web de este mismo puente: sin salir a la red
        otro = virtuales.get(ip)
        if otro: return otro.entregar((self.virtual, args.puerto_virtual), d)
        otro = publicas.get((ip, puerto))
        if otro: return otro.entregar(self.publica, d)
        a = ipaddress.ip_address(ip)
        if puerto < 1024 or a.is_multicast or a.is_unspecified or ip == "255.255.255.255": return
        if not a.is_global and not args.lan: return aviso("rechazado destino privado", ip, puerto)
        destino = (ip, puerto)
        if destino not in self.destinos:
            if len(self.destinos) >= MAX_DESTINOS: return
            self.destinos.add(destino)
        if destino not in self.respondio:
            self.enviados[destino] = self.enviados.get(destino, 0) + 1
            if self.enviados[destino] > MAX_SIN_RESPUESTA: return
        self.t.sendto(d, destino)

    async def direccion_publica(self):
        puerto = self.t.get_extra_info("sockname")[1]
        if args.ip: return args.ip, puerto
        bucle = asyncio.get_running_loop()
        for servidor in (("stun.l.google.com", 19302), ("stun.cloudflare.com", 3478)):
            try:
                info = await bucle.getaddrinfo(*servidor, family=socket.AF_INET, type=socket.SOCK_DGRAM)
                tid = os.urandom(12)
                self.stun = (tid, bucle.create_future())
                self.t.sendto(b"\x00\x01\x00\x00\x21\x12\xa4\x42" + tid, info[0][4])
                return await asyncio.wait_for(self.stun[1], 1.5)
            except (OSError, asyncio.TimeoutError):
                pass
        return "127.0.0.1", puerto


async def puente_udp(r, w, q):
    bucle = asyncio.get_running_loop()
    pedido = int(q.get("puerto", "0") or 0)
    j = Jugador(w)
    for p in ([pedido] if 1024 <= pedido < 65536 else []) + [0]:
        try:
            await bucle.create_datagram_endpoint(lambda: j, local_addr=("0.0.0.0", p)); break
        except OSError:
            if p == 0: raise
    try:
        j.publica = await j.direccion_publica()
        j.stun = None
        virtuales[j.virtual] = j
        publicas[j.publica] = j
        aviso("udp", j.virtual, "=", "%s:%d" % j.publica)
        ws_enviar(w, ("HOLA %s:%d %s" % (j.publica[0], j.publica[1], j.virtual)).encode(), 1)
        while True:
            op, d = await ws_leer(r)
            if op == 8: break
            if op == 9: ws_enviar(w, d, 10)
            if op == 2 and len(d) > 6: j.enviar(socket.inet_ntoa(d[:4]), struct.unpack(">H", d[4:6])[0], d[6:])
    finally:
        virtuales.pop(j.virtual, None)
        if publicas.get(j.publica) is j: del publicas[j.publica]
        j.t.close()


# ---------------------------------------------------------------- TCP: solo el buzon de salas
def buzon_local(pet):
    cab, _, cuerpo = pet.partition(b"\r\n\r\n")
    metodo, ruta = cab.split(b" ")[:2]
    tema = ruta.split(b"?")[0].split(b"/")[1]
    ahora = time.time()
    for k in [k for k, v in buzon.items() if ahora - v[0] > 3600]: del buzon[k]
    if metodo == b"POST" and len(buzon) < 500:
        v = buzon.setdefault(tema, [ahora, []]); v[1] = (v[1] + [cuerpo[:200]])[-12:]
    lineas = buzon.get(tema, [0, []])[1] if metodo == b"GET" else []
    return b"HTTP/1.0 200 OK\r\n\r\n" + b"".join(l + b"\n" for l in lineas)


async def puente_tcp(r, w, q):
    if q.get("host") != BUZON or q.get("puerto") != "80": return aviso("tcp rechazado", q)
    if args.buzon_local:
        ws_enviar(w, b"OK", 1)
        pet = b""
        while True:
            op, d = await asyncio.wait_for(ws_leer(r), 10)
            if op != 2: return
            pet += d
            cab, sep, cuerpo = pet.partition(b"\r\n\r\n")
            largo = [int(l.split(b":")[1]) for l in cab.split(b"\r\n") if l.lower().startswith(b"content-length")]
            if sep and len(cuerpo) >= (largo[0] if largo else 0): break
        ws_enviar(w, buzon_local(pet))
        return
    tr, tw = await asyncio.wait_for(asyncio.open_connection(BUZON, 80), 5)
    ws_enviar(w, b"OK", 1)

    async def subir():
        total = 0
        while True:
            op, d = await ws_leer(r)
            total += len(d)
            if op == 8 or total > 4096: return
            if op == 2: tw.write(d)

    async def bajar():
        total = 0
        while total < 65536:
            d = await tr.read(4096)
            if not d: return
            total += len(d); ws_enviar(w, d)
    t = [asyncio.ensure_future(subir()), asyncio.ensure_future(bajar())]
    await asyncio.wait(t, timeout=15, return_when=asyncio.FIRST_COMPLETED)
    for x in t: x.cancel()
    await asyncio.gather(*t, return_exceptions=True)
    tw.close()


# ---------------------------------------------------------------- HTTP
async def atender(r, w):
    ip = w.get_extra_info("peername")[0]
    try:
        cab = (await asyncio.wait_for(r.readuntil(b"\r\n\r\n"), 15)).decode("latin1").split("\r\n")
        metodo, destino = cab[0].split(" ")[:2]
        h = {k.strip().lower(): v.strip() for k, _, v in (l.partition(":") for l in cab[1:] if l)}
        u = urllib.parse.urlsplit(destino)
        if u.path == "/red" and h.get("upgrade", "").lower() == "websocket":
            if sum(por_ip.values()) >= MAX_CLIENTES or por_ip.get(ip, 0) >= MAX_POR_IP: return
            clave = base64.b64encode(hashlib.sha1((h["sec-websocket-key"] + "258EAFA5-E914-47DA-95CA-C5AB0DC85B11").encode()).digest()).decode()
            w.write(("HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Accept: %s\r\n\r\n" % clave).encode())
            q = dict(urllib.parse.parse_qsl(u.query))
            por_ip[ip] = por_ip.get(ip, 0) + 1
            try:
                await (puente_udp if q.get("tipo") == "udp" else puente_tcp)(r, w, q)
                ws_enviar(w, b"", 8)
            finally:
                por_ip[ip] -= 1
            return
        ruta = os.path.normpath(urllib.parse.unquote(u.path)).lstrip("/")
        f = os.path.join(args.dir, ruta)                              # los enlaces dentro de la carpeta (datos del juego) se siguen
        if metodo not in ("GET", "HEAD") or ruta.startswith("..") or "\0" in ruta or not os.path.isfile(f):
            w.write(b"HTTP/1.1 404 Not Found\r\nContent-Length: 0\r\nConnection: close\r\n\r\n"); return
        tipo = {".wasm": "application/wasm", ".js": "text/javascript", ".html": "text/html; charset=utf-8"}.get(os.path.splitext(f)[1]) or mimetypes.guess_type(f)[0] or "application/octet-stream"
        w.write(("HTTP/1.1 200 OK\r\nContent-Type: %s\r\nContent-Length: %d\r\nCache-Control: no-cache\r\nConnection: close\r\n\r\n" % (tipo, os.path.getsize(f))).encode())
        if metodo == "GET":
            with open(f, "rb") as o:
                while True:
                    d = o.read(262144)
                    if not d: break
                    w.write(d); await w.drain()
    except (asyncio.IncompleteReadError, asyncio.TimeoutError, ConnectionError, ValueError, KeyError, OSError) as e:
        aviso("conexion", ip, type(e).__name__, e)
    finally:
        try: await w.drain()
        except ConnectionError: pass
        w.close()


async def main():
    tls = None
    if args.cert:
        tls = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER); tls.load_cert_chain(args.cert, args.clave)
    s = await asyncio.start_server(atender, args.escucha, args.puerto, ssl=tls)
    print("%s://%s:%d/bgdi.html   (carpeta %s)" % ("https" if tls else "http", args.escucha, args.puerto, args.dir), flush=True)
    async with s: await s.serve_forever()


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--puerto", type=int, default=8765)
    p.add_argument("--escucha", default="127.0.0.1")
    p.add_argument("--dir", default=os.path.join(RAIZ, "build", "wasm", "bin"))
    p.add_argument("--ip", help="direccion publica del puente (si no, se averigua con STUN)")
    p.add_argument("--lan", action="store_true", help="permite enviar a direcciones privadas / este equipo")
    p.add_argument("--buzon-local", action="store_true", help="los codigos de sala se guardan aqui en vez de en ntfy.sh (solo entre jugadores web)")
    p.add_argument("--puerto-virtual", type=int, default=24500, help="puerto con el que se ven entre si los jugadores web (el RED_PUERTO del juego)")
    p.add_argument("--cert", help="certificado (PEM) para servir por https/wss; el microfono lo exige fuera de localhost")
    p.add_argument("--clave", help="clave privada del certificado")
    p.add_argument("--verboso", action="store_true")
    args = p.parse_args()
    try: asyncio.run(main())
    except KeyboardInterrupt: pass
