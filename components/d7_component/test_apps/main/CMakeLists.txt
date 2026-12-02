idf_component_register(SRCS "test_app_main.c" "pm_d7_test.c"
                       INCLUDE_DIRS "."
                       REQUIRES d7_component esp_driver_uart esp_timer)