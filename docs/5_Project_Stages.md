# Project Stages

The project is built in stages. Each stage adds only one new part to the previous stage. I start the next stage only after the check of the current stage is passed. So if something stops working, the reason has to be in the part which was added last.

| Stage | What is added | How I check it | Status |
|---|---|---|---|
| 1 | LED blinks using a simple program | LED is blinking, and the log is seen on the laptop | Completed |
| 2 | Wi-Fi, and a test message sent to AWS every second over MQTT | The message is seen on the AWS console while the LED is blinking | Completed |
| 3 | Two hardware timers: one for the sample pin (2 ms) and one for the LED (100 ms). Made-up readings go through the queue to AWS | 10 messages per second reach AWS, and no serial number is missing | Completed |
| 4 | STM32F407 and DS3231 to measure the timing | It shows gaps of 2 ms and 100 ms | Completed |
| 5 | IMU in place of the made-up readings | When the IMU is kept flat, Z shows around 1 g | Completed |
| 6 | Web page with the state of the LED | The LED state is seen on the phone | Completed |
| 7 | OTA update from AWS | The LED changes from 5 Hz to 1 Hz. With a wrong download link, the web page shows an error | Completed |
| 8 | Everything together, i.e. all that is asked in the assignment | All the tests in the Test Report are done | Completed. T7 and T10 are partly passed |

The order is decided for these reasons:

- AWS and MQTT come early, since these are new to me and may take more time.
- The timing is checked with the STM32F407 before adding the IMU. So if the timing becomes worse in stage 5, it is because of the IMU reading.
- OTA comes near the end, since it needs a working firmware to update from.

After a stage works, I add its details to the documents, like the pin connections, settings and measured values. So these details are written only after they are checked.

At the end of each stage, the code is tagged in git as `stage-1`, `stage-2` and so on. So the code of any stage can be seen again.

## Details of each stage

The ESP32 code is built and tested on Fedora KDE 44, using ESP-IDF v6.1.1. The STM32F407 code in stage 4 is built and tested on Windows, using STM32CubeIDE.

## Stage 1: LED blink

