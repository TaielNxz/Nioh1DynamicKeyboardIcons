cmake_minimum_required(VERSION 3.20)
project(Nioh1DynamicInputIcons LANGUAGES CXX)

add_library(DynamicInputIconsCore STATIC
    src/assignment/AssignmentResolver.cpp
    src/editor/EditorPromptPresenter.cpp)
target_include_directories(DynamicInputIconsCore PUBLIC src)
target_compile_features(DynamicInputIconsCore PUBLIC cxx_std_17)

if(MSVC)
    target_compile_options(DynamicInputIconsCore PRIVATE /W4 /permissive- /utf-8)
endif()

add_executable(Nioh1IconConfigurator src/configurator/Main.cpp)
target_link_libraries(Nioh1IconConfigurator PRIVATE DynamicInputIconsCore)
if(MSVC)
    target_compile_options(Nioh1IconConfigurator PRIVATE /W4 /permissive- /utf-8)
endif()

include(CTest)
option(NIOH_BUILD_DIAGNOSTIC "Build the local diagnostic module" OFF)
option(NIOH_BUILD_EDITOR_INTEGRATION "Build the experimental live editor module" OFF)
option(NIOH_TRACE_INTERFACE_SYMBOLS "Record interface symbols from the editor module in a diagnostic log" OFF)

if(BUILD_TESTING OR NIOH_BUILD_DIAGNOSTIC)
    add_library(DynamicInputIconsDiagnosticReport STATIC native/DiagnosticReport.cpp)
    target_include_directories(DynamicInputIconsDiagnosticReport PUBLIC native)
    target_link_libraries(DynamicInputIconsDiagnosticReport PUBLIC DynamicInputIconsCore)
    if(MSVC)
        target_compile_options(DynamicInputIconsDiagnosticReport PRIVATE /W4 /permissive- /utf-8)
    endif()
endif()

