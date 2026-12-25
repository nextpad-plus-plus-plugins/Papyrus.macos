cmake_minimum_required(VERSION 3.20)
project(Papyrus VERSION 1.0.0 LANGUAGES CXX OBJCXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_OBJCXX_STANDARD 17)
set(CMAKE_CXX_VISIBILITY_PRESET hidden)
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0")
set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64")
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
endif()

# Host plugin interface + Scintilla/Lexilla (read-only; NO host changes).
# The ILexer5 the factory returns crosses the dylib boundary into the host's
# NppExternalLexerManager, so the lexer MUST compile against the host's own
# Scintilla/Lexilla headers.
set(NPP_MACOS_DIR      "${CMAKE_SOURCE_DIR}/../../notepad-plus-plus-macos")
set(NPP_PLUGIN_INCLUDE "${NPP_MACOS_DIR}/src")
set(SCINTILLA_INCLUDE  "${NPP_MACOS_DIR}/scintilla/include")
set(LEXILLA_DIR        "${NPP_MACOS_DIR}/lexilla")

add_library(Papyrus SHARED
    src/Papyrus.mm
    src/PapyrusLexer.cpp
    "${LEXILLA_DIR}/lexlib/Accessor.cxx"
    "${LEXILLA_DIR}/lexlib/LexAccessor.cxx"
    "${LEXILLA_DIR}/lexlib/StyleContext.cxx"
    "${LEXILLA_DIR}/lexlib/PropSetSimple.cxx"
    "${LEXILLA_DIR}/lexlib/WordList.cxx"
    "${LEXILLA_DIR}/lexlib/InList.cxx"
    "${LEXILLA_DIR}/lexlib/CharacterSet.cxx"
)
target_include_directories(Papyrus PRIVATE
    src
    ${NPP_PLUGIN_INCLUDE} ${SCINTILLA_INCLUDE}
    "${LEXILLA_DIR}/include" "${LEXILLA_DIR}/lexlib")
target_link_libraries(Papyrus PRIVATE "-framework Cocoa")
target_compile_options(Papyrus PRIVATE
    -Wall -Wno-unused-parameter -fvisibility=hidden
    $<$<COMPILE_LANGUAGE:OBJCXX>:-fobjc-arc>)
set_target_properties(Papyrus PROPERTIES PREFIX "" SUFFIX ".dylib")
target_link_options(Papyrus PRIVATE "-Wl,-current_version,${PROJECT_VERSION}")

set(PLUGIN_INSTALL_DIR "$ENV{HOME}/Library/Application Support/Nextpad++/plugins/Papyrus")
install(TARGETS Papyrus DESTINATION "${PLUGIN_INSTALL_DIR}")
install(FILES resources/Papyrus.xml DESTINATION "${PLUGIN_INSTALL_DIR}/resources")
# The host's external-lexer manager requires plugins/Config/Papyrus.xml at
# plugin load (release zips ship it as a top-level Config/ entry).
install(FILES resources/Papyrus.xml
        DESTINATION "$ENV{HOME}/Library/Application Support/Nextpad++/plugins/Config")
