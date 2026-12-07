/*
 *  Copyright (C) SplinterGU (Fenix/BennuGD) (Since 2006)
 *
 *  This file is part of Bennu Game Development
 *
 *  This software is provided 'as-is', without any express or implied
 *  warranty. In no event will the authors be held liable for any damages
 *  arising from the use of this software.
 *
 *  Permission is granted to anyone to use this software for any purpose,
 *  including commercial applications, and to alter it and redistribute it
 *  freely, subject to the following restrictions:
 *
 *     1. The origin of this software must not be misrepresented; you must not
 *     claim that you wrote the original software. If you use this software
 *     in a product, an acknowledgment in the product documentation would be
 *     appreciated but is not required.
 *
 *     2. Altered source versions must be plainly marked as such, and must not be
 *     misrepresented as being the original software.
 *
 *     3. This notice may not be removed or altered from any source
 *     distribution.
 *
 */

/* --------------------------------------------------------------------------- */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>

#ifdef _WIN32
#ifdef _WIN32_WINNT
#undef _WIN32_WINNT
#define _WIN32_WINNT 0x0600  // Define Windows Vista or higher
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#pragma comment(lib, "ws2_32.lib")
#elif __SWITCH__
#include <switch.h>
#endif

#include "net.h"

#ifdef PS3_PPU

#include "net_ps3.inc"

#else

#ifndef _WIN32
    #define closesocket(x)    close(x)
#endif

/* --------------------------------------------------------------------------- */

/** Initialize networking library.
 * This function initializes the networking library. On Windows, it initializes Winsock,
 * and on Switch, it initializes sockets.
 * \return 0 on success, -1 on failure.
 */
int net_init() {
#ifdef _WIN32
    WSADATA wsaData;
    if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0) {
        perror("WSAStartup failed");
        return -1;
    }
#elif __SWITCH__
    socketInitializeDefault();
    sslInitialize(0x300);          /* the console's SSL service: FFmpeg's https/tls protocol (tls_libnx) uses it */
#endif
    return 0;
}

/* --------------------------------------------------------------------------- */

/** Cleanup networking library.
 * This function cleans up the networking library. On Windows, it calls WSACleanup,
 * and on Switch, it exits the socket service.
 */
void net_exit() {
#ifdef _WIN32
    WSACleanup();
#elif __SWITCH__
    sslExit();
    socketExit();
#endif
}

/* --------------------------------------------------------------------------- */

/** Open a network connection.
 * This function opens a network connection based on the specified mode, protocol, address, and port.
 * \param mode Mode of operation (server or client).
 * \param proto Protocol to use (TCP or UDP).
 * \param addr Address to bind/connect.
 * \param port Port to bind/connect.
 * \return Pointer to the newly opened network connection (_net structure), or NULL on failure.
 */
