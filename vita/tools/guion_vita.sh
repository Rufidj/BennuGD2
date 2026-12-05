#!/bin/bash
# capturas en $P. uso: guion_vita.sh <vpk> <segundos_total> <pasos...>
#   paso "12:k:x"  -> a los 12 s pulsa la tecla x (0.15 s)
#   paso "20:h:w:3" -> a los 20 s mantiene w 3 s
#   capturas: CAPTURA=n al principio de args.txt (las escribe el propio juego) y vita/tools/capturas.py
T=$(cd $(dirname $0) && pwd); P=${P:-/tmp}; V=$(cd $T/../.. && pwd)/build/vita/vita3k
VPK="$1"; T="$2"; shift 2
rm -f $V/pref/ux0/data/bennugd2/log.txt
cd /mnt/archivo/Vita3k && (timeout -k 5 $T ./Vita3K -c $V/config.yml -w "$VPK" > $V/run.log 2>&1 &)
t0=$(date +%s.%N)
for paso in "$@"; do
    IFS=: read -r ts tipo a b <<< "$paso"
    while (( $(echo "$(date +%s.%N) - $t0 < $ts" | bc) )); do sleep 0.1; done
    case $tipo in
        k) python3 $T/tecla.py $a ;;
        h) python3 $T/tecla.py $a $b ;;
        f) echo "las capturas de pantalla del PC estan quitadas (podian coger otras ventanas): usar CAPTURA=n en args.txt" ;;
    esac
done
