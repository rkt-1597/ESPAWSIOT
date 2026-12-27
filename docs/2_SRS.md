# Software Requirements Specification (SRS)

This document gives the requirements of the software, and the result which is acceptable for each of them. The reason for each of these results is given after the tables. The requirements are written in the EARS format [[1]](#ref-1), i.e. When / If (something happens), the software shall (do something).

One reading means 3 accelerometer values, 3 gyroscope values and the temperature, taken together.

## Software on the ESP32

| Number | Requirement | Acceptable result |
|---|---|---|
| SRS-1 | Every 2 ms (= 1/500 Hz), the software shall take one reading from the IMU. | 300,000 ± 30 readings in 10 minutes, and 2 ms ± 0.1 ms between any two readings |
| SRS-2 | The software shall add a timestamp and a serial number to every reading. | No serial number is missing in 10 minutes |
| SRS-3 | The software shall send the readings to AWS using MQTT, while the sampling continues. | Every reading reaches AWS within 1 second, when the network is working |
| SRS-4 | The software shall toggle the LED at the interval defined in the firmware which is running: 100 ms in v1.0 (5 Hz) and 500 ms in v1.1 (1 Hz). | 100 ms ± 0.1 ms in v1.0, and 500 ms ± 0.5 ms in v1.1 |
| SRS-5 | When the LED toggles, the software shall send its new state and the time of the change to the web page on the phone. | All 600 changes in 1 minute are received (v1.0) |
| SRS-6 | When the Update button on the web page is pressed, the software shall download the new firmware from AWS and restart with it. | The web page shows version 1.1, and the LED blinks at 1 Hz |
| SRS-7 | If the network goes down, the software shall continue taking readings and keep them in a queue. If the queue gets full, it shall remove the oldest reading and count it. | Readings continue every 2 ms, and the count of removed readings is equal to the serial numbers missing on AWS |
| SRS-8 | If the IMU does not reply, the software shall send `---` in place of the values of that reading. | The reading is still sent, with its serial number and timestamp |
| SRS-9 | If the IMU is not found at startup, the software shall show an error and not send any data. | Error is seen on the serial monitor, and nothing reaches AWS |
| SRS-10 | If the OTA update fails, the software shall continue with the old firmware and show the reason on the web page. | The reason is seen on the web page, the LED blinks at the same rate as before, and the IMU readings start again |

## Software on the STM32F407

The ESP32 cannot find an error in its own clock. So a separate STM32F407 board measures the timing from outside, and it has its own small software. It is used only for testing, and it is not a part of the final device.

| Number | Requirement | Acceptable result |
|---|---|---|
| SRS-11 | When the sample pin or the LED pin of the ESP32 changes, the software shall save the time of the change. | Time is saved with a resolution better than 0.01 ms |
| SRS-12 | The software shall check its own clock using the 1 second pulses of the DS3231. | The error of its clock is known, and it is removed from the results |
| SRS-13 | The software shall give the number of readings, and the minimum, maximum and average gap. | For a known 500 Hz signal, it shows 2 ms |

## How I decided the acceptable results

The assignment asks for precise timing, but it does not mention any limit. A timing requirement without a limit cannot be tested [[1]](#ref-1), so I had to decide the limits.

No clock is perfect, so even correct code will have a very small error. If the limit is too small, correct code will also fail. If the limit is too big, wrong code will also pass. So I kept each limit in between. For example, this is for the LED, which should change every 100 ms:

| | Error in 100 ms |
|---|---|
| Correct code, using a hardware timer | A few microseconds, i.e. around 0.005 ms (expected) |
| **My limit** | **0.1 ms** |
| Wrong code, using a software delay | 1 ms or more |

### SRS-1: 300,000 ± 30 readings in 10 minutes

500 readings per second x 600 seconds = 300,000 readings.

The ESP32 keeps its time using a small crystal inside the module. As per the datasheet, it can be wrong by ±10 ppm [[2]](#ref-2). ppm means parts per million. So in 300,000 readings, it can cause an error of 300,000 x 10 / 1,000,000 = 3 readings, even if the code is correct.

I have allowed 30 readings. If the error is more than this, the crystal cannot be the reason. It means that the code is losing readings.

### SRS-1: 2 ms ± 0.1 ms between two readings

Counting the readings is not enough. For example, these are the gaps between 5 readings in two cases:

| Case | Gaps | Total time |
|---|---|---|
| Correct | 2 ms, 2 ms, 2 ms, 2 ms | 8 ms |
| Wrong | 1 ms, 3 ms, 1 ms, 3 ms | 8 ms |

The number of readings and the total time are the same in both. But in the second case, the readings are not evenly spaced. So every gap is also checked, and it should be from 1.9 ms to 2.1 ms.

The limit of 0.1 ms is decided in the same way as for the LED. With a hardware timer, the error should be a few microseconds. With a software delay like vTaskDelay(), it will be 1 ms or more, since it can only wait in steps of 1 ms or more [[3]](#ref-3).

### SRS-2: No serial number missing in 10 minutes

Every reading is put in a queue, and the sending task takes it out from there. This works like a water tank. 500 readings come in and 500 go out every second, so the queue is normally almost empty.

If the network stops, nothing goes out and the queue starts filling. It takes 5 seconds to get full. When the network comes back, all the waiting readings are sent and the queue is empty again.

So the 5 seconds are not for the whole 10 minutes. They are for one stoppage at a time. A reading is removed only if the network stops for more than 5 seconds at a stretch.

### SRS-3: Within 1 second

The IMU readings are not sent one by one. 50 readings are sent together in one message, so there are 10 messages every second. I selected 50 for these reasons:

- AWS IoT Core allows 100 messages per second on one connection [[4]](#ref-4). This is the number of messages, and not the number of readings. If every reading is sent separately, there will be 500 messages per second, which is 5 times the limit. With 50 readings in one message, there are only 500 / 50 = 10.
- In a bigger group, the readings have to wait longer. With 50, the first reading waits for the other 49, i.e. 49 x 2 ms = 98 ms. This is only around 0.1 second.

After this, the message goes over Wi-Fi and the internet to AWS. This time is different for every message and it is not in my control. So I have left the remaining 0.9 second for it.

To check this, my laptop receives the messages from AWS and notes when each one comes. The clocks of the laptop and the ESP32 are different, so I have to find the difference between them first. The ESP32 sends its own time to the web page at every LED change. It comes directly over the local Wi-Fi within a few ms, so the laptop also uses this to find the difference. The result also has the time from AWS to my laptop, so the actual time to reach AWS is less than this.

### SRS-4: ± 0.1 ms in v1.0 and ± 0.5 ms in v1.1

The LED toggles twice in one blink, once to go ON and once to go OFF.

| Firmware | Time between two toggles | Allowed error | LED frequency with this error |
|---|---|---|---|
| v1.0 | 100 ms (= 1 / (2 x 5 Hz)) | ± 0.1 ms | 4.995 to 5.005 Hz |
| v1.1 | 500 ms (= 1 / (2 x 1 Hz)) | ± 0.5 ms | 0.999 to 1.001 Hz |

The allowed error is 0.1% in both cases: 0.1 ms is 0.1% of 100 ms, and 0.5 ms is 0.1% of 500 ms.

### SRS-5: 600 changes in 1 minute

At 5 Hz, the LED goes ON 5 times and OFF 5 times every second, i.e. 10 changes. So there are 10 x 60 = 600 changes in 1 minute.

### SRS-6: Version and LED rate after the update

These are the two things which are different in the new firmware. The version shows that the new firmware is running, and the LED shows that it works as required.

### SRS-7: Count of removed readings

5 seconds of readings take around 70 KB of RAM. A bigger queue would leave less RAM for Wi-Fi and MQTT. So if the network is down for longer than this, some readings have to be lost, and the software should at least tell how many.

### SRS-8: `---` for a missed reading

If nothing is sent for a missed reading, it will look like the network lost it. With `---`, it is clear that the IMU did not reply.

### SRS-9: No data without the IMU

If the software continues without the IMU, zeros or wrong values will reach AWS and will look like actual readings. So it is better to stop with an error.

### SRS-10: Old firmware after a failed update

A failed update should not stop the device. The new firmware is written in a separate slot, so the old one is still there and can continue. The reason is shown on the web page, since the Update button is also there.

### SRS-11: Resolution better than 0.01 ms

The board which measures should be at least 10 times better than the smallest limit, which is 0.1 ms. The timer of the STM32F407 counts at 84 MHz [[5]](#ref-5). So one count is 1 / 84,000,000 second = 11.9 ns, which is much smaller than 0.01 ms.

### SRS-12: Checking the clock of the STM32F407

The STM32F407 also has a crystal, which can also be wrong by some amount. The DS3231 gives one pulse every second, and it is wrong by not more than ±2 ppm, i.e. 2 microseconds in one second [[6]](#ref-6). So by comparing with it, I can find the error of the STM32F407 and remove it from the results.

### SRS-13: Known 500 Hz signal

Before using a weighing scale, we can check it by keeping a known weight of 1 kg on it. I am checking the STM32F407 in the same way. One of its own timers makes a 500 Hz signal, and this signal is given to the input which is later used for the ESP32. The correct answer is already known, i.e. 2 ms. If the STM32F407 shows 2 ms, its code is measuring correctly, and I can use it to check the ESP32.

## What is running during the tests

The IMU, LED, MQTT and web page all work together during the timing tests, since this is how the device will actually be used. If I switch off Wi-Fi and then test, there is nothing left to disturb the timing. The result would then look better than it actually is.

## References

The section, page or slide used is given with each reference.

1. <a id="ref-1"></a>[Embedded Software Requirements, lecture slides by Prof. Philip Koopman, CMU](https://users.ece.cmu.edu/~koopman/lectures/ece642/07_Requirements.pdf): slides 4 and 5 (a requirement needs a number with a tolerance), slide 10 (EARS). [Video of the lecture](https://youtu.be/P9P1iJBUDCI)
2. <a id="ref-2"></a>[ESP32-WROOM-32 datasheet v3.8, Espressif](https://documentation.espressif.com/esp32-wroom-32_datasheet_en.html): section 7, Figure 5, p. 34 (the crystal is marked as 40 MHz ±10 ppm)
3. <a id="ref-3"></a>[Configuration options, ESP-IDF](https://docs.espressif.com/projects/esp-idf/en/v6.1/esp32/api-reference/kconfig-reference.html): CONFIG_FREERTOS_HZ (maximum 1000 Hz, so one step is at least 1 ms)
4. <a id="ref-4"></a>[Limits of AWS IoT Core, AWS](https://docs.aws.amazon.com/general/latest/gr/iot-core.html): section "AWS IoT Core message broker and protocol limits and quotas", row "Publish requests per second per connection"
5. <a id="ref-5"></a>[STM32F407 datasheet, Rev 12, STMicroelectronics](https://www.st.com/resource/en/datasheet/stm32f407vg.pdf): Table 4, p. 33 (timers)
6. <a id="ref-6"></a>[DS3231 datasheet, Rev 10, Analog Devices](https://www.analog.com/media/en/technical-documentation/data-sheets/ds3231.pdf): p. 1 and p. 3 (accuracy)
