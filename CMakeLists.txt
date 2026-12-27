cmake_minimum_required(VERSION 3.25)
project(MothuraVocal VERSION 1.0.0 LANGUAGES C CXX)
if(APPLE)
  enable_language(OBJC OBJCXX)
  set(CMAKE_OSX_DEPLOYMENT_TARGET 10.13 CACHE STRING "")
  set(CMAKE_OSX_ARCHITECTURES "x86_64;arm64" CACHE STRING "")
endif()
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>") # no VC++ redistributable needed

option(MV_GUI "Build the custom interface (needs VSTGUI)" ON)
set(SMTG_ENABLE_VST3_PLUGIN_EXAMPLES OFF CACHE BOOL "" FORCE)
set(SMTG_ENABLE_VSTGUI_SUPPORT ${MV_GUI} CACHE BOOL "" FORCE)
set(SMTG_CREATE_PLUGIN_LINK OFF CACHE BOOL "" FORCE)
set(SMTG_ENABLE_VST3_HOSTING_EXAMPLES OFF CACHE BOOL "Build the Steinberg validator")

# Official Steinberg VST 3 SDK 3.8.1 (MIT). Downloaded automatically unless VST3_SDK_ROOT is given.
if(NOT VST3_SDK_ROOT)
  include(FetchContent)
  set(subs base cmake pluginterfaces public.sdk)
  if(MV_GUI)
    list(APPEND subs vstgui4)
  endif()
  FetchContent_Declare(vst3sdk
    GIT_REPOSITORY https://github.com/steinbergmedia/vst3sdk.git
    GIT_TAG 3cdf9ca5d1f5b1b21e0a86832aa4abe55607bd96
    GIT_SUBMODULES ${subs}
    SOURCE_SUBDIR do-not-add)
  FetchContent_MakeAvailable(vst3sdk)
  set(VST3_SDK_ROOT ${vst3sdk_SOURCE_DIR})
endif()
add_subdirectory(${VST3_SDK_ROOT} ${CMAKE_BINARY_DIR}/vst3sdk)
smtg_enable_vst3_sdk()

set(sources source/plugin.cpp source/dsp.h source/params.h source/presets.h
    ${VST3_SDK_ROOT}/public.sdk/source/vst/vstsinglecomponenteffect.cpp)
if(MV_GUI)
  list(APPEND sources source/editor.cpp source/editor.h)
endif()
smtg_add_vst3plugin(MothuraVocal ${sources})
target_link_libraries(MothuraVocal PRIVATE sdk)
if(MV_GUI)
  target_link_libraries(MothuraVocal PRIVATE vstgui_support)
  target_compile_definitions(MothuraVocal PRIVATE MV_HAS_GUI=1)
endif()
if(APPLE)
  smtg_target_set_bundle(MothuraVocal BUNDLE_IDENTIFIER "com.mothura.vocal" COMPANY_NAME "Mothura Audio")
endif()
