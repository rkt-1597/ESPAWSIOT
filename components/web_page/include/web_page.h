#pragma once

/* Starts the web server, and the task which sends the LED state to the phone.
   Call it after cloud_start(), since it needs the network. */
void web_page_start(void);