_net *net_open(enum net_mode mode, enum net_proto proto, char *addr, int port) {
#ifndef PS3_PPU
    _net *neth = malloc(sizeof(_net));
    if (!neth) {
        perror("Error allocating memory for _net");
        return NULL;
    }

    memset(neth, 0, sizeof(_net));
    neth->mode = mode;
    neth->proto = proto;

    struct addrinfo hints, *res;
    char port_str[6]; // Maximum number of characters for a port (including null terminator)

    snprintf(port_str, sizeof(port_str), "%d", port);

    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_UNSPEC; // IPv4 or IPv6
    hints.ai_socktype = (proto == NET_PROTO_UDP) ? SOCK_DGRAM : SOCK_STREAM;
    hints.ai_flags = (mode == NET_MODE_SERVER) ? AI_PASSIVE : 0; // For binding in server mode

    int status = getaddrinfo(addr, port_str, &hints, &res);
    if (status != 0) {
        fprintf(stderr, "Error obtaining address information: %s\n", gai_strerror(status));
        free(neth);
        return NULL;
    }

    // Iterate over all addresses and connect/bind to the first available
    struct addrinfo *p;
    for (p = res; p != NULL; p = p->ai_next) {
        neth->sock = socket(p->ai_family, p->ai_socktype, p->ai_protocol);
        if (neth->sock == -1) {
            perror("Error creating socket");
            continue;
        }

        setsockopt(neth->sock, SOL_SOCKET, SO_REUSEADDR, (const char *)&(int){1}, sizeof(int));

        if (proto == NET_PROTO_TCP) {
            // Configure other socket options (KEEPALIVE, NODELAY)
            setsockopt(neth->sock, SOL_SOCKET, SO_KEEPALIVE, (const char *)&(int){1}, sizeof(int));
            setsockopt(neth->sock, IPPROTO_TCP, TCP_NODELAY, (const char *)&(int){1}, sizeof(int));
//        setsockopt(neth->sock, SOL_SOCKET, SO_DONTROUTE, &(int){1}, sizeof(int));
        }

        if (mode == NET_MODE_SERVER) {
            if (bind(neth->sock, p->ai_addr, p->ai_addrlen) != 0) {
                closesocket(neth->sock);
                perror("Error in socket bind");
                continue;
            }

            if (proto == NET_PROTO_TCP && listen(neth->sock, SOMAXCONN) == -1) {
                closesocket(neth->sock);
                perror("Error in socket listen");
                continue;
            }
        } else if (proto == NET_PROTO_TCP) {
#if defined(_WIN32)
            /* connect con tiempo limite (4 s) tambien en Windows */
            {
                u_long nb = 1; ioctlsocket(neth->sock, FIONBIO, &nb);
                int cr = connect(neth->sock, p->ai_addr, (int)p->ai_addrlen);
                if (cr != 0 && WSAGetLastError() == WSAEWOULDBLOCK) {
                    fd_set wf, ef; struct timeval tvc = { 4, 0 };
                    FD_ZERO(&wf); FD_ZERO(&ef); FD_SET(neth->sock, &wf); FD_SET(neth->sock, &ef);
                    cr = (select(0, NULL, &wf, &ef, &tvc) > 0 && FD_ISSET(neth->sock, &wf) && !FD_ISSET(neth->sock, &ef)) ? 0 : -1;
                }
                nb = 0; ioctlsocket(neth->sock, FIONBIO, &nb);
                if (cr != 0) {
                    closesocket(neth->sock);
                    fprintf(stderr, "No se pudo conectar (sin respuesta o rechazado)\n");
                    continue;
                }
            }
#elif defined(__PROSPERO__) || defined(__SWITCH__)
            if (connect(neth->sock, p->ai_addr, p->ai_addrlen) != 0) {
                closesocket(neth->sock);
                perror("Error connecting socket");
                continue;
            }
#else
            /* connect con tiempo limite (4 s): sin esto, una IP que no responde congela el juego durante minutos */
            {
                int fl = fcntl(neth->sock, F_GETFL, 0);
                fcntl(neth->sock, F_SETFL, fl | O_NONBLOCK);
                int cr = connect(neth->sock, p->ai_addr, p->ai_addrlen);
                if (cr != 0 && errno == EINPROGRESS) {
                    fd_set wf; struct timeval tvc = { 4, 0 };
                    FD_ZERO(&wf); FD_SET(neth->sock, &wf);
                    if (select(neth->sock + 1, NULL, &wf, NULL, &tvc) > 0) {
                        int soerr = 1; socklen_t sl = sizeof(soerr);
                        getsockopt(neth->sock, SOL_SOCKET, SO_ERROR, &soerr, &sl);
                        cr = soerr == 0 ? 0 : -1;
                    } else cr = -1;
                }
                fcntl(neth->sock, F_SETFL, fl);
                if (cr != 0) {
                    closesocket(neth->sock);
                    fprintf(stderr, "No se pudo conectar (sin respuesta o rechazado)\n");
                    continue;
                }
            }
#endif
        }

#if _WIN32
        ioctlsocket(neth->sock, FIONBIO, &(unsigned long){1});
#elif defined(__PROSPERO__)
        /* The console refuses FIONBIO/fcntl; its own non-blocking option is 0x1200. */
        setsockopt(neth->sock, SOL_SOCKET, 0x1200, &(int){1}, sizeof(int));
#else
        ioctl(neth->sock, FIONBIO, &(unsigned long){1});
#endif

        memcpy(&neth->srcaddr, p->ai_addr, p->ai_addrlen);
        neth->srcaddrlen = p->ai_addrlen;

        break; // Successful connection/binding
    }

    freeaddrinfo(res);

    if (p == NULL) {
        fprintf(stderr, "Error: could not connect/bind\n");
        free(neth);
        return NULL;
    }

    return neth;
#else
    return NULL;
#endif
}

