# Build hooks and tests for custom modules kept outside Telegram/SourceFiles.

cmake_minimum_required(VERSION 3.25...3.31)

if (CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(tdesktop_mod LANGUAGES C CXX)
endif()

set(MOD_SQLITE_DIR "" CACHE PATH "Directory containing the SQLite amalgamation")
if (NOT MOD_SQLITE_DIR)
    foreach(_candidate
        "${CMAKE_CURRENT_SOURCE_DIR}/../../Libraries/win64/tde2e/sqlite/sqlite"
        "${CMAKE_CURRENT_SOURCE_DIR}/../../Libraries/tde2e/sqlite/sqlite"
        "${CMAKE_CURRENT_SOURCE_DIR}/../../deps/Libraries/win64/tde2e/sqlite/sqlite"
    )
        if (EXISTS "${_candidate}/sqlite3.c")
            set(MOD_SQLITE_DIR "${_candidate}")
            break()
        endif()
    endforeach()
endif()
if (NOT EXISTS "${MOD_SQLITE_DIR}/sqlite3.c")
    message(FATAL_ERROR "SQLite amalgamation not found; pass -DMOD_SQLITE_DIR=<dir>")
endif()

add_library(mod_sqlite STATIC "${CMAKE_CURRENT_SOURCE_DIR}/storage/sqlite_build.c")
target_include_directories(mod_sqlite PUBLIC "${MOD_SQLITE_DIR}")
target_compile_definitions(mod_sqlite PRIVATE
    SQLITE_THREADSAFE=1
    SQLITE_OMIT_LOAD_EXTENSION=1
    SQLITE_DEFAULT_FOREIGN_KEYS=1
    SQLITE_DQS=0
    SQLITE_HAS_CODEC=1
)
get_filename_component(_mod_libs_dir "${CMAKE_CURRENT_SOURCE_DIR}/../../Libraries" ABSOLUTE)
if (EXISTS "${_mod_libs_dir}/win64/openssl3/include")
    target_include_directories(mod_sqlite PRIVATE "${_mod_libs_dir}/win64/openssl3/include")
endif()
if (EXISTS "${_mod_libs_dir}/win64/zlib")
    target_include_directories(mod_sqlite PRIVATE "${_mod_libs_dir}/win64/zlib")
endif()
if (TARGET desktop-app::external_openssl)
    target_link_libraries(mod_sqlite PRIVATE
        desktop-app::external_openssl
        desktop-app::external_zlib
    )
else()
    target_link_libraries(mod_sqlite PRIVATE
        "${_mod_libs_dir}/win64/openssl3/out/libcrypto.lib"
        "${_mod_libs_dir}/win64/zlib/Release/zlibstatic.lib"
    )
endif()
if (WIN32)
    target_link_libraries(mod_sqlite PRIVATE ws2_32 mswsock Crypt32)
endif()
if (MSVC)
    target_compile_options(mod_sqlite PRIVATE /w)
endif()

function(mod_add_logic_library target)
    add_library(${target} STATIC ${ARGN})
    target_compile_features(${target} PUBLIC cxx_std_20)
    target_include_directories(${target} PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/..)
endfunction()

function(mod_add_test module source library)
    set(target test_mod_${module})
    add_executable(${target} ${source})
    target_link_libraries(${target} PRIVATE ${library})
    set_target_properties(${target} PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/mod
    )
    add_test(NAME mod_${module} COMMAND ${target})
endfunction()

mod_add_logic_library(mod_main_menu_drag_logic
    mainmenu/mod_main_menu_drag.cpp
    mainmenu/mod_main_menu_drag.h
)

mod_add_logic_library(mod_stable_chats_logic
    stablechats/mod_stable_chats_logic.cpp
    stablechats/mod_stable_chats_logic.h
)

mod_add_logic_library(mod_link_cleaner_logic
    linkcleaner/mod_link_cleaner_logic.cpp
    linkcleaner/mod_link_cleaner_logic.h
)

mod_add_logic_library(mod_accounts
    accounts/mod_accounts.cpp
    accounts/mod_accounts.h
)
add_library(tdesktop::mod_accounts ALIAS mod_accounts)

mod_add_logic_library(mod_lastseen_logic
    lastseen/mod_lastseen_logic.cpp
    lastseen/mod_lastseen_logic.h
)

mod_add_logic_library(mod_phone_spoiler_logic
    streamermode/phonespoiler/mod_phone_spoiler_logic.cpp
    streamermode/phonespoiler/mod_phone_spoiler_logic.h
)

mod_add_logic_library(mod_username_spoiler_logic
    streamermode/usernamespoiler/mod_username_spoiler_logic.cpp
    streamermode/usernamespoiler/mod_username_spoiler_logic.h
)

mod_add_logic_library(mod_ttlmedia_logic
    ttlmedia/mod_ttlmedia_logic.cpp
    ttlmedia/mod_ttlmedia_logic.h
)

mod_add_logic_library(mod_button_copy_logic
    buttoncopy/mod_button_copy_logic.cpp
    buttoncopy/mod_button_copy_logic.h
)

mod_add_logic_library(mod_profile_id_logic
    profileid/mod_profile_id_logic.cpp
    profileid/mod_profile_id_logic.h
)

mod_add_logic_library(mod_message_details_logic
    messagedetails/mod_message_details_logic.cpp
    messagedetails/mod_message_details_logic.h
)

mod_add_logic_library(mod_idlookup_logic
    idlookup/mod_idlookup_logic.cpp
    idlookup/mod_idlookup_logic.h
)

mod_add_logic_library(mod_user_lookup_logic
    userlookup/mod_user_lookup_logic.cpp
    userlookup/mod_user_lookup_logic.h
)

mod_add_logic_library(mod_pack_owner_logic
    packowner/mod_pack_owner_logic.cpp
    packowner/mod_pack_owner_logic.h
)

mod_add_logic_library(mod_auth_logic
    auth/mod_auth_logic.cpp
    auth/mod_auth_logic.h
)

mod_add_logic_library(mod_storage
    storage/mod_storage.cpp
    storage/mod_storage.h
)
target_link_libraries(mod_storage PUBLIC mod_sqlite)

mod_add_logic_library(mod_msg_history_logic
    msghistory/mod_msg_history_logic.cpp
    msghistory/mod_msg_history_logic.h
)

mod_add_logic_library(mod_msg_history_storage
    msghistory/mod_msg_history_storage.cpp
    msghistory/mod_msg_history_storage.h
)
target_link_libraries(mod_msg_history_storage PUBLIC mod_msg_history_logic mod_storage)
mod_add_logic_library(mod_history_cleanup_logic
    msghistorycleanup/mod_history_cleanup_logic.cpp
    msghistorycleanup/mod_history_cleanup_logic.h
)
target_link_libraries(mod_history_cleanup_logic PUBLIC mod_msg_history_logic)

mod_add_logic_library(mod_deleted_saver_logic
    deletedsaver/mod_deleted_saver_logic.cpp
    deletedsaver/mod_deleted_saver_logic.h
)
target_link_libraries(mod_deleted_saver_logic PUBLIC mod_msg_history_logic)

if (TARGET td_iv)
    target_include_directories(td_iv PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/..)
endif()

if (TARGET Telegram)
    target_link_libraries(Telegram PRIVATE
        tdesktop::mod_accounts
        mod_link_cleaner_logic
        mod_stable_chats_logic
        mod_main_menu_drag_logic
        mod_lastseen_logic
        mod_phone_spoiler_logic
        mod_username_spoiler_logic
        mod_ttlmedia_logic
        mod_button_copy_logic
        mod_profile_id_logic
        mod_message_details_logic
        mod_idlookup_logic
        mod_user_lookup_logic
        mod_pack_owner_logic
        mod_auth_logic
        mod_storage
        mod_msg_history_logic
        mod_msg_history_storage
        mod_history_cleanup_logic
        mod_deleted_saver_logic
    )
    if (WIN32)
        target_link_libraries(Telegram PRIVATE Dnsapi Crypt32)
    endif()
    target_sources(Telegram PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/storage/mod_storage_qt.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/storage/mod_storage_qt.h
        ${CMAKE_CURRENT_SOURCE_DIR}/auth/mod_auth.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/auth/mod_auth.h
        ${CMAKE_CURRENT_SOURCE_DIR}/auth/mod_auth_logic.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/auth/mod_auth_logic.h
        ${CMAKE_CURRENT_SOURCE_DIR}/brand/mod_brand.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/brand/mod_brand.h
        ${CMAKE_CURRENT_SOURCE_DIR}/deletedsaver/mod_deleted_saver.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/deletedsaver/mod_deleted_saver.h
        ${CMAKE_CURRENT_SOURCE_DIR}/deletedsaver/mod_deleted_saver_logic.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/deletedsaver/mod_deleted_saver_logic.h
        ${CMAKE_CURRENT_SOURCE_DIR}/deletedsaver/mod_deleted_saver_ui.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/deletedsaver/mod_deleted_saver_ui.h
        ${CMAKE_CURRENT_SOURCE_DIR}/stablechats/mod_stable_chats.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/stablechats/mod_stable_chats.h
        ${CMAKE_CURRENT_SOURCE_DIR}/linkcleaner/mod_link_cleaner.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/linkcleaner/mod_link_cleaner.h
        ${CMAKE_CURRENT_SOURCE_DIR}/ads/mod_ads.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/ads/mod_ads.h
        ${CMAKE_CURRENT_SOURCE_DIR}/buttoncopy/mod_button_copy.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/buttoncopy/mod_button_copy.h
        ${CMAKE_CURRENT_SOURCE_DIR}/idlookup/mod_idlookup.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/idlookup/mod_idlookup.h
        ${CMAKE_CURRENT_SOURCE_DIR}/idlookup/mod_idlookup_logic.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/idlookup/mod_idlookup_logic.h
        ${CMAKE_CURRENT_SOURCE_DIR}/idlookup/mod_idlookup_text.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/lastseen/mod_lastseen.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/lastseen/mod_lastseen.h
        ${CMAKE_CURRENT_SOURCE_DIR}/localization/mod_localization.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/localization/mod_localization.h
        ${CMAKE_CURRENT_SOURCE_DIR}/localization/mod_localization_strings.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/messagedetails/mod_message_details.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/messagedetails/mod_message_details.h
        ${CMAKE_CURRENT_SOURCE_DIR}/mainmenu/mod_main_menu.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/mainmenu/mod_main_menu.h
        ${CMAKE_CURRENT_SOURCE_DIR}/msghistory/mod_msg_history.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/msghistory/mod_msg_history.h
        ${CMAKE_CURRENT_SOURCE_DIR}/msghistory/mod_msg_history_icons.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/msghistory/mod_msg_history_icons.h
        ${CMAKE_CURRENT_SOURCE_DIR}/msghistory/mod_msg_history_logic.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/msghistory/mod_msg_history_logic.h
        ${CMAKE_CURRENT_SOURCE_DIR}/msghistory/history_inner.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/msghistory/history_inner.h
        ${CMAKE_CURRENT_SOURCE_DIR}/msghistory/history_item.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/msghistory/history_item.h
        ${CMAKE_CURRENT_SOURCE_DIR}/msghistory/history_section.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/msghistory/history_section.h
        ${CMAKE_CURRENT_SOURCE_DIR}/msghistory/mod_msg_history_settings.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/msghistory/mod_msg_history_store.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/msghistory/mod_msg_history_store.h
        ${CMAKE_CURRENT_SOURCE_DIR}/msghistorycleanup/mod_history_cleanup.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/msghistorycleanup/mod_history_cleanup.h
        ${CMAKE_CURRENT_SOURCE_DIR}/msghistorycleanup/mod_history_cleanup_logic.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/msghistorycleanup/mod_history_cleanup_logic.h
        ${CMAKE_CURRENT_SOURCE_DIR}/msghistorycleanup/mod_history_cleanup_section.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/packowner/mod_pack_owner.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/packowner/mod_pack_owner.h
        ${CMAKE_CURRENT_SOURCE_DIR}/packowner/mod_pack_owner_logic.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/packowner/mod_pack_owner_logic.h
        ${CMAKE_CURRENT_SOURCE_DIR}/profileid/mod_profile_id.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/profileid/mod_profile_id.h
        ${CMAKE_CURRENT_SOURCE_DIR}/profileid/mod_profile_id_settings.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/streamermode/masking_settings_ui.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/streamermode/masking_settings_ui.h
        ${CMAKE_CURRENT_SOURCE_DIR}/streamermode/masking_utils.h
        ${CMAKE_CURRENT_SOURCE_DIR}/streamermode/mod_streamermode.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/streamermode/mod_streamermode.h
        ${CMAKE_CURRENT_SOURCE_DIR}/streamermode/phonespoiler/mod_phone_spoiler.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/streamermode/phonespoiler/mod_phone_spoiler.h
        ${CMAKE_CURRENT_SOURCE_DIR}/streamermode/phonespoiler/mod_phone_spoiler_logic.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/streamermode/phonespoiler/mod_phone_spoiler_logic.h
        ${CMAKE_CURRENT_SOURCE_DIR}/streamermode/phonespoiler/mod_phone_spoiler_settings.cpp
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
        ${CMAKE_CURRENT_SOURCE_DIR}/userlookup/mod_user_lookup.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/userlookup/mod_user_lookup.h
        ${CMAKE_CURRENT_SOURCE_DIR}/userlookup/mod_user_lookup_logic.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/userlookup/mod_user_lookup_logic.h
        ${CMAKE_CURRENT_SOURCE_DIR}/vibegram/mod_tray_icon.h
        ${CMAKE_CURRENT_SOURCE_DIR}/vibegram/mod_vibegram.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/vibegram/mod_vibegram.h
        ${CMAKE_CURRENT_SOURCE_DIR}/vibegram/mod_vibegram.qrc
    )
endif()

enable_testing()

mod_add_test(mainmenudrag tests/test_main_menu_drag.cpp mod_main_menu_drag_logic)
mod_add_test(stablechats tests/test_stable_chats.cpp mod_stable_chats_logic)
mod_add_test(linkcleaner tests/test_link_cleaner.cpp mod_link_cleaner_logic)
mod_add_test(accounts tests/test_accounts.cpp tdesktop::mod_accounts)
mod_add_test(lastseen tests/test_lastseen.cpp mod_lastseen_logic)
mod_add_test(phonespoiler tests/test_phone_spoiler.cpp mod_phone_spoiler_logic)
mod_add_test(usernamespoiler tests/test_username_spoiler.cpp mod_username_spoiler_logic)
mod_add_test(ttlmedia tests/test_ttlmedia.cpp mod_ttlmedia_logic)
mod_add_test(buttoncopy tests/test_button_copy.cpp mod_button_copy_logic)
mod_add_test(profileid tests/test_profile_id.cpp mod_profile_id_logic)
mod_add_test(messagedetails tests/test_message_details.cpp mod_message_details_logic)
mod_add_test(idlookup tests/test_idlookup.cpp mod_idlookup_logic)
mod_add_test(userlookup tests/test_user_lookup.cpp mod_user_lookup_logic)
mod_add_test(packowner tests/test_pack_owner.cpp mod_pack_owner_logic)
mod_add_test(auth tests/test_auth.cpp mod_auth_logic)
mod_add_test(msghistory tests/test_msg_history.cpp mod_msg_history_logic)
mod_add_test(storage tests/test_storage.cpp mod_msg_history_storage)
mod_add_test(historycleanup tests/test_history_cleanup.cpp mod_history_cleanup_logic)
mod_add_test(deletedsaver tests/test_deleted_saver.cpp mod_deleted_saver_logic)
