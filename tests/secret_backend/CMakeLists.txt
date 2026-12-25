cmake_minimum_required(VERSION 3.21)

# Отдельная сборка тестов хранилища секретов и URL-безопасности для
# платформ, где полная сборка KYMusic требует KDE Frameworks 6.
# Используется в CI для Windows (DPAPI) и macOS (Keychain), чтобы
# платформенные ветки SecretStore хотя бы компилировались и проверялись.

project(KYMusicSecurityTests LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(CMAKE_AUTOMOC ON)

enable_testing()

find_package(Qt6 6.6 REQUIRED COMPONENTS Core Network Test)
find_package(KF6Config REQUIRED)

add_library(kymusic_secret_backend INTERFACE)

if(APPLE)
    target_link_libraries(kymusic_secret_backend INTERFACE "-framework Security")
elseif(WIN32)
    target_link_libraries(kymusic_secret_backend INTERFACE crypt32)
endif()

add_executable(
        tst_secret_store
        ../tst_secret_store.cpp
        ../../src/Core/AppConfig.cpp
        ../../src/Security/SecretStore.cpp
)

target_link_libraries(
        tst_secret_store
        PRIVATE
        Qt6::Core
        Qt6::Test
        KF6::ConfigCore
        kymusic_secret_backend
)

add_test(
        NAME secret_store
        COMMAND tst_secret_store
)

add_executable(
        tst_token_storage
        ../tst_token_storage.cpp
        ../../src/Core/AppConfig.cpp
        ../../src/Yandex/Auth/YandexTokenStorage.cpp
        ../../src/Security/SecretStore.cpp
)

target_link_libraries(
        tst_token_storage
        PRIVATE
        Qt6::Core
        Qt6::Test
        KF6::ConfigCore
        kymusic_secret_backend
)

add_test(
        NAME token_storage
        COMMAND tst_token_storage
)

add_executable(
        tst_url_security
        ../tst_url_security.cpp
        ../../src/Yandex/YandexClient.cpp
        ../../src/Yandex/AccountParser.cpp
        ../../src/Yandex/Catalog/SearchParser.cpp
        ../../src/Yandex/Parsers.cpp
        ../../src/Ynison/YnisonClient.cpp
        ../../src/Ynison/WebSocketClient.cpp
)

target_link_libraries(
        tst_url_security
        PRIVATE
        Qt6::Core
        Qt6::Network
        Qt6::Test
)

add_test(
        NAME url_security
        COMMAND tst_url_security
)
