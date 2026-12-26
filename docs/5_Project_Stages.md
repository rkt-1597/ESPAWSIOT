# Project Stages

The project is built in stages. Each stage adds only one new part to the previous stage. I start the next stage only after the check of the current stage is passed. So if something stops working, the reason has to be in the part which was added last.

| Stage | What is added | How I check it | Status |
|---|---|---|---|
| 1 | LED blinks using a simple program | LED is blinking, and the log is seen on the laptop | Completed |
| 2 | Wi-Fi, and a test message sent to AWS every second over MQTT | The message is seen on the AWS console while the LED is blinking | Completed |
| 3 | Two hardware timers: one for the sample pin (2 ms) and one for the LED (100 ms). Made-up readings go through the queue to AWS | 10 messages per second reach AWS, and no serial number is missing | Completed |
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
3. Run `idf.py set-target esp32` and `idf.py menuconfig`. In "Stage-2 Configuration", enter the Wi-Fi name, password, AWS domain name and thing name. The Wi-Fi should be 2.4 GHz.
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

### Stage 3: Hardware timers and queue

This stage makes the timing part. The values of the readings are made up, since the IMU is added in stage 5. So if a reading is lost here, the reason is in the timer, queue or sending, and not in the IMU.

**How the parts are connected**

```mermaid
flowchart TB
    subgraph C1["Core 1: timing"]
        subgraph LED["components/led"]
            T1["LED timer<br/>100 ms"] -->|"interrupt"| CB1["led_timer_cb()"]
        end
        subgraph SAMPLING["components/sampling"]
            T2["Sampling timer<br/>2 ms"] -->|"interrupt"| CB2["sampling_timer_cb()"]
            CB2 -->|"task notification"| ST["sampling_task()"]
        end
    end
    CB1 -->|"toggles"| PIN["LED pin"]
    ST -->|"add_to_queue()"| Q["Reading queue<br/>2500 readings"]
    Q -->|"sampling_get()"| SEND
    subgraph C0["Core 0: network"]
        subgraph CLOUD["components/cloud"]
            SEND["sending_task()"] --> MQTT["ESP-MQTT"]
        end
    end
    MQTT -->|"around 10 messages per second"| AWS["AWS IoT Core"]
```

**Components and their functions**

| Component | What it does | Functions in the component |
|---|---|---|
| `led` | Toggles the LED in the interrupt itself. It does not need a task | `configure_led()`, `led_timer_cb()`, `led_init()`, `led_start()` |
| `sampling` | Takes a reading every 2 ms and puts it in the queue | `sampling_timer_cb()`, `sampling_task()`, `add_to_queue()`, `sampling_init()`, `sampling_start()`, `sampling_enable_logging()`, `sampling_get()`, `sampling_removed()` |
| `cloud` | Connects to Wi-Fi and AWS, and sends 50 readings in one message | `mqtt_init()`, `mqtt_event_handler()`, `wifi_init_sta()`, `event_handler()`, `lost_readings()`, `sending_task()`, `cloud_start()` |

The queue is inside `sampling`, and the other components cannot use it directly. `cloud` gets the readings only through `sampling_get()`.

**What `main` does**

1. `led_init()` prepares the LED pin and the LED timer.
2. `sampling_init()` prepares the sample pin, queue, sampling task and sampling timer.
3. `led_start()` and `sampling_start()` start the two timers, one after the other. So the LED timer stays 1 ms ahead of the sampling timer.
4. `cloud_start()` starts Wi-Fi, MQTT and the sending task.

The work of `main` is over after this. The timers and tasks do everything.

**What happens to one reading**

