#!/usr/bin/env python3
import socket
import struct
import numpy as np
import matplotlib.pyplot as plt
from pathlib import Path

HOST = "0.0.0.0"
PORT = 9999

MAGIC = 0xDEADBEEF
HEADER_FORMAT = ">IIII"
HEADER_SIZE = struct.calcsize(HEADER_FORMAT)

SAVE_DIR = Path("bin_output")
SAVE_DIR.mkdir(exist_ok=True)


def recv_all(conn: socket.socket, length: int) -> bytes:
    buf = bytearray()
    while len(buf) < length:
        chunk = conn.recv(length - len(buf))
        if not chunk:
            raise ConnectionError("연결이 끊어졌습니다.")
        buf.extend(chunk)
    return bytes(buf)


def recv_f32_array(conn, count):
    raw = recv_all(conn, count * 4)
    return np.frombuffer(raw, dtype=">f4").astype(np.float32)


def recv_i32_array(conn, count):
    raw = recv_all(conn, count * 4)
    return np.frombuffer(raw, dtype=">i4").astype(np.int32)


def print_map_stats(name, arr):
    print(
        f"  {name:<15}: min={arr.min():.9e}  "
        f"max={arr.max():.9e}  mean={arr.mean():.9e}"
    )


def show_2d_map(title, arr2d):
    plt.figure()
    plt.imshow(
        arr2d,
        aspect="auto",
        origin="lower",
        interpolation="nearest"
    )
    plt.colorbar(label="value")
    plt.title(title)
    plt.xlabel("Pulse")
    plt.ylabel("Fast-time")
    plt.tight_layout()
    plt.show(block=False)


def show_2d_map_with_det(title, arr2d, det_mask_2d=None):
    plt.figure()
    plt.imshow(
        arr2d,
        aspect="auto",
        origin="lower",
        interpolation="nearest"
    )
    plt.colorbar(label="value")
    plt.title(title)
    plt.xlabel("Pulse")
    plt.ylabel("Fast-time")

    if det_mask_2d is not None:
        mask = det_mask_2d != 0
        if np.any(mask):
            det_y, det_x = np.where(mask)
            plt.scatter(
                det_x, det_y,
                c="red",
                s=40,
                marker="o",
                label="det_mask"
            )
            plt.legend()

    plt.tight_layout()
    plt.show(block=False)


def save_maps_to_bin(dwell_id, rxsig_power_map, pc_map, power_map, threshold_map, det_mask):
    rxsig_power_map.astype(np.float32).tofile(
        SAVE_DIR / f"dwell_{dwell_id}_rxsig_power_map.bin"
    )
    power_map.astype(np.float32).tofile(
        SAVE_DIR / f"dwell_{dwell_id}_power_map.bin"
    )
    pc_map.astype(np.float32).tofile(
        SAVE_DIR / f"dwell_{dwell_id}_pc_map.bin"
    )
    threshold_map.astype(np.float32).tofile(
        SAVE_DIR / f"dwell_{dwell_id}_threshold_map.bin"
    )
    det_mask.astype(np.int32).tofile(
        SAVE_DIR / f"dwell_{dwell_id}_det_mask.bin"
    )

    print(f"[+] BIN 저장 완료: dwell_id={dwell_id}")


def handle_client(conn: socket.socket, addr):
    print(f"\n[+] 연결: {addr}")
    try:
        while True:
            try:
                raw_header = recv_all(conn, HEADER_SIZE)
            except ConnectionError:
                print(f"[-] {addr} 연결 종료")
                break

            magic, dwell_id, num_fasttime, num_pulses = struct.unpack(
                HEADER_FORMAT, raw_header
            )

            if magic != MAGIC:
                print(f"[!] magic 불일치: 0x{magic:08X}")
                break

            map_count = num_fasttime * num_pulses

            rxsig_power_map = recv_f32_array(conn, map_count)
            pc_map       = recv_f32_array(conn, map_count)
            power_map       = recv_f32_array(conn, map_count)
            threshold_map   = recv_f32_array(conn, map_count)
            det_mask        = recv_i32_array(conn, map_count)

            rxsig_power_map_2d = rxsig_power_map.reshape(num_fasttime, num_pulses)
            pc_map_2d       = power_map.reshape(num_fasttime, num_pulses)
            power_map_2d       = power_map.reshape(num_fasttime, num_pulses)
            threshold_map_2d   = threshold_map.reshape(num_fasttime, num_pulses)
            det_mask_2d        = det_mask.reshape(num_fasttime, num_pulses)

            print(f"\n--- dwell_id={dwell_id} ---")
            print_map_stats("rxsig_power_map", rxsig_power_map)
            print_map_stats("pc_map", pc_map)
            print_map_stats("power_map", power_map)
            print_map_stats("threshold_map", threshold_map)
            print_map_stats("det_mask", det_mask.astype(np.float32))

            save_maps_to_bin(
                dwell_id,
                rxsig_power_map,
                pc_map,
                power_map,
                threshold_map,
                det_mask
            )

            # show_2d_map(f"rxsig_power_map 2D (dwell {dwell_id})", rxsig_power_map_2d)
            # show_2d_map(f"pc_map 2D (dwell {dwell_id})", pc_map_2d)
            # show_2d_map_with_det(
            #     f"power_map 2D + det_mask (dwell {dwell_id})",
            #     power_map_2d,
            #     det_mask_2d
            # )
            # show_2d_map(f"threshold_map 2D (dwell {dwell_id})", threshold_map_2d)

            plt.pause(0.001)

    except Exception as e:
        print(f"[!] 오류: {e}")
    finally:
        conn.close()
        print(f"[-] {addr} 소켓 닫힘")


def main():
    plt.ion()
    with socket.socket(socket.AF_INET, socket.SOCK_STREAM) as server:
        server.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
        server.bind((HOST, PORT))
        server.listen(1)
        print(f"[*] 대기 중: {HOST}:{PORT}")

        while True:
            conn, addr = server.accept()
            handle_client(conn, addr)


if __name__ == "__main__":
    main()