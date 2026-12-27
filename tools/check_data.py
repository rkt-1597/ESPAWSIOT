# Receives the IMU readings from AWS and the LED changes from the ESP32, and saves them.
# Use: python check_data.py <AWS domain name> <seconds> <IP address of the ESP32>
import csv
import json
import sys
import threading
import time

import paho.mqtt.client as mqtt
from websockets.sync.client import connect

address, seconds, ip = sys.argv[1], int(sys.argv[2]), sys.argv[3]
certs = sys.path[0] + "/certs/"

readings = {}      # serial number -> time when it came, time on the ESP32, values
counts = {}        # last serial number of a message -> removed, lost
led = []           # time when it came, time on the ESP32


def now():
    return time.monotonic_ns() // 1000       # in us


def from_aws(client, userdata, message):
    came = now()
    data = json.loads(message.payload)
    for r in data["readings"]:
        readings.setdefault(r[0], [came] + r[1:])     # Same message can come twice (QoS 1)
    counts[data["readings"][-1][0]] = (data["removed"], data["lost"])


def from_esp32():
    # Same connection as the web page. One message is like: 1.0 ON 12500123
    try:
        for text in connect(f"ws://{ip}/ws"):
            led.append([now(), int(text.split()[2])])
    except Exception as error:
        print("Web page is disconnected:", error)     # Readings still come from AWS


def connect_to_aws(clean):
    # If clean is False, AWS keeps the messages when the laptop is disconnected
    client = mqtt.Client(mqtt.CallbackAPIVersion.VERSION2, client_id="laptop-checker", clean_session=clean)
    client.tls_set(certs + "root_ca.pem", certs + "client.crt", certs + "client.key")
    if not clean:
        client.on_connect = lambda *args: client.subscribe("esp32-asgn/imu", qos=1)
    client.on_message = from_aws
    client.reconnect_delay_set(1, 3)
    client.connect(address, 8883, keepalive=30)
    client.loop_start()
    return client


old = connect_to_aws(True)        # Removes the messages which AWS kept after the last run
time.sleep(3)
old.disconnect()
old.loop_stop()

threading.Thread(target=from_esp32, daemon=True).start()
client = connect_to_aws(False)

for s in range(10, seconds + 10, 10):
    time.sleep(10)
    removed, lost = counts[max(counts)] if counts else ("-", "-")
    print(f"{s} s : {len(readings)} readings, {len(led)} LED changes, removed {removed}, lost {lost}")
client.loop_stop()

if not readings:
    sys.exit("No readings came from AWS. Check that the ESP32 is connected.")

# The laptop and the ESP32 have different clocks. An LED message comes directly over
# the local Wi-Fi in a few ms, so the smallest value is the difference between the clocks.
difference = min((came - t for came, t in led), default=None)

with open("readings.csv", "w", newline="") as f:
    w = csv.writer(f)
    w.writerow(["serial", "time_us", "delay_ms", "acc_x", "acc_y", "acc_z", "gyro_x", "gyro_y", "gyro_z", "temp"])
    for serial, (came, t, *values) in sorted(readings.items()):
        delay = "" if difference is None else (came - difference - t) // 1000
        w.writerow([serial, t, delay] + values)

first, last = counts[min(counts)], counts[max(counts)]
print("Removed in this run:", last[0] - first[0], " Lost in this run:", last[1] - first[1])
gaps = [b[1] - a[1] for a, b in zip(led, led[1:])]
if gaps:
    print("LED changes:", len(led), " gap:", min(gaps), "to", max(gaps), "us")
print("Saved in readings.csv")
