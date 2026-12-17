# Linux port: reuse the portable pre-Metal engine with SDL2, desktop OpenGL,
# FreeType and mpg123. Separate from upstream platform build files.
cmake_minimum_required(VERSION 3.20)
project(LithtechLinux CXX C)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type")
if(NOT CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    message(FATAL_ERROR "Use clang/clang++ (on Bookworm: clang-16/clang++-16)")
endif()
set(CMAKE_CXX_FLAGS_RELEASE "-O2 -DNDEBUG")
set(CMAKE_C_FLAGS_RELEASE "-O2 -DNDEBUG")
find_package(PkgConfig REQUIRED)
pkg_check_modules(SDL2 REQUIRED IMPORTED_TARGET sdl2)
pkg_check_modules(FREETYPE REQUIRED IMPORTED_TARGET freetype2)
pkg_check_modules(MPG123 REQUIRED IMPORTED_TARGET libmpg123)
find_package(OpenGL REQUIRED)
find_package(Threads REQUIRED)
set(ENABLE_D3D OFF)
set(ENABLE_DIRECTX OFF)

# The vendored sub-CMakeLists declare cmake_minimum_required(3.5); allow them.
set(CMAKE_POLICY_VERSION_MINIMUM 3.5)

# ⚠️ NO Debug CONFIGURATION ON THE MULTI-CONFIG (Xcode) GENERATOR.
#
# Xcode builds Debug by default, so a fresh ⌘B used to fail immediately — and
# Debug is not a supported configuration for this port:
#
#  * `_DEBUG` pulls in Win32-only debug code (stacktrace.h's <imagehlp.h>, the
#    UberAssert clipboard/_CrtDbgReport tail). Those two are now guarded, but
#  * it still fails to LINK: GetFrameStats, CountPercent::In/Out/Clear and
#    CUIDebug::DebugPrint are Debug-only diagnostics that this port never
#    implemented, and
#  * more fundamentally, the port compiles asserts OUT on purpose for retail
#    parity — the game code is full of diagnostic asserts that were never
#    executed at retail and that abort here.
#
# RelWithDebInfo is the useful middle: full symbols for crash reports, but the
# retail `_FINAL` code path. Re-add "Debug" here if you ever want to take the
# link errors on.
if(CMAKE_CONFIGURATION_TYPES)
	set(CMAKE_CONFIGURATION_TYPES "Release;RelWithDebInfo" CACHE STRING "" FORCE)
endif()

set(CMAKE_CXX_STANDARD 14)
set(CMAKE_CXX_STANDARD_REQUIRED OFF)
set(CMAKE_C_STANDARD 11)

# This engine targets little-endian 64-bit (arm64/x86_64). No 32-bit on macOS.
# The codebase uses _LINUX/__LINUX as its generic "not-Windows / POSIX" gate, so
# we join that path on macOS and special-case the genuinely Linux-only bits via
# __APPLE__ (predefined by clang). LT_MACOS marks our own divergences.
add_compile_definitions(_LINUX __LINUX LT_MACOS LT_LINUX_PORT GL_GLEXT_PROTOTYPES)
add_compile_definitions($<IF:$<CONFIG:Debug>,_DEBUG,_FINAL>)
# Retail parity: NOLF2 shipped with assert() compiled out. The game code is full
# of diagnostic asserts (e.g. LTStrCpy truncation) that abort our build but were
# never executed at retail. Real faults still surface via signals/lldb.
add_compile_definitions($<$<NOT:$<CONFIG:Debug>>:NDEBUG>)

get_filename_component(ROOT "${CMAKE_CURRENT_SOURCE_DIR}/.." ABSOLUTE)
find_package(Python3 REQUIRED COMPONENTS Interpreter)
execute_process(COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/make-vfs.py ${ROOT} ${CMAKE_BINARY_DIR}/case-vfs.json RESULT_VARIABLE overlay_status)
if(NOT overlay_status EQUAL 0)
    message(FATAL_ERROR "Unable to generate case-insensitive include mapping")
endif()
add_compile_options(-ivfsoverlay ${CMAKE_BINARY_DIR}/case-vfs.json)
# Force-include the MSVC CRT compat shim into every TU (stricmp, _strupr, ...).
add_compile_options(-include ${ROOT}/macbuild/compat/msvc_crt_compat.h)

# Old (2003-era) code: relax a few clang errors that were warnings back then.
add_compile_options(
	-fdeclspec                  # accept __declspec(dllexport/import/...) on clang
	-fshort-wchar               # 16-bit wchar_t (NOLF/Win assume it; macOS native is 32-bit)
    -fsigned-char
	-fno-strict-aliasing
	-Wno-deprecated-declarations
	-Wno-writable-strings        # string literal -> char*
	-Wno-c++11-narrowing
	-Wno-invalid-offsetof
	-Wno-register
	-Wno-address-of-temporary   # old code passes &LTVector(...) temporaries
	-Wno-return-type
)

get_filename_component(ROOT "${CMAKE_CURRENT_SOURCE_DIR}/.." ABSOLUTE)
# compat/ first: provides the macOS <windows.h> shim (and friends).
include_directories(${ROOT}/macbuild/compat)
include_directories(${ROOT}/sdk/inc)

# --- Foundation (Phase 0) ---
add_subdirectory(${ROOT}/libs/zlib     ${CMAKE_BINARY_DIR}/zlib)
add_subdirectory(${ROOT}/libs/lith     ${CMAKE_BINARY_DIR}/lith)
add_subdirectory(${ROOT}/libs/stdlith  ${CMAKE_BINARY_DIR}/stdlith)
add_subdirectory(${ROOT}/libs/ltmem    ${CMAKE_BINARY_DIR}/ltmem)
add_subdirectory(${ROOT}/libs/rezmgr   ${CMAKE_BINARY_DIR}/rezmgr)
target_link_libraries(Lib_RezMgr Lib_Lith Lib_StdLith)

# --- Next-tier support libs (exercise the windows.h shim) ---
add_subdirectory(${ROOT}/libs/MFCStub  ${CMAKE_BINARY_DIR}/MFCStub)
add_subdirectory(${ROOT}/libs/CryptMgr ${CMAKE_BINARY_DIR}/CryptMgr)
add_subdirectory(${ROOT}/libs/ButeMgr  ${CMAKE_BINARY_DIR}/ButeMgr)
target_link_libraries(ButeMgr Lib_StdLith)
add_subdirectory(${ROOT}/libs/LTGUIMgr ${CMAKE_BINARY_DIR}/LTGUIMgr)
# --- Phase 3 prereq libs (needed by the game DLLs) ---
add_subdirectory(${ROOT}/libs/RegMgr    ${CMAKE_BINARY_DIR}/RegMgr)   # Win32 registry -> winreg.h stub (config uses defaults)
add_subdirectory(${ROOT}/libs/ServerDir ${CMAKE_BINARY_DIR}/ServerDir) # WON/Titan online -> NULL-factory stub (single-player)
# --- Engine support libs ---
add_subdirectory(${ROOT}/runtime/info  ${CMAKE_BINARY_DIR}/info)
add_subdirectory(${ROOT}/runtime/sound ${CMAKE_BINARY_DIR}/sound)
add_subdirectory(${ROOT}/runtime/ui    ${CMAKE_BINARY_DIR}/ui)

# --- Engine server (DLL_Server) -- has a non-WIN32 (linux) sys path ---
add_subdirectory(${ROOT}/runtime/server ${CMAKE_BINARY_DIR}/server)

# --- Engine client (EXE_Lithtech) -- platform shell; portables swapped to linux ---
add_subdirectory(${ROOT}/runtime/client ${CMAKE_BINARY_DIR}/client)

# --- macOS platform shell (Phase 1): Cocoa + OpenGL window + client bridge ---
target_sources(EXE_Lithtech PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/sdl_window.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/sdl_input.cpp
    ${ROOT}/runtime/kernel/src/sys/macos/macos_client.cpp
    ${ROOT}/runtime/kernel/src/sys/macos/macos_clientshell.cpp   # null IClientShell (Phase 1 bring-up)
    ${ROOT}/runtime/kernel/src/sys/macos/macos_cres.cpp          # cres.dll PE string resources (game UI text)
    ${ROOT}/runtime/kernel/src/sys/macos/macos_music.cpp         # interactive music (.SGT wave-track scheduler)
    ${ROOT}/runtime/render_a/src/sys/nulldib/nullrender.cpp   # renderer front-end (rdll_RenderDLLSetup)
    ${ROOT}/runtime/render_a/src/sys/gl/gl_worlddata.cpp      # Phase-2 GL world loader/draw
    ${ROOT}/runtime/render_a/src/sys/gl/gl_texture.cpp        # Phase-2 GL DTX texture upload
    ${ROOT}/runtime/render_a/src/sys/gl/gl_model.cpp          # Phase-2 GL model meshes + draw
    ${ROOT}/runtime/render_a/src/sys/gl/gl_drawprim.cpp       # Phase-2 GL ILTDrawPrim (2D/console; replaced macos_nulldrawprim)
    ${ROOT}/runtime/render_a/src/sys/gl/gl_renderstyle.cpp    # Phase-2 GL render styles (authored model render state)
    ${ROOT}/runtime/render_a/src/sys/gl/gl_convar.cpp         # renderer console vars (rendererconsolevars.h) -> engine console
    ${ROOT}/runtime/render_a/src/sys/gl/gl_polygrid.cpp       # OT_POLYGRID (water, ice) height-field draw
    ${ROOT}/runtime/render_a/src/sys/gl/gl_particles.cpp      # OT_PARTICLESYSTEM (fire, smoke, waterfall)
    ${ROOT}/runtime/sound/src/sys/macos/s_coreaudio.cpp       # Phase-3 CoreAudio ILTSoundSys (registers the sound factory)
    ${ROOT}/runtime/render_b/src/sys/d3d/d3dtexinterface.cpp) # ILTTexInterface (renderer-agnostic; console font/UI textures)
# -g on the ENGINE as well as the game DLLs. Asserts are compiled out (NDEBUG,
# §5), so crashes arrive as bare signals and the backtrace IS the diagnosis —
# without this, engine frames resolve to a symbol but no source line, which for
# something like CheapLTLink::Remove (a force_inline in a header, called from
# dozens of places) tells you almost nothing. Costs binary size, not speed.
target_compile_options(EXE_Lithtech PRIVATE -g)

target_include_directories(EXE_Lithtech PRIVATE
    ${ROOT}/runtime/kernel/src/sys/macos
    ${ROOT}/runtime/render_a/src/sys/d3d   # d3d_device/texture/renderstatemgr/rendererframestats.h (vs the d3d9 stub)
    ${ROOT}/runtime/render_a/src
    ${ROOT}/runtime/render_b/src           # gendrawprim.h (CGenDrawPrim base for the GL drawprim)
    ${ROOT}/runtime/render_b/src/sys/d3d)  # d3dtexinterface.h
# CoreText/CoreGraphics: CUIVectorFont rasterizes the game's TTF UI fonts
# (runtime/ui/src/cuivectorfont.cpp — the macOS replacement for Win32 GDI).
set_target_properties(EXE_Lithtech PROPERTIES ENABLE_EXPORTS ON)
target_link_libraries(EXE_Lithtech PkgConfig::SDL2 OpenGL::GL PkgConfig::MPG123 PkgConfig::FREETYPE Threads::Threads ${CMAKE_DL_LIBS})
target_link_libraries(Lib_UI PkgConfig::FREETYPE)
target_link_libraries(DLL_Server Threads::Threads ${CMAKE_DL_LIBS})


# --- Game DLLs (Phase 3): the real game logic the engine loads. NOLF2 = "TO2". ---
add_subdirectory(${ROOT}/NOLF2/ObjectDLL/TO2 ${CMAKE_BINARY_DIR}/ObjectDLL)  # -> Object.lto (server game logic)
# Upstream omitted the generated lexer/parser .o text files from Git.
find_package(BISON REQUIRED)
find_package(FLEX REQUIRED)
set(ANIM_DIR ${ROOT}/NOLF2/ObjectDLL/ObjectShared)
set(ANIM_GEN ${CMAKE_BINARY_DIR}/animation-generated)
file(MAKE_DIRECTORY ${ANIM_GEN})
BISON_TARGET(AnimParser ${ANIM_DIR}/AnimationParse.y ${ANIM_GEN}/AnimationParse.cpp
    DEFINES_FILE ${ANIM_GEN}/AnimationTokens.h COMPILE_FLAGS "-p yyanimation")
FLEX_TARGET(AnimLexer ${ANIM_DIR}/AnimationLex.l ${ANIM_GEN}/AnimationLex.cpp
    COMPILE_FLAGS "-Pyyanimation")
ADD_FLEX_BISON_DEPENDENCY(AnimLexer AnimParser)
add_custom_target(generate_animation DEPENDS ${BISON_AnimParser_OUTPUTS} ${FLEX_AnimLexer_OUTPUTS})
add_dependencies(NOLF2_ObjectDLL generate_animation)
set_source_files_properties(${BISON_AnimParser_OUTPUTS} ${FLEX_AnimLexer_OUTPUTS} TARGET_DIRECTORY NOLF2_ObjectDLL PROPERTIES GENERATED TRUE)
get_target_property(obj_sources NOLF2_ObjectDLL SOURCES)
list(REMOVE_ITEM obj_sources ../ObjectShared/AnimationLex.cpp ../ObjectShared/AnimationParse.cpp)
set_property(TARGET NOLF2_ObjectDLL PROPERTY SOURCES "${obj_sources}")
target_sources(NOLF2_ObjectDLL PRIVATE ${BISON_AnimParser_OUTPUTS} ${FLEX_AnimLexer_OUTPUTS})
target_include_directories(NOLF2_ObjectDLL PRIVATE ${ANIM_GEN})
# The game code leans on MSVC extensions; -fms-extensions helps with the mild
# ones. Do NOT add -fms-compatibility: it stops defining __GNUC__ and un-keywords
# char16_t/char32_t, which poisons the macOS system headers (va_list/unistd/...).
# Forward-declared enums (the big MSVC-ism) are instead fixed in-source by giving
# them a fixed underlying type (enum X : int) — standard C++11.
# -Wno-invalid-token-paste: MSVC's preprocessor pastes then RE-LEXES, so pastes
# that form no single valid token (e.g. `name ## (`) are fine there; with
# -fms-extensions clang accepts them too once the diagnostic is disabled.
target_compile_options(NOLF2_ObjectDLL PRIVATE -fms-extensions -Wno-invalid-token-paste -g)
add_subdirectory(${ROOT}/NOLF2/ClientShellDLL/TO2 ${CMAKE_BINARY_DIR}/ClientShellDLL)  # -> CShell (client game logic)
target_compile_options(NOLF2_ClientShellDLL PRIVATE -fms-extensions -Wno-invalid-token-paste -g)

# --- ClientFX (Phase 4): the effect library. Waterfalls, mist, smoke, spray,
# sparks, muzzle flashes and the menu background art are all ClientFX effects
# (level data references them by name via SpecialFX objects' FxName property).
# Retail ships it as Game/CLIENTFX.FXD, a Win32 DLL, loaded by
# CClientFXDB::LoadFxDll() -- which is wrapped entirely in #ifdef WIN32 and so
# was a silent no-op here, leaving m_nNumEffectTypes = 0 and every effect lookup
# missing. We build it as a normal dylib and dlopen it (see ClientFXDB.cpp).
# NOTE deliberately NOT named ClientFx.fxd: the retail Win32 CLIENTFX.FXD sits in
# the same game directory and the names would collide.
add_subdirectory(${ROOT}/NOLF2/ClientFxDLL ${CMAKE_BINARY_DIR}/ClientFxDLL)
set_target_properties(NOLF2_ClientFXDLL PROPERTIES OUTPUT_NAME ClientFx SUFFIX .so)
target_compile_options(NOLF2_ClientFXDLL PRIVATE -fms-extensions -Wno-invalid-token-paste)

# ⚠️ EACH GAME MODULE MUST BE A CLOSED WORLD (Windows DLL semantics).
# libObject.lto and libCShell.dylib are built from a large amount of the SAME
# source (NOLF2/Shared/*: FXButeMgr, WeaponMgr, ModelButeMgr, ... each with its
# own g_p* singleton pointer). On Windows those are two independent DLLs with
# private copies. On macOS, dyld COALESCES weak definitions — C++ template
# instantiations, inline functions and some vtables — across every loaded image
# regardless of two-level namespace: the first image loaded wins for ALL of
# them. libCShell is dlopen'd before libObject, so the server's
# `debug_new(CFXButeMgr)` (= the template `debug_new_fn<CFXButeMgr>`) resolved
# to the CLIENT's instantiation, constructing the server's object with the
# CLIENT's vtable. Its virtual Init() then ran client code, saw the CLIENT's
# already-set g_pFXButeMgr, and bailed — killing every "New Game" mission load.
# Exporting only the engine's dlsym entry points makes everything else private
# to its image, which is exactly the Windows model. Do NOT widen these lists.
foreach(pair IN ITEMS "NOLF2_ObjectDLL;object" "NOLF2_ClientShellDLL;cshell" "NOLF2_ClientFXDLL;clientfx")
    list(GET pair 0 target)
    list(GET pair 1 name)
    set(map "${CMAKE_CURRENT_SOURCE_DIR}/exports_${name}.map")
    target_link_options(${target} PRIVATE "LINKER:--version-script=${map}" "LINKER:-Bsymbolic" "LINKER:--no-undefined")
    target_link_libraries(${target} ${CMAKE_DL_LIBS} Threads::Threads)
    set_property(TARGET ${target} APPEND PROPERTY LINK_DEPENDS "${map}")
endforeach()
