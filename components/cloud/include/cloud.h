#pragma once

/* Connects to Wi-Fi, and then to AWS IoT Core. Call it once. */
void cloud_start(void);

/* Sends one text message to AWS with QoS 1. It does not wait for the network. */
void cloud_send(const char *msg);