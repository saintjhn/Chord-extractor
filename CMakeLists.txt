cmake_minimum_required(VERSION 3.20)
project(ChordExtractor VERSION 0.1.4 LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 17)
if(WIN32)
 set(S vendor/sdk)
 set(P ${S}/public.sdk/source)
 add_library(Extractor MODULE Source/AudioFileLoader.cpp Source/PluginProcessor.cpp
  ${S}/base/source/baseiids.cpp ${S}/base/source/fbuffer.cpp ${S}/base/source/fdebug.cpp
  ${S}/base/source/fobject.cpp ${S}/base/source/fstreamer.cpp ${S}/base/source/fstring.cpp
  ${S}/base/source/updatehandler.cpp ${S}/base/thread/source/flock.cpp
  ${S}/pluginterfaces/base/coreiids.cpp ${S}/pluginterfaces/base/funknown.cpp
  ${S}/pluginterfaces/base/ustring.cpp
  ${P}/main/dllmain.cpp ${P}/main/pluginfactory.cpp ${P}/main/moduleinit.cpp
  ${P}/common/pluginview.cpp ${P}/common/commoniids.cpp
  ${P}/vst/vstinitiids.cpp ${P}/vst/vstsinglecomponenteffect.cpp
  ${P}/vst/vstbus.cpp ${P}/vst/vstparameters.cpp
  ${P}/vst/vstcomponentbase.cpp)
 target_include_directories(Extractor PRIVATE ${S} vendor)
 target_compile_definitions(Extractor PRIVATE RELEASE UNICODE _UNICODE NOMINMAX)
 target_link_libraries(Extractor PRIVATE ole32 uuid comdlg32 shell32 gdi32 user32)
 if(MINGW)
  target_link_options(Extractor PRIVATE -static -s)
 endif()
 if(MSVC)
  target_compile_options(Extractor PRIVATE /utf-8 /EHsc)
  set_property(TARGET Extractor PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
 endif()
 set_target_properties(Extractor PROPERTIES PREFIX "" OUTPUT_NAME "Chord Extractor" SUFFIX ".vst3")
 install(TARGETS Extractor DESTINATION "Chord Extractor.vst3/Contents/x86_64-win")
endif()
enable_testing()
add_executable(core Tests/core.cpp Source/AudioFileLoader.cpp)
target_include_directories(core PRIVATE Source vendor)
add_test(NAME core COMMAND core)
if(WIN32)
 add_executable(host Tests/host.cpp)
 target_include_directories(host PRIVATE vendor/sdk)
 target_compile_definitions(host PRIVATE RELEASE NOMINMAX)
 if(MINGW)
  target_link_options(host PRIVATE -static)
  target_link_options(core PRIVATE -static)
 endif()
 add_dependencies(host Extractor)
 add_test(NAME host COMMAND host)
 set_tests_properties(host PROPERTIES WORKING_DIRECTORY "$<TARGET_FILE_DIR:Extractor>")
endif()
add_executable(measure Tests/measure.cpp Source/AudioFileLoader.cpp)
target_include_directories(measure PRIVATE Source vendor)
if(MINGW)
 target_link_options(measure PRIVATE -static)
endif()
