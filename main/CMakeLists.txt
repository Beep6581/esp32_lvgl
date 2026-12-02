idf_component_register(
    SRCS "src/main.c"
    REQUIRES display ui clock building_clock_app air_quality i2c_bus touch
)
