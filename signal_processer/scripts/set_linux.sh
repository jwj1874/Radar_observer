#!/bin/sh

echo 1024 | tee /proc/sys/vm/nr_hugepages
echo always | sudo tee /sys/kernel/mm/transparent_hugepage/enabled

for c in /sys/devices/system/cpu/cpu*/cpufreq/scaling_governor; do
    echo performance | tee $c
done
