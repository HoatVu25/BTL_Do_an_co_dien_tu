idf_component_register(
    SRCS "smart_key.c" "storage.c" "web_server.c" "cloud_firebase.c"
    INCLUDE_DIRS "."
    REQUIRES lcd1602 keypad4x4 rc522 as608 dfplayer
             nvs_flash esp_wifi esp_event esp_netif esp_http_server esp_http_client
             esp_timer json lwip mbedtls
    EMBED_TXTFILES "../../../web/index.html" "../../../web/style.css"
                   "../../../web/app.js" "../../../web/firebase-config.js"
)
