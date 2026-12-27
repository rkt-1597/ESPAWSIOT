# IMU data logger using ESP32

An ESP32 reads a 6-axis IMU (MPU6500) at 500 Hz and sends the data to AWS in real time over MQTT. An LED blinks at 5 Hz, and its state is shown on a web page which can be opened on a phone. The blinking is then changed to 1 Hz through an OTA update hosted on AWS.

The timing is measured from outside by a separate STM32F407 board. The clock of the STM32F407 is checked using a DS3231, which has an accuracy of ±2 ppm.

The code which I submitted is in the `main` branch. The tests and corrections after that are in the `after-submission` branch.

## Result

This is the timing measured from outside by the STM32F407, with the IMU, LED, AWS and web page all running:

| | Required gap | Smallest | Largest |
|---|---|---|---|
| IMU readings (500 Hz) | 2 ms | 1.985 ms | 2.015 ms |
| LED in firmware 1.0 (5 Hz) | 100 ms | 99.9997 ms | 100.0014 ms |
| LED in firmware 1.1 (1 Hz) | 500 ms | 500.002 ms | 500.003 ms |

The first two are from a run of 10 minutes, and the last one is from a run of 2 minutes. All the tests are in the [Test Report](docs/7_Test_Report.md). Two of them, T7 and T10, are only partly passed.

## Hardware used

- ESP32 DevKit V1 board
- MPU6500 module. It was sold as an MPU6050 (GY-521), which is explained in stage 5
- STM32F407VET6 development board
- DS3231 RTC module
- LED with a 330 ohm resistor

## Documents

The documents are numbered in the order of reading.

1. [PRS](docs/1_PRS.md): what the project has to do
2. [SRS](docs/2_SRS.md): what the software has to do, with the limits and the reason for each limit
3. [HRS](docs/3_HRS.md): what the hardware should have
4. [System Architecture](docs/4_System_Architecture.md): components selected, choice of bus, precision of operation, design and pin connections
5. [Project Stages](docs/5_Project_Stages.md): the order in which the project is built
6. [Traceability](docs/6_Traceability.md): which code and test belong to which requirement
7. [Test Report](docs/7_Test_Report.md): how each requirement is tested

I wrote the requirements first and decided a test for each of them, and then started the coding. This is similar to the V-model explained in [Prof. Philip Koopman's lecture on software process](https://users.ece.cmu.edu/~koopman/lectures/ece642/03_SoftwareProcess.pdf) (slides 6 to 8).
