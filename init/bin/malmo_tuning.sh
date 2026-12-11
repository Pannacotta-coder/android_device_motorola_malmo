#!/vendor/bin/sh
# Ajustes de red y scheduler aplicados una vez arrancado el sistema.
# (El write de init no siempre se aplica a sysfs; un oneshot como root sí.)

# Red: qdisc y congestion (BBR solo si el kernel lo trae)
echo fq_codel > /proc/sys/net/core/default_qdisc
echo 1 > /proc/sys/net/ipv4/tcp_bbr 2>/dev/null || true
echo bbr > /proc/sys/net/ipv4/tcp_congestion_control 2>/dev/null || true

# WALT: rate limits para que los hints no "reboten" de frecuencia
for c in cpu0 cpu6; do
    echo 0     > /sys/devices/system/cpu/$c/cpufreq/walt/up_rate_limit_us   2>/dev/null
    echo 20000 > /sys/devices/system/cpu/$c/cpufreq/walt/down_rate_limit_us 2>/dev/null
done

# Gestos de pantalla apagada (sin esto SystemUI los considera desactivados)
for k in doze_double_tap_gesture doze_tap_screen_gesture doze_pick_up_gesture doze_udfps_long_press; do
    settings put secure $k 1
done
