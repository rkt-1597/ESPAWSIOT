# Traceability

This table connects each requirement to its design, code and test. So it can be checked that nothing is left out and nothing extra is added [[1]](#ref-1). The IDs of all the documents are used together only here.

The rows are in the order of the project stages. The Stage column shows the stage in which that requirement is completed. The Design column gives the section number in System Architecture.

| Stage | Requirement | PRS | SRS | HRS | Design | Code | Test | Result |
|---|---|---|---|---|---|---|---|---|
| 2 | Data to AWS | PR-2 | SRS-3 | HRS-3 | 5.4 | `cloud`, `tools` | T7 | Partly passed, since 0.2% of the readings came after more than 1 second |
| 3 | LED at 5 Hz | PR-3 | SRS-4 | HRS-4 | 3, 5.2, 5.3 | `led` | T6 | Passed |
| 3 | Timestamp and serial number | PR-1 | SRS-2 | HRS-6 | 5.1 | `sampling` | T7 | Passed |
| 3 | Network goes down | PR-1, 2 | SRS-7 | HRS-6 | 5.1 | `sampling`, `cloud` | T10 | Partly passed, since some readings were late or skipped when the Wi-Fi was switched off and on |
| 4 | Proof of timing | PR-6 | SRS-11, 12, 13 | HRS-7, 8, 9 | 5.7 | `stm32_checker` | T1, T2, T5, T6, T9 | Passed |
| 5 | IMU reading at 500 Hz | PR-1 | SRS-1 | HRS-1, 2, 4 | 2, 3, 5.1, 5.3 | `imu`, `sampling` | T3, T4, T5 | Passed |
| 5 | IMU does not reply | PR-1 | SRS-8 | HRS-1 | 5.1 | `imu`, `sampling` | T11 | Passed. But some readings are lost, since one failed reading takes around 0.3 seconds |
| 5 | IMU not found at startup | PR-1 | SRS-9 | HRS-1 | 5.1 | `imu` | T12 | Passed |
| 6 | LED state on the phone | PR-4 | SRS-5 | HRS-3 | 5.5 | `web_page` | T8 | Passed |
| 7 | OTA update to 1 Hz | PR-5 | SRS-4, 6 | HRS-3, 5 | 5.6 | `ota` | T9 | Passed |
| 7 | OTA update fails | PR-5 | SRS-10 | HRS-3, 5 | 5.6 | `ota`, `web_page` | T13 | Passed |

- Stage 1 is only for checking the board and the tools, and stage 8 is for doing all the tests together. So they do not have their own rows.
- HRS-10 (3.3 V signals and common ground) and HRS-11 (supply of the ESP32 board) are common for the whole setup, so they do not have a separate test.

## How I use this table

- Every requirement should have a design, code and a test. If something is missing in a row, that work is still left.
- `main` only starts the other parts. If any other code is not in this table, no requirement needs it, so I will remove it.
- I write the ID in the commit message also, for example `SRS-4: Toggle LED using hardware timer`.

## Reference

1. <a id="ref-1"></a>[Traceability, lecture slides by Prof. Philip Koopman, CMU](https://users.ece.cmu.edu/~koopman/lectures/ece642/14_Traceability.pdf): slide 2 (nothing left out, nothing extra), slide 4 (requirement to design, code and test), slide 7 (an ID for everything). [Video of the lecture](https://youtu.be/ElEfzVY_XbQ)
