base_name="SIGNAL_DATA/DTT_PROC_DATA"
dwell_duration=51200
start_signal_port=4444
dest_ip="192.168.10.2"
dest_port=9000
./build/udp_sender_app "$base_name" "$dwell_duration" "$start_signal_port" "$dest_ip" "$dest_port"

