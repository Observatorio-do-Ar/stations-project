idf_component_register(SRCS "test_app_main.c" "json_serializer_test.c"
                       INCLUDE_DIRS "."
                       REQUIRES json_serializer esp_timer)

# JS11 conta as alocações feitas pela libc durante a serialização.
target_link_libraries(${COMPONENT_LIB} INTERFACE
    "-Wl,--wrap=malloc"
    "-Wl,--wrap=calloc"
    "-Wl,--wrap=realloc")