# Test Report

## How the timing is checked

A clock cannot be used to check itself. So a second board, the STM32F407, watches the ESP32 from outside.

1. The ESP32 makes one pin high every time it reads the IMU. The LED is on another pin.
2. Both the pins are connected to the STM32F407. Whenever a pin changes, it notes the time.
3. The time between two changes is called a gap. The STM32F407 counts the readings, and finds the smallest and the largest gap.
4. The DS3231 is a very accurate clock which gives one pulse every second. The STM32F407 uses it to check that its own clock is correct.

If the smallest and the largest gap are both within the limit, then every gap in between is also within the limit.

## How the data on AWS is checked

A small script on my laptop receives the data from AWS and saves it in a file. Then it checks if any serial number is missing. Every message has the time of its first reading, so the script also finds how long the message took to arrive.

## Tests

### First, each part separately

| No. | What I do | What should happen | Result |
|---|---|---|---|
| T1 | Check the STM32F407 with a known signal. One of its own timers makes a 500 Hz signal, and it is connected to its own input | It shows a gap of 2 ms | |
| T2 | Connect the DS3231 to the STM32F407 | It shows how much its own clock is fast or slow, in ppm | |
| T3 | Keep the IMU flat on the table without moving it | Accelerometer shows around 1 g on Z and around 0 on X and Y. Gyroscope shows around 0 on all three | |
| T4 | Measure how long the sample pin stays high, using the STM32F407. This is the time taken by one IMU reading | Less than 1 ms (calculated value is 0.39 ms) | |

### Then, everything together

The IMU, LED, AWS and web page are all running in these tests.

| No. | What I do | What should happen | Result |
|---|---|---|---|
| T5 | Let it run for 10 minutes, and check the IMU readings on the STM32F407 | 299,970 to 300,030 readings. Every gap is from 1.9 ms to 2.1 ms | |
| T6 | Check the LED in the same 10 minutes | Every gap is from 99.9 ms to 100.1 ms | |
| T7 | Check the data received from AWS in the same 10 minutes | No serial number is missing, and every reading is received within 1 second | |
| T8 | Keep the web page open on the phone for 1 minute | 600 LED changes are received | |
| T9 | Press the Update button on the web page | LED keeps blinking during the update. Then the web page shows version 1.1, and every gap of the LED is from 499.5 ms to 500.5 ms | |
| T10 | Switch off the Wi-Fi for a few seconds | Every gap between readings is still from 1.9 ms to 2.1 ms. The count of removed readings is equal to the missing serial numbers | |
| T11 | Remove the SDA wire of the IMU for a few seconds | `---` is seen in place of the values | |
| T12 | Start the ESP32 without the IMU | Error is shown on the serial monitor, and no data is sent | |
| T13 | Send a wrong download link to the ESP32, and press the Update button | The web page shows the reason. The LED blinks at the same rate as before, and the IMU readings start again | |
