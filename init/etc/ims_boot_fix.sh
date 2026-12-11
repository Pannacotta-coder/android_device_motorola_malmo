#!/system/bin/sh
# ims_boot_fix.sh - fuerza VoLTE/VoNR en la SIM presente y asegura el registro IMS.
LOG=/data/local/tmp/ims_boot_fix.log

# Desacoplarse de init para no bloquear el arranque.
if [ -z "$IMS_FIX_CHILD" ]; then
    IMS_FIX_CHILD=1 setsid /system/bin/sh "$0" "$@" >/dev/null 2>&1 &
    exit 0
fi

log() { echo "$(date '+%F %T') $*" >> "$LOG"; }
check() { logcat -d -b all -s ImsPhoneCallTracker 2>/dev/null | grep -q "isVolteEnabled=true"; }

log "hook de arranque"
sleep 45

# Forzar VoLTE y VoNR en cada SIM presente (el override se guarda por SIM).
i=0
for st in $(getprop gsm.sim.state | tr ',' ' '); do
    case "$st" in
        LOADED|READY)
            cmd phone cc set-value -s $i -p carrier_volte_available_bool true >/dev/null 2>&1
            cmd phone cc set-value -s $i -p vonr_enabled_bool true >/dev/null 2>&1
            log "slot $i: VoLTE+VoNR forzados"
            ;;
    esac
    i=$((i+1))
done

if check; then
    log "VoLTE OK al arranque"
    exit 0
fi

for n in 1 2; do
    log "intento $n: VoLTE no detectado; reinicio com.android.phone"
    killall -9 com.android.phone 2>/dev/null
    sleep 15
    if check; then
        log "VoLTE OK tras reinicio $n"
        exit 0
    fi
done
log "VoLTE sigue sin registrar tras 2 intentos"
