cmake_minimum_required(VERSION 3.25)
project(wtl LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(SRC ${CMAKE_CURRENT_SOURCE_DIR}/../../src)
set(COMPAT ${CMAKE_CURRENT_SOURCE_DIR}/compat)

# ---------------------------------------------------------------- compat lib
add_library(wtl_compat STATIC compat/kernel32_shim.cpp)
target_include_directories(wtl_compat SYSTEM PUBLIC ${COMPAT})

find_package(PkgConfig REQUIRED)
pkg_check_modules(ICU REQUIRED IMPORTED_TARGET icu-uc icu-i18n)

# ---------------------------------------------------------------- engine
add_library(wtl_engine STATIC
    # buffer
    ${SRC}/buffer/out/OutputCell.cpp
    ${SRC}/buffer/out/OutputCellIterator.cpp
    ${SRC}/buffer/out/OutputCellRect.cpp
    ${SRC}/buffer/out/OutputCellView.cpp
    ${SRC}/buffer/out/Row.cpp
    ${SRC}/buffer/out/TextAttribute.cpp
    ${SRC}/buffer/out/TextColor.cpp
    ${SRC}/buffer/out/ImageSlice.cpp
    ${SRC}/buffer/out/cursor.cpp
    ${SRC}/buffer/out/search.cpp
    ${SRC}/buffer/out/textBuffer.cpp
    ${SRC}/buffer/out/textBufferCellIterator.cpp
    ${SRC}/buffer/out/textBufferTextIterator.cpp
    ${SRC}/buffer/out/UTextAdapter.cpp
    # parser
    ${SRC}/terminal/parser/stateMachine.cpp
    ${SRC}/terminal/parser/InputStateMachineEngine.cpp
    ${SRC}/terminal/parser/OutputStateMachineEngine.cpp
    ${SRC}/terminal/parser/base64.cpp
    ${SRC}/terminal/parser/tracing.cpp
    # adapter
    ${SRC}/terminal/adapter/adaptDispatch.cpp
    ${SRC}/terminal/adapter/adaptDispatchGraphics.cpp
    ${SRC}/terminal/adapter/MacroBuffer.cpp
    ${SRC}/terminal/adapter/PageManager.cpp
    ${SRC}/terminal/adapter/SixelParser.cpp
    ${SRC}/terminal/adapter/terminalOutput.cpp
    ${SRC}/terminal/adapter/FontBuffer.cpp
    # input
    ${SRC}/terminal/input/mouseInput.cpp
    ${SRC}/terminal/input/terminalInput.cpp
    ${SRC}/terminal/input/TestHook.cpp
    # renderer base
    ${SRC}/renderer/base/CSSLengthPercentage.cpp
    ${SRC}/renderer/base/FontInfoBase.cpp
    ${SRC}/renderer/base/FontInfoDesired.cpp
    ${SRC}/renderer/base/FontResource.cpp
    ${SRC}/renderer/base/RenderEngineBase.cpp
    ${SRC}/renderer/base/RenderSettings.cpp
    ${SRC}/renderer/base/fontinfo.cpp
    ${SRC}/renderer/base/renderer.cpp
    # types (engine-relevant)
    ${SRC}/types/CodepointWidthDetector.cpp
    ${SRC}/types/ColorFix.cpp
    ${SRC}/types/GlyphWidth.cpp
    ${SRC}/types/colorTable.cpp
    ${SRC}/types/convert.cpp
    ${SRC}/types/sgrStack.cpp
    ${SRC}/types/utils.cpp
    ${SRC}/types/viewport.cpp
    # terminal core
    ${SRC}/cascadia/TerminalCore/Terminal.cpp
    ${SRC}/cascadia/TerminalCore/TerminalApi.cpp
    ${SRC}/cascadia/TerminalCore/TerminalSelection.cpp
    ${SRC}/cascadia/TerminalCore/terminalrenderdata.cpp
)

target_include_directories(wtl_engine SYSTEM PUBLIC
    ${COMPAT}
    ${COMPAT}/nlohmann_stub
    ${SRC}/inc
    ${SRC}/../oss/chromium
    ${SRC}/../oss/interval_tree
)
target_include_directories(wtl_engine PUBLIC ${SRC}/cascadia/TerminalCore)
target_link_libraries(wtl_engine PUBLIC wtl_compat PkgConfig::ICU)
target_compile_options(wtl_engine PRIVATE -fno-strict-aliasing -w -march=x86-64-v3 -include wt_features.h)

# ---------------------------------------------------------------- headless demo
add_executable(wtl_demo wtl_demo.cpp)
target_include_directories(wtl_demo PRIVATE \/cascadia/TerminalCore)
target_compile_options(wtl_demo PRIVATE -w)
target_link_libraries(wtl_demo PRIVATE wtl_engine wtl_compat util)

# ---------------------------------------------------------------- GUI (X11 + Xft)
find_package(X11 REQUIRED)
add_executable(wtl_gui wtl_gui.cpp)
target_include_directories(wtl_gui SYSTEM PRIVATE /usr/include/freetype2 ${X11_INCLUDE_DIR})
target_compile_options(wtl_gui PRIVATE -w -march=x86-64-v3 -include wt_features.h)
target_link_libraries(wtl_gui PRIVATE wtl_engine wtl_compat ${X11_X11_LIB} ${X11_Xft_LIB} util fmt)
