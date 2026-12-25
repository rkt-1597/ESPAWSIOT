# Project Stages

The project is built in stages. Each stage adds only one new part to the previous stage. I start the next stage only after the check of the current stage is passed. So if something stops working, the reason has to be in the part which was added last.

| Stage | What is added | How I check it | Status |
|---|---|---|---|
| 1 | LED blinks using a simple program | LED is blinking, and the log is seen on the laptop | Pending |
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
