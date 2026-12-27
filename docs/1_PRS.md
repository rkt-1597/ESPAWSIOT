# Product Requirements Specification (PRS)

In this project, an ESP32 reads data from a motion sensor (IMU) and sends it to AWS. It also blinks an LED, and the blinking rate is changed later by an over-the-air (OTA) update. The requirements are as follows:

| Number | Requirement |
|---|---|
| PR-1 | Log data from a 6-axis IMU at precisely 500 Hz, along with a timestamp |
| PR-2 | Send this data to AWS in real time using MQTT |
| PR-3 | Blink an LED at precisely 5 Hz |
| PR-4 | Show the state of the LED on a mobile phone, over Bluetooth or Wi-Fi |
| PR-5 | Change the LED blinking to 1 Hz using an OTA update hosted on AWS |
| PR-6 | Give proof that the timing is as per the specification |

## My choices

Some things were left open in the assignment. This is what I selected for them:

| What was open | My choice | Reason |
|---|---|---|
| 6-axis IMU | MPU6500, on a board which was sold as an MPU6050 | It can give 1000 readings per second, so 500 Hz is possible. I have used the MPU6050 before, and I could get this board within the given time |
| Bluetooth or Wi-Fi | Wi-Fi, with a web page opened on the phone | Wi-Fi is already needed for AWS. No app has to be installed on the phone, and the same page can be used for the OTA update |
| AWS instance | AWS IoT Core | It already provides an MQTT broker, so there is no need to set up a separate server on EC2 |
| Allowed error in the timing | Given in the SRS, with the reason for each | No clock is perfectly accurate, so a limit is needed to say whether a test has passed |

## Assumptions

- The phone and the ESP32 are on the same Wi-Fi network.

## Out of scope

Due to limited time, I have not included a mobile app, a dashboard for the IMU data and battery operation.
