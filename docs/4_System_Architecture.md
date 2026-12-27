# System Architecture

This document has the components I selected, the choice of bus, how the timing is kept precise, and then the design. The numbers in square brackets are references. Clicking on a number goes to its link at the end of this document, where the section or page used is also given.

## 1. Selection of components

### Microcontroller: ESP32-WROOM-32

- It has Wi-Fi, which is needed for AWS, for the web page on the phone and for the OTA update.
- It has four hardware timers [[2]](#ref-2). Two of them are used here, one for the IMU and one for the LED.
- It has two cores [[2]](#ref-2). This work can be done on a single core also, but with two cores, the network work can be kept away from the timing work.
- nRF52840 and STM32F407 were the other options I had, but they do not have Wi-Fi.
- I already had two ESP32 boards, and I have used ESP32 with FreeRTOS before.
- I started with a 38-pin board. The LED program worked on it, but it restarted every time Wi-Fi was switched on, on the laptop and also on a 5V 2A adapter. The module needs a supply which can give at least 0.5 A [[1]](#ref-1). Most probably, this board cannot supply it now, but I could not measure it, since I did not have a multimeter at that time. So I changed to an ESP32 DevKit V1 board (ESP32-32), and the same program worked on it.

### IMU: MPU6500

- It has a 3-axis accelerometer and a 3-axis gyroscope, and it can give 1000 readings per second [[4]](#ref-4). So reading it at 500 Hz is possible.
- I bought the board as an MPU6050, but the chip on it is an MPU6500. I found this from its ID in stage 5. I have used the MPU6050 before, and this was the 6-axis IMU which I could get within the given time.
- TDK does not recommend the MPU6500 for new designs now, and the MPU6050 is obsolete. In place of the MPU6050, it recommends the ICM-42670-P [[5]](#ref-5). So for a product, I would use that.

### RTOS: FreeRTOS, using ESP-IDF v6.1.1

- In ESP-IDF, Espressif supports Wi-Fi, OTA and both the cores together.
- v6.1.1 was the latest stable version when I started.
- I have used Zephyr in an earlier project, so I considered it here also. But as per Espressif's Zephyr support page, using both the cores together (SMP) does not work on it currently [[10]](#ref-10).

### Cloud: AWS IoT Core and S3

- AWS IoT Core provides an MQTT broker, so there is no server to set up or maintain. Each device connects using its own certificate [[16]](#ref-16).
- S3 stores the new firmware file for the OTA update.

### LED state on the phone: web page over Wi-Fi

- Wi-Fi is already needed for AWS, so nothing extra is added.
- I have not used Bluetooth, because the ESP32 has only one radio for both Wi-Fi and Bluetooth [[11]](#ref-11). If both are on, they have to use it by turns, and the IMU data has to wait during the turn of Bluetooth. With only Wi-Fi, this problem does not come at all.
- A web page opens in the browser of any phone, so no app has to be installed.
- The same page can have the button for the OTA update.
- The limitation is that the phone and the ESP32 have to be on the same Wi-Fi network.

### Measuring the timing: STM32F407 and DS3231

- STM32F407 has its own crystal, so its clock is independent of the ESP32. When a pin changes, its timer hardware itself saves the time (input capture) [[7]](#ref-7). So there is no software delay in the measurement.
- DS3231 is a clock module with an accuracy of ±2 ppm from 0 °C to 40 °C [[8]](#ref-8). It is used to check the crystal of the STM32F407.
- I already had both of them.

## 2. Choice of bus

The IMU is connected over I2C at 400 kHz. The requirement was to transfer one reading in less than 1 ms, 500 times a second.

### What is transferred in one reading

The IMU keeps its latest reading in 14 registers of 1 byte each, one after the other [[4]](#ref-4):

| Registers | Data | Bytes |
|---|---|---|
| 0x3B to 0x40 | Accelerometer X, Y, Z | 3 x 2 = 6 |
| 0x41 to 0x42 | Temperature | 2 |
| 0x43 to 0x48 | Gyroscope X, Y, Z | 3 x 2 = 6 |
| | Total | 14 |

All of them are read in a single transfer, which is called a burst read. I have used it for two reasons:

- The address has to be sent only once, so it takes less time.
- All the values belong to the same instant. If the registers are read one by one, a new reading can come in between [[4]](#ref-4).

The temperature comes in between the other two, so logging it does not take any extra time.

### Time taken by one reading

On I2C, every byte takes 9 clock pulses: 8 for the data and 1 for the acknowledgement [[9]](#ref-9).

| Part of the transfer | Bits |
|---|---|
| Address of the IMU (to write) | 9 |
| Register number (0x3B) | 9 |
| Address of the IMU again (to read) | 9 |
| 14 bytes of data | 14 x 9 = 126 |
| Start, repeated start and stop | around 3 |
| Total | around 156 |

At 400 kHz, one bit takes 1 / 400,000 second = 2.5 µs. So one reading takes 156 x 2.5 µs = 390 µs, i.e. around 0.39 ms. This is around 20% of the 2 ms (= 1/500 Hz) available.

This is a calculated value, so the actual time is also measured. The ESP32 keeps the sample pin high during the whole transfer, and the STM32F407 measures how long the pin stays high. In stage 8, it was up to 0.66 ms (T4), i.e. around 33% of the 2 ms. It is more than the calculated value, since it also has the time taken by the I2C library and the driver.

### Why I2C and not SPI

For this project, I2C is the better option for these reasons:

1. **It is fast enough.** SPI would finish the same transfer sooner, but the next reading is due only after 2 ms. So the extra speed has no use here.
2. **It needs only two wires.** SPI needs four, and one of them is CS (chip select). When there is only one sensor, CS is not needed for selecting the sensor. But it still cannot be removed, since the sensor uses it to know where a transfer starts and ends [[3]](#ref-3). I2C does this on the same two wires, using the start and stop conditions [[9]](#ref-9).
3. **It tells when something is wrong.** The IMU has to acknowledge its address and the register number in every transfer. So if a wire comes out, the ESP32 comes to know, and marks that reading as missed. SPI has no acknowledgement, so it can keep reading wrong values without any error.

The MPU6500 also supports SPI [[3]](#ref-3), but my board does not have the CS pin. So only I2C can be used on this board.

| | I2C | SPI |
|---|---|---|
| Wires | 2 for all the sensors | 4, and 1 more for every additional sensor |
| Speed | 400 kHz | Much higher. For example, up to 20 MHz for the readings of the MPU6500 [[3]](#ref-3) |
| Acknowledgement | After every byte | None |
| Better when | There are only a few sensors, and the rate is up to around 1 kHz | The rate is several kHz, or many sensors have to be read together |

For example, one reading actually takes at least 0.6 ms (T4). So four such IMUs at 500 Hz would need 4 x 0.6 = 2.4 ms on I2C, but only 2 ms is available. In that case, I would use SPI.

## 3. Precision of operation

Precise timing means two things here:

- The rate should be correct in the long run, i.e. 500 readings every second even after many minutes.
- Every single gap should be correct, i.e. 2 ms between any two readings and 100 ms between any two LED toggles.

These are the things which can disturb the timing, and what I have done for each of them:

| What can disturb the timing | Its effect | What I have done |
|---|---|---|
| Software delay in a loop, like vTaskDelay() | The time taken by the work gets added to every delay, so the rate keeps falling behind | Used hardware timers. They start the next interval by themselves, without waiting for the software [[12]](#ref-12) |
| Clock of the IMU | It can be off by around 1% [[3]](#ref-3), i.e. 495 to 505 Hz instead of 500 Hz | The ESP32 decides when to take a reading, and not the IMU |
| Crystal of the ESP32 | ±10 ppm [[1]](#ref-1), i.e. ±0.001 ms in 100 ms | It cannot be removed, so it is measured using the DS3231 |
| Wi-Fi and AWS work | It can take the CPU at any time | It runs on core 0, and the timing work runs on core 1 |
| Wi-Fi going off and on | In stage 8 (T10), a reading was 0.4 ms late in one run, and 3 readings were skipped in another | This is not solved yet. The most probable reason is given in T10 |
| Slow network | Sending can take up to a few seconds | The sampling task only puts the reading in a queue, and never waits for the network |
| Both the timers firing together | One has to wait for the other | The LED timer is kept 1 ms ahead of the sampling timer. This is explained in section 5.3 |
| Writing to the flash during OTA | All the tasks stop while the flash is being written [[13]](#ref-13) | The LED is toggled by an interrupt which is kept in RAM, so it keeps blinking. The IMU readings are paused till the update is over |

What remains is the small delay between the timer firing and the reading actually starting. In the 10 minute test of stage 8 (T5), the gaps were off by up to 0.015 ms because of this. The timestamp is noted just before the IMU is read. So if a reading starts 5 µs late, its timestamp is also 5 µs more, and this delay can be seen in the data. The STM32F407 also measures the same moment from outside.

## 4. High level design

```mermaid
flowchart TB
    IMU["MPU6500"] -->|"I2C"| S
    subgraph ESP32
        subgraph C1["Core 1: timing"]
            S["Sampling task,<br/>every 2 ms"]
            L["LED interrupt,<br/>every 100 ms"]
        end
        S --> Q1["Reading queue"]
        L --> Q2["LED queue"]
        subgraph C0["Core 0: network"]
            M["Sending task"]
            W["Web page"]
            O["OTA task"]
        end
        Q1 --> M
        Q2 --> W
        W -->|"Update<br/>button"| O
        O -->|"writes"| F["Flash,<br/>2 firmware slots"]
    end
    L --> LED["LED"]
    M -->|"MQTT"| AWS["AWS IoT Core"]
    W -->|"LED state"| P["Phone"]
    O <-->|"download"| S3["AWS S3"]
```

- Core 1 is used only for the timing work, i.e. reading the IMU and toggling the LED.
- Core 0 is used for the network work, i.e. sending the data to AWS, the web page and the OTA update. ESP-IDF runs its Wi-Fi task on core 0 by default [[14]](#ref-14).
- There are two queues between the cores, one for the IMU readings and one for the LED states. If the network is slow, they wait in the queue and the timing work is not affected.
- The flash has two slots for the firmware. The ESP32 runs from one slot, and the OTA task writes the new firmware in the other.

## 5. Detailed design

### 5.1 Reading the IMU

1. At startup, the ESP32 checks that the IMU is connected, and sets its low pass filter. If it is not found, an error is printed and no data is sent.
2. A hardware timer gives an interrupt every 2 ms (= 1/500 Hz). The interrupt only wakes up the sampling task. The IMU is not read inside the interrupt, since a reading takes around 0.6 ms and an interrupt should be over quickly.
3. The sampling task makes the sample pin high, notes the timestamp and reads the 14 bytes. Then it makes the pin low again.
4. It puts the reading in the queue, along with its timestamp and serial number. This starts only when AWS is connected for the first time, since the queue can hold only 5 seconds of readings. If the network goes down later, the readings continue.
5. If the IMU does not reply, the entry is still added with its serial number and timestamp, and it is marked as missed. It is sent as `---` in place of the values, so that a missed reading can be identified. The next 500 readings (1 second) are also marked as missed without trying the IMU, and then it is tried again. This was added in stage 8, since one failed reading takes around 0.3 seconds. No other reading can be taken during this time, so these are counted in `lost`.
6. The queue can hold 5 seconds of readings. If it is full, the oldest reading is removed and counted, and the new reading is added. In real time data, the latest readings are more useful than the old ones. The missing serial numbers show which readings were removed.

I am using a ready library of the MPU6050 for setting up the IMU [[15]](#ref-15), so I do not have to write its driver from the beginning. It works for the MPU6500 also, except the filter of the accelerometer, which I set in my code.

**Low pass filter:** Taking 500 readings per second is like taking 500 photos per second. To catch one complete vibration, at least 2 photos are needed. So the fastest vibration which can be caught is 500 / 2 = 250 per second, i.e. 250 Hz. If something vibrates faster than this, the readings show a slower movement which was never there. This is called aliasing.

So the vibrations above 250 Hz have to be reduced before the reading is taken. The MPU6500 has low pass filters inside it for this, one for the accelerometer and one for the gyroscope. Both have a few fixed settings [[4]](#ref-4):

| Accelerometer | Gyroscope | Selected or not |
|---|---|---|
| 460 Hz | 250 Hz | No, it is not below 250 Hz |
| 184 Hz | 184 Hz | **Yes**, it is the highest one below 250 Hz |
| 92 Hz and lower | 92 Hz and lower | No, it would also reduce more of the actual movement |

This filter delays the accelerometer data by 5.8 ms and the gyroscope data by 2.9 ms [[4]](#ref-4).

**Timestamp and serial number:** The timestamp is the time since startup in microseconds. A 32-bit number would overflow in around 71 minutes, so a 64-bit number is used. The serial number increases only by 1 every 2 ms, so a 32-bit number is enough for around 99 days.

### 5.2 LED

1. A second hardware timer gives an interrupt at the interval defined in the firmware, i.e. 100 ms in v1.0 (5 Hz) and 500 ms in v1.1 (1 Hz).
2. The interrupt toggles the LED, notes the time, and puts the new state and the time in the LED queue. The LED is toggled in the interrupt itself and not in a task, so it does not have to wait for any task.
3. The code of this interrupt is kept in RAM, so the LED keeps blinking even when the flash is being written during OTA.

### 5.3 Avoiding a clash between the two timers

The LED interval (100 ms) is a multiple of the sampling interval (2 ms). So if both the timers start from 0, both the interrupts will come at the same instant after every 50 readings. They are on the same core, which can run only one of them at a time. So one of them will be late by a few microseconds.

To avoid this, the LED timer starts counting from 1 ms instead of 0 [[12]](#ref-12). So it is always 1 ms ahead of the sampling timer:

| | Starts from | Interrupts come at |
|---|---|---|
| Sampling timer | 0 ms | 2, 4, 6 ... 98, 100, 102 ms |
| LED timer | 1 ms | 99, 199, 299 ms |

The sampling interrupts always come at an even number and the LED interrupts at an odd number, so they never come together. For example, one IMU reading is taken at 98 ms and it is over by around 98.7 ms. The LED toggles at 99 ms, and the next reading is taken at 100 ms. So nothing has to wait, and the gap between two LED toggles is still 100 ms. In v1.1, the LED toggles at 499, 999, 1499 ms, which are also odd numbers.

Both the timers run from the same crystal, so we can consider that this gap of 1 ms does not change, even after many hours.

### 5.4 Sending data to AWS

1. The sending task takes 50 readings from the queue and makes one message in JSON format.
2. Each message has the firmware version, the 50 readings, and the number of readings which were removed or lost. Every reading has its own serial number and timestamp.
3. The message is sent to AWS IoT Core over MQTT, with QoS 1.

**Why 50 readings in one message:** AWS IoT Core has a limit of 100 messages per second on one connection [[17]](#ref-17). This limit is on the number of messages, and not on the number of readings. One message can have many readings in it. There are 500 readings every second, so:

| Readings in one message | Messages per second | Within the limit of 100? |
|---|---|---|
| 1 | 500 / 1 = 500 | No, it is 5 times the limit |
| 5 | 500 / 5 = 100 | It is exactly at the limit, so nothing extra can be sent |
| 50 | 500 / 50 = 10 | Yes, it is only 10% of the limit |

So with 50, there is enough margin. This margin is needed after a network problem, since the readings waiting in the queue have to be sent along with the new ones. I have not kept more than 50 because then the readings have to wait longer. With 50, the first reading waits for the other 49, i.e. 49 x 2 ms = 98 ms.

**QoS:** It means Quality of Service. It decides how MQTT handles a message which may get lost on the way:

| QoS | What it does |
|---|---|
| 0 | Sends the message once. If it is lost, nobody knows |
| 1 | Sends the message again until AWS replies that it has received it. So it may reach twice |
| 2 | Delivers the message exactly once. AWS IoT Core does not support this [[18]](#ref-18) |

I selected QoS 1 so that a message is not lost without knowing. If a message reaches twice, it can be identified from the serial numbers.

**JSON:** I have used it since the values can be seen directly on the AWS console. A binary format would be smaller, so it would be better for a battery operated device.

### 5.5 Web page on the phone

The ESP32 runs a small web server. Its page has:

- the state of the LED, and the time since startup
- the last 10 changes, with the time of each
- the firmware version
- the Update button for OTA, and its result

The time is shown in seconds, with 4 digits after the decimal point. In v1.0, it should increase by 0.1 s at every change, and in v1.1 by 0.5 s. If a change is missed, it can also be seen from this. This time is from the clock of the ESP32, which is off by only around 5 ppm, as measured in stage 4.

The page keeps a connection open with the ESP32 (WebSocket) [[19]](#ref-19). So the new state is sent to the phone as soon as the LED changes, and the page does not have to be refreshed.

### 5.6 OTA update

1. The `.bin` file of the new firmware is uploaded to a private S3 bucket from the AWS console.
2. I create a temporary download link for this file [[21]](#ref-21), and set it in menuconfig while building firmware 1.0.
3. I press the Update button on the web page.
4. The IMU readings are paused, i.e. core 1 stops reading the IMU and nothing new is added to the queue. The readings which are already in the queue are sent to AWS.
5. The OTA task downloads the file over HTTPS [[20]](#ref-20), and writes it in the flash slot which is not in use. The LED continues to blink during this.
6. After the complete file is received and verified, the ESP32 restarts with the new firmware. The IMU readings start again, the LED toggles every 500 ms (1 Hz), and the web page shows version 1.1.

**Why the IMU readings are paused:** While the flash is being written, all the tasks on both the cores stop [[13]](#ref-13). So the readings would come late, and not at every 2 ms. It is better to have no readings for this time than readings with wrong timing. Also, the queue is in RAM, so any new readings in it would be lost when the ESP32 restarts.

**If the update fails:** The new firmware is written in a separate slot, so the old firmware is still there. The ESP32 continues with it, the IMU readings start again, and the web page shows the reason:

| What went wrong | Message on the web page |
|---|---|
| The download link is wrong or has expired | Update failed: file not available |
| The internet stopped during the download | Update failed: download not completed |
| The file is damaged, or it is not a firmware for the ESP32 | Update failed: file not valid |

After this, the update can be tried again.

I selected the web page for showing this and not AWS. If the internet stops, a message cannot reach AWS. But the phone and the ESP32 are on the same Wi-Fi network, so the web page can still show it. The Update button is also on the same page.

There is no option on the web page to upload a firmware file directly to the ESP32, for two reasons. The assignment asks for the update to be hosted on AWS. Also, anyone on the same Wi-Fi network could then put their own firmware on the device.

### 5.7 Measuring the timing from outside

```mermaid
flowchart LR
    subgraph ESP32
        S["Sample pin"]
        L["LED pin"]
    end
    subgraph STM32["STM32F407"]
        IC["Timer hardware<br/>saves the time of every change"] --> R["Count, minimum gap,<br/>maximum gap, average gap"]
    end
    S --> IC
    L --> IC
    D["DS3231<br/>1 pulse every second"] --> IC
    R -->|"ST-Link"| PC["Laptop"]
```

Both the boards note the time, but for different purposes:

| Board | What it notes | Where it goes |
|---|---|---|
| ESP32 | Timestamp of every IMU reading and every LED change | To AWS and the web page. This is the actual data of the device |
| STM32F407 | Gaps between the changes on the two pins | To my laptop, through the ST-Link. This is only the proof |

The STM32F407 is used like a measuring instrument, and it is not a part of the device. It does not send its time to the ESP32. The ESP32 should keep the correct time by itself. If it takes the time from the STM32F407, its own clock will not be tested.

**How the gaps are measured:**

1. When the sample pin or the LED pin changes, the timer hardware of the STM32F407 saves its count at that instant [[7]](#ref-7). The timer counts at 84 MHz, so one count is 11.9 ns [[6]](#ref-6).
2. The difference between two saved counts is the gap.
3. The time for which the sample pin stays high is also measured [[7]](#ref-7). This is the time taken by one IMU reading.
4. At the end, the STM32F407 gives the number of readings, and the minimum, maximum and average gap.

**How the DS3231 is used:** The STM32F407 also has a crystal, which can also be wrong by some amount. The DS3231 gives one pulse every second [[8]](#ref-8), and this pulse is given to the same timer. So between two pulses, the STM32F407 should count 84,000,000. If it counts 84,000,840, for example, its clock is fast by 10 ppm. This error is then removed from all the results. The 10 minutes of the test are also measured using these pulses, i.e. the test ends after 600 pulses.

### 5.8 Task priorities

| Task | Core | Priority |
|---|---|---|
| Sampling | 1 | Highest |
| Sending to AWS | 0 | Medium |
| Web page | 0 | Medium |
| OTA | 0 | Lowest |

The sampling task has the highest priority, and it is the only one of my tasks on core 1. The TCP/IP task of ESP-IDF can run on any core by default. So it is fixed to core 0, which Espressif also suggests [[14]](#ref-14). The LED is not in this table since it is toggled in an interrupt, which runs before any task.

### 5.9 Code structure

```
├── main/              (starts all the parts)
├── components/
│   ├── cloud/         (Wi-Fi and MQTT)
│   ├── led/           (LED timer and LED queue)
│   ├── sampling/      (2 ms timer, sampling task and reading queue)
│   ├── imu/           (setting up and reading the IMU)
│   ├── web_page/      (web server and the page)
│   └── ota/           (firmware update)
├── stm32_checker/     (separate project for the STM32F407)
├── tools/             (laptop scripts which save the data from AWS, check it and make graphs)
└── docs/
```

## References

The section or page used is given with each reference.

The STM32F407, MPU6500 and DS3231 are on ready boards here, while their datasheets are of the chips. I have used the datasheets only for the things which are inside the chip, like the timers, registers and accuracy. These are the same on every board. The crystal of the STM32F407 is outside the chip, so its accuracy is not taken from the datasheet but checked using the DS3231. The crystal of the DS3231 is inside the chip itself, so its accuracy is valid on any board.

The MPU6500 has two separate documents. The product specification has the electrical details, clock and interface. The register map has the registers and the filter settings.

Datasheets and manuals:

1. <a id="ref-1"></a>[ESP32-WROOM-32 datasheet v3.8, Espressif](https://documentation.espressif.com/esp32-wroom-32_datasheet_en.html): section 7, Figure 5, p. 34 (crystal), section 5.2, Table 13, p. 26 (supply current)
2. <a id="ref-2"></a>[ESP32 datasheet v5.3, Espressif](https://documentation.espressif.com/esp32_datasheet_en.pdf): section 4.1.1, p. 26 (cores), section 4.4.1, p. 31 (timers)
3. <a id="ref-3"></a>[MPU6500 product specification, Rev 1.1, TDK InvenSense](https://product.tdk.com/system/files/dam/doc/product/sensor/mortion-inertial/imu/data_sheet/mpu-6500-datasheet2.pdf): section 3.3.2, Table 4, p. 13 (accuracy of its clock), section 3.3.3, Table 5, p. 14 (speed of I2C and SPI), section 6.5, p. 34 (use of CS in SPI)
4. <a id="ref-4"></a>[MPU6500 register map, Rev 2.1, InvenSense](https://catalog.tinytronics.nl/product_files/001439_MPU-6500-Register-Map2%20%281%29.pdf): section 4.4, p. 12 (1 kHz rate), section 4.5, p. 14 and section 4.8, p. 15 (low pass filters), section 4.22, p. 31 (accelerometer), section 4.23, p. 33 (temperature), section 4.24, p. 33 (gyroscope). The use of a burst read is explained only in the [MPU6050 register map](https://cdn.sparkfun.com/datasheets/Sensors/Accelerometers/RM-MPU-6000A.pdf), section 4.18, p. 30
5. <a id="ref-5"></a>TDK product pages of the [MPU6500](https://product.tdk.com/en/search/sensor/mortion-inertial/imu/info?part_no=MPU-6500) (Product Status) and the [MPU6050](https://product.tdk.com/en/search/sensor/mortion-inertial/imu/info?part_no=MPU-6050) (Product Status, Recommended Alternate Part No.)
6. <a id="ref-6"></a>[STM32F407 datasheet, Rev 12, STMicroelectronics](https://www.st.com/resource/en/datasheet/stm32f407vg.pdf): Table 4, p. 33 (timers)
7. <a id="ref-7"></a>[STM32F407 reference manual (RM0090), Rev 23, STMicroelectronics](https://www.st.com/resource/en/reference_manual/rm0090-stm32f405415-stm32f407417-stm32f427437-and-stm32f429439-advanced-armbased-32bit-mcus-stmicroelectronics.pdf): section 18.3.5, p. 604 (input capture), section 18.3.6, p. 605 (measuring how long a pin stays high)
8. <a id="ref-8"></a>[DS3231 datasheet, Rev 10, Analog Devices](https://www.analog.com/media/en/technical-documentation/data-sheets/ds3231.pdf): p. 1 and p. 3 (accuracy), p. 13 (1 pulse every second)
9. <a id="ref-9"></a>[I2C bus specification (UM10204), Rev 7, NXP](https://www.nxp.com/docs/en/user-guide/UM10204.pdf): section 3.1.4, p. 9 (start and stop), section 3.1.5, p. 9 (byte format), section 3.1.6, p. 10 (acknowledge)

ESP-IDF, library and Espressif pages:

10. <a id="ref-10"></a>[Zephyr support status, Espressif](https://developer.espressif.com/software/zephyr-support-status/): legend of the Peripheral Support Table (SMP)
11. <a id="ref-11"></a>[RF Coexistence, ESP-IDF](https://docs.espressif.com/projects/esp-idf/en/v6.1/esp32/api-guides/coexist.html): section Overview
12. <a id="ref-12"></a>[General Purpose Timer (GPTimer), ESP-IDF](https://docs.espressif.com/projects/esp-idf/en/v6.1/api-reference/peripherals/gptimer.html): section Triggering Periodic Alarm Events (next interval starts by itself), section Setting and Getting the Count Value (starting from 1 ms)
13. <a id="ref-13"></a>[Concurrency Constraints for Flash, ESP-IDF](https://docs.espressif.com/projects/esp-idf/en/v6.1/esp32/api-reference/peripherals/spi_flash/spi_flash_concurrency.html): section Cache Disabled (Default)
14. <a id="ref-14"></a>[Speed Optimization, ESP-IDF](https://docs.espressif.com/projects/esp-idf/en/v6.1/esp32/api-guides/performance/speed.html): section Built-in Task Priorities, section Choosing Task Priorities of the Application
15. <a id="ref-15"></a>[MPU6050 library, esp-idf-lib](https://components.espressif.com/components/esp-idf-lib/mpu6050): v2.1.12

AWS pages:

16. <a id="ref-16"></a>[Device communication protocols, AWS IoT Core](https://docs.aws.amazon.com/iot/latest/developerguide/protocols.html): section Protocols, port mappings, and authentication
17. <a id="ref-17"></a>[Limits of AWS IoT Core](https://docs.aws.amazon.com/general/latest/gr/iot-core.html): section AWS IoT Core message broker and protocol limits and quotas, row Publish requests per second per connection
18. <a id="ref-18"></a>[MQTT, AWS IoT Core](https://docs.aws.amazon.com/iot/latest/developerguide/mqtt.html): section MQTT Quality of Service (QoS) options

Web page and OTA:

19. <a id="ref-19"></a>[HTTP Server, ESP-IDF](https://docs.espressif.com/projects/esp-idf/en/v6.1/api-reference/protocols/esp_http_server.html): section WebSocket Server
20. <a id="ref-20"></a>[ESP HTTPS OTA, ESP-IDF](https://docs.espressif.com/projects/esp-idf/en/v6.1/api-reference/system/esp_https_ota.html): section Overview
21. <a id="ref-21"></a>[Sharing objects with presigned URLs, Amazon S3](https://docs.aws.amazon.com/AmazonS3/latest/userguide/ShareObjectPreSignedURL.html): section Using the S3 console
