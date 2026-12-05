/* PS Vita: no hay ioctl() de sockets. Lo que usa libmod_net (FIONBIO, FIONREAD) se hace con setsockopt y recv. */
#ifndef VITA_SYS_IOCTL_H
#define VITA_SYS_IOCTL_H
#include <sys/types.h>
#include <sys/socket.h>
#ifndef FIONBIO
#define FIONBIO  0x8004667e
#endif
#ifndef FIONREAD
#define FIONREAD 0x4004667f
#endif
static inline int vita_ioctl( int fd, unsigned long req, void * arg ) {
    if ( req == FIONBIO ) {
        int on = *( unsigned long * ) arg ? 1 : 0;
        return setsockopt( fd, SOL_SOCKET, SO_NONBLOCK, &on, sizeof( on ) );
    }
    if ( req == FIONREAD ) {                         /* lo que hay en la cola: se mira sin sacarlo */
        static char tmp[ 65536 ];
        int n = ( int ) recv( fd, tmp, sizeof( tmp ), MSG_PEEK | MSG_DONTWAIT );
        *( int * ) arg = n > 0 ? n : 0;
        return 0;
    }
    return -1;
}
#define ioctl( fd, req, arg ) vita_ioctl( ( fd ), ( req ), ( arg ) )
#endif