/* --------------------------------------------------------------------------- */

/** Wait for events on multiple network connections.
 * This function waits for events on multiple network connections with optional timeout.
 * \param socks network connections List (_net structures).
 * \param timeout Timeout in milliseconds (-1 for infinite timeout).
 * \param events events List to store network connections with events.
 * \return Number of network connections with events, or -1 on error.
 */
int net_wait(List *socks, int timeout, List *events) {
#ifndef PS3_PPU
    fd_set set;
    struct timeval tv;
    int result, max_sock = 0;

    list_empty(events, NULL);

    FD_ZERO(&set);

    _net *s;
    void * ctx = NULL;
    while( ( s = list_walk( socks, &ctx ) ) ) {
        FD_SET(s->sock, &set);
        if (s->sock > max_sock) max_sock = s->sock;
        s->is_new_connection = 0;
    }

    if (max_sock >= FD_SETSIZE) max_sock = FD_SETSIZE - 2;

    if (timeout != -1) {
        tv.tv_sec = timeout / 1000;
        tv.tv_usec = (timeout % 1000) * 1000;
    }

    result = select(max_sock + 1, &set, NULL, NULL, (timeout != -1) ? &tv : NULL);
    if (result < 0) {
        perror("Error in select");
        return -1;
    } else if (result == 0) {
        return 0; // Timeout
    } else {
        if (events) {
            ctx = NULL;
            while( ( s = list_walk( socks, &ctx ) ) ) {
                if (FD_ISSET(s->sock, &set)) {
                    if (s->mode == NET_MODE_SERVER && s->proto == NET_PROTO_TCP) {
                        SOCKET client_sockfd = accept(s->sock, (struct sockaddr *)NULL, NULL);
                        if (client_sockfd != -1) {
                            _net *client = malloc(sizeof(_net));
                            if (!client) {
                                perror("Error allocating memory for client _net");
                                closesocket(client_sockfd);
                                continue;
                            }
                            client->mode = NET_MODE_CLIENT;
                            client->proto = NET_PROTO_TCP;
                            client->sock = client_sockfd;
                            client->is_new_connection = 1;
                            list_insertItem( events, client );
                        }
                    } else {
                        list_insertItem( events, s );
                    }
                    FD_CLR(s->sock, &set);
                }
            }
        }
        return result; // Number of _net with ready events
    }

    return result;
#else
    return -1;
#endif
}

/* --------------------------------------------------------------------------- */

/** Send data over a network connection.
 * This function sends data over the specified network connection.
 * \param neth Pointer to the network connection (_net structure).
 * \param buf Pointer to the data buffer.
 * \param len Length of the data to send.
 * \return Number of bytes sent on success, or -1 on error.
 */
int net_send(_net *neth, const void *buf, size_t len) {
#ifndef PS3_PPU
    int sent_bytes;
    if (neth->proto == NET_PROTO_TCP) {
        sent_bytes = send(neth->sock, buf, len, 0);
    } else {
        sent_bytes = sendto(neth->sock, buf, len, 0, (struct sockaddr *)&(neth->srcaddr), neth->srcaddrlen);
    }

    if (sent_bytes == -1) {
        perror("Error sending data");
        return -1;
    }
    return sent_bytes;
#else
    return -1;
#endif
}

/* --------------------------------------------------------------------------- */

/** Receive data from a network connection.
 * This function receives data from the specified network connection.
 * \param neth Pointer to the network connection (_net structure).
 * \param buf Pointer to the buffer to store received data.
 * \param len Maximum length of the buffer.
 * \return Number of bytes received on success, or -1 on error.
 */
int net_recv(_net *neth, void *buf, size_t len) {
#ifndef PS3_PPU
    int recv_bytes;
    if (neth->proto == NET_PROTO_TCP) {
        recv_bytes = recv(neth->sock, buf, len, 0);
    } else {
        recv_bytes = recvfrom(neth->sock, buf, len, 0, (struct sockaddr *)&(neth->srcaddr), (socklen_t *)&(neth->srcaddrlen));
    }

    if (recv_bytes == -1) {
#ifdef _WIN32
        int e = WSAGetLastError();
        if (e == WSAEWOULDBLOCK) return -1;                       /* sin datos: no es un error que valga un mensaje */
#else
        if (errno == EAGAIN || errno == EWOULDBLOCK) return -1;
        if (errno == ECONNRESET || errno == ENOTCONN || errno == EPIPE) return NET_DISCONNECTED;   /* el otro lado se ha ido: no es un error */
#endif
        perror("Error receiving data");
        return -1;
    }
    return recv_bytes;
#else
    return -1;
#endif
}

