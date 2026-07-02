#!/bin/sh

sysctl -w net.core.wmem_max=2147483647
sysctl -w net.core.rmem_max=2147483647
sysctl -w net.ipv4.tcp_wmem="4096 65536 2147483647"
sysctl -w net.ipv4.tcp_rmem="4096 65536 2147483647"

sysctl -w net.ipv4.udp_rmem_min=1073741824
sysctl -w net.core.rmem_default=1073741824

cat /proc/sys/net/core/wmem_max
cat /proc/sys/net/core/rmem_max

tc qdisc replace dev eth0 root handle 1: prio bands 3
tc qdisc show dev eth0
