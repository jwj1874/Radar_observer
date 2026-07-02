#!/usr/bin/env bash

trap 'sudo cset shield --reset' EXIT INT TERM

export OMP_NUM_THREADS=3
export OMP_PROC_BIND=true
export OMP_PLACES=cores
export OMP_WAIT_POLICY=active
export GOMP_SPINCOUNT=INFINITE

LIBRARY=armpl
IP=192.168.10.3
IQ_PORT=9000
TARGET_PORT=7777
GRAPH_PORT=9999

# 코어 1-3 격리
sudo cset shield --cpu=1-3 --kthread=on

# cset 안에서 실행 (taskset 제거)
sudo cset shield --exec chrt -f 99 -- \
    ./build/release/radar_dsp \
    ../../data/metadata.csv "$LIBRARY" "$IP" "$IQ_PORT" "$TARGET_PORT" "$GRAPH_PORT"

# 종료 후 격리 해제
sudo cset shield --reset
