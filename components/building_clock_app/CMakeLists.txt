set(builders_app_sources)
if(CONFIG_APP_MODE_BUILDERS)
    list(APPEND builders_app_sources "building_clock_app.c")
endif()

idf_component_register(
    SRCS ${builders_app_sources}
    INCLUDE_DIRS "include"
    REQUIRES building_clock esp_lcd
    PRIV_REQUIRES display board esp_timer heap freertos
)

if(CONFIG_APP_MODE_BUILDERS)
    target_compile_options(${COMPONENT_LIB} PRIVATE -fstack-usage)
endif()