if(NIOH_BUILD_DIAGNOSTIC)
    if(NOT MSVC OR NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
        message(FATAL_ERROR "The diagnostic module requires x64 MSVC")
    endif()
    add_library(Nioh1DynamicInputIconsDiagnostic MODULE native/DiagnosticModule.cpp native/HostIdentity.cpp)
    target_link_libraries(Nioh1DynamicInputIconsDiagnostic PRIVATE DynamicInputIconsDiagnosticReport crypt32)
    target_compile_options(Nioh1DynamicInputIconsDiagnostic PRIVATE /W4 /permissive- /utf-8)
endif()

if(NIOH_BUILD_EDITOR_INTEGRATION)
    if(NOT MSVC OR NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
        message(FATAL_ERROR "The editor module requires x64 MSVC")
    endif()
    set(NIOH_MINHOOK_SOURCE_DIR "" CACHE PATH "Local MinHook v1.3.4 source directory")
    if(NOT EXISTS "${NIOH_MINHOOK_SOURCE_DIR}/include/MinHook.h")
        message(FATAL_ERROR "Set NIOH_MINHOOK_SOURCE_DIR to a local MinHook v1.3.4 checkout")
    endif()
    enable_language(ASM_MASM)
    add_subdirectory("${NIOH_MINHOOK_SOURCE_DIR}" "${CMAKE_CURRENT_BINARY_DIR}/minhook" EXCLUDE_FROM_ALL)
    get_target_property(minhook_type minhook TYPE)
    if(NOT minhook_type STREQUAL "STATIC_LIBRARY")
        message(FATAL_ERROR "The editor module requires a static MinHook build (BUILD_SHARED_LIBS=OFF)")
    endif()
    add_library(Nioh1DynamicInputIconsEditor MODULE
        native/EditorIntegration.cpp native/EditorDeliveryRelay.asm native/HostIdentity.cpp)
    target_link_libraries(Nioh1DynamicInputIconsEditor PRIVATE DynamicInputIconsCore minhook crypt32)
    target_compile_options(Nioh1DynamicInputIconsEditor PRIVATE
        $<$<COMPILE_LANGUAGE:CXX>:/W4;/permissive-;/utf-8>)
    if(NIOH_TRACE_INTERFACE_SYMBOLS)
        target_compile_definitions(Nioh1DynamicInputIconsEditor PRIVATE NIOH_TRACE_INTERFACE_SYMBOLS)
    endif()
    add_custom_command(TARGET Nioh1DynamicInputIconsEditor POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "${NIOH_MINHOOK_SOURCE_DIR}/LICENSE.txt"
            "$<TARGET_FILE_DIR:Nioh1DynamicInputIconsEditor>/MinHook-LICENSE.txt")
endif()

if(BUILD_TESTING)
    if(NIOH_BUILD_EDITOR_INTEGRATION)
        add_executable(EditorDeliveryRelayTest tests/EditorDeliveryRelayTest.cpp
            tests/EditorDeliveryRelayCaller.asm native/EditorDeliveryRelay.asm)
        target_compile_features(EditorDeliveryRelayTest PRIVATE cxx_std_17)
        target_compile_options(EditorDeliveryRelayTest PRIVATE
            $<$<COMPILE_LANGUAGE:CXX>:/W4;/permissive-;/utf-8>)
        add_test(NAME EditorDeliveryRelayTest COMMAND EditorDeliveryRelayTest)

        add_executable(HudBindingsTest tests/HudBindingsTest.cpp native/HostIdentity.cpp)
        target_include_directories(HudBindingsTest PRIVATE native)
        target_link_libraries(HudBindingsTest PRIVATE DynamicInputIconsCore minhook crypt32 d3d11)
        target_compile_options(HudBindingsTest PRIVATE /W4 /permissive- /utf-8)
        add_test(NAME HudBindingsTest COMMAND HudBindingsTest)

        add_executable(HookInstallTest tests/HookInstallTest.cpp)
        target_include_directories(HookInstallTest PRIVATE native "${NIOH_MINHOOK_SOURCE_DIR}/include")
        target_compile_features(HookInstallTest PRIVATE cxx_std_17)
        target_compile_options(HookInstallTest PRIVATE /W4 /permissive- /utf-8)
        add_test(NAME HookInstallTest COMMAND HookInstallTest)
    endif()

    add_executable(EditorDeliveryTest tests/EditorDeliveryTest.cpp)
    target_include_directories(EditorDeliveryTest PRIVATE native)
    target_link_libraries(EditorDeliveryTest PRIVATE DynamicInputIconsCore)
    target_compile_options(EditorDeliveryTest PRIVATE
        "$<$<COMPILE_LANG_AND_ID:CXX,MSVC>:/W4;/permissive-;/utf-8>")
    add_test(NAME EditorDeliveryTest COMMAND EditorDeliveryTest)

    add_test(NAME IconConfiguratorTest
        COMMAND ${CMAKE_COMMAND}
            "-DCONFIGURATOR=$<TARGET_FILE:Nioh1IconConfigurator>"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/IconConfiguratorTest.cmake")

    add_executable(AssignmentResolverTest tests/AssignmentResolverTest.cpp)
    target_link_libraries(AssignmentResolverTest PRIVATE DynamicInputIconsCore)
    if(MSVC)
        target_compile_options(AssignmentResolverTest PRIVATE /W4 /permissive- /utf-8)
    endif()
    add_test(NAME AssignmentResolverTest COMMAND AssignmentResolverTest)

    add_executable(EditorPromptPresenterTest tests/EditorPromptPresenterTest.cpp)
    target_link_libraries(EditorPromptPresenterTest PRIVATE DynamicInputIconsCore)
    if(MSVC)
        target_compile_options(EditorPromptPresenterTest PRIVATE /W4 /permissive- /utf-8)
    endif()
    add_test(NAME EditorPromptPresenterTest COMMAND EditorPromptPresenterTest)

    add_executable(DiagnosticReportTest tests/DiagnosticReportTest.cpp)
    target_link_libraries(DiagnosticReportTest PRIVATE DynamicInputIconsDiagnosticReport)
    if(MSVC)
        target_compile_options(DiagnosticReportTest PRIVATE /W4 /permissive- /utf-8)
    endif()
    add_test(NAME DiagnosticReportTest COMMAND DiagnosticReportTest)

    if(NIOH_BUILD_DIAGNOSTIC)
        add_executable(DiagnosticModuleLoadTest tests/DiagnosticModuleLoadTest.cpp)
        target_compile_options(DiagnosticModuleLoadTest PRIVATE /W4 /permissive- /utf-8)
        target_compile_features(DiagnosticModuleLoadTest PRIVATE cxx_std_17)
        add_dependencies(DiagnosticModuleLoadTest Nioh1DynamicInputIconsDiagnostic)
        add_test(NAME DiagnosticModuleLoadTest
            COMMAND DiagnosticModuleLoadTest $<TARGET_FILE:Nioh1DynamicInputIconsDiagnostic>)
        foreach(host_case wrong-size wrong-digest)
            if(host_case STREQUAL "wrong-digest")
                set(exact_size ON)
            else()
                set(exact_size OFF)
            endif()
            add_test(NAME DiagnosticHost-${host_case}
                COMMAND ${CMAKE_COMMAND}
                    "-DTEST_HOST=$<TARGET_FILE:DiagnosticModuleLoadTest>"
                    "-DTEST_MODULE=$<TARGET_FILE:Nioh1DynamicInputIconsDiagnostic>"
                    "-DHOST_DIR=${CMAKE_CURRENT_BINARY_DIR}/diagnostic-host-tests/${host_case}"
                    "-DEXACT_SIZE=${exact_size}"
                    -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/VerifyDiagnosticHost.cmake")
        endforeach()
    endif()
endif()
