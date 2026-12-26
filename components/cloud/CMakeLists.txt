idf_component_register(SRCS "cloud.c"
                    INCLUDE_DIRS "include"
                    PRIV_REQUIRES mqtt nvs_flash esp_netif esp_wifi esp_event sampling
                    EMBED_TXTFILES "certs/root_ca.pem" "certs/client.crt" "certs/client.key")