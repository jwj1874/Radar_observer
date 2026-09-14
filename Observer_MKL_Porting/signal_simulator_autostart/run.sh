base_name="SIGNAL_DATA/DTT_PROC_DATA"
dwell_duration=51200
file_index=0
dest_ip="127.0.0.1"
dest_port=9999
./build/udp_sender_app "$base_name" "$dwell_duration" "$file_index" "$dest_ip" "$dest_port"
