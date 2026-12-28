# SPDX-License-Identifier: LicenseRef-LMG-SAPEL-1.0
add_executable(test_catalog_compat
    test_catalog_compat.cpp
    ${CMAKE_SOURCE_DIR}/src/CatalogCompat.cpp
)
target_include_directories(test_catalog_compat PRIVATE ${CMAKE_SOURCE_DIR}/include)
target_link_libraries(test_catalog_compat PRIVATE Qt6::Core Qt6::Network)
add_test(NAME catalog_compat COMMAND test_catalog_compat)

add_executable(test_catalog_trust
    test_catalog_trust.cpp
    ${CMAKE_SOURCE_DIR}/src/CatalogTrustInfo.cpp
    ${CMAKE_SOURCE_DIR}/src/InstalledTrustSnapshot.cpp
)
target_include_directories(test_catalog_trust PRIVATE ${CMAKE_SOURCE_DIR}/include)
target_link_libraries(test_catalog_trust PRIVATE Qt6::Core)
add_test(NAME catalog_trust COMMAND test_catalog_trust)

add_executable(test_game_runtime
    test_game_runtime.cpp
    ${CMAKE_SOURCE_DIR}/src/core/GameRuntime.cpp
    ${CMAKE_SOURCE_DIR}/src/core/GameRuntime.h
)
target_include_directories(test_game_runtime PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(test_game_runtime PRIVATE Qt6::Core)
add_test(NAME game_runtime_compat COMMAND test_game_runtime)

# Generated large locale fixtures avoid checking megabytes of filler into Git.
set(I18N_CACHE_FIXTURE_DIR "${CMAKE_CURRENT_BINARY_DIR}/i18n-cache-fixture")
file(MAKE_DIRECTORY "${I18N_CACHE_FIXTURE_DIR}")
string(REPEAT "x" 1500000 I18N_CACHE_FILLER)
file(WRITE "${I18N_CACHE_FIXTURE_DIR}/large.json" "{\"large\":\"${I18N_CACHE_FILLER}\",\"ok\":\"large bundle\"}")
unset(I18N_CACHE_FILLER)
file(WRITE "${I18N_CACHE_FIXTURE_DIR}/bad.json" "{broken")
file(WRITE "${I18N_CACHE_FIXTURE_DIR}/en.json" "{\"fallback\":\"English fallback\"}")
file(WRITE "${I18N_CACHE_FIXTURE_DIR}/cache.qrc" "<RCC><qresource prefix=\"/mods/cache_fixture/i18n\"><file>en.json</file><file alias=\"zz.json\">bad.json</file>")
foreach(code IN ITEMS aa ab ac ad ae af)
    file(APPEND "${I18N_CACHE_FIXTURE_DIR}/cache.qrc" "<file alias=\"${code}.json\">large.json</file>")
endforeach()
file(APPEND "${I18N_CACHE_FIXTURE_DIR}/cache.qrc" "</qresource></RCC>")
add_executable(test_game_services test_game_services.cpp fixtures/i18n/locales.qrc "${I18N_CACHE_FIXTURE_DIR}/cache.qrc")
target_link_libraries(test_game_services PRIVATE lmg_core)
add_test(NAME game_services_regressions COMMAND test_game_services)
set_tests_properties(game_services_regressions PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

add_executable(test_settings_commit test_settings_commit.cpp)
target_link_libraries(test_settings_commit PRIVATE lmg_core)
add_test(NAME settings_commit COMMAND test_settings_commit)

add_executable(test_settings_quota test_settings_quota.cpp)
target_link_libraries(test_settings_quota PRIVATE lmg_core)
add_test(NAME settings_quota COMMAND test_settings_quota)

add_executable(test_storage_lock test_storage_lock.cpp)
target_link_libraries(test_storage_lock PRIVATE lmg_core)
add_test(NAME exclusive_storage COMMAND test_storage_lock)
set_tests_properties(exclusive_storage PROPERTIES TIMEOUT 30)

add_executable(test_lifecycle_reentrancy test_lifecycle_reentrancy.cpp)
target_link_libraries(test_lifecycle_reentrancy PRIVATE lmg_core)
add_test(NAME lifecycle_reentrancy COMMAND test_lifecycle_reentrancy)

add_executable(test_update_navigation test_update_navigation.cpp)
target_link_libraries(test_update_navigation PRIVATE lmg_core)
add_test(NAME update_navigation COMMAND test_update_navigation)
set_tests_properties(update_navigation PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

add_executable(test_update_reentrancy test_update_reentrancy.cpp)
target_link_libraries(test_update_reentrancy PRIVATE lmg_core)
add_test(NAME update_reentrancy COMMAND test_update_reentrancy)

add_executable(test_input_reentrancy test_input_reentrancy.cpp)
target_link_libraries(test_input_reentrancy PRIVATE lmg_core)
add_test(NAME input_reentrancy COMMAND test_input_reentrancy)
set_tests_properties(input_reentrancy PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software")

add_executable(test_catalog_pages test_catalog_pages.cpp)
target_link_libraries(test_catalog_pages PRIVATE lmg_core)
add_test(NAME catalog_pages COMMAND test_catalog_pages)

add_executable(test_catalog_tickets test_catalog_tickets.cpp)
target_link_libraries(test_catalog_tickets PRIVATE lmg_core)
add_test(NAME catalog_tickets COMMAND test_catalog_tickets)

add_executable(test_diagnostics_rate test_diagnostics_rate.cpp)
target_link_libraries(test_diagnostics_rate PRIVATE lmg_core)
add_test(NAME diagnostics_rate COMMAND test_diagnostics_rate)

add_executable(test_diagnostics_session test_diagnostics_session.cpp)
target_link_libraries(test_diagnostics_session PRIVATE lmg_core)
add_test(NAME diagnostics_session COMMAND test_diagnostics_session)

add_executable(test_runtime_platform test_runtime_platform.cpp)
target_link_libraries(test_runtime_platform PRIVATE lmg_core)
add_test(NAME runtime_platform_contract COMMAND test_runtime_platform)
set_tests_properties(runtime_platform_contract PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software")

add_executable(test_publisher_trust_resolver
    test_publisher_trust_resolver.cpp
    ${CMAKE_SOURCE_DIR}/src/core/PublisherTrustResolver.cpp
    ${CMAKE_SOURCE_DIR}/src/core/PublisherTrustResolver.h
)
target_include_directories(test_publisher_trust_resolver PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(test_publisher_trust_resolver PRIVATE Qt6::Core)
add_test(NAME publisher_trust_resolver COMMAND test_publisher_trust_resolver)

set(COMPAT_FIXTURE_DIR ${CMAKE_SOURCE_DIR}/tests/fixtures/compat)
set(COMPAT_RCC_DIR ${CMAKE_CURRENT_BINARY_DIR}/compat-rcc)
file(MAKE_DIRECTORY ${COMPAT_RCC_DIR})
set(COMPAT_RCC_FILES)
foreach(name IN ITEMS v0_5_canonical v0_5_legacy_prefix v0_6_services v0_7_modern v0_7_migration unsupported_api unsupported_minimum unsupported_capability malicious_legacy_namespace)
    file(GLOB_RECURSE fixture_inputs CONFIGURE_DEPENDS ${COMPAT_FIXTURE_DIR}/${name}/*)
    set(out ${COMPAT_RCC_DIR}/${name}.rcc)
    add_custom_command(
        OUTPUT ${out}
        COMMAND $<TARGET_FILE:Qt6::rcc> --binary ${COMPAT_FIXTURE_DIR}/${name}/mod.qrc -o ${out}
        DEPENDS
            ${fixture_inputs}
        WORKING_DIRECTORY ${COMPAT_FIXTURE_DIR}/${name}
        VERBATIM
    )
    list(APPEND COMPAT_RCC_FILES ${out})
endforeach()
add_custom_target(compat_rcc_fixtures ALL DEPENDS ${COMPAT_RCC_FILES})
add_dependencies(LeoMiniGames compat_rcc_fixtures)
add_test(NAME installed_rcc_session COMMAND LeoMiniGames --smoke-test)
set_tests_properties(installed_rcc_session PROPERTIES TIMEOUT 35
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software;LMG_SMOKE_MOD_RCC=${COMPAT_RCC_DIR}/v0_6_services.rcc;LMG_SMOKE_ONLY_MOD=1")

add_test(NAME installed_api07_session COMMAND LeoMiniGames --smoke-test)
set_tests_properties(installed_api07_session PROPERTIES TIMEOUT 35
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software;LMG_SMOKE_MOD_RCC=${COMPAT_RCC_DIR}/v0_7_modern.rcc;LMG_SMOKE_ONLY_MOD=1")

# Same manifest and version, distinct RCC encoding for republish recovery tests.
add_custom_command(OUTPUT ${COMPAT_RCC_DIR}/republished.rcc
    COMMAND $<TARGET_FILE:Qt6::rcc> --binary --format-version 2 --no-compress
        ${COMPAT_FIXTURE_DIR}/v0_7_modern/mod.qrc -o ${COMPAT_RCC_DIR}/republished.rcc
    DEPENDS ${COMPAT_RCC_DIR}/v0_7_modern.rcc
    VERBATIM)
add_custom_target(republished_rcc DEPENDS ${COMPAT_RCC_DIR}/republished.rcc)
add_dependencies(republished_rcc compat_rcc_fixtures)
add_executable(test_mod_recovery test_mod_recovery.cpp)
target_link_libraries(test_mod_recovery PRIVATE lmg_core)
add_dependencies(test_mod_recovery republished_rcc)
add_test(NAME mod_recovery COMMAND test_mod_recovery ${COMPAT_RCC_DIR})

add_executable(test_rcc_compat
    test_rcc_compat.cpp
    ${CMAKE_SOURCE_DIR}/src/core/RccPackageInspector.cpp
    ${CMAKE_SOURCE_DIR}/src/core/RccPackageInspector.h
)
target_include_directories(test_rcc_compat PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(test_rcc_compat PRIVATE Qt6::Core)
add_dependencies(test_rcc_compat compat_rcc_fixtures)
add_test(NAME rcc_backward_compat COMMAND test_rcc_compat ${COMPAT_RCC_DIR})

add_executable(test_rcc_budget test_rcc_budget.cpp)
target_link_libraries(test_rcc_budget PRIVATE lmg_core)
add_test(NAME rcc_budget COMMAND test_rcc_budget $<TARGET_FILE:Qt6::rcc>)

add_executable(test_save_safety test_save_safety.cpp
    ${CMAKE_SOURCE_DIR}/src/core/GameSave.cpp ${CMAKE_SOURCE_DIR}/src/core/GameSave.h
    ${CMAKE_SOURCE_DIR}/src/core/AppPaths.cpp ${CMAKE_SOURCE_DIR}/src/core/AppPaths.h)
target_include_directories(test_save_safety PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(test_save_safety PRIVATE Qt6::Core Qt6::Qml)
add_test(NAME save_safety COMMAND test_save_safety)

add_executable(test_game_network test_game_network.cpp)
target_link_libraries(test_game_network PRIVATE lmg_core)
add_test(NAME game_network_budget COMMAND test_game_network)
set_tests_properties(game_network_budget PROPERTIES TIMEOUT 30)

add_executable(test_network_safety test_network_safety.cpp)
target_include_directories(test_network_safety PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(test_network_safety PRIVATE Qt6::Core Qt6::Network)
add_test(NAME network_safety COMMAND test_network_safety)

add_executable(test_developer_import test_developer_import.cpp)
target_link_libraries(test_developer_import PRIVATE lmg_core)
add_dependencies(test_developer_import compat_rcc_fixtures)
add_test(NAME developer_import COMMAND test_developer_import ${COMPAT_RCC_DIR}/v0_7_modern.rcc)

add_executable(test_developer_manager test_developer_manager.cpp)
target_include_directories(test_developer_manager PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(test_developer_manager PRIVATE lmg_core Qt6::Core Qt6::Gui Qt6::Qml
    Qt6::Quick Qt6::QuickControls2 Qt6::Network Qt6::Svg qt6keychain)
if(TARGET Qt6::Multimedia)
    target_link_libraries(test_developer_manager PRIVATE Qt6::Multimedia)
    target_compile_definitions(test_developer_manager PRIVATE LMG_HAS_MULTIMEDIA=1)
endif()
add_test(NAME developer_auth_races COMMAND test_developer_manager)

add_executable(test_patch_runtime test_patch_runtime.cpp
    fixtures/resources/path.qrc
    ${CMAKE_SOURCE_DIR}/plugins/builtin/MemoryMatch/MemoryMatchGame.cpp
    ${CMAKE_SOURCE_DIR}/plugins/builtin/MemoryMatch/MemoryMatchGame.h
    ${CMAKE_SOURCE_DIR}/plugins/builtin/ReactionTap/ReactionTapGame.cpp
    ${CMAKE_SOURCE_DIR}/plugins/builtin/ReactionTap/ReactionTapGame.h)
target_include_directories(test_patch_runtime PRIVATE ${CMAKE_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/plugins/builtin)
target_link_libraries(test_patch_runtime PRIVATE lmg_core Qt6::Core Qt6::Gui Qt6::Quick)
add_test(NAME patch_runtime_regressions COMMAND test_patch_runtime)
set_tests_properties(patch_runtime_regressions PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

add_test(NAME builtin_qml_sessions COMMAND LeoMiniGames --smoke-test)
set_tests_properties(builtin_qml_sessions PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software;XDG_DATA_HOME=${CMAKE_CURRENT_BINARY_DIR}/smoke-data;XDG_CONFIG_HOME=${CMAKE_CURRENT_BINARY_DIR}/smoke-config;XDG_CACHE_HOME=${CMAKE_CURRENT_BINARY_DIR}/smoke-cache"
    TIMEOUT 30)

add_executable(test_app_session test_app_session.cpp)
target_link_libraries(test_app_session PRIVATE lmg_core)
add_test(NAME app_session_ownership COMMAND test_app_session)

add_executable(test_external_startup test_external_startup.cpp fixtures/runtime/startup.qrc)
target_link_libraries(test_external_startup PRIVATE lmg_core)
add_test(NAME external_startup COMMAND test_external_startup)
set_tests_properties(external_startup PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software;QML_DISABLE_DISK_CACHE=1" TIMEOUT 45)

add_executable(test_external_session test_external_session.cpp fixtures/runtime/runtime.qrc fixtures/i18n/locales.qrc)
target_link_libraries(test_external_session PRIVATE lmg_core)
add_dependencies(test_external_session compat_rcc_fixtures)
add_test(NAME external_engine_session COMMAND test_external_session ${COMPAT_RCC_DIR})
set_tests_properties(external_engine_session PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

add_executable(test_download_budget test_download_budget.cpp)
target_link_libraries(test_download_budget PRIVATE lmg_core)
add_test(NAME download_budget COMMAND test_download_budget)

add_executable(test_mod_cancel test_mod_cancel.cpp)
target_link_libraries(test_mod_cancel PRIVATE lmg_core)
add_dependencies(test_mod_cancel compat_rcc_fixtures)
add_test(NAME mod_cancel COMMAND test_mod_cancel ${COMPAT_RCC_DIR}/v0_7_modern.rcc)

add_executable(test_library_refresh test_library_refresh.cpp)
target_link_libraries(test_library_refresh PRIVATE lmg_core)
add_dependencies(test_library_refresh compat_rcc_fixtures)
add_test(NAME library_refresh COMMAND test_library_refresh ${COMPAT_RCC_DIR})

add_executable(test_registry_collision test_registry_collision.cpp)
target_link_libraries(test_registry_collision PRIVATE lmg_core XoxPlugin)
add_dependencies(test_registry_collision compat_rcc_fixtures)
add_test(NAME registry_collision COMMAND test_registry_collision ${COMPAT_RCC_DIR}/v0_7_modern.rcc)

add_executable(test_installed_publisher test_installed_publisher.cpp)
target_link_libraries(test_installed_publisher PRIVATE lmg_core)
add_dependencies(test_installed_publisher compat_rcc_fixtures)
add_test(NAME installed_publisher COMMAND test_installed_publisher ${COMPAT_RCC_DIR}/v0_7_modern.rcc)

add_executable(test_catalog_operations test_catalog_operations.cpp)
target_link_libraries(test_catalog_operations PRIVATE lmg_core)
add_dependencies(test_catalog_operations compat_rcc_fixtures)
add_test(NAME catalog_operations COMMAND test_catalog_operations ${COMPAT_RCC_DIR})
set_tests_properties(catalog_operations PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software" TIMEOUT 60)

add_test(NAME builtin_qml_landscape COMMAND LeoMiniGames --smoke-test)
set_tests_properties(builtin_qml_landscape PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software;LMG_SMOKE_SIZE=640x360;XDG_DATA_HOME=${CMAKE_CURRENT_BINARY_DIR}/landscape-data;XDG_CONFIG_HOME=${CMAKE_CURRENT_BINARY_DIR}/landscape-config;XDG_CACHE_HOME=${CMAKE_CURRENT_BINARY_DIR}/landscape-cache"
    TIMEOUT 30)

add_executable(test_credential_order test_credential_order.cpp)
target_link_libraries(test_credential_order PRIVATE lmg_core)
add_test(NAME credential_store_order COMMAND test_credential_order)

set(THEME_RCC_DIR ${CMAKE_CURRENT_BINARY_DIR}/theme-rcc)
file(MAKE_DIRECTORY ${THEME_RCC_DIR})
set(THEME_RCC_FILES)
foreach(name IN ITEMS valid updated outside cycle bad_api bad_version legacy_data legacy_outside legacy_bad_id legacy_bad_data qml_payload)
    file(GLOB_RECURSE theme_inputs CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/tests/fixtures/themes/${name}/*)
    set(out ${THEME_RCC_DIR}/${name}.rcc)
    add_custom_command(OUTPUT ${out}
        COMMAND $<TARGET_FILE:Qt6::rcc> --binary ${CMAKE_SOURCE_DIR}/tests/fixtures/themes/${name}/theme.qrc -o ${out}
        DEPENDS ${theme_inputs} VERBATIM)
    list(APPEND THEME_RCC_FILES ${out})
endforeach()
add_custom_target(theme_rcc_fixtures ALL DEPENDS ${THEME_RCC_FILES})
add_executable(test_theme_package test_theme_package.cpp ${CMAKE_SOURCE_DIR}/resources/resources.qrc)
target_link_libraries(test_theme_package PRIVATE lmg_core)
add_dependencies(test_theme_package theme_rcc_fixtures)
add_test(NAME theme_package_identity COMMAND test_theme_package ${THEME_RCC_DIR})

add_executable(test_builtin_persistence test_builtin_persistence.cpp)
target_include_directories(test_builtin_persistence PRIVATE ${CMAKE_SOURCE_DIR}/plugins/builtin)
target_link_libraries(test_builtin_persistence PRIVATE lmg_core XoxPlugin BlackjackPlugin MinesweeperPlugin TwentyFortyEightPlugin MemoryMatchPlugin ReactionTapPlugin)
add_test(NAME builtin_state_persistence COMMAND test_builtin_persistence)
set_tests_properties(builtin_state_persistence PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 30)

# Dynamic plugin discovery can be tested without contacting production servers.
get_target_property(LMG_QT_NETWORK_TYPE Qt6::Network TYPE)
if(NOT ANDROID AND NOT IOS AND LMG_QT_NETWORK_TYPE STREQUAL "SHARED_LIBRARY")
    add_executable(test_tls_runtime test_tls_runtime.cpp)
    target_link_libraries(test_tls_runtime PRIVATE lmg_core)
    add_test(NAME tls_backend_discovery COMMAND test_tls_runtime)
endif()

add_executable(test_audio test_audio.cpp
    ${CMAKE_SOURCE_DIR}/resources/resources.qrc
    ${CMAKE_SOURCE_DIR}/tests/fixtures/audio/audio.qrc)
target_link_libraries(test_audio PRIVATE lmg_core)
add_test(NAME host_audio_compatibility COMMAND test_audio)
set_tests_properties(host_audio_compatibility PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 30)

find_package(Python3 REQUIRED COMPONENTS Interpreter)
set(SDK_RCC_DIR ${CMAKE_CURRENT_BINARY_DIR}/sdk-rcc)
file(MAKE_DIRECTORY ${SDK_RCC_DIR})
set(SDK_RCC_FILES)
foreach(example IN ITEMS ExampleHelloMod ExampleModernMod ExampleTheme)
    if(example STREQUAL "ExampleTheme")
        set(sdk_project ${CMAKE_SOURCE_DIR}/theme-sdk/${example})
    else()
        set(sdk_project ${CMAKE_SOURCE_DIR}/mod-sdk/${example})
    endif()
    file(GLOB_RECURSE sdk_inputs CONFIGURE_DEPENDS ${sdk_project}/*)
    list(FILTER sdk_inputs EXCLUDE REGEX "/build/")
    set(out ${SDK_RCC_DIR}/${example}.rcc)
    add_custom_command(OUTPUT ${out}
        COMMAND ${Python3_EXECUTABLE} ${CMAKE_SOURCE_DIR}/tools/sdk/build_package.py
            ${sdk_project} --output ${out} --rcc $<TARGET_FILE:Qt6::rcc>
        DEPENDS ${sdk_inputs} ${CMAKE_SOURCE_DIR}/tools/sdk/build_package.py VERBATIM)
    list(APPEND SDK_RCC_FILES ${out})
endforeach()
add_custom_target(sdk_rcc_examples ALL DEPENDS ${SDK_RCC_FILES})
add_executable(test_sdk_examples test_sdk_examples.cpp ${CMAKE_SOURCE_DIR}/resources/resources.qrc)
target_link_libraries(test_sdk_examples PRIVATE lmg_core)
add_dependencies(test_sdk_examples sdk_rcc_examples)
add_test(NAME sdk_examples COMMAND test_sdk_examples ${SDK_RCC_DIR})
add_test(NAME sdk_examples_async COMMAND test_sdk_examples ${SDK_RCC_DIR} --async)
set_tests_properties(sdk_examples sdk_examples_async PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software" TIMEOUT 30)

# The native SDK is independently buildable; compile it on each desktop test kit.
# This does not load the module or grant the host's native trust permission.
if(NOT ANDROID AND NOT IOS)
    add_subdirectory(${CMAKE_SOURCE_DIR}/native-sdk/ExampleNativeGame ${CMAKE_CURRENT_BINARY_DIR}/native-sdk-example)
endif()

add_executable(test_settings_schema test_settings_schema.cpp)
target_link_libraries(test_settings_schema PRIVATE lmg_core)
add_test(NAME settings_schema COMMAND test_settings_schema)

# Exercise the production shared pressable control with synthetic key events.
add_executable(test_pressable_keyboard test_pressable_keyboard.cpp)
target_link_libraries(test_pressable_keyboard PRIVATE Qt6::Core Qt6::Gui Qt6::Qml Qt6::Quick)
target_compile_definitions(test_pressable_keyboard PRIVATE LMG_PRESSABLE_SOURCE="${CMAKE_SOURCE_DIR}/qml/PressableSurface.qml")
add_test(NAME pressable_keyboard COMMAND test_pressable_keyboard)
set_tests_properties(pressable_keyboard PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software" TIMEOUT 30)

add_executable(test_virtual_joystick test_virtual_joystick.cpp)
target_link_libraries(test_virtual_joystick PRIVATE lmg_core Qt6::Core Qt6::Gui Qt6::Qml Qt6::Quick)
target_compile_definitions(test_virtual_joystick PRIVATE LMG_JOYSTICK_SOURCE="${CMAKE_SOURCE_DIR}/qml/VirtualJoystick.qml")
add_test(NAME virtual_joystick_ownership COMMAND test_virtual_joystick)
set_tests_properties(virtual_joystick_ownership PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software" TIMEOUT 30)

add_executable(test_viewport_insets test_viewport_insets.cpp)
target_link_libraries(test_viewport_insets PRIVATE lmg_core)
add_test(NAME viewport_insets COMMAND test_viewport_insets)

get_target_property(lmg_qt_core_type Qt6::Core TYPE)
if(NOT ANDROID AND NOT IOS AND NOT EMSCRIPTEN AND lmg_qt_core_type STREQUAL "SHARED_LIBRARY")
    add_library(native_startup_fixture MODULE native_startup_fixture.cpp)
    target_include_directories(native_startup_fixture PRIVATE ${CMAKE_SOURCE_DIR}/src)
    target_link_libraries(native_startup_fixture PRIVATE Qt6::Core)
    add_executable(test_native_startup test_native_startup.cpp)
    target_link_libraries(test_native_startup PRIVATE lmg_core)
    add_dependencies(test_native_startup native_startup_fixture)
    add_test(NAME native_startup_recovery COMMAND test_native_startup $<TARGET_FILE:native_startup_fixture>)
    set_tests_properties(native_startup_recovery PROPERTIES TIMEOUT 120)
endif()
