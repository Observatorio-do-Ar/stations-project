cmake_minimum_required(VERSION 3.22)

# O componente testado fica duas pastas acima (components/json_serializer).
set(EXTRA_COMPONENT_DIRS "../")

include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(json_serializer_test_app)