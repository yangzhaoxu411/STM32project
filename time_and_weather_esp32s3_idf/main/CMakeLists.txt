idf_component_register(
    SRCS
        "main.cpp"
        "app_state.cpp"
        "app_task.cpp"
        "audio_hal.cpp"
        "doubao_session.cpp"
        "esp_sr_frontend.cpp"
        "pcm_debug_feed.cpp"
        "storage_prefs.cpp"
        "uart_protocol.cpp"
        "voice_state.cpp"
        "voice_hub.cpp"
        "weather_service.cpp"
        "web_server.cpp"
        "wifi_manager.cpp"
    INCLUDE_DIRS "."
    REQUIRES espressif__arduino-esp32
    EMBED_FILES
        "assets/wake_ack_wozai_16k.pcm"
)
