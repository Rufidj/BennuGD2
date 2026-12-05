/* PS Vita: sin prctl (Jolt lo usa para poner nombre a sus hilos): no hace nada */
#ifndef VITA_SYS_PRCTL_H
#define VITA_SYS_PRCTL_H
#define PR_SET_NAME 15
static inline int prctl( int op, ... ) { ( void ) op; return 0; }
#endif
