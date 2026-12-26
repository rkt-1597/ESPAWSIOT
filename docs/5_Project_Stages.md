# Project Stages

The project is built in stages. Each stage adds only one new part to the previous stage. I start the next stage only after the check of the current stage is passed. So if something stops working, the reason has to be in the part which was added last.

| Stage | What is added | How I check it | Status |
|---|---|---|---|
| 1 | LED blinks using a simple program | LED is blinking, and the log is seen on the laptop | Completed |
| 2 | Wi-Fi, and a test message sent to AWS every second over MQTT | The message is seen on the AWS console while the LED is blinking | Pending |
| 3 | Two hardware timers: one for the sample pin (2 ms) and one for the LED (100 ms). Made-up readings go through the queue to AWS | 10 messages per second reach AWS, and no serial number is missing | Pending |
| 4 | STM32F407 and DS3231 to measure the timing | It shows gaps of 2 ms and 100 ms | Pending |
| 5 | MPU6050 in place of the made-up readings | When the IMU is kept flat, Z shows around 1 g | Pending |
| 6 | Web page with the state of the LED | The LED state is seen on the phone | Pending |
| 7 | OTA update from AWS | The LED changes from 5 Hz to 1 Hz. With a wrong download link, the web page shows an error | Pending |
| 8 | Everything together, i.e. all that is asked in the assignment | All the tests in the Test Report are done | Pending |

The order is decided for these reasons:

- AWS and MQTT come early, since these are new to me and may take more time.
- The timing is checked with the STM32F407 before adding the IMU. So if the timing becomes worse in stage 5, it is because of the IMU reading.
- OTA comes near the end, since it needs a working firmware to update from.

After a stage works, I add its details to the documents, like the pin connections, settings and measured values. So these details are written only after they are checked.

At the end of each stage, the code is tagged in git as `stage-1`, `stage-2` and so on. So the code of any stage can be seen again.

## Details of each stage

Everything given below is built and tested on Fedora KDE 44, using ESP-IDF v6.1.1.

### Stage 1: LED blink

This stage checks that the ESP32 board and ESP-IDF are working. I started from the [blink example of ESP-IDF](https://github.com/espressif/esp-idf/tree/v6.1.1/examples/get-started/blink).

- The example supports a normal LED and an addressable RGB LED. My board has a normal LED, so I kept only that part of the code.
- I took the LED pin and the blink time settings from its `Kconfig.projbuild`. So they can be changed from menuconfig, without changing the code.
- The default pin in that file is GPIO 8. On this module, GPIO 6 to 11 are connected to the flash ([ESP32-WROOM-32 datasheet](https://documentation.espressif.com/esp32-wroom-32_datasheet_en.html), section 2.2, note 2 below Table 2, p. 10). So I changed the default to GPIO 2, which has the LED of the board.

Steps to build and flash:

1. Open a terminal in which ESP-IDF v6.1.1 is activated.
2. Go to the code of this stage using `git checkout stage-1`, and then `cd components/led`.
3. Connect the board and run these commands. The port can be different on another laptop.

```
idf.py set-target esp32
idf.py -p /dev/ttyUSB0 flash monitor
```

Result: The LED changes every 1 second, and its state is printed on the serial monitor. `Ctrl + ]` closes the monitor.

This code uses vTaskDelay(), so its timing is not precise. It is replaced by a hardware timer in stage 3.

### Stage 2: Wi-Fi and AWS

This stage sends a test message to AWS every second, while the LED is blinking.

**Checking AWS separately**

AWS and MQTT were new to me. So I first checked them with the `ssl_mutual_auth` example of [ESP-MQTT](https://components.espressif.com/components/espressif/mqtt), before adding anything to the project. I selected this example because AWS checks the certificate of the ESP32 also, and the example supports that.

On AWS IoT Core :

1. Created a certificate, and downloaded it with its private key and the Amazon Root CA 1 certificate.
2. Created a policy. It allows a device to connect only with its own name, and to publish only to the topics starting with its own name.
3. Created a thing named `esp32-asgn`.
4. Attached the policy and the thing to the certificate.

In the example, I changed the three certificate files, the broker address, the client ID (same as the name of the thing) and the topic. The message reached AWS.

**Making the `cloud` component**

I moved the LED project to the top folder and made a component named `cloud` in it. Its code is made from two examples:

| Part | Taken from | What I changed |
|---|---|---|
| MQTT settings and event handler | [`ssl_mutual_auth`](https://github.com/espressif/esp-mqtt/tree/b520bf48cd1753b2192e15491099d8ecadc16320/examples/ssl_mutual_auth) | The handler only notes if AWS is connected or not. The address and the client ID come from menuconfig |
| Wi-Fi | [station example of ESP-IDF](https://github.com/espressif/esp-idf/tree/v6.1.1/examples/wifi/getting_started/station) | It does not wait for the connection, and it keeps trying till it connects |
| `cloud_start()` and `cloud_send()` | Written by me | `main` uses only these two functions |

The reasons for these changes:

- **No waiting for Wi-Fi:** The example stops at one line till Wi-Fi connects or fails. Here the LED has to continue even without a network, so I removed that part.
- **No limit on retries:** The example stops after a few tries. Here the ESP32 should connect again by itself, whenever the network comes back.
- **MQTT starts after getting an IP address:** Before that, there is no network to reach AWS. It is started only once, since ESP-MQTT connects again by itself.
- **`esp_mqtt_client_enqueue()` in place of `esp_mqtt_client_publish()`:** `publish()` can block for several seconds if the network is slow, and this would stop the LED. `enqueue()` only stores the message, and the task of ESP-MQTT sends it ([ESP-MQTT documentation](https://docs.espressif.com/projects/esp-mqtt/en/stable/esp32/), section API Reference, Functions).
- **WPA2 or stronger:** The ESP32 does not join a Wi-Fi network with weaker security.

**How it works**

1. `cloud_start()` prepares MQTT, switches on Wi-Fi and returns. The LED starts blinking immediately.
2. When Wi-Fi starts, the ESP32 connects to the router. If it fails, it tries again.
3. When it gets an IP address, it starts MQTT.
4. When AWS accepts the connection, `cloud_send()` starts sending the messages with QoS 1.

**Problems faced**

| Problem | Reason | Solution |
|---|---|---|
| The first ESP32 board restarted when Wi-Fi was switched on | Most probably its 3.3 V supply | Changed the board |
| AWS disconnected the ESP32 just after it connected | The test client in the browser had the same client ID. AWS allows a client ID only once at a time | Used a different client ID in the browser |

**Steps to build and flash**

1. Go to the code of this stage using `git checkout stage-2`.
2. Copy the three AWS files to `components/cloud/certs/` with the names `root_ca.pem`, `client.crt` and `client.key`.
3. Run `idf.py set-target esp32` and `idf.py menuconfig`. In "Asgn Cloud Configuration", enter the Wi-Fi name, password, AWS domain name and thing name. The Wi-Fi should be 2.4 GHz.
4. Run `idf.py -p /dev/ttyUSB0 flash monitor`.
5. In the MQTT test client of AWS, subscribe to `esp32-asgn/test`.

The certificates, private key and Wi-Fi password are not in this repository. They are present inside the built firmware, so the `.bin` file is also not added.

**Result**

- The messages `{"test": 1}`, `{"test": 2}` and so on are seen on AWS every second, while the LED is blinking.

![Messages on AWS](images/stage2_aws_message.png)

![Log of the ESP32](images/stage2_esp32_log.png)

- When the hotspot was off, the LED continued blinking and the ESP32 kept trying to connect. So switching on the network solved the problem.

![Log of LED switching when no Wi-Fi](images/stage2_esp32_no_wifi_led_switch.png)

The LED still uses vTaskDelay(). It is replaced by a hardware timer in stage 3.