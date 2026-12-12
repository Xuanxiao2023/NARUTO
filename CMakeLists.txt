cmake_minimum_required(VERSION 3.16)

project(NarutoBattleEngine VERSION 0.2.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(NARUTO_BUILD_TESTS "Build the standalone battle smoke-test executable" ON)
# The supported Python integration is the JSON-lines subprocess bridge. The
# pybind11 module is opt-in because MinGW C++ + MSVC CPython can otherwise mix
# incompatible ABIs.
option(NARUTO_BUILD_PYTHON "Build the optional pybind11 module" OFF)

add_library(naruto_core STATIC
	src/Types.cpp
	src/Json.cpp
	src/Card.cpp
	src/BuffSystem.cpp
	src/Entity.cpp
	src/SummonSystem.cpp
	src/EffectSystem.cpp
	src/Enemy.cpp
	src/EnemyAI.cpp
	src/BattleEngine.cpp
)

target_include_directories(naruto_core PUBLIC
	$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
	$<INSTALL_INTERFACE:include>
)

if(MSVC)
	target_compile_options(naruto_core PRIVATE /W4 /permissive-)
else()
	target_compile_options(naruto_core PRIVATE -Wall -Wextra -Wpedantic)
endif()

add_executable(naruto_cli src/naruto_cli.cpp)
target_link_libraries(naruto_cli PRIVATE naruto_core)

if(NARUTO_BUILD_TESTS)
	enable_testing()
	add_executable(test_battle tests/test_battle.cpp)
	target_link_libraries(test_battle PRIVATE naruto_core)
	add_test(NAME naruto_battle_smoke
		COMMAND test_battle --cards "${CMAKE_CURRENT_SOURCE_DIR}/data/cards.json")

	add_executable(test_enemy_ai tests/test_enemy_ai.cpp)
	target_link_libraries(test_enemy_ai PRIVATE naruto_core)
	add_test(NAME naruto_enemy_ai
		COMMAND test_enemy_ai --cards "${CMAKE_CURRENT_SOURCE_DIR}/data/cards.json"
			--tokens "${CMAKE_CURRENT_SOURCE_DIR}/data/tokens.json"
			--enemies "${CMAKE_CURRENT_SOURCE_DIR}/data/enemies.json")

	find_package(Python3 COMPONENTS Interpreter QUIET)
	if(Python3_Interpreter_FOUND)
		add_test(NAME naruto_cli_smoke
			COMMAND ${CMAKE_COMMAND} -E env NARUTO_CLI=$<TARGET_FILE:naruto_cli>
				NARUTO_CARDS=${CMAKE_CURRENT_SOURCE_DIR}/data/cards.json
				NARUTO_ENEMIES=${CMAKE_CURRENT_SOURCE_DIR}/data/enemies.json
				NARUTO_TOKENS=${CMAKE_CURRENT_SOURCE_DIR}/data/tokens.json
				${Python3_EXECUTABLE} "${CMAKE_CURRENT_SOURCE_DIR}/python/test_engine_bridge.py")
		add_test(NAME naruto_campaign_unit
			COMMAND ${Python3_EXECUTABLE} "${CMAKE_CURRENT_SOURCE_DIR}/python/test_campaign.py")
		add_test(NAME naruto_campaign_engine
			COMMAND ${CMAKE_COMMAND} -E env NARUTO_CLI=$<TARGET_FILE:naruto_cli>
				NARUTO_CARDS=${CMAKE_CURRENT_SOURCE_DIR}/data/cards.json
				NARUTO_ENEMIES=${CMAKE_CURRENT_SOURCE_DIR}/data/enemies.json
				NARUTO_TOKENS=${CMAKE_CURRENT_SOURCE_DIR}/data/tokens.json
				${Python3_EXECUTABLE} "${CMAKE_CURRENT_SOURCE_DIR}/python/test_campaign_integration.py")

		find_program(NPM_EXECUTABLE NAMES npm.cmd npm)
		find_program(NODE_EXECUTABLE NAMES node node.exe)
		if(NPM_EXECUTABLE AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/node_cli/node_modules")
			add_test(NAME naruto_node_cli_smoke
				COMMAND "${NPM_EXECUTABLE}" test
				WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/node_cli")
			if(NODE_EXECUTABLE)
				add_test(NAME naruto_tui_render
					COMMAND "${NODE_EXECUTABLE}" tui_render_test.js
					WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/node_cli")
				add_test(NAME naruto_web_smoke
					COMMAND "${NODE_EXECUTABLE}" web_smoke_test.js
					WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/node_cli")
			endif()
		else()
			message(STATUS "npm or node_cli/node_modules not found; Node CLI smoke test is skipped.")
		endif()
	else()
		message(STATUS "Python3 not found; campaign/CLI integration tests are skipped.")
	endif()
endif()

if(NARUTO_BUILD_PYTHON)
	find_package(pybind11 CONFIG QUIET)
	if(pybind11_FOUND)
		pybind11_add_module(naruto_engine python/bindings.cpp)
		target_link_libraries(naruto_engine PRIVATE naruto_core)
		# Keep the generated module next to the Python demo/CLI for convenience.
		set_target_properties(naruto_engine PROPERTIES
			LIBRARY_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/python"
			RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/python")
	else()
		message(WARNING
			"pybind11 was not found. naruto_core and test_battle will still build. "
			"Install it with: python -m pip install pybind11, then configure with "
			"-Dpybind11_DIR=$(python -m pybind11 --cmakedir). "
			"Set -DNARUTO_BUILD_PYTHON=OFF to silence this warning.")
	endif()
endif()


