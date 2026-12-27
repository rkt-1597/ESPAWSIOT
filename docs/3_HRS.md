# Hardware Requirements Specification (HRS)

This document gives what the hardware should have, so that the project can work as required.

| Number | The hardware shall | Reason |
|---|---|---|
| HRS-1 | have a 6-axis IMU (3-axis accelerometer and 3-axis gyroscope) which gives at least 500 new readings per second | Data has to be logged at 500 Hz |
| HRS-2 | transfer one reading from the IMU in less than 1 ms | The next reading is due after 2 ms (= 1/500 Hz). So at least half of the time stays free |
| HRS-3 | have Wi-Fi | For AWS, for the web page on the phone and for the OTA update |
| HRS-4 | have at least two hardware timers | One decides when to read the IMU, and the other decides when to toggle the LED |
| HRS-5 | have at least 4 MB of flash | To store two copies of the firmware |
| HRS-6 | have at least 70 KB of free RAM for the queue | To store 5 seconds of readings |
| HRS-7 | have two output pins: one for the LED, and one which goes high at every IMU reading | To measure the timing from outside |
| HRS-8 | include a second board to measure the timing | The ESP32 cannot find an error in its own clock |
| HRS-9 | include a reference clock with an accuracy of ±2 ppm | To check the clock of the second board |
| HRS-10 | use 3.3 V signals and a common ground on all the boards | To connect the boards directly |
| HRS-11 | have a 3.3 V supply on the ESP32 board which can give at least 0.5 A | Wi-Fi needs much more current than the rest of the work |

## Explanation

### HRS-5: 4 MB of flash

During OTA, the new firmware is saved in the flash while the old one is still running. So the flash needs space for two copies. The flash is divided into parts using a partition table, and ESP-IDF v6.1.1 has five ready tables for two OTA copies [[1]](#ref-1). This is how I selected one:

| Partition table | What it has | Selected or not |
|---|---|---|
| `partitions_two_ota.csv` | One factory copy and two OTA copies, 1 MB each | No. Wi-Fi, MQTT, web server and OTA together are expected to need around 1 MB, so there would be no space left |
| `partitions_two_ota_coredump.csv` | Same as above, with 64 KB more for saving the details of a crash | No, for the same reason |
| `partitions_two_ota_encr_nvs.csv` | Same as the first one, with space for a key to encrypt the saved settings | No, for the same reason |
| `partitions_two_ota_tee.csv` | Two OTA copies with a separate secure firmware (TEE) | No. This is only for some newer chips like ESP32-C6, and not for ESP32 |
| `partitions_two_ota_large.csv` | Two OTA copies of 1700 KB each, without a factory copy | **Yes** |

The factory copy is not needed, since one of the two OTA copies is always a working one. Two copies need 2 x 1700 = 3400 KB, so a flash of 4 MB (4096 KB) is enough.

### HRS-6: 70 KB of RAM

One reading takes 28 bytes in the queue:

| Part of the reading | Bytes | From where |
|---|---|---|
| 7 values of 2 bytes each (accelerometer X, Y, Z, temperature, gyroscope X, Y, Z) | 14 | MPU6500 register map [[2]](#ref-2) |
| Timestamp | 8 | Added by my software |
| Serial number | 4 | Added by my software |
| Status (whether the IMU replied or not) | 2 | Added by my software |
| Total | 28 | |

500 readings per second x 5 seconds x 28 bytes = 70,000 bytes, i.e. around 70 KB.

### HRS-7: Two output pins

- **LED pin:** It turns the LED ON and OFF.
- **Sample pin:** It goes high when the ESP32 starts reading the IMU, and goes low when the reading is over. An IMU reading cannot be seen from outside, so this pin makes it visible.

Both these pins are also connected to the second board, which measures the time between the changes.

### HRS-8: Second board

I already had an STM32F407VET6 board. It is suitable for this because:

- It has its own crystal, so its clock is separate from the ESP32.
- Its timers have the input capture feature. When a pin changes, the hardware itself saves the count of the timer [[3]](#ref-3). So there is no software delay in the measurement.
- One of its timers counts at 84 MHz, so one count is 11.9 ns [[4]](#ref-4).
- It works on 3.3 V, same as the ESP32.

### HRS-9: Reference clock

The STM32F407 board also has a crystal, but its accuracy is not known. I already had a DS3231 module, which has an accuracy of ±2 ppm from 0 °C to 40 °C and can give one pulse every second [[5]](#ref-5). So it is used to check the clock of the STM32F407.

### HRS-11: Supply of the ESP32 board

The datasheet asks for a supply of at least 0.5 A for this module [[6]](#ref-6). My first ESP32 board could blink an LED, but it restarted every time Wi-Fi started, even with a 5 V 2 A adapter. So I changed to another ESP32 board, which works with Wi-Fi.

## References

The section or page used is given with each reference.

The STM32F407, MPU6500 and DS3231 are on ready boards here, while these datasheets are of the chips. I have used the datasheets only for the things which are inside the chip, like the timers, registers and accuracy. These are the same on every board. The crystal of the STM32F407 is outside the chip, so its accuracy is not taken from the datasheet. The crystal of the DS3231 is inside the chip itself, so its accuracy is valid on any board.

1. <a id="ref-1"></a>[Partition tables, ESP-IDF v6.1.1](https://github.com/espressif/esp-idf/tree/v6.1.1/components/partition_table): files with names starting with `partitions_two_ota`
2. <a id="ref-2"></a>[MPU6500 register map, Rev 2.1, InvenSense](https://catalog.tinytronics.nl/product_files/001439_MPU-6500-Register-Map2%20%281%29.pdf): section 4.22, p. 31 (accelerometer), section 4.23, p. 33 (temperature), section 4.24, p. 33 (gyroscope)
3. <a id="ref-3"></a>[STM32F407 reference manual (RM0090), Rev 23, STMicroelectronics](https://www.st.com/resource/en/reference_manual/rm0090-stm32f405415-stm32f407417-stm32f427437-and-stm32f429439-advanced-armbased-32bit-mcus-stmicroelectronics.pdf): section 18.3.5, p. 604 (input capture)
4. <a id="ref-4"></a>[STM32F407 datasheet, Rev 12, STMicroelectronics](https://www.st.com/resource/en/datasheet/stm32f407vg.pdf): Table 4, p. 33 (timers)
5. <a id="ref-5"></a>[DS3231 datasheet, Rev 10, Analog Devices](https://www.analog.com/media/en/technical-documentation/data-sheets/ds3231.pdf): p. 1 and p. 3 (accuracy), p. 9 (SQW pin)
6. <a id="ref-6"></a>[ESP32-WROOM-32 datasheet v3.8, Espressif](https://documentation.espressif.com/esp32-wroom-32_datasheet_en.html): section 5.2, Table 13, p. 26 (minimum current of the supply)
