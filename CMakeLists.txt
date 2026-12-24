
cmake_minimum_required(VERSION 3.20)

project(FluxProxy VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Boost REQUIRED)
find_package(yaml-cpp CONFIG REQUIRED)
find_package(Threads REQUIRED)

file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/config")
configure_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/config/proxy.yaml"
    "${CMAKE_CURRENT_BINARY_DIR}/config/proxy.yaml"
    COPYONLY
)

add_executable(fluxproxy
    src/main.cpp
    src/loader/yaml_config_loader.cpp
    src/networking/http_client.cpp
    src/networking/forwarder.cpp
    src/networking/tcp_server.cpp
    src/proxy_runtime/proxy_runtime.cpp
    src/worker_pool/workers_pool.cpp
)

target_include_directories(fluxproxy PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/src"
)

target_link_libraries(fluxproxy PRIVATE
    Boost::headers
    Threads::Threads
    mswsock
    ws2_32
    yaml-cpp::yaml-cpp
)