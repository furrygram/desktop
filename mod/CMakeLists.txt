# Build hooks and tests for custom modules kept outside Telegram/SourceFiles.

cmake_minimum_required(VERSION 3.25...3.31)

if (CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(tdesktop_mod LANGUAGES CXX)
endif()

add_library(mod_accounts STATIC
    accounts/mod_accounts.cpp
    accounts/mod_accounts.h
)
add_library(tdesktop::mod_accounts ALIAS mod_accounts)
target_compile_features(mod_accounts PUBLIC cxx_std_20)
target_include_directories(mod_accounts PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/..)

add_library(mod_lastseen_logic STATIC
    lastseen/mod_lastseen_logic.cpp
    lastseen/mod_lastseen_logic.h
)
target_compile_features(mod_lastseen_logic PUBLIC cxx_std_20)
target_include_directories(mod_lastseen_logic PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/..)

add_library(mod_phone_spoiler_logic STATIC
    streamermode/phonespoiler/mod_phone_spoiler_logic.cpp
    streamermode/phonespoiler/mod_phone_spoiler_logic.h
)
target_compile_features(mod_phone_spoiler_logic PUBLIC cxx_std_20)
target_include_directories(mod_phone_spoiler_logic PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/..)

add_library(mod_username_spoiler_logic STATIC
    streamermode/usernamespoiler/mod_username_spoiler_logic.cpp
    streamermode/usernamespoiler/mod_username_spoiler_logic.h
)
target_compile_features(mod_username_spoiler_logic PUBLIC cxx_std_20)
target_include_directories(mod_username_spoiler_logic PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/..)

add_library(mod_ttlmedia_logic STATIC
    ttlmedia/mod_ttlmedia_logic.cpp
    ttlmedia/mod_ttlmedia_logic.h
)
target_compile_features(mod_ttlmedia_logic PUBLIC cxx_std_20)
target_include_directories(mod_ttlmedia_logic PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/..)

add_library(mod_button_copy_logic STATIC
    buttoncopy/mod_button_copy_logic.cpp
    buttoncopy/mod_button_copy_logic.h
)
target_compile_features(mod_button_copy_logic PUBLIC cxx_std_20)
target_include_directories(mod_button_copy_logic PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/..)

add_library(mod_profile_id_logic STATIC
    profileid/mod_profile_id_logic.cpp
    profileid/mod_profile_id_logic.h
)
target_compile_features(mod_profile_id_logic PUBLIC cxx_std_20)
target_include_directories(mod_profile_id_logic PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/..)

add_library(mod_message_details_logic STATIC
    messagedetails/mod_message_details_logic.cpp
    messagedetails/mod_message_details_logic.h
)
target_compile_features(mod_message_details_logic PUBLIC cxx_std_20)
target_include_directories(mod_message_details_logic PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/..)

add_library(mod_idlookup_logic STATIC
    idlookup/mod_idlookup_logic.cpp
    idlookup/mod_idlookup_logic.h
)
target_compile_features(mod_idlookup_logic PUBLIC cxx_std_20)
target_include_directories(mod_idlookup_logic PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/..)

add_library(mod_pack_owner_logic STATIC
    packowner/mod_pack_owner_logic.cpp
    packowner/mod_pack_owner_logic.h
)
target_compile_features(mod_pack_owner_logic PUBLIC cxx_std_20)
target_include_directories(mod_pack_owner_logic PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/..)

if (TARGET td_iv)
    target_include_directories(td_iv PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/..)
endif()

if (TARGET Telegram)
    target_link_libraries(Telegram PRIVATE tdesktop::mod_accounts mod_lastseen_logic mod_phone_spoiler_logic mod_username_spoiler_logic mod_ttlmedia_logic mod_button_copy_logic mod_profile_id_logic mod_message_details_logic mod_idlookup_logic mod_pack_owner_logic)
    if (WIN32)
        target_link_libraries(Telegram PRIVATE Dnsapi)
    endif()
    target_sources(Telegram PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/ads/mod_ads.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/ads/mod_ads.h
        ${CMAKE_CURRENT_SOURCE_DIR}/buttoncopy/mod_button_copy.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/buttoncopy/mod_button_copy.h
        ${CMAKE_CURRENT_SOURCE_DIR}/idlookup/mod_idlookup.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/idlookup/mod_idlookup.h
        ${CMAKE_CURRENT_SOURCE_DIR}/idlookup/mod_idlookup_logic.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/idlookup/mod_idlookup_logic.h
        ${CMAKE_CURRENT_SOURCE_DIR}/lastseen/mod_lastseen.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/lastseen/mod_lastseen.h
        ${CMAKE_CURRENT_SOURCE_DIR}/localization/mod_localization.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/localization/mod_localization.h
        ${CMAKE_CURRENT_SOURCE_DIR}/localization/mod_localization_strings.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/streamermode/mod_streamermode.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/streamermode/mod_streamermode.h
        ${CMAKE_CURRENT_SOURCE_DIR}/streamermode/phonespoiler/mod_phone_spoiler.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/streamermode/phonespoiler/mod_phone_spoiler.h
        ${CMAKE_CURRENT_SOURCE_DIR}/streamermode/phonespoiler/mod_phone_spoiler_logic.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/streamermode/phonespoiler/mod_phone_spoiler_logic.h
        ${CMAKE_CURRENT_SOURCE_DIR}/messagedetails/mod_message_details.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/messagedetails/mod_message_details.h
        ${CMAKE_CURRENT_SOURCE_DIR}/packowner/mod_pack_owner.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/packowner/mod_pack_owner.h
        ${CMAKE_CURRENT_SOURCE_DIR}/packowner/mod_pack_owner_logic.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/packowner/mod_pack_owner_logic.h
        ${CMAKE_CURRENT_SOURCE_DIR}/streamermode/phonespoiler/mod_phone_spoiler_settings.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/profileid/mod_profile_id.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/profileid/mod_profile_id.h
        ${CMAKE_CURRENT_SOURCE_DIR}/profileid/mod_profile_id_settings.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/streamermode/usernamespoiler/mod_username_spoiler.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/streamermode/usernamespoiler/mod_username_spoiler.h
        ${CMAKE_CURRENT_SOURCE_DIR}/streamermode/usernamespoiler/mod_username_spoiler_logic.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/streamermode/usernamespoiler/mod_username_spoiler_logic.h
        ${CMAKE_CURRENT_SOURCE_DIR}/streamermode/usernamespoiler/mod_username_spoiler_settings.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/ttlmedia/mod_ttlmedia.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/ttlmedia/mod_ttlmedia.h
        ${CMAKE_CURRENT_SOURCE_DIR}/ttlmedia/mod_ttlmedia_logic.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/ttlmedia/mod_ttlmedia_logic.h
        ${CMAKE_CURRENT_SOURCE_DIR}/updates/mod_updates.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/updates/mod_updates.h
        ${CMAKE_CURRENT_SOURCE_DIR}/vibegram/mod_vibegram.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/vibegram/mod_vibegram.h
        ${CMAKE_CURRENT_SOURCE_DIR}/vibegram/mod_vibegram.qrc
    )
endif()

enable_testing()

add_executable(test_mod_accounts tests/test_accounts.cpp)
target_link_libraries(test_mod_accounts PRIVATE tdesktop::mod_accounts)
set_target_properties(test_mod_accounts PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/mod
)
add_test(NAME mod_accounts COMMAND test_mod_accounts)

add_executable(test_mod_lastseen tests/test_lastseen.cpp)
target_link_libraries(test_mod_lastseen PRIVATE mod_lastseen_logic)
set_target_properties(test_mod_lastseen PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/mod
)
add_test(NAME mod_lastseen COMMAND test_mod_lastseen)

add_executable(test_mod_phonespoiler tests/test_phone_spoiler.cpp)
target_link_libraries(test_mod_phonespoiler PRIVATE mod_phone_spoiler_logic)
set_target_properties(test_mod_phonespoiler PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/mod
)
add_test(NAME mod_phonespoiler COMMAND test_mod_phonespoiler)

add_executable(test_mod_usernamespoiler tests/test_username_spoiler.cpp)
target_link_libraries(test_mod_usernamespoiler PRIVATE mod_username_spoiler_logic)
set_target_properties(test_mod_usernamespoiler PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/mod
)
add_test(NAME mod_usernamespoiler COMMAND test_mod_usernamespoiler)

add_executable(test_mod_ttlmedia tests/test_ttlmedia.cpp)
target_link_libraries(test_mod_ttlmedia PRIVATE mod_ttlmedia_logic)
set_target_properties(test_mod_ttlmedia PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/mod
)
add_test(NAME mod_ttlmedia COMMAND test_mod_ttlmedia)

add_executable(test_mod_button_copy tests/test_button_copy.cpp)
target_link_libraries(test_mod_button_copy PRIVATE mod_button_copy_logic)
set_target_properties(test_mod_button_copy PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/mod
)
add_test(NAME mod_buttoncopy COMMAND test_mod_button_copy)

add_executable(test_mod_profile_id tests/test_profile_id.cpp)
target_link_libraries(test_mod_profile_id PRIVATE mod_profile_id_logic)
set_target_properties(test_mod_profile_id PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/mod
)
add_test(NAME mod_profileid COMMAND test_mod_profile_id)

add_executable(test_mod_message_details tests/test_message_details.cpp)
target_link_libraries(test_mod_message_details PRIVATE mod_message_details_logic)
set_target_properties(test_mod_message_details PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/mod
)
add_test(NAME mod_messagedetails COMMAND test_mod_message_details)

add_executable(test_mod_idlookup tests/test_idlookup.cpp)
target_link_libraries(test_mod_idlookup PRIVATE mod_idlookup_logic)
set_target_properties(test_mod_idlookup PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/mod
)
add_test(NAME mod_idlookup COMMAND test_mod_idlookup)

add_executable(test_mod_pack_owner tests/test_pack_owner.cpp)
target_link_libraries(test_mod_pack_owner PRIVATE mod_pack_owner_logic)
set_target_properties(test_mod_pack_owner PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/mod
)
add_test(NAME mod_packowner COMMAND test_mod_pack_owner)
