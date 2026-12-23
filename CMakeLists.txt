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

include(CTest)
if(BUILD_TESTING)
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
endif()
