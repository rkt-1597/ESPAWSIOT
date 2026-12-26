#pragma once

/* Downloads the new firmware from this link and restarts with it. If it fails, the old
   firmware continues. It returns immediately, since a separate task does the work. */
void ota_start(const char *url);

/* Result of the update as text, for the web page. It is empty before the first update. */
const char *ota_status(void);