/* --------------------------------------------------------------------------- */

/** Close a network connection.
 * This function closes the specified network connection and frees memory.
 * \param neth Pointer to the network connection (_net structure).
 */
void net_close(_net *neth) {
#ifndef PS3_PPU
    closesocket(neth->sock);
    free(neth);
#endif
}

/* --------------------------------------------------------------------------- */

/** Get the number of available bytes in the receive buffer of the network socket.
 *  This function retrieves the number of bytes available to read from the receive buffer of the network socket.
 *  \param neth Pointer to the network connection (_net structure).
 *  \return Number of available bytes in the receive buffer.
 */
int net_getavailablebytes(_net *neth) {
#ifndef PS3_PPU
#ifdef _WIN32
    long unsigned int availableBytes;
    ioctlsocket(neth->sock, FIONREAD, &availableBytes);
#else
    int availableBytes = 0;
    ioctl(neth->sock, FIONREAD, &availableBytes);
#endif
    return availableBytes;
#else
    return 0;
#endif
}

/* --------------------------------------------------------------------------- */

/** Get the size of the receive buffer of the network socket.
 *  This function retrieves the size of the receive buffer of the network socket.
 *  \param neth Pointer to the network connection (_net structure).
 *  \return Size of the receive buffer.
 */
int net_getReceiveBufferSize(_net *neth) {
#ifndef PS3_PPU
    int bufferSize;
#ifdef _WIN32
    int size = sizeof(bufferSize);
    if (getsockopt(neth->sock, SOL_SOCKET, SO_RCVBUF, (char*)&bufferSize, &size) == SOCKET_ERROR)
#else
    socklen_t size = sizeof(bufferSize);
    if (getsockopt(neth->sock, SOL_SOCKET, SO_RCVBUF, &bufferSize, &size) < 0)
#endif
    {
        return -1;
    }
    return bufferSize;
#else
    return 0;
#endif
}

/* --------------------------------------------------------------------------- */

/** Get the remote IP address of the client connected to the network socket.
 *  This function retrieves the remote IP address of the client connected to the network socket.
 *  \param neth Pointer to the network connection (_net structure).
 *  \return Pointer to a string containing the remote IP address.
 */
char * net_getremoteaddr(_net *neth) {
#ifndef PS3_PPU
    struct sockaddr_storage remoteAddr;
    socklen_t remoteAddrLen = sizeof(remoteAddr);

    if (getpeername(neth->sock, (struct sockaddr*)&remoteAddr, &remoteAddrLen) == -1) return NULL;

    char *ip = NULL, *res = NULL;

    if (remoteAddr.ss_family == AF_INET) {
        // IPv4
        struct sockaddr_in *ipv4 = (struct sockaddr_in*)&remoteAddr;
        ip = malloc(INET_ADDRSTRLEN);
        if (!ip) return NULL;
        res = (char *)inet_ntop(AF_INET, &(ipv4->sin_addr), ip, INET_ADDRSTRLEN);

    } else if (remoteAddr.ss_family == AF_INET6) {
        // IPv6
        struct sockaddr_in6 *ipv6 = (struct sockaddr_in6*)&remoteAddr;
        ip = malloc(INET6_ADDRSTRLEN);
        if (!ip) return NULL;
        res = (char *)inet_ntop(AF_INET6, &(ipv6->sin6_addr), ip, INET6_ADDRSTRLEN);

    }

    if (!res) free(ip);

    return res;
#else
    return NULL;
#endif
}

/* --------------------------------------------------------------------------- */

/** Check if the event corresponds to a new client connection.
 *  This function checks if the given event represents a new client connection.
 *  \param event Pointer to the network event (_net structure).
 *  \return 1 if the event is a new client connection, 0 otherwise.
 */
int net_is_new_connection(_net *neth) {
#ifndef PS3_PPU
    if ( !neth ) return 0;
    return neth->is_new_connection;
#else
    return 0;
#endif
}