This stage checks that the ESP32 board and ESP-IDF are working. I started from the [blink example of ESP-IDF](https://github.com/espressif/esp-idf/tree/v6.1.1/examples/get-started/blink).

- The example supports a normal LED and an addressable RGB LED. My board has a normal LED, so I kept only that part of the code.
- I took the LED pin and the blink time settings from its `Kconfig.projbuild`. So they can be changed from menuconfig, without changing the code.
- The default pin in that file is GPIO 8. On this module, GPIO 6 to 11 are connected to the flash ([ESP32-WROOM-32 datasheet](https://documentation.espressif.com/esp32-wroom-32_datasheet_en.html), section 2.2, note 2 below Table 2, p. 10). So I changed the default to GPIO 2, which has the LED of the board.

**<ins>Steps to build & flash</ins>**

1. Open a terminal in which ESP-IDF v6.1.1 is activated.
2. Go to the code of this stage using `git checkout stage-1`, and then `cd components/led`.
3. Connect the board and run these commands. The port can be different on another laptop.

```
idf.py set-target esp32
idf.py -p /dev/ttyUSB0 flash monitor
```

Result: The LED changes every 1 second, and its state is printed on the serial monitor. `Ctrl + ]` closes the monitor.

This code uses vTaskDelay(), so its timing is not precise. It is replaced by a hardware timer in stage 3.

## Stage 2: Wi-Fi and AWS

This stage sends a test message to AWS every second, while the LED is blinking.

**<ins>Checking AWS separately</ins>**

AWS and MQTT were new to me. So I first checked them with the `ssl_mutual_auth` example of [ESP-MQTT](https://components.espressif.com/components/espressif/mqtt), before adding anything to the project. I selected this example because AWS checks the certificate of the ESP32 also, and the example supports that.

On AWS IoT Core :

1. Created a certificate, and downloaded it with its private key and the Amazon Root CA 1 certificate.
2. Created a thing named `esp32-asgn`.
3. Created a policy. It allows a device to connect only with its own thing name, and to publish only to the topics starting with its own thing name.
4. Attached the policy and the thing to the certificate.

In the example, I changed the three certificate files, the broker address, the client ID (same as the name of the thing) and the topic. The message reached AWS.

**<ins>Making the `cloud` component</ins>**

I moved the LED project to the top folder and made a component named `cloud` in it. Its code is made from two examples:

| Part | Taken from | What I changed |
|---|---|---|
| MQTT settings and event handler | [`ssl_mutual_auth`](https://github.com/espressif/esp-mqtt/tree/b520bf48cd1753b2192e15491099d8ecadc16320/examples/ssl_mutual_auth) |  It notes if AWS is connected or not, and prints the confirmations and errors. The address and the client ID come from menuconfig, and the certificate files are mine |
| Wi-Fi | [station example of ESP-IDF](https://github.com/espressif/esp-idf/tree/v6.1.1/examples/wifi/getting_started/station) | It does not wait for the connection, and it keeps trying till it connects |
| `cloud_start()` and `cloud_send()` | Written by me | `main` uses only these two functions |

The reasons for these changes:

- **No waiting for Wi-Fi:** The example stops at one line till Wi-Fi connects or fails. Here the LED has to continue even without a network, so I removed that part.
- **No limit on retries:** The example stops after a few tries. Here the ESP32 should connect again by itself, whenever the network comes back.
- **MQTT starts after getting an IP address:** Before that, there is no network to reach AWS. It is started only once, since ESP-MQTT connects again by itself.
- **`esp_mqtt_client_enqueue()` in place of `esp_mqtt_client_publish()`:** `publish()` can block for several seconds if the network is slow, and this would stop the LED. `enqueue()` only stores the message, and the task of ESP-MQTT sends it ([ESP-MQTT documentation](https://docs.espressif.com/projects/esp-mqtt/en/stable/esp32/), section API Reference, Functions).
- **WPA2 or stronger:** The ESP32 does not join a Wi-Fi network with weaker security.

**<ins>How it works</ins>**

1. `cloud_start()` prepares MQTT, switches on Wi-Fi and returns. The LED starts blinking immediately.
2. When Wi-Fi starts, the ESP32 connects to the router. If it fails, it tries again.
3. When it gets an IP address, it starts MQTT.
4. When AWS accepts the connection, `cloud_send()` starts sending the messages with QoS 1.

**<ins>Problems faced</ins>**

| Problem | Reason | Solution |
|---|---|---|
| The first ESP32 board restarted when Wi-Fi was switched on | Most probably its 3.3 V supply, unfortunately couldn't check this, since I did not have a multimeter | Changed the board |
| AWS disconnected the ESP32 just after it connected | The test client in the browser had the same client ID. AWS allows a client ID only once at a time | Used a different client ID in the browser |

**<ins>Steps to build and flash</ins>**

1. Open a terminal in which ESP-IDF v6.1.1 is activated.
2. Go to the code of this stage using `git checkout stage-2`.
3. Copy the three AWS files to `components/cloud/certs/` with the names `root_ca.pem`, `client.crt` and `client.key`.
4. Set the chip and open the settings:

```
idf.py set-target esp32
idf.py menuconfig
```

5. In "Stage-2 Configuration", enter the Wi-Fi name, password, AWS domain name and thing name. The Wi-Fi should be 2.4 GHz.
6. Connect the board, and run this command. The port can be different on another laptop.

```
idf.py -p /dev/ttyUSB0 flash monitor
```

7. In the MQTT test client of AWS, subscribe to `esp32-asgn/test`.

The certificates, private key and Wi-Fi password are not in this repository. They are present inside the built firmware, so the `.bin` file is also not added.

**<ins>Result</ins>**

- The messages `{"test": 1}`, `{"test": 2}` and so on are seen on AWS every second, while the LED is blinking.

![Messages on AWS](images/stage2_aws_message.png)

![Log of the ESP32](images/stage2_esp32_log.png)

- When the hotspot was off, the LED continued blinking and the ESP32 kept trying to connect.

![Log of LED switching when no Wi-Fi](images/stage2_esp32_no_wifi_led_switch.png)

The LED still uses vTaskDelay(). It is replaced by a hardware timer in stage 3.

## Stage 3: Hardware timers and queue

This stage makes the timing part. The values of the readings are made up, since the IMU is added in stage 5. So if a reading is lost here, the reason is in the timer, queue or sending, and not in the IMU.

**<ins>How the parts are connected</ins>**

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

**<ins>Components and their functions</ins>**

| Component | What it does | Functions in the component |
|---|---|---|
| `led` | Toggles the LED in the interrupt itself. It does not need a task | `configure_led()`, `led_timer_cb()`, `led_init()`, `led_start()` |
| `sampling` | Takes a reading every 2 ms and puts it in the queue | `sampling_timer_cb()`, `sampling_task()`, `add_to_queue()`, `sampling_init()`, `sampling_start()`, `sampling_enable_logging()`, `sampling_get()`, `sampling_removed()` |
| `cloud` | Connects to Wi-Fi and AWS, and sends 50 readings in one message | `mqtt_init()`, `mqtt_event_handler()`, `wifi_init_sta()`, `event_handler()`, `lost_readings()`, `sending_task()`, `cloud_start()` |

The queue is inside `sampling` component, and the other components cannot use it directly. `cloud` gets the readings only through `sampling_get()`.

**<ins>What `main` does</ins>**

1. `led_init()` prepares the LED pin and the LED timer.
2. `sampling_init()` prepares the sample pin, queue, sampling task and sampling timer.
3. `led_start()` and `sampling_start()` start the two timers, one after the other. So the LED timer stays 1 ms ahead of the sampling timer.
4. `cloud_start()` starts Wi-Fi, MQTT and the sending task.

The work of `main` is over after this. The timers and tasks do everything.

**<ins>What happens to one reading</ins>**

1. **`sampling_timer_cb()`:** The sampling timer reaches 2 ms and gives an interrupt, which calls this function. The timer starts again from 0 by itself. This function only wakes up the sampling task, since an interrupt should be over quickly and cannot wait.
2. **`sampling_task()`:** It makes the sample pin high, notes the serial number, timestamp and values, and makes the pin low. The timestamp is from `esp_timer_get_time()`, which gives the time since startup in microseconds ([ESP Timer](https://docs.espressif.com/projects/esp-idf/en/v6.1/esp32/api-reference/system/esp_timer.html), section Obtaining Current Time).
3. **`add_to_queue()`:** It puts the reading at the back of the queue using `xQueueSend()`. If the queue is full, it first takes out oldest reading using `xQueueReceive()` and counts it as removed. `xQueueReceive()` always takes from the front of the queue, so it is always the oldest reading.
4. **`sampling_get()`:** The sending task uses this to take one reading from the front of the queue. If the queue is empty, it waits till a reading comes.
5. **`sending_task()`:** When it has 50 readings, it makes one JSON message and sends it to `esp32-asgn/imu`.

**<ins>When the readings start</ins>**

Connecting to AWS took from around 7 to 24 seconds in different runs, but the queue can hold only 5 seconds of readings. So the first readings were getting removed. Now the readings start only when AWS is connected for the first time. `mqtt_event_handler()` calls `sampling_enable_logging()` for this. I have not used a fixed delay, since the connection takes a different time in every run.

The LED does not wait for this. If the network goes down later, the readings continue.

**<ins>Why 50 readings in one message</ins>**

AWS IoT Core allows 100 messages per second on one connection ([Limits of AWS IoT Core](https://docs.aws.amazon.com/general/latest/gr/iot-core.html), row Publish requests per second per connection). If every reading is sent separately, there will be 500 messages per second. With 50 readings in one message:

$$\text{messages per second} = \frac{500}{50} = 10$$

The sending task does not have a timer. It waits till it has 50 readings, and the sampling timer decides how fast they come:

$$\text{time for 50 readings} = \frac{50}{500} = 0.1\ \text{s}$$

So the aim is roughly 10 messages of 50 readings every second. The exact time of a message can change a little because of the network, but this does not affect the readings, since each one has its own timestamp. This can be checked on AWS by comparing two messages which came one after the other. The first serial number should differ by 50, and its timestamp by around 100,000 µs.

**<ins>How I check readings lost</ins>**

Every reading is either sent, or removed because the queue was full. So this should always be 0:

$$\text{lost} = \text{last serial number} - \text{readings sent} - \text{readings removed}$$

`lost_readings()` calculates this for every message, and both the counts are sent to AWS along with the readings:

- **`removed`:** It increases only when the network is down or too slow for more than 5 seconds, for example when Wi-Fi goes on and off. Till then, the queue has space (2500 / 500 = 5 seconds), so nothing has to be removed. The timing part does not cause it.
- **`lost`:** It should always be 0. If it is not, there is a mistake in the code. In stage 8, I found two more reasons, i.e. when the IMU does not reply (T11), and when a reading is delayed while the Wi-Fi goes off and on (T10).

**<ins>Size of the queue</ins>**

The queue has a fixed size, which is decided when it is made in `sampling_init()`. It should be big enough for a short network problem, and small enough to leave RAM for Wi-Fi and MQTT. I selected 5 seconds:

$$\text{readings in the queue} = 500 \times 5 = 2500$$

$$\text{RAM needed} = 2500 \times 28\ \text{bytes} = 70{,}000\ \text{bytes} \approx 70\ \text{KB}$$

**<ins>Why task notification and not a semaphore for sampling task</ins>**

Both can wake up a task from an interrupt. But as per FreeRTOS, a task notification is 45% faster and uses less RAM ([Task notifications, FreeRTOS](https://FreeRTOS.org/RTOS_Task_Notification_As_Counting_Semaphore.html)). A semaphore is useful when more than one task can wait for it, but here only one task has to be woken up.

`vTaskNotifyGiveFromISR()` adds 1 to a count, and `ulTaskNotifyTake()` returns this count and makes it 0 again ([FreeRTOS, ESP-IDF](https://docs.espressif.com/projects/esp-idf/en/v6.1/esp32/api-reference/system/freertos_idf.html), function `ulTaskNotifyTake`). So it is normally 1. If the task is late and the timer has called twice, it is 2. I add this count to the serial number, so a serial number is skipped and the missed reading can be noticed.

**<ins>Problem faced</ins>**

In some runs, the count of removed readings was high even after connecting, i.e. the sending was too slow. I found three reasons for it.

*Reason 1: `enqueue()` and `publish()`.* ESP-MQTT has two functions for sending ([ESP-MQTT documentation](https://docs.espressif.com/projects/esp-mqtt/en/stable/esp32/), section API Reference, Functions):

| Function | Effect |
|---|---|
| `esp_mqtt_client_enqueue()` | If the reply from AWS takes 200 ms, only 5 messages can go in one second, but 10 are needed |
| `esp_mqtt_client_publish()` | It does not wait for the reply of the previous message |

In stage 2, I used `enqueue()` since `publish()` can block, and the LED was in the same loop. Now the sending has its own task, so blocking does not affect the LED and the sampling. So I changed it to `publish()`.

*Reason 2: Wi-Fi power saving.* By default, the Wi-Fi of the ESP32 sleeps in between and wakes up at fixed intervals. If a reply comes when it is sleeping, the router keeps it till the next wake-up, so it is received late. I switched this off using `esp_wifi_set_ps(WIFI_PS_NONE)`. It takes more power, but the board is powered from USB ([Wi-Fi Performance and Power Save](https://docs.espressif.com/projects/esp-idf/en/v6.1/esp32/api-guides/wifi-driver/wifi-performance-and-power-save.html), section ESP32 Wi-Fi Power-saving Mode).

*Reason 3: Send buffer.* TCP keeps a copy of the data till the other side confirms it. This copy is kept in the send buffer, which is 5760 bytes by default. When it is full, nothing more can be sent till a confirmation comes. So if the confirmation takes 200 ms:

$$\text{maximum speed} = \frac{5760\ \text{bytes}}{0.2\ \text{s}} = 28{,}800\ \text{bytes per second}$$

Now 10 messages take around 17,000 bytes per second. With the actual IMU values, the messages will be bigger and can come close to this maximum. So I increased the buffer to 17280 bytes, i.e. 3 times. In stage 8, I found that this uses too much memory, so the final value is 5760 bytes.

After these changes, the count increased only when the internet itself stopped.

**<ins>Settings</ins>**

The timers are on core 1, and the network work is on core 0. An interrupt runs on the core on which it is set up. So `app_main()` runs on core 1, since it sets up both the timers. These are set in menuconfig, under Component config:

| Menu | Setting | Value |
|---|---|---|
| ESP System Settings | Main task core affinity | CPU1 |
| ESP-Driver:GPTimer Configurations | Allow GPTimer ISR to execute when cache is disabled | On |
| ESP-Driver:GPIO Configurations | Place GPIO control functions into IRAM | On |
| LWIP | TCP/IP task affinity | CPU0 |
| LWIP, TCP | Default send buffer size | 17280 (5760 in the final one) |
| ESP-MQTT Configurations | Enable MQTT task core selection | On, with Core 0 |

The timer code is based on the [gptimer example of ESP-IDF](https://github.com/espressif/esp-idf/tree/v6.1.1/examples/peripherals/timer_group/gptimer).

**<ins>Steps to build and flash</ins>**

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

**<ins>Result</ins>**

- Around 10 messages reach AWS every second, with 50 readings in each.
- In a run of around 9 minutes, 284,140 readings were taken. `lost` was 0, and the count of removed readings did not increase after connecting.
- The LED was blinking during the whole run.
- In another run, the internet stopped for around 25 seconds. Till then, `removed` and `lost` were both 0:

![Log before the internet stopped](images/stage3_net_intermittent_p1.png)

- The readings continued during this time, and the ESP32 connected to AWS again by itself. 10,025 of the oldest readings were removed, and `lost` was still 0:

![Log after connecting again](images/stage3_net_intermittent_p2.png)

## Stage 4: Measuring the timing using STM32F407

The ESP32 cannot find an error in its own clock. So in this stage, an STM32F407 board measures the timing of the ESP32 from outside. It is only a measuring tool, and not a part of the device. I already had this board and the DS3231 module.

**<ins>How the parts are connected</ins>**

```mermaid
flowchart TB
    subgraph ESP32
        S["Sample pin<br/>GPIO 4"]
        L["LED pin<br/>GPIO 2"]
    end
    D["DS3231 SQW<br/>1 pulse every second"]
    subgraph STM32["STM32F407"]
        T["TIM5 counts at 84 MHz<br/>and saves its count at every change"] --> CB["HAL_TIM_IC_CaptureCallback()<br/>checks which pin changed"]
        CB --> C["add_change()<br/>smallest, largest and total gap"]
    end
    S -->|"PA1"| T
    L -->|"PA2"| T
    D -->|"PA3"| T
    C -->|"ST-Link"| PC["Live Expressions<br/>in STM32CubeIDE"]
```

| From | To STM32F407 |
|---|---|
| ESP32 GPIO 4 (sample pin) | PA1 |
| ESP32 GPIO 2 (LED pin) | PA2 |
| ESP32 GND | GND |
| DS3231 SQW | PA3 |
| DS3231 SCL, SDA | PB10, PB11 |
| DS3231 VCC, GND | 3.3V, GND |

The two boards have separate power, and only GND is common.

**<ins>How the time is measured</ins>**

1. TIM5 runs at 84 MHz, i.e. 84,000,000 ticks per second.
2. When a pin changes, the timer hardware saves its count at that instant (input capture). So there is no software delay in the measurement.
3. The difference between two saved counts is the gap in ticks. For example, 168,000 ticks are 168,000 / 84,000,000 = 2 ms.
4. `add_change()` keeps the smallest gap, the largest gap and the total. If the smallest and the largest are within the limit, every gap in between is also within the limit.
5. The measurement starts at a pulse of the DS3231 and stops after 600 pulses, i.e. 10 minutes.

**<ins>Why the DS3231 is needed</ins>**

The crystal of the STM32F407 also has some error, so its timer may not run at exactly 84 MHz. The DS3231 gives one pulse every second with an accuracy of ±2 ppm. So I used it to find the actual speed of the timer, by counting the ticks in 600 pulses:

$$\text{ticks per second} = \frac{50{,}402{,}726{,}319}{600} = 84{,}004{,}544$$

It is fast by 4,544 ticks per second, i.e. around 54 ppm. I used this actual speed to calculate the results, so this error is removed from them.

**<ins>Self check</ins>**

Before connecting the ESP32, I checked the measurement with a known signal. TIM4 of the STM32F407 gives a 500 Hz signal on PB6, and I connected PB6 to PA1.

| | Result in 10 minutes |
|---|---|
| Gap | All gaps were exactly 168,000 ticks |
| Number of gaps | 300,015 |

![Self check of the STM32F407](images/stage4_self_check.jpeg)

The expected number is 500 x 600 = 300,000. It is more by around 16, since this signal is made using the same clock, which is fast by around 54 ppm:

$$300{,}000 \times \frac{54}{1{,}000{,}000} \approx 16$$

Without the DS3231, this would look like an error of the ESP32.

**<ins>How the limits are decided</ins>**

- **Gap (±0.1 ms):** A software delay like vTaskDelay() is off by 1 ms or more, and a hardware timer should be off by much less than that. So I selected 0.1 ms in between. If the hardware timer is working correctly it will pass, and if the timing depends on a software delay it will fail. The same limit is used for the LED and the readings.
- **Number of readings (±30):** The crystal of the ESP32 can be off by ±10 ppm, which is 3 readings in 300,000. I have allowed 10 times of that. If the difference is more than 30, the crystal cannot be the reason, and it means that readings are being lost.

**<ins>Result of the ESP32</ins>**

This is a 10 minute run with the LED, sampling and AWS working. The IMU and the web page are not added yet.

| | Expected | Smallest gap | Largest gap | Average | Limit |
|---|---|---|---|---|---|
| LED | 100 ms | 99.997 ms | 100.004 ms | 100.001 ms | 99.9 to 100.1 ms |
| Reading | 2 ms | 1.925 ms | 2.075 ms | 2.000 ms | 1.9 to 2.1 ms |

| | Expected | Result | Limit |
|---|---|---|---|
| Number of readings | 300,000 | 299,998 | 299,970 to 300,030 |

![Result of the ESP32](images/stage4_esp32_result.jpeg)

- All the results are within the limits.
- Both the averages are slow by around 5 ppm. This is from the crystal of the ESP32, which can be off by ±10 ppm.
- The LED is off by less than 4 µs, since it is toggled in the interrupt itself. A reading can be off by up to around 75 µs, since the interrupt has to wake up a task for it. I will try to reduce this in the next stage.

**<ins>Settings in STM32CubeMX</ins>**

| Part | Setting |
|---|---|
| Clock | 8 MHz crystal, CPU at 168 MHz, timers at 84 MHz |
| TIM5 | Prescaler 0, period 4294967295, interrupt on. Channel 2: rising edge, channel 3: both edges, channel 4: falling edge |
| TIM4 | Channel 1 PWM on PB6, prescaler 83, period 1999, pulse 390 |
| I2C2 | 100 kHz. It is used only once, to switch on the 1 second pulse of the DS3231 (register 0x0E) |

**<ins>Steps to run</ins>**

1. Open `stm32_checker` in STM32CubeIDE, using File > Import > Existing Projects into Workspace.
2. Build it, and start it using Debug.
3. Add `second`, `sample`, `led` and `done` in Live Expressions, and press Resume.
4. `done` becomes 1 after 10 minutes, and the result is ready.

## Stage 5: Reading the IMU

This stage replaces the made-up values with the actual readings of the IMU. The timers, queue and sending part are the same as in stage 3.

**<ins>Which IMU it actually is</ins>**

I bought the board as an MPU6050. But every IMU of this family has an ID in register 0x75, so I read it using the `i2c_tools` example of ESP-IDF:

![ID of the IMU](images/stage5_imu_id.png)

| | MPU6050 | MPU6500 | My board |
|---|---|---|---|
| Value in the ID register (0x75) | 0x68 | 0x70 | **0x70** |
| Reference | [Register map](https://cdn.sparkfun.com/datasheets/Sensors/Accelerometers/RM-MPU-6000A.pdf), section 4.34, p. 46 | [Register map](https://catalog.tinytronics.nl/product_files/001439_MPU-6500-Register-Map2%20%281%29.pdf), section 4.38, p. 44 | Screenshot above |

So the chip on my board is an MPU6500. The 0x68 shown by `i2cdetect` is the I2C address, which is the same for both.

I could still use the MPU6050 library, since both have the readings in the same registers. Only one setting which I use is different, i.e. the low pass filter:

| Register | In the MPU6050 | In the MPU6500 | Set by |
|---|---|---|---|
| 0x1A (Register 26) | Filter of the gyroscope and the accelerometer | Filter of the gyroscope and the temperature | The library |
| 0x1D (Register 29) | This register is not there | Filter of the accelerometer | My code, since the library does not set it |
| Reference | [Register map](https://cdn.sparkfun.com/datasheets/Sensors/Accelerometers/RM-MPU-6000A.pdf), section 4.3, p. 13 | [Register map](https://catalog.tinytronics.nl/product_files/001439_MPU-6500-Register-Map2%20%281%29.pdf), sections 4.5 and 4.8, p. 13 to 15 | |

The numbers in brackets are the same register numbers in decimal, as the headings of the register maps use decimal.

**<ins>Connections</ins>**

| IMU board | ESP32 |
|---|---|
| VCC | 3V3 |
| GND | GND |
| SDA | GPIO 21 |
| SCL | GPIO 22 |
| AD0 | GND, so that the address is 0x68 |

SPI cannot be used on this board. The MPU6500 supports it, but the breakout board does not have the CS pin of SPI.

**<ins>How it works</ins>**

```mermaid
flowchart TB
    IMU["MPU6500"] -->|"I2C, 14 bytes"| S["sampling_task()<br/>calls imu_read() every 2 ms"]
    S -->|"add_to_queue()"| Q["Reading queue"]
    Q -->|"sampling_get()"| N["sending_task()<br/>50 readings per message"]
    N -->|"MQTT"| AWS["AWS IoT Core"]
```

| Function | What it does |
|---|---|
| `imu_init()` | Runs once at startup. Checks that the IMU is connected, wakes it up, and sets the range, filter and output rate. If the IMU is not found, it returns an error and `main` stops, so no data is sent |
| `imu_read()` | Takes one reading: accelerometer X, Y, Z, gyroscope X, Y, Z and temperature |

If the IMU does not reply, `imu_read()` returns an error. That reading is still added to the queue, and it is sent as `---` in place of the values.

**<ins>Settings of the IMU</ins>**

| Setting | Value | Register | Set by | Reference in the MPU6500 register map |
|---|---|---|---|---|
| Range of the gyroscope | ±250 degrees per second | 0x1B (27) | [`mpu6050_init()`, line 228](https://github.com/esp-idf-lib/mpu6050/blob/v2.1.12/mpu6050.c#L228) | [Section 4.6, p. 14](https://catalog.tinytronics.nl/product_files/001439_MPU-6500-Register-Map2%20%281%29.pdf) |
| Range of the accelerometer | ±2 g | 0x1C (28) | [`mpu6050_init()`, line 229](https://github.com/esp-idf-lib/mpu6050/blob/v2.1.12/mpu6050.c#L229) | [Section 4.7, p. 14 and 15](https://catalog.tinytronics.nl/product_files/001439_MPU-6500-Register-Map2%20%281%29.pdf) |
| Filter of the gyroscope and temperature | 184 Hz and 188 Hz | 0x1A (26) = 1 | [`mpu6050_set_dlpf_mode()`](https://github.com/esp-idf-lib/mpu6050/blob/v2.1.12/mpu6050.h#L456) | [Section 4.5, p. 13 and 14](https://catalog.tinytronics.nl/product_files/001439_MPU-6500-Register-Map2%20%281%29.pdf) |
| Filter of the accelerometer | 184 Hz | 0x1D (29) = 1 | [`i2c_dev_write_reg()`](https://github.com/esp-idf-lib/i2cdev/blob/v2.3.0/i2cdev.h#L461) | [Section 4.8, p. 15](https://catalog.tinytronics.nl/product_files/001439_MPU-6500-Register-Map2%20%281%29.pdf) |
| Output rate | 1000 Hz | 0x19 (25) = 0 | [`mpu6050_set_rate()`](https://github.com/esp-idf-lib/mpu6050/blob/v2.1.12/mpu6050.h#L401) | [Section 4.4, p. 12](https://catalog.tinytronics.nl/product_files/001439_MPU-6500-Register-Map2%20%281%29.pdf) |

The raw values are in LSB, i.e. steps of the raw value. For these ranges, the [product specification of the MPU6500](https://product.tdk.com/system/files/dam/doc/product/sensor/mortion-inertial/imu/data_sheet/mpu-6500-datasheet2.pdf) gives:

| | Raw value | Reference |
|---|---|---|
| Accelerometer | 16,384 LSB for 1 g | Section 3.2, Table 2, p. 10 |
| Gyroscope | 131 LSB for 1 degree per second | Section 3.1, Table 1, p. 9 |

**Filter:** The readings are at 500 Hz, so vibrations above 250 Hz have to be reduced before the reading is taken. 184 Hz is the highest setting below this.

**Output rate:** This is how often the IMU puts a new reading in its registers:

$$\text{Output rate} = \frac{1000\ \text{Hz}}{1 + \text{value of 0x19}} = \frac{1000\ \text{Hz}}{1 + 0} = 1000\ \text{Hz}$$

**Why not 500 Hz:** The IMU runs on its own clock, which can be off by up to 1% at 25 °C ([product specification](https://product.tdk.com/system/files/dam/doc/product/sensor/mortion-inertial/imu/data_sheet/mpu-6500-datasheet2.pdf), section 3.3.2, Table 4, p. 13). 1% of 500 is 5, so up to 5 readings per second could be repeated or skipped. At 1000 Hz, there is always a new reading, and it is not older than around 1 ms. The filter is already below 250 Hz, so taking only every second reading does not cause aliasing.

**<ins>Reading all the values together</ins>**

The IMU keeps its latest reading in 14 registers, one after the other. Both the IMUs have the same registers:

| Registers | Data | Bytes | MPU6500 [register map](https://catalog.tinytronics.nl/product_files/001439_MPU-6500-Register-Map2%20%281%29.pdf) | MPU6050 [register map](https://cdn.sparkfun.com/datasheets/Sensors/Accelerometers/RM-MPU-6000A.pdf) |
|---|---|---|---|---|
| 0x3B to 0x40 | Accelerometer X, Y, Z | 6 | Section 4.22, p. 31 | Section 4.18, p. 30 |
| 0x41 and 0x42 | Temperature | 2 | Section 4.23, p. 33 | Section 4.19, p. 31 |
| 0x43 to 0x48 | Gyroscope X, Y, Z | 6 | Section 4.24, p. 33 | Section 4.20, p. 32 |

The library has separate functions for [acceleration](https://github.com/esp-idf-lib/mpu6050/blob/v2.1.12/mpu6050.h#L1615), [rotation](https://github.com/esp-idf-lib/mpu6050/blob/v2.1.12/mpu6050.h#L1679) and [temperature](https://github.com/esp-idf-lib/mpu6050/blob/v2.1.12/mpu6050.h#L1647), so using them needs three I2C transfers. In place of this, `imu_read()` reads all the 14 bytes in one transfer, starting from 0x3B. This is called a burst read ([MPU6500](https://product.tdk.com/system/files/dam/doc/product/sensor/mortion-inertial/imu/data_sheet/mpu-6500-datasheet2.pdf), section 6.3, p. 33). It is done using [`i2c_dev_read_reg()`](https://github.com/esp-idf-lib/i2cdev/blob/v2.3.0/i2cdev.h#L442), from the I2C library which the MPU6050 library also uses.

I used it for three reasons:

- **All the values are of the same instant.** With three transfers, a new reading can come in between. Then the accelerometer values would be of one instant, and the gyroscope values of the next. The [MPU6050 register map](https://cdn.sparkfun.com/datasheets/Sensors/Accelerometers/RM-MPU-6000A.pdf), section 4.18, p. 30, states that a burst read avoids this. The documents of the MPU6500 do not mention it separately.
- **It takes less time.** Every transfer first sends the address of the IMU and the register number, which takes around 30 bits. Every byte takes 9 bits, i.e. 8 of data and 1 of acknowledgement, so the 14 bytes take 14 x 9 = 126 bits. At 400 kHz:

$$\text{Three transfers} = \frac{(3 \times 30 + 126)\ \text{bits}}{400{,}000\ \text{bits/s}} = 0.54\ \text{ms}$$

$$\text{Burst read} = \frac{(30 + 126)\ \text{bits}}{400{,}000\ \text{bits/s}} = 0.39\ \text{ms}$$

- **A reading is never half updated.** If the transfer fails, the whole reading is marked as missed.

**<ins>Why raw values are used</ins>**

The IMU gives every value as a 16-bit whole number. The library can convert them to floats like -0.47 g. A float takes 4 bytes in place of 2, so the queue would need more RAM. So the raw values are sent, and the conversion can be done later on the laptop.

The [formula for the temperature in the library](https://github.com/esp-idf-lib/mpu6050/blob/v2.1.12/mpu6050.c#L1022-L1023) is of the MPU6050. For the MPU6500, it is:

$$\text{Temperature} = \frac{\text{raw value (LSB)}}{333.87\ \text{LSB/°C}} + 21\ \text{°C}$$

The formula is in the [register map](https://catalog.tinytronics.nl/product_files/001439_MPU-6500-Register-Map2%20%281%29.pdf), section 4.23, p. 33, and its values are in the [product specification](https://product.tdk.com/system/files/dam/doc/product/sensor/mortion-inertial/imu/data_sheet/mpu-6500-datasheet2.pdf), section 3.3.2, Table 4, p. 12.

**<ins>Checking the values</ins>**

I kept the IMU flat on the table, and then turned it upside down. Z should be +1 g and -1 g, i.e. +16,384 LSB and -16,384 LSB:

| | Expected (LSB) | Reading (LSB) |
|---|---|---|
| Flat | 16,384 | Around 18,000 |
| Upside down | -16,384 | Around -14,700 |

Both are more than expected by nearly the same amount, so this is a fixed bias:

$$\text{Bias} = \frac{18{,}000\ \text{LSB} + (-14{,}700\ \text{LSB})}{2} = 1{,}650\ \text{LSB}$$

$$\text{Bias in g} = \frac{1{,}650\ \text{LSB}}{16{,}384\ \text{LSB/g}} \approx 0.1\ \text{g}$$

$$\text{Reading for 1 g} = \frac{18{,}000\ \text{LSB} - (-14{,}700\ \text{LSB})}{2} = 16{,}350\ \text{LSB}$$

For 1 g it reads 16,350 LSB, which is very close to 16,384 LSB. So the IMU is measuring correctly, and its Z axis only has a bias of around 0.1 g. I have not removed this bias from the data, since the raw values are sent as they are.

**<ins>Reducing the delay of a reading</ins>**

In stage 4, the time between two readings was off by up to around 75 µs, while that of the LED was off by less than 4 µs. The code of the LED interrupt is in RAM, but the sampling task and the FreeRTOS functions were in the flash. Both the cores use the same flash, so core 1 may have to wait when core 0 is busy. So I moved these to RAM:

| Moved to RAM | Used for | How |
|---|---|---|
| `sampling_task()` | Making the sample pin high and noting the time | `IRAM_ATTR` in the code |
| `ulTaskNotifyTake()` | Waiting for the timer interrupt | "Place FreeRTOS functions in IRAM" in menuconfig |
| `xQueueSend()`, `xQueueReceive()` | Reading queue | Same setting |

`vTaskNotifyGiveFromISR()`, which wakes up the sampling task from the interrupt, was already in RAM. After this, the STM32F407 measured gaps of 1.985 to 2.015 ms in stage 8 (T5), i.e. off by up to 15 µs in place of 75 µs.

**<ins>Settings</ins>**

These are in addition to the settings of stage 3:

| Menu | Setting | Value |
|---|---|---|
| Component config, FreeRTOS, Port | Place FreeRTOS functions in IRAM | On |
| Component config, FreeRTOS, Kernel | Tick rate | 1000 Hz |
| Stage-5 Configuration | SDA and SCL pins of the IMU | 21 and 22 |

**<ins>Steps to build and flash</ins>**

1. Open a terminal in which ESP-IDF v6.1.1 is activated.
2. Go to the code of this stage using `git checkout stage-5`.
3. Copy the three AWS files to `components/cloud/certs/` with the names `root_ca.pem`, `client.crt` and `client.key`.
4. Set the chip and open the settings:

```
idf.py set-target esp32
idf.py menuconfig
```

5. In "Stage-5 Configuration", enter the Wi-Fi name, password, AWS domain name and thing name. Also change the settings given above and in stage 3.
6. Connect the board, and run this command. The port can be different on another laptop.

```
idf.py -p /dev/ttyUSB0 flash monitor
```

7. In the MQTT test client of AWS, subscribe to `esp32-asgn/imu`.

**<ins>Result</ins>**

- The actual readings of the IMU reach AWS, and `lost` is 0, i.e. no reading was lost:

![Readings of the IMU on AWS](images/stage5_aws_values.png)

## Stage 6: Web page for the LED state

In this stage, the state of the LED is shown on a mobile phone over Wi-Fi. The ESP32 itself is the web server, so the page does not need AWS, or any app on the phone.

**<ins>How it works</ins>**

```mermaid
flowchart TB
    L["LED timer interrupt"] -->|"state and time"| Q["LED queue"]
    Q -->|"led_get()"| W["web_task()"]
    W -->|"WebSocket over Wi-Fi"| P["Web page on the phone"]
```

| Function | What it does |
|---|---|
| `web_page_start()` | Starts the web server using [`httpd_start()`](https://github.com/espressif/esp-idf/blob/v6.1.1/components/esp_http_server/include/esp_http_server.h#L337), and then `web_task()`. It is called after `cloud_start()`, since it needs the network |
| `page_handler()` | Sends `page.html` using [`httpd_resp_sendstr()`](https://github.com/espressif/esp-idf/blob/v6.1.1/components/esp_http_server/include/esp_http_server.h#L1275-L1277), when the IP address of the ESP32 is opened on the phone |
| `phone_connected()` | Runs when a phone connects, using [`open_fn`](https://github.com/espressif/esp-idf/blob/v6.1.1/components/esp_http_server/include/esp_http_server.h#L261) of the server. It turns on `TCP_NODELAY` for that connection, so that every small message is sent immediately |
| `ws_handler()` | Receives a message from the phone using [`httpd_ws_recv_frame()`](https://github.com/espressif/esp-idf/blob/v6.1.1/components/esp_http_server/include/esp_http_server.h#L1848). The page does not send anything in this stage |
| `web_task()` | Waits for a change of the LED, and makes a message from it |
| `send_to_all()` | Sends the message to all the phones on which the page is open, using [`httpd_ws_send_data()`](https://github.com/espressif/esp-idf/blob/v6.1.1/components/esp_http_server/include/esp_http_server.h#L1921). At most 4 can be connected |

One message is sent at every change of the LED:

```
1.0 ON 12500123
```

These are the firmware version, the state of the LED, and the time of the change in microseconds since startup. The page shows the time in seconds.

The page is stored inside the firmware using [`EMBED_TXTFILES`](https://github.com/espressif/esp-idf/blob/v6.1.1/docs/en/api-guides/build-system.rst?plain=1#L977-L989). It adds a zero at the end of the file, like any string in C, so the length of the page does not have to be given while sending it.

**<ins>Why WebSocket is used</ins>**

The LED changes every 100 ms. With a normal web page, the phone has to ask for the state again and again. A WebSocket keeps one connection open, and the ESP32 itself sends a message at every change.

**<ins>Why a queue is used</ins>**

Sending over Wi-Fi takes time, so it is not done in the interrupt. The interrupt only toggles the LED, and puts the state and the time in the queue. The queue has a space of 50 changes, i.e. 50 x 100 ms = 5 seconds.

If the queue is full, the new change is not added to it. In the reading queue of stage 3, the oldest one is removed instead. I have not done that here, since it adds one more step inside the interrupt. The LED still toggles on time, and the missing change can be seen from the times on the page.

The queue normally does not fill up, since `web_task()` empties it even when no phone is connected. It can fill only while the ESP32 is connecting to Wi-Fi after startup.

**<ins>Why the last 10 changes are shown</ins>**

The delay of Wi-Fi is not the same for every message, so two messages can reach the phone almost together. Then only the second one can be seen, and the page does not look in step with the LED. So the page also has a table of the last 10 changes, with the time of each. This time is noted in the interrupt, so it does not depend on the Wi-Fi.

**<ins>Settings</ins>**

These are in addition to the settings of stages 3 and 5:

| Menu | Setting | Value |
|---|---|---|
| Component config, HTTP Server | WebSocket server support | On |
| Partition Table | Partition Table | Two large size OTA partitions |
| Stage-6 Configuration | Firmware version | 1.0 |

The firmware is now close to 1 MB, which is the limit in the default partition table. The new one has two slots of 1700 KB each.

**<ins>Steps to build and flash</ins>**

1. Open a terminal in which ESP-IDF v6.1.1 is activated.
2. Go to the code of this stage using `git checkout stage-6`.
3. Copy the three AWS files to `components/cloud/certs/` with the names `root_ca.pem`, `client.crt` and `client.key`.
4. Set the chip and open the settings:

```
idf.py set-target esp32
idf.py menuconfig
```

5. In "Stage-6 Configuration", enter the Wi-Fi name, password, AWS domain name and thing name. Also change the settings given above and in stages 3 and 5.
6. Connect the board, and run this command. The port can be different on another laptop.

```
idf.py -p /dev/ttyUSB0 flash monitor
```

7. Note the IP address given after `sta ip:` in the log.
8. Connect the phone to the same Wi-Fi, and open `http://` followed by this IP address in its browser.

**<ins>Result</ins>**

- The web page shows the state of the LED, the firmware version and the last 10 changes:

| LED on | LED off |
|---|---|
| <img src="images/stage6_led_on_status.jpeg" width="250"> | <img src="images/stage6_led_off_status.jpeg" width="250"> |

- ON and OFF come alternately, and the gap between two changes is 0.1 s, i.e. 5 Hz. These times are from the clock of the ESP32, which is off by only around 5 ppm, as measured in [stage 4](#stage-4-measuring-the-timing-using-stm32f407).

**<ins>References</ins>**

Examples of ESP-IDF v6.1.1:

- [ws_echo_server](https://github.com/espressif/esp-idf/blob/v6.1.1/examples/protocols/http_server/ws_echo_server/main/ws_echo_server.c#L276-L325): web server and WebSocket
- [captive_portal](https://github.com/espressif/esp-idf/blob/v6.1.1/examples/protocols/http_server/captive_portal/main/main.c#L109-L118): page stored inside the firmware
- [wss_server](https://github.com/espressif/esp-idf/blob/v6.1.1/examples/protocols/https_server/wss_server/main/wss_server_example.c#L271-L305): sending to all the connected phones
- [gptimer](https://github.com/espressif/esp-idf/blob/v6.1.1/examples/peripherals/timer_group/gptimer/main/gptimer_example_main.c#L30-L32): queue in the timer interrupt

## Stage 7: OTA update from AWS

In this stage, the LED changes from 5 Hz to 1 Hz using an OTA update. The new firmware is stored in AWS S3, and the ESP32 downloads it over Wi-Fi when the Update button on the web page is pressed.

**<ins>How it works</ins>**

```mermaid
flowchart TB
    B["Update button on the web page"] -->|"ws_handler()"| T["ota_task()"]
    T -->|"sampling_pause()"| P["IMU readings are paused"]
    P --> D["Download firmware 1.1 from AWS S3,<br/>and write it in the slot which is not in use"]
    D -->|"successful"| R["Restart with firmware 1.1"]
    D -->|"failed"| F["Show the reason on the web page,<br/>and continue with firmware 1.0"]
```

| Function | What it does |
|---|---|
| `ota_start()` | Starts `ota_task()` when the Update button is pressed |
| `ota_task()` | Pauses the IMU readings, downloads the firmware and restarts. If the update fails, it starts the readings again |
| `download()` | Opens the link using [`esp_https_ota_begin()`](https://github.com/espressif/esp-idf/blob/v6.1.1/components/esp_https_ota/include/esp_https_ota.h#L147), downloads and writes the file part by part using [`esp_https_ota_perform()`](https://github.com/espressif/esp-idf/blob/v6.1.1/components/esp_https_ota/include/esp_https_ota.h#L170), and verifies it using [`esp_https_ota_finish()`](https://github.com/espressif/esp-idf/blob/v6.1.1/components/esp_https_ota/include/esp_https_ota.h#L204) |
| `ota_status()` | Gives the result as text, which is shown on the web page |

**<ins>The two firmwares</ins>**

Both are built from the same code. Only two settings are different:

| | Firmware 1.0 | Firmware 1.1 |
|---|---|---|
| Firmware version | 1.0 | 1.1 |
| Time between two changes of the LED | 100 ms | 500 ms |
| How it reaches the ESP32 | USB cable | OTA, from AWS S3 |

One blink has two changes, i.e. ON and OFF:

$$\text{Firmware 1.0} = \frac{1}{2 \times 100\ \text{ms}} = 5\ \text{Hz}$$

$$\text{Firmware 1.1} = \frac{1}{2 \times 500\ \text{ms}} = 1\ \text{Hz}$$

**<ins>Why two slots are used</ins>**

The ESP32 runs from one slot, and the new firmware is written in the other one. So if the update fails, the old firmware is still there. The firmware is now more than 1 MB, so I selected the partition table which has two slots of 1700 KB each. This needs around 3.4 MB, so the flash size is set to 4 MB.

**<ins>Why the IMU readings are paused</ins>**

While the flash is being written, the tasks have to wait, so the readings would not be at every 2 ms. So they are paused till the update is over. The LED is toggled by an interrupt which is kept in RAM, so it does not need the flash.

**<ins>If the update fails</ins>**

| What went wrong | Message on the web page |
|---|---|
| The link is wrong or has expired, or there is no internet | Update failed: file not available |
| The connection stopped during the download | Update failed: download not completed |
| The file is damaged, or it is not a firmware for the ESP32 | Update failed: file not valid |

**<ins>Storing the firmware on AWS</ins>**

The firmware has the Wi-Fi password and the private key inside it, so the S3 bucket is private. The ESP32 downloads it using a [presigned URL](https://docs.aws.amazon.com/AmazonS3/latest/userguide/ShareObjectPreSignedURL.html), which is a temporary link. From the AWS console, it can be valid for at most 12 hours. After that, a new link has to be made and firmware 1.0 has to be built again with it.

**<ins>Settings</ins>**

These are in addition to the settings of stages 3, 5 and 6:

| Menu | Setting | Value |
|---|---|---|
| Serial flasher config | Flash size | 4 MB |
| Partition Table | Partition Table | Two large size OTA partitions |
| Stage-7 Configuration | Firmware version | 1.0 or 1.1 |
| Stage-7 Configuration | Time between two changes of the LED, in ms | 100 or 500 |
| Stage-7 Configuration | Download link of firmware 1.1 | Presigned URL |

**<ins>Steps to build and update</ins>**

1. Open a terminal in which ESP-IDF v6.1.1 is activated.
2. Go to the code of this stage using `git checkout stage-7`.
3. Copy the three AWS files to `components/cloud/certs/` with the names `root_ca.pem`, `client.crt` and `client.key`.
4. Set the chip and open the settings:

```
idf.py set-target esp32
idf.py menuconfig
```

5. In "Stage-7 Configuration", enter the Wi-Fi name, password, AWS domain name and thing name. Also change the settings given above and in stages 3, 5 and 6.
6. For firmware 1.1, set the version to 1.1 and the time to 500 ms, and build it:

```
idf.py build
cp build/imu_logger.bin ~/firmware_v1.1.bin
```

7. In AWS S3, create a bucket with "Block all public access" on, and upload `firmware_v1.1.bin` to it.
8. Select the file, and make its link using "Share with a presigned URL".
9. For firmware 1.0, open the settings again. Set the version to 1.0 and the time to 100 ms, and paste the link.
10. Connect the board, and run this command. The port can be different on another laptop.

```
idf.py -p /dev/ttyUSB0 flash monitor
```

11. Open the web page on the phone, and press "Update to 1.1".
12. After the ESP32 restarts, refresh the page.

**<ins>Result</ins>**

After the update, the web page shows firmware 1.1, and the gap between two changes of the LED is 0.5 s in place of 0.1 s:

| Before the update | After the update |
|---|---|
| <img src="images/stage7_v1.0.jpeg" width="250"> | <img src="images/stage7_v1.1.jpeg" width="250"> |

**<ins>References</ins>**

- [advanced_https_ota](https://github.com/espressif/esp-idf/blob/v6.1.1/examples/system/ota/advanced_https_ota/main/advanced_https_ota_example.c#L291-L343), example of ESP-IDF v6.1.1
- [Sharing objects with presigned URLs](https://docs.aws.amazon.com/AmazonS3/latest/userguide/ShareObjectPreSignedURL.html), AWS

## Post submission: Stage 7 again

The code which I submitted is in the `main` branch, and I have not changed it. The changes given here were made after the submission, while doing the tests of stage 8. They are only in the `after-submission` branch.

**<ins>What I found, and what I changed</ins>**

| What I found | Reason | What I did |
|---|---|---|
| When the update failed, the reason was seen in the log but not on the web page. The Update button was also not greyed out in firmware 1.1 | The two lines for this in `page.html` were in `onclose` in place of `onmessage`, so they were not running when a message came | Moved both of them to `onmessage` |
| In my submitted build, three settings were not as given in stages 3 and 5: FreeRTOS functions in IRAM, tick rate and send buffer | `sdkconfig` is not in git, so I did not notice it | Corrected the first two. Kept the send buffer at 5760 bytes, since 17280 used up the memory when the page was open on two phones. Added `sdkconfig.defaults`, so that the settings are also in git |
| Some lines in the other documents did not match the code: the chip of the IMU, the delay to AWS, the OTA link and the details on the web page | I wrote them while planning, and did not update them later | Corrected them |
| The two images in the result of stage 7 were missing | I had not added them before submitting | Added them |

So the submitted firmware updates the LED from 5 Hz to 1 Hz correctly, but it does not show the reason of a failed update on the page.

**<ins>Update to firmware 1.1</ins>**

| Before | During the update | Update is over | After the restart |
|---|---|---|---|
| <img src="images/stage8_t9_before.jpeg" width="180"> | <img src="images/stage8_t9_updating.jpeg" width="180"> | <img src="images/stage8_t9_update_done.jpeg" width="180"> | <img src="images/stage8_t9_after.jpeg" width="180"> |

- During the update, the gaps are still 0.1 s, so the LED does not stop.
- After the update, the gaps are 0.5 s, and the button is greyed out.

**<ins>Update with a wrong link</ins>**

I renamed the file on S3, so that the link does not work:

![Log of the failed update](images/stage8_t13_wrong_link_log.png)

The log and the web page show the reason, i.e. `Update failed: file not available`. The ESP32 continues with firmware 1.0, and starts sending the readings again. `lost` is still 0.

## Stage 8: Testing everything together

In this stage, all the parts run together, and the tests given in the Test Report are done. The code is in the `after-submission` branch.

**<ins>Settings and scripts</ins>**

- `sdkconfig.defaults` has all the settings given in the earlier stages. So only the Wi-Fi name, password, AWS domain name and download link have to be entered in menuconfig. For firmware 1.1, the version and the LED time also have to be changed, as given in stage 7.
- `tools/check_data.py` runs on my laptop. It receives the readings from AWS and saves them in a CSV file. It also receives the LED changes from the ESP32, in the same way as the web page. For this, the laptop has to be on the same Wi-Fi as the ESP32.
- `tools/analyse_data.py` checks this file. It gives the missing serial numbers, the gaps and the time taken by the readings, and makes a graph.
- Both need the Python packages `paho-mqtt`, `websockets` and `matplotlib`. The three AWS files should be in `tools/certs/`, with the same names as in the code of the ESP32. This folder is not in git.
- For the tests, I allowed one more client named `laptop-checker` in the policy on AWS, so that the laptop can also receive the readings.

These are the commands for a run of 10 minutes:

```
python tools/check_data.py <AWS domain name> 600 <IP address of the ESP32>
python tools/analyse_data.py readings.csv
```

**<ins>T1: Self check of the STM32F407</ins>**

[Done in stage 4](#stage-4-measuring-the-timing-using-stm32f407). All the 300,015 gaps were exactly 168,000 ticks, i.e. 2 ms ([image](images/stage4_self_check.jpeg)).

**<ins>T2: Checking the clock of the STM32F407</ins>**

[Done in stage 4](#stage-4-measuring-the-timing-using-stm32f407). It is fast by around 54 ppm, and this is removed from the results.

**<ins>T3: IMU kept flat</ins>**

I kept the IMU flat on the table for 20 seconds, without moving it. This is the average of 10,050 readings:

| | X | Y | Z | Expected |
|---|---|---|---|---|
| Accelerometer | 1,797 LSB = 0.11 g | -147 LSB = -0.01 g | 18,299 LSB = 1.12 g | 0, 0 and 1 g |
| Gyroscope | -113 LSB = -0.9 °/s | 416 LSB = 3.2 °/s | -174 LSB = -1.3 °/s | 0 on all three |

- Z has the same bias of around 0.1 g which I found in [stage 5](#stage-5-reading-the-imu).
- X is 0.11 g in place of 0. It can be a bias, or the board was tilted by around 6 degrees. I have not checked which one it is.
- The gyroscope can show up to ±5 °/s even when it is not moving ([product specification](https://product.tdk.com/system/files/dam/doc/product/sensor/mortion-inertial/imu/data_sheet/mpu-6500-datasheet2.pdf), section 3.1, Table 1, p. 9), so these values are normal.

**<ins>T4, T5 and T6: Timing measured using the STM32F407</ins>**

The IMU, LED, AWS and web page were all running, and the web page was open on the phone. The connections are the same as in [stage 4](#stage-4-measuring-the-timing-using-stm32f407). This is the result of 10 minutes:

![Result of 10 minutes on the STM32F407](images/stage8_t4_t5_t6_result.png)

The values are in ticks of TIM5. The 600 pulses of the DS3231 took 50,402,728,812 ticks, so 1 ms is 84,004.55 ticks. For example, the largest gap between two readings is:

$$\frac{169{,}263\ \text{ticks}}{84{,}004.55\ \text{ticks/ms}} = 2.015\ \text{ms}$$

| Test | What is measured | Smallest | Largest | Average | Limit |
|---|---|---|---|---|---|
| T4 | Time of one IMU reading | 0.602 ms | 0.660 ms | | Less than 1 ms |
| T5 | Gap between two readings | 1.985 ms | 2.015 ms | 2.00001 ms | 1.9 to 2.1 ms |
| T6 | Gap between two LED changes | 99.9997 ms | 100.0014 ms | 100.0005 ms | 99.9 to 100.1 ms |

| Test | | Expected | Result | Limit |
|---|---|---|---|---|
| T5 | Number of readings | 300,000 | 299,998 | 299,970 to 300,030 |

- All the results are within the limits.
- Both the averages are slow by around 5 ppm, the same as in stage 4. This is 1.5 readings in 300,000, so the count of 299,998 is as expected.
- **T4:** I added channel 1 of TIM5 in the code of the STM32F407. It saves the time when the sample pin goes low, so `high_min` and `high_max` show how long the pin stays high.
- The calculated time was 0.39 ms, and it is actually up to 0.66 ms. The calculation has only the bits on the I2C wires. The sample pin is high till `imu_read()` is over, so the measured time also has the time taken by the I2C library and the driver.

**<ins>T7: Data received on AWS</ins>**

I ran `check_data.py` for 10 minutes on the same firmware, in a separate run:

![Graph of 10 minutes](images/stage8_t7_graph.png)

| | Result |
|---|---|
| Readings received | 300,000 |
| Serial numbers missing | 0 |
| Gap between two readings, as per their timestamps | 1.986 to 2.014 ms |
| Readings received within 1 second | 299,415, i.e. 99.8% |
| Readings which took more than 1 second | 585, i.e. 0.2% |
| Slowest reading | 30.2 s |

- The gaps are almost the same as those measured by the STM32F407 in T5, so the timestamps of the ESP32 are correct.
- **The limit of 1 second is not met for 585 readings.** None of them is missing, but they came late. In the CSV file, all of them are in 14 messages out of 6,000:

| Messages | Slowest reading in them | Most probable reason |
|---|---|---|
| 1 | 30.2 s | AWS sent this message again to my laptop |
| 9, one after another | 1.1 to 1.9 s | The network was slow for around 2 s, since all of them came together |
| 4, at different times | 1.03 to 1.05 s | The network was slow for a short time |

- The messages just before and after the one of 30.2 s came in around 0.2 s, so the network was working at that time. With QoS 1, a message is sent again if there is no reply from the receiver ([MQTT, AWS IoT Core](https://docs.aws.amazon.com/iot/latest/developerguide/mqtt.html), section "MQTT Quality of Service (QoS) options"). The ESP32 does this after around 1 s ([`mqtt_client.h`, line 353](https://github.com/espressif/esp-mqtt/blob/v1.2.0/include/mqtt_client.h#L353)), and not after 30 s. So it should be AWS which sent it again. I have not confirmed this.
- The time given here is till my laptop, and not only till AWS. So this test does not show how many readings were late in reaching AWS.

**<ins>T8: LED changes on the web page</ins>**

The web page shows only the last 10 changes, so I counted them in the 10 minutes of T7 using `check_data.py`. It uses the same WebSocket connection as the web page.

| | Expected | Result |
|---|---|---|
| Changes in 600 seconds | 6,000 | 6,001 |
| Gap between two changes, as per the time sent by the ESP32 | 100 ms | 99.997 to 100.003 ms |

- The largest gap is 100.003 ms. If a change was missed, there would be a gap of 200 ms, so no change was missed.
- There is 1 extra change since the script starts receiving the LED changes slightly before it starts counting the time.

**<ins>T9: OTA update to 1 Hz</ins>**

[Done in stage 7](#stage-7-ota-update-from-aws), before the submission. I repeated it after correcting the web page ([Post submission](#post-submission-stage-7-again)). Both the times, the web page showed firmware 1.1 after the update, and the gap between two changes of the LED was 0.5 s in place of 0.1 s. The LED did not stop during the update.

Images of the phone: [before](images/stage8_t9_before.jpeg), [during the update](images/stage8_t9_updating.jpeg), [update is over](images/stage8_t9_update_done.jpeg), [after the restart](images/stage8_t9_after.jpeg).

Then I measured firmware 1.1 using the STM32F407, for around 2 minutes:

![Result of 1 Hz on the STM32F407](images/stage8_t9_1hz_stm32.png)

| | Expected | Smallest | Largest | Average | Limit |
|---|---|---|---|---|---|
| Gap between two LED changes | 500 ms | 500.002 ms | 500.003 ms | 500.003 ms | 499.5 to 500.5 ms |
| Gap between two readings | 2 ms | 1.986 ms | 2.014 ms | | 1.9 to 2.1 ms |

**<ins>T10: Wi-Fi switched off</ins>**

I switched off the Wi-Fi of the ESP32 for some time, and switched it on again. This was done 4 times: 2 times for the gaps, and 2 times for the missing readings.

*Gaps, using the STM32F407.* All the times in this table are in ms:

| | Gap between readings | Longest time of one reading | Gap between LED changes |
|---|---|---|---|
| Run 1, Wi-Fi off for 15 s ([image](images/stage8_t10_run1.png)) | **1.591 to 2.409** | 0.958 | 99.9997 to 100.0014 |
| Run 2, before switching it off ([image](images/stage8_t10_run2_wifi_on.png)) | 1.989 to 2.010 | 0.650 | 100.0001 to 100.0009 |
| Run 2, after it was off for 10 s ([image](images/stage8_t10_run2_wifi_off.png)) | 1.924 to 2.075 | 0.683 | 99.9998 to 100.0013 |
| Run 2, after it was connected again ([image](images/stage8_t10_run2_connected.png)) | 1.924 to 2.075 | **1.228** | 99.9998 to 100.0013 |
| Limit | 1.9 to 2.1 | 1 | 99.9 to 100.1 |

*Missing readings, using `check_data.py`.* My laptop was on another Wi-Fi, so it was connected to AWS all the time. Run 3 was done with a smaller version of this script:

| | Run 3 | Run 4 |
|---|---|---|
| Serial numbers missing on AWS | 6,998 | 7,997 |
| `removed` | 6,995 | 7,997 |
| `lost` | 3 | 0 |

This is the graph of run 4:

![Readings on AWS when the Wi-Fi was off](images/stage8_t10_wifi_off.png)

- **Every missing reading is counted,** either in `removed` or in `lost`.
- **The readings continued when the Wi-Fi was off.** In run 4, the serial number increased by 7,998 between the last reading before the missing ones and the first one after them. At 2 ms each, this is 15.996 s, and their timestamps also differ by exactly 15.996 s.
- **The LED was not affected.**
- **The limit of the gap is not always met.** In run 1, at least one reading was around 0.4 ms late. In run 3, 3 readings were skipped, so the delay was more than 2 ms. In runs 2 and 4, the gaps were within the limit, but one reading of run 2 took more than 1 ms.

*Why this may happen.* By default, the Wi-Fi driver saves its settings in the flash ([Wi-Fi NVS Flash, ESP-IDF](https://github.com/espressif/esp-idf/blob/v6.1.1/docs/en/api-guides/wifi-driver/overview.rst?plain=1#L1290-L1295)), so it may be writing to the flash when the connection changes. While the flash is being written, the tasks on both the cores stop, and only the interrupts which are kept in RAM continue ([Concurrency Constraints for Flash, ESP-IDF](https://docs.espressif.com/projects/esp-idf/en/v6.1/esp32/api-reference/peripherals/spi_flash/spi_flash_concurrency.html), section Cache Disabled). The readings are taken by a task, and the LED is toggled by an interrupt which is kept in RAM. So this would delay a reading but not the LED, which matches the result. I have not confirmed it. To check it, the Wi-Fi settings can be kept only in RAM using `esp_wifi_set_storage(WIFI_STORAGE_RAM)`, and this test can be repeated.

**<ins>T11: IMU removed while running</ins>**

I pulled out the SDA wire while the readings were being sent. The ESP32 did not restart, but it could take only 3 or 4 readings in one second:

![Log without the SDA wire](images/stage8_t11_log_before_change.png)

*Why this happens.* One failed call of `imu_read()` takes around 0.28 s, as per this log and the code of the libraries:

1. SDA is not connected, so the transfer cannot be completed. The I2C hardware gives an interrupt, and ESP-IDF marks it as a timeout ([`i2c_master.c`, lines 801 to 803](https://github.com/espressif/esp-idf/blob/v6.1.1/components/esp_driver_i2c/i2c_master.c#L801-L803)).
2. ESP-IDF resets the I2C hardware ([lines 549 to 555](https://github.com/espressif/esp-idf/blob/v6.1.1/components/esp_driver_i2c/i2c_master.c#L549-L555)) and returns an error ([line 726](https://github.com/espressif/esp-idf/blob/v6.1.1/components/esp_driver_i2c/i2c_master.c#L726)). In the log, this takes around 24 ms.
3. The I2C library does not return this error immediately. It tries 4 times ([`i2cdev.c`, lines 60 and 61](https://github.com/esp-idf-lib/i2cdev/blob/v2.3.0/i2cdev.c#L60-L61)), and waits for 20, 40 and 80 ms in between ([lines 712 to 716](https://github.com/esp-idf-lib/i2cdev/blob/v2.3.0/i2cdev.c#L712-L716)).

The readings which are due in this 0.28 s are not taken, i.e. 0.28 s / 2 ms = 140 readings.

*What I changed.* After a failed call, `imu_read()` does not try the IMU for the next 500 readings, i.e. 1 second. There is no value for these readings, so each of them is sent as `---` on time ([seen on AWS](images/stage8_t11_aws_after_change.png)). Then the IMU is tried again.

*Result.* I recorded 1 minute with each version, and removed the wire for some time in between:

| Before the change | After the change |
|---|---|
| <img src="images/stage8_t11_before.png" width="420"> | <img src="images/stage8_t11_after.png" width="420"> |

| While the wire was out | Before the change | After the change |
|---|---|---|
| Time | 34.0 s | 23.5 s |
| Readings lost | 16,907, i.e. 497 per second | 3,254, i.e. 138 per second |
| `---` received | 114, i.e. 3 per second | 8,517, i.e. 362 per second |
| Slowest reading to reach the laptop | 14.6 s | 1.5 s |
| Gap between two changes of the LED | 0.1 s | 0.1 s |

- **Upper graph, after the change:** one failed call takes away around 140 readings, so a second with a full failed call shows 500 - 140 = 360. The first failed call took 1.2 s, so the graph falls more there. One try can wait for up to 1 s ([`i2cdev.c`, line 659](https://github.com/esp-idf-lib/i2cdev/blob/v2.3.0/i2cdev.c#L659)), so most probably one of the 4 tries waited for this long. The last fall, at around 45 s, came just after the wire was connected again.
- **Lower graph, after the change:** after a failed call, the next reading is taken immediately, and the one after it comes at its usual time. So the gap between these two is less than 2 ms. The dot of 2.6 ms is from when the wire was connected again.
- When the wire is connected again, the values come back by themselves, without a restart.
- Some readings are still lost during a failed call. To avoid this, a failed call has to be over within 2 ms, i.e. without the 4 tries of the library. I have not done this.

**<ins>T12: Starting without the IMU</ins>**

The ESP32 tries 5 times, prints `IMU not found`, and the program stops. So no data is sent to AWS:

![Log without the IMU](images/stage8_t12_no_imu.png)

**<ins>T13: OTA update fails</ins>**

I tried it with two links which do not work, once each:

| Link | How | Reply from AWS |
|---|---|---|
| Expired | The link was more than 12 hours old | 403 |
| File is not there | I changed the name of the file on S3, to simulate a wrong link ([log](images/stage8_t13_wrong_link_log.png)) | 404 |

Both the times, the ESP32 continued with firmware 1.0 and started sending the readings again. With the expired link, the reason was not shown on the web page. After [correcting it](#post-submission-stage-7-again), the web page also shows `Update failed: file not available`.
