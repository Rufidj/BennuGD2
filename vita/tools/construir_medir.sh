#!/bin/bash
# Compila bgdi de Vita CON la medicion: instrumenta core/bgdrtm/interpreter.c solo mientras compila y lo restaura.
# (los tiempos van al log si existe ux0:data/bennugd2/medir; ver vita/medir_vita.c)
cd "$(dirname "$0")/../.." || exit 1
LIMPIO=$(mktemp); cp core/bgdrtm/interpreter.c "$LIMPIO"
trap 'cp "$LIMPIO" core/bgdrtm/interpreter.c; rm -f "$LIMPIO"; echo "interpreter.c restaurado"' EXIT
python3 -I - <<'P' || exit 1
f='core/bgdrtm/interpreter.c'
def sub(old,new):
    s=open(f).read(); assert s.count(old)==1,(old[:60],s.count(old)); open(f,'w').write(s.replace(old,new))
ini='{ extern uint64_t medir_sys_antes( void ); extern void medir_sys_despues( const char *, uint64_t );\n                  uint64_t t_ = medir_sys_antes(); '
sub('                r->stack_ptr -= p->params;\n                *r->stack_ptr = ( *p->func )( r, r->stack_ptr );\n                ++r->stack_ptr;',
    '                r->stack_ptr -= p->params;\n                '+ini+'*r->stack_ptr = ( *p->func )( r, r->stack_ptr ); if ( t_ ) medir_sys_despues( p->name, t_ ); }\n                ++r->stack_ptr;')
sub('                r->stack_ptr -= p->params;\n                ( *p->func )( r, r->stack_ptr );\n                pc += 2;',
    '                r->stack_ptr -= p->params;\n                '+ini+'( *p->func )( r, r->stack_ptr ); if ( t_ ) medir_sys_despues( p->name, t_ ); }\n                pc += 2;')
sub('                instance_go( i );\n\n                i_count++;',
    '                { extern uint64_t medir_sys_antes( void ); extern void medir_proceso( const char *, uint64_t );\n                  const char * n_ = i->proc->name; uint64_t t_ = medir_sys_antes(); instance_go( i ); if ( t_ ) medir_proceso( n_, t_ ); }\n\n                i_count++;')
P
LOG=$(mktemp); vita/build.sh > "$LOG" 2>&1; r=$?
echo build=$r; grep -v warning "$LOG" | grep -m8 "error\|ERROR\|undefined"; rm -f "$LOG"
exit $r