/* --------------------------------------------------------------------------- */

/** Check if the event corresponds to an incoming message.
 *  This function checks if the given event represents an incoming message.
 *  \param event Pointer to the network event (_net structure).
 *  \return 1 if the event is an incoming message, 0 otherwise.
 */
int net_is_message_incoming(_net *neth) {
#ifndef PS3_PPU
    if (!neth) return 0;
    return !neth->is_new_connection;
#else
    return 0;
#endif
}

/* --------------------------------------------------------------------------- */

#endif

/* IP local (IPv4) por la que se sale a internet: se "conecta" un socket UDP a una direccion publica (no se envia nada) y se lee
   a que direccion local lo asocia el sistema. Devuelve NULL si no hay red. Hay que liberar el resultado con free(). */
char * net_getlocaladdr(void) {
#ifndef PS3_PPU
    struct sockaddr_in dst, loc; socklen_t ll = sizeof(loc);
    SOCKET so = socket(AF_INET, SOCK_DGRAM, 0);
    if (so == (SOCKET)-1) return NULL;
    memset(&dst, 0, sizeof(dst)); dst.sin_family = AF_INET; dst.sin_port = htons(9); inet_pton(AF_INET, "192.0.2.1", &dst.sin_addr);
    if (connect(so, (struct sockaddr *)&dst, sizeof(dst)) != 0 || getsockname(so, (struct sockaddr *)&loc, &ll) != 0) { closesocket(so); return NULL; }
    closesocket(so);
    char *ip = malloc(INET_ADDRSTRLEN);
    if (!ip) return NULL;
    if (!inet_ntop(AF_INET, &loc.sin_addr, ip, INET_ADDRSTRLEN)) { free(ip); return NULL; }
    return ip;
#else
    return NULL;
#endif
}

/* ===========================================================================
 *  UDP con destino por mensaje (para el online del juego: traspaso de NAT, "hole punching").
 *  - net_udp_open: un socket UDP sin conexion, no bloqueante (port 0 = el sistema elige uno).
 *  - net_udp_sendto / net_udp_recv: se envia a (ip, puerto) y se recibe de cualquiera, apuntando quien lo mando.
 *  - net_udp_stun: pregunta a un servidor STUN publico (por el MISMO socket) que direccion publica ve: "ip:puerto".
 * ===========================================================================
 */
#ifndef PS3_PPU
typedef struct { SOCKET sock; struct sockaddr_in from; char fromip[48]; } _udp;

void *net_udp_open(int port) {
    _udp *u = (_udp *)calloc(1, sizeof(_udp));
    if (!u) return NULL;
    u->sock = socket(AF_INET, SOCK_DGRAM, 0);
    if (u->sock == (SOCKET)-1) { free(u); return NULL; }
    struct sockaddr_in a; memset(&a, 0, sizeof(a));
    a.sin_family = AF_INET; a.sin_addr.s_addr = htonl(INADDR_ANY); a.sin_port = htons((unsigned short)port);
    if (bind(u->sock, (struct sockaddr *)&a, sizeof(a)) != 0) { closesocket(u->sock); free(u); return NULL; }
#ifdef _WIN32
    { u_long nb = 1; ioctlsocket(u->sock, FIONBIO, &nb); }
    { BOOL nr = FALSE; DWORD br = 0; WSAIoctl(u->sock, _WSAIOW(IOC_VENDOR, 12), &nr, sizeof(nr), NULL, 0, &br, NULL, NULL); }   /* SIO_UDP_CONNRESET: un destino caido no rompe el socket */
#elif defined(__PROSPERO__)
    setsockopt(u->sock, SOL_SOCKET, 0x1200, &(int){1}, sizeof(int));     /* la consola rechaza fcntl/FIONBIO: su opcion de "no bloqueante" */
#else
    { int fl = fcntl(u->sock, F_GETFL, 0); fcntl(u->sock, F_SETFL, fl | O_NONBLOCK); }
#endif
    return u;
}

