idf_component_register(SRCS "clock_sync.c"
                    INCLUDE_DIRS "include"
                    PRIV_REQUIRES
                        lwip esp_netif esp_event)