1. **`sampling_timer_cb()`:** The sampling timer reaches 2 ms and gives an interrupt, which calls this function. The timer starts again from 0 by itself. This function only wakes up the sampling task, since an interrupt should be over quickly and cannot wait.
2. **`sampling_task()`:** It makes the sample pin high, notes the serial number, timestamp and values, and makes the pin low. The timestamp is from `esp_timer_get_time()`, which gives the time since startup in microseconds ([ESP Timer](https://docs.espressif.com/projects/esp-idf/en/v6.1/esp32/api-reference/system/esp_timer.html), section Obtaining Current Time).
3. **`add_to_queue()`:** It puts the reading at the back of the queue using `xQueueSend()`. If the queue is full, it first takes out one reading using `xQueueReceive()` and counts it as removed. `xQueueReceive()` always takes from the front of the queue, so it is always the oldest reading.
4. **`sampling_get()`:** The sending task uses this to take one reading from the front of the queue. If the queue is empty, it waits till a reading comes.
5. **`sending_task()`:** When it has 50 readings, it makes one JSON message and sends it to `esp32-asgn/imu`.

**When the readings start**

Connecting to AWS took from around 7 to 24 seconds in different runs, but the queue can hold only 5 seconds of readings. So the first readings were getting removed. Now the readings start only when AWS is connected for the first time. `mqtt_event_handler()` calls `sampling_enable_logging()` for this. I have not used a fixed delay, since the connection takes a different time in every run.

The LED does not wait for this. If the network goes down later, the readings continue.

**Size of the queue**

The queue has a fixed size, which is decided when it is made in `sampling_init()`. It should be big enough for a short network problem, and small enough to leave RAM for Wi-Fi and MQTT. I selected 5 seconds:

$$\text{readings in the queue} = 500 \times 5 = 2500$$

$$\text{RAM needed} = 2500 \times 28\ \text{bytes} = 70{,}000\ \text{bytes} \approx 70\ \text{KB}$$

**Why task notification and not a semaphore**

Both can wake up a task from an interrupt. But as per FreeRTOS, a task notification is 45% faster and uses less RAM ([Task notifications, FreeRTOS](https://FreeRTOS.org/RTOS_Task_Notification_As_Counting_Semaphore.html)). A semaphore is useful when more than one task can wait for it, but here only one task has to be woken up.

`vTaskNotifyGiveFromISR()` adds 1 to a count, and `ulTaskNotifyTake()` returns this count and makes it 0 again ([FreeRTOS, ESP-IDF](https://docs.espressif.com/projects/esp-idf/en/v6.1/esp32/api-reference/system/freertos_idf.html), function `ulTaskNotifyTake`). So it is normally 1. If the task is late and the timer has called twice, it is 2. I add this count to the serial number, so a serial number is skipped and the missed reading can be noticed.

**Why 50 readings in one message**

AWS IoT Core allows 100 messages per second on one connection ([Limits of AWS IoT Core](https://docs.aws.amazon.com/general/latest/gr/iot-core.html), row Publish requests per second per connection). If every reading is sent separately, there will be 500 messages per second. With 50 readings in one message:

$$\text{messages per second} = \frac{500}{50} = 10$$

The sending task does not have a timer. It waits till it has 50 readings, and the sampling timer decides how fast they come:

$$\text{time for 50 readings} = \frac{50}{500} = 0.1\ \text{s}$$

So the aim is roughly 10 messages of 50 readings every second. The exact time of a message can change a little because of the network, but this does not affect the readings, since each one has its own timestamp. This can be checked on AWS by comparing two messages which came one after the other. The first serial number should differ by 50, and its timestamp by around 100,000 µs.

**How I check that no reading is lost**

Every reading is either sent, or removed because the queue was full. So this should always be 0:

$$\text{lost} = \text{last serial number} - \text{readings sent} - \text{readings removed}$$

`lost_readings()` calculates this for every message, and both the counts are sent to AWS along with the readings:

- **`removed`:** It increases only when the network is down or too slow for more than 5 seconds, for example when Wi-Fi goes on and off. Till then, the queue has space (2500 / 500 = 5 seconds), so nothing has to be removed. The timing part does not cause it.
- **`lost`:** It should always be 0. If it is not, there is a mistake in the code.

**Problem faced**

In some runs, the count of removed readings was high even after connecting, i.e. the sending was too slow. I found three reasons for it.

*Reason 1: `enqueue()` and `publish()`.* ESP-MQTT has two functions for sending ([ESP-MQTT documentation](https://docs.espressif.com/projects/esp-mqtt/en/stable/esp32/), section API Reference, Functions):

| Function | What it does | Effect |
|---|---|---|
| `esp_mqtt_client_enqueue()` | Only stores the message. The task of ESP-MQTT sends one stored message, and then waits for up to 1 second for a reply before sending the next one | If the reply from AWS takes 200 ms, only 5 messages can go in one second, but 10 are needed |
| `esp_mqtt_client_publish()` | Sends the message immediately, and keeps a copy till AWS confirms it | It does not wait for the reply of the previous message |

In stage 2, I used `enqueue()` since `publish()` can block, and the LED was in the same loop. Now the sending has its own task, so blocking does not affect the LED and the sampling. So I changed it to `publish()`.

*Reason 2: Wi-Fi power saving.* By default, the Wi-Fi of the ESP32 sleeps in between and wakes up at fixed intervals. If a reply comes when it is sleeping, the router keeps it till the next wake-up, so it is received late. I switched this off using `esp_wifi_set_ps(WIFI_PS_NONE)`. It takes more power, but the board is powered from USB ([Wi-Fi Performance and Power Save](https://docs.espressif.com/projects/esp-idf/en/v6.1/esp32/api-guides/wifi-driver/wifi-performance-and-power-save.html), section ESP32 Wi-Fi Power-saving Mode).

*Reason 3: Send buffer.* TCP keeps a copy of the data till the other side confirms it. This copy is kept in the send buffer, which is 5760 bytes by default. When it is full, nothing more can be sent till a confirmation comes. So if the confirmation takes 200 ms:

$$\text{maximum speed} = \frac{5760\ \text{bytes}}{0.2\ \text{s}} = 28{,}800\ \text{bytes per second}$$

Now 10 messages take around 17,000 bytes per second. With the actual IMU values, the messages will be bigger and can come close to this maximum. So I increased the buffer to 17280 bytes, i.e. 3 times.

After these changes, the count increased only when the internet itself stopped.

**Settings**

The timers are on core 1, and the network work is on core 0. An interrupt runs on the core on which it is set up. So `app_main()` runs on core 1, since it sets up both the timers. These are set in menuconfig, under Component config:

| Menu | Setting | Value |
|---|---|---|
| ESP System Settings | Main task core affinity | CPU1 |
| ESP-Driver:GPTimer Configurations | Allow GPTimer ISR to execute when cache is disabled | On |
| ESP-Driver:GPIO Configurations | Place GPIO control functions into IRAM | On |
| LWIP | TCP/IP task affinity | CPU0 |
| LWIP, TCP | Default send buffer size | 17280 |
| ESP-MQTT Configurations | Enable MQTT task core selection | On, with Core 0 |

The timer code is based on the [gptimer example of ESP-IDF](https://github.com/espressif/esp-idf/tree/v6.1.1/examples/peripherals/timer_group/gptimer).

**Steps to build and flash**

1. Open a terminal in which ESP-IDF v6.1.1 is activated.
2. Go to the code of this stage using `git checkout stage-3`.
3. Copy the three AWS files to `components/cloud/certs/` with the names `root_ca.pem`, `client.crt` and `client.key`.
4. Set the chip and open the settings:

```
idf.py set-target esp32
idf.py menuconfig
```

5. In "Stage-3 Configuration", enter the Wi-Fi name, password, AWS domain name and thing name. The Wi-Fi should be 2.4 GHz. Also change the settings given in the table above.
6. Build and flash. The port can be different on another laptop.

```
idf.py -p /dev/ttyUSB0 flash monitor
```

7. In the MQTT test client of AWS, subscribe to `esp32-asgn/imu`.

**Result**

- Around 10 messages reach AWS every second, with 50 readings in each.
- In a run of around 9 minutes, 284,140 readings were taken. `lost` was 0, and the count of removed readings did not increase after connecting.
- The LED was blinking during the whole run.
- In another run, the internet stopped for around 25 seconds. Till then, `removed` and `lost` were both 0:

![Log before the internet stopped](images/stage3_net_intermittent_p1.png)

- The readings continued during this time, and the ESP32 connected to AWS again by itself. 10,025 of the oldest readings were removed, and `lost` was still 0:

![Log after connecting again](images/stage3_net_intermittent_p2.png)