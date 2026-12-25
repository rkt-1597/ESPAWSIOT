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
2. Go to the code of this stage using `git checkout stage-1`.
3. Connect the board and run these commands. The port can be different on another laptop.

```
idf.py set-target esp32
idf.py -p /dev/ttyUSB0 flash monitor
```

Result: The LED changes every 1 second, and its state is printed on the serial monitor. `Ctrl + ]` closes the monitor.

This code uses vTaskDelay(), so its timing is not precise. It is replaced by a hardware timer in stage 3.