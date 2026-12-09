# ULANA for Oblivion: the xOBSE plugin (ULANA.dll, 32-bit) and its tests.
# SPDX-License-Identifier: MIT
cmake_minimum_required(VERSION 3.21)
project(ULANA VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_SIZEOF_VOID_P EQUAL 4)
	message(FATAL_ERROR "Oblivion is a 32-bit game: configure with an x86 toolchain (vcvars32, or the 'release' preset from tools\build.ps1)")
endif()

# ---- ULANA SDK (third_party/ulana_sdk, see VERSION.txt) ----
set(ULANA_SDK_TESTS OFF CACHE BOOL "" FORCE)
set(ULANA_SDK_EXAMPLES OFF CACHE BOOL "" FORCE)
add_subdirectory(third_party/ulana_sdk ulana_sdk)

# ---- the mod without the game: core, link, features (no game API; unit and scenario tested) ----
add_library(ulana_mod STATIC
	src/core/Facts.cpp
	src/core/Keys.cpp
	src/core/LipTrack.cpp
	src/core/Log.cpp
	src/core/Manifest.cpp
	src/core/Messages.cpp
	src/core/Roster.cpp
	src/core/Session.cpp
	src/core/Settings.cpp
	src/core/Texts.cpp
	src/core/Wav.cpp
	src/core/WorldContext.cpp
	src/link/Link.cpp
	src/link/State.cpp
	src/features/Actions.cpp
	src/features/AutoStart.cpp
	src/features/Characters.cpp
	src/features/Commands.cpp
	src/features/Display.cpp
	src/features/Events.cpp
	src/features/ExternalEvents.cpp
	src/features/GamePause.cpp
	src/features/InputState.cpp
	src/features/Lifecycle.cpp
	src/features/Membership.cpp
	src/features/Notifications.cpp
	src/features/Pause.cpp
	src/features/Positions.cpp
	src/features/RosterSync.cpp
	src/features/Runtime.cpp
	src/features/Speech.cpp
	src/features/Subtitles.cpp
	src/features/Target.cpp
	src/features/VanillaLines.cpp
	src/features/WorldContext.cpp
)
target_include_directories(ulana_mod PUBLIC src third_party/ulana_sdk/third_party)
target_compile_definitions(ulana_mod PUBLIC NOMINMAX WIN32_LEAN_AND_MEAN)
target_link_libraries(ulana_mod PUBLIC ulana_sdk)
if(MSVC)
	target_compile_options(ulana_mod PRIVATE /W4 /utf-8)
endif()

