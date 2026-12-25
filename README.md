# IMU data logger using ESP32

An ESP32 reads a 6-axis IMU (MPU6050) at 500 Hz and sends the data to AWS in real time over MQTT. An LED blinks at 5 Hz, and its state is shown on a web page which can be opened on a phone. The blinking is then changed to 1 Hz through an OTA update hosted on AWS.

The timing is measured from outside by a separate STM32F407 board. The clock of the STM32F407 is checked using a DS3231, which has an accuracy of ±2 ppm.

## Hardware used

- ESP32-WROOM-32 development board
- MPU6050 (GY-521 module)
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
