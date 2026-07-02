#!/usr/bin/env bash

export OMP_NUM_THREADS=4
export OMP_PROC_BIND=true
export OMP_PLACES=cores

LIBRARY=armpl
IP=192.168.10.3
IQ_PORT=9000
TARGET_PORT=7777
GRAPH_PORT=9999

sudo perf record -o ./test/record.out -F 99 -g -- ./build/Debug/radar_dsp ../../data/metadata2.csv "$LIBRARY" "$IP" "$IQ_PORT" "$TARGET_PORT" "$GRAPH_PORT" > /dev/null
