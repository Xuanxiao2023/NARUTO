# CMake generated Testfile for 
# Source directory: D:/Harness/Game/NARUTO
# Build directory: D:/Harness/Game/NARUTO/build
# 
# This file includes the relevant testing commands required for 
# testing this directory and lists subdirectories to be tested as well.
add_test(naruto_battle_smoke "D:/Harness/Game/NARUTO/build/test_battle.exe" "--cards" "D:/Harness/Game/NARUTO/data/cards.json")
set_tests_properties(naruto_battle_smoke PROPERTIES  _BACKTRACE_TRIPLES "D:/Harness/Game/NARUTO/CMakeLists.txt;46;add_test;D:/Harness/Game/NARUTO/CMakeLists.txt;0;")
add_test(naruto_enemy_ai "D:/Harness/Game/NARUTO/build/test_enemy_ai.exe" "--cards" "D:/Harness/Game/NARUTO/data/cards.json" "--tokens" "D:/Harness/Game/NARUTO/data/tokens.json" "--enemies" "D:/Harness/Game/NARUTO/data/enemies.json")
set_tests_properties(naruto_enemy_ai PROPERTIES  _BACKTRACE_TRIPLES "D:/Harness/Game/NARUTO/CMakeLists.txt;51;add_test;D:/Harness/Game/NARUTO/CMakeLists.txt;0;")
add_test(naruto_cli_smoke "C:/msys64/ucrt64/bin/cmake.exe" "-E" "env" "NARUTO_CLI=D:/Harness/Game/NARUTO/build/naruto_cli.exe" "NARUTO_CARDS=D:/Harness/Game/NARUTO/data/cards.json" "NARUTO_ENEMIES=D:/Harness/Game/NARUTO/data/enemies.json" "NARUTO_TOKENS=D:/Harness/Game/NARUTO/data/tokens.json" "C:/Users/32288/AppData/Local/Programs/Python/Python313/python.exe" "D:/Harness/Game/NARUTO/python/test_engine_bridge.py")
set_tests_properties(naruto_cli_smoke PROPERTIES  _BACKTRACE_TRIPLES "D:/Harness/Game/NARUTO/CMakeLists.txt;58;add_test;D:/Harness/Game/NARUTO/CMakeLists.txt;0;")
add_test(naruto_campaign_unit "C:/Users/32288/AppData/Local/Programs/Python/Python313/python.exe" "D:/Harness/Game/NARUTO/python/test_campaign.py")
set_tests_properties(naruto_campaign_unit PROPERTIES  _BACKTRACE_TRIPLES "D:/Harness/Game/NARUTO/CMakeLists.txt;64;add_test;D:/Harness/Game/NARUTO/CMakeLists.txt;0;")
add_test(naruto_campaign_engine "C:/msys64/ucrt64/bin/cmake.exe" "-E" "env" "NARUTO_CLI=D:/Harness/Game/NARUTO/build/naruto_cli.exe" "NARUTO_CARDS=D:/Harness/Game/NARUTO/data/cards.json" "NARUTO_ENEMIES=D:/Harness/Game/NARUTO/data/enemies.json" "NARUTO_TOKENS=D:/Harness/Game/NARUTO/data/tokens.json" "C:/Users/32288/AppData/Local/Programs/Python/Python313/python.exe" "D:/Harness/Game/NARUTO/python/test_campaign_integration.py")
set_tests_properties(naruto_campaign_engine PROPERTIES  _BACKTRACE_TRIPLES "D:/Harness/Game/NARUTO/CMakeLists.txt;66;add_test;D:/Harness/Game/NARUTO/CMakeLists.txt;0;")
add_test(naruto_node_cli_smoke "C:/Users/32288/AppData/Roaming/fnm/node-versions/v26.13.1/installation/npm.cmd" "test")
set_tests_properties(naruto_node_cli_smoke PROPERTIES  WORKING_DIRECTORY "D:/Harness/Game/NARUTO/node_cli" _BACKTRACE_TRIPLES "D:/Harness/Game/NARUTO/CMakeLists.txt;76;add_test;D:/Harness/Game/NARUTO/CMakeLists.txt;0;")
add_test(naruto_tui_render "C:/Users/32288/AppData/Roaming/fnm/node-versions/v26.13.1/installation/node.exe" "tui_render_test.js")
set_tests_properties(naruto_tui_render PROPERTIES  WORKING_DIRECTORY "D:/Harness/Game/NARUTO/node_cli" _BACKTRACE_TRIPLES "D:/Harness/Game/NARUTO/CMakeLists.txt;80;add_test;D:/Harness/Game/NARUTO/CMakeLists.txt;0;")
add_test(naruto_web_smoke "C:/Users/32288/AppData/Roaming/fnm/node-versions/v26.13.1/installation/node.exe" "web_smoke_test.js")
set_tests_properties(naruto_web_smoke PROPERTIES  WORKING_DIRECTORY "D:/Harness/Game/NARUTO/node_cli" _BACKTRACE_TRIPLES "D:/Harness/Game/NARUTO/CMakeLists.txt;83;add_test;D:/Harness/Game/NARUTO/CMakeLists.txt;0;")
