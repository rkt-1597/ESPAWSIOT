idf_component_register(SRCS "web_page.c"
                    INCLUDE_DIRS "include"
                    PRIV_REQUIRES esp_http_server led ota
                    EMBED_TXTFILES "page.html")