int net_udp_sendto(void *up, const char *ip, int port, const void *buf, size_t len) {
    _udp *u = (_udp *)up;
    struct sockaddr_in a; memset(&a, 0, sizeof(a));
    a.sin_family = AF_INET; a.sin_port = htons((unsigned short)port);
    if (!u || inet_pton(AF_INET, ip, &a.sin_addr) != 1) return -1;
    return (int)sendto(u->sock, (const char *)buf, (int)len, 0, (struct sockaddr *)&a, sizeof(a));
}

/* devuelve los bytes recibidos, 0 si no hay nada, -1 si error */
int net_udp_recv(void *up, void *buf, size_t len) {
    _udp *u = (_udp *)up;
    socklen_t fl = sizeof(u->from);
    int n = (int)recvfrom(u->sock, (char *)buf, (int)len, 0, (struct sockaddr *)&u->from, &fl);
    if (n < 0) {
#ifdef _WIN32
        int e = WSAGetLastError();
        if (e == WSAEWOULDBLOCK || e == WSAECONNRESET) return 0;
#else
        if (errno == EAGAIN || errno == EWOULDBLOCK || errno == ECONNREFUSED) return 0;
#endif
        return -1;
    }
    inet_ntop(AF_INET, &u->from.sin_addr, u->fromip, sizeof(u->fromip));
    return n;
}

const char *net_udp_from_ip(void *up) { _udp *u = (_udp *)up; return u ? u->fromip : ""; }
int net_udp_from_port(void *up) { _udp *u = (_udp *)up; return u ? (int)ntohs(u->from.sin_port) : 0; }
void net_udp_close(void *up) { _udp *u = (_udp *)up; if (u) { closesocket(u->sock); free(u); } }

/* STUN (RFC 5389) minimo: una peticion "Binding" y se lee XOR-MAPPED-ADDRESS. Espera hasta ~1.5 s por servidor. */
char *net_udp_stun(void *up, const char *server, int port) {
    _udp *u = (_udp *)up;
    if (!u) return NULL;
    struct addrinfo hints, *res = NULL; char ps[8];
    memset(&hints, 0, sizeof(hints)); hints.ai_family = AF_INET; hints.ai_socktype = SOCK_DGRAM;
    snprintf(ps, sizeof(ps), "%d", port);
    if (getaddrinfo(server, ps, &hints, &res) != 0 || !res) return NULL;
    unsigned char req[20]; memset(req, 0, sizeof(req));
    req[0] = 0x00; req[1] = 0x01; req[4] = 0x21; req[5] = 0x12; req[6] = 0xA4; req[7] = 0x42;
    for (int i = 8; i < 20; i++) req[i] = (unsigned char)(rand() & 0xFF);
    char *out = NULL;
    for (int intento = 0; intento < 3 && !out; intento++) {
        sendto(u->sock, (const char *)req, 20, 0, res->ai_addr, (socklen_t)res->ai_addrlen);
        for (int w = 0; w < 25 && !out; w++) {                      /* 25 x 20 ms = 0.5 s por intento */
            unsigned char d[512]; struct sockaddr_in from; socklen_t fl = sizeof(from);
            int n = (int)recvfrom(u->sock, (char *)d, sizeof(d), 0, (struct sockaddr *)&from, &fl);
            if (n < 20) {
#ifdef _WIN32
                Sleep(20);
#else
                usleep(20000);
#endif
                continue;
            }
            if (d[0] != 0x01 || d[1] != 0x01 || memcmp(d + 8, req + 8, 12) != 0) continue;       /* no es la respuesta a lo nuestro */
            int i = 20;
            while (i + 4 <= n) {
                int t = (d[i] << 8) | d[i + 1], l = (d[i + 2] << 8) | d[i + 3];
                if (t == 0x0020 && l >= 8 && d[i + 5] == 0x01) {                          /* XOR-MAPPED-ADDRESS, IPv4 */
                    int p = (((d[i + 6] << 8) | d[i + 7]) ^ 0x2112) & 0xFFFF;
                    unsigned char b[4] = { d[i + 8] ^ 0x21, d[i + 9] ^ 0x12, d[i + 10] ^ 0xA4, d[i + 11] ^ 0x42 };
                    out = (char *)malloc(32);
                    if (out) snprintf(out, 32, "%d.%d.%d.%d:%d", b[0], b[1], b[2], b[3], p);
                    break;
                }
                i += 4 + ((l + 3) & ~3);
            }
        }
    }
    freeaddrinfo(res);
    return out;
}
#endif