# ---- tests (no game) ----
option(ULANA_TESTS "Build the unit and scenario tests" ON)
if(ULANA_TESTS)
	add_executable(unit_tests tests/unit/unit_tests.cpp)
	target_link_libraries(unit_tests PRIVATE ulana_mod)
	target_compile_definitions(unit_tests PRIVATE ULANA_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
	add_executable(scenario_tests tests/scenario/scenario.cpp)
	target_link_libraries(scenario_tests PRIVATE ulana_mod)
	if(MSVC)
		target_compile_options(unit_tests PRIVATE /utf-8)
		target_compile_options(scenario_tests PRIVATE /utf-8)
	endif()
endif()

# ---- the plugin: xOBSE's description of Oblivion 1.2.0.416 (its source folder, not copied here) ----
option(ULANA_PLUGIN "Build the xOBSE plugin" ON)
set(OBSE_SOURCE_DIR "$ENV{OBSE_SOURCE_DIR}" CACHE PATH
	"xOBSE's source folder (the one holding common/ and obse/), from the xOBSE source release")
if(ULANA_PLUGIN)
	if(NOT OBSE_SOURCE_DIR)
		message(FATAL_ERROR "xOBSE's source folder unknown: pass -DOBSE_SOURCE_DIR=<folder> or set OBSE_SOURCE_DIR")
	endif()
	if(NOT EXISTS "${OBSE_SOURCE_DIR}/obse/obse/PluginAPI.h")
		message(FATAL_ERROR "xOBSE sources not found in OBSE_SOURCE_DIR=${OBSE_SOURCE_DIR}")
	endif()
	set(OBSE "${OBSE_SOURCE_DIR}/obse/obse")
	file(GLOB OBSE_COMMON_SOURCES "${OBSE_SOURCE_DIR}/common/*.cpp")
	set(OBSE_GAME_SOURCES
		GameActorValues GameAPI GameBSExtraData GameData GameExtraData GameForms GameMenus GameObjects
		GameOSDepend GameProcess GameTasks GameTiles GameTypes NiAPI NiNodes NiRTTI Script Utilities)
	list(TRANSFORM OBSE_GAME_SOURCES PREPEND "${OBSE}/")
	list(TRANSFORM OBSE_GAME_SOURCES APPEND ".cpp")

	# The game's classes, compiled the way xOBSE builds them (its prefix headers forced in, old conformance).
	set(OBSE_FLAGS /FIcommon/IPrefix.h "/FI${CMAKE_CURRENT_SOURCE_DIR}/src/obse/Prefix.h" /FIobse_common/obse_prefix.h
		/permissive /wd4996 /wd4267 /wd4244 /wd4018 /wd4805)
	set(OBSE_DEFINES OBLIVION_VERSION=0x010201A0 OBLIVION _CRT_SECURE_NO_WARNINGS _CRT_NO_VA_START_VALIDATION)
	set(OBSE_INCLUDES "${OBSE_SOURCE_DIR}" "${OBSE_SOURCE_DIR}/obse" "${OBSE}")

	add_library(obse_game STATIC ${OBSE_GAME_SOURCES} ${OBSE_COMMON_SOURCES} "${OBSE_SOURCE_DIR}/obse/obse_common/SafeWrite.cpp")
	set_target_properties(obse_game PROPERTIES CXX_STANDARD 17)
	target_include_directories(obse_game PUBLIC ${OBSE_INCLUDES})
	target_compile_definitions(obse_game PUBLIC ${OBSE_DEFINES})
	target_compile_options(obse_game PRIVATE ${OBSE_FLAGS} /w)
	target_link_libraries(obse_game PUBLIC dbghelp winmm)

	add_library(${PROJECT_NAME} SHARED
		src/entry/main.cpp
		src/game/Combat.cpp
		src/game/Dialogue.cpp
		src/game/DialogueTopics.cpp
		src/game/Engine.cpp
		src/game/Face.cpp
		src/game/Hooks.cpp
		src/game/ModEvents.cpp
		src/game/OblivionAdapter.cpp
		src/game/Powers.cpp
		src/game/Voices.cpp
		src/game/World.cpp
		src/obse/Stubs.cpp
	)
	# The sources that use xOBSE's headers get its prefixes too (xOBSE targets Windows 2000: Voices.cpp, which
	# needs XAudio2 2.9 from Windows 10, does not include them).
	set_source_files_properties(src/entry/main.cpp src/game/Combat.cpp src/game/Dialogue.cpp src/game/DialogueTopics.cpp src/game/Engine.cpp src/game/Face.cpp
		src/game/Hooks.cpp src/game/ModEvents.cpp src/game/OblivionAdapter.cpp src/game/Powers.cpp src/game/World.cpp src/obse/Stubs.cpp
		PROPERTIES COMPILE_OPTIONS "${OBSE_FLAGS}")
	set_source_files_properties(src/game/Voices.cpp PROPERTIES COMPILE_DEFINITIONS "_WIN32_WINNT=0x0A00")
	target_compile_definitions(${PROJECT_NAME} PRIVATE ULANA_MOD_VERSION="${PROJECT_VERSION}")
	target_link_libraries(${PROJECT_NAME} PRIVATE ulana_mod obse_game xaudio2 shell32)
	target_compile_options(${PROJECT_NAME} PRIVATE /utf-8 /W3)
	set_target_properties(${PROJECT_NAME} PROPERTIES OUTPUT_NAME "ULANA")
endif()
