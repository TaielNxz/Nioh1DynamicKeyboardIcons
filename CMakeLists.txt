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
    add_library(Nioh1DynamicInputIconsDiagnostic MODULE native/DiagnosticModule.cpp)
    target_link_libraries(Nioh1DynamicInputIconsDiagnostic PRIVATE DynamicInputIconsDiagnosticReport crypt32)
    target_compile_options(Nioh1DynamicInputIconsDiagnostic PRIVATE /W4 /permissive- /utf-8)
endif()

if(BUILD_TESTING)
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
