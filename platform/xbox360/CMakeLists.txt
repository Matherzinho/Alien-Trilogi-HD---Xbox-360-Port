# Alien Trilogy for Xbox 360 (xsdk). Built by build.sh.
cmake_minimum_required(VERSION 3.25)
project(AlienTrilogy360 CXX C ASM)

set(GAME "${CMAKE_CURRENT_LIST_DIR}/../../decompilation/cpp")
file(READ "${GAME}/CMakeLists.txt" UPSTREAM)
string(REGEX MATCH "add_library\\(trilogy_recovered STATIC ([^)]*)\\)" _ "${UPSTREAM}")
separate_arguments(LIB_NAMES UNIX_COMMAND "${CMAKE_MATCH_1}")
list(TRANSFORM LIB_NAMES PREPEND "${GAME}/")

add_library(trilogy_recovered STATIC ${LIB_NAMES})
target_include_directories(trilogy_recovered PUBLIC "${GAME}")
target_compile_features(trilogy_recovered PUBLIC cxx_std_20)
target_compile_options(trilogy_recovered PUBLIC -O2 -fwrapv -ffp-contract=off)

add_executable(at_sim src/sim_main.cpp sim/sim.cpp
    "${GAME}/ExplorerPs1Memory.cpp" "${GAME}/ExplorerAssets.cpp" "${GAME}/ExplorerEnemies.cpp")
target_compile_definitions(at_sim PRIVATE _XBOX_SIM)
target_link_libraries(at_sim PRIVATE trilogy_recovered)
xsdk_add_xex(at_sim NAME "Alien Trilogy logic check")

# The game: the upstream host (menus, HUD, campaign, movies) over our Windows layer, drawn by Xenos.
set(COMPAT "${CMAKE_CURRENT_LIST_DIR}/../compat")
set(HOST LevelExplorer ExplorerPs1Memory ExplorerCoop ExplorerController ExplorerEnemies ExplorerAssets ExplorerAudio
    ExplorerHud ExplorerLogic ExplorerLighting ExplorerPickups ExplorerObjects ExplorerMission ExplorerMenu ExplorerPresentation)
list(TRANSFORM HOST PREPEND "${GAME}/")
list(TRANSFORM HOST APPEND ".cpp")
add_executable(alien ${HOST} "${COMPAT}/gdi.cpp" "${COMPAT}/win.cpp" "${COMPAT}/compress.cpp"
    src/plat_xbox.cpp src/xbox_gpu.cpp)
target_include_directories(alien PRIVATE "${COMPAT}" src)
target_link_libraries(alien PRIVATE trilogy_recovered)
target_compile_definitions(alien PRIVATE _XBOX_PROFILE)
# Profile-guided build: PGO=gen records counters on the console (src/pgo.cpp), PGO=use builds with them.
if(ALIEN_PGO STREQUAL "gen")
  foreach(t alien trilogy_recovered)
    target_compile_options(${t} PRIVATE -fprofile-arcs -fprofile-info-section=gcov_info)
  endforeach()
  target_sources(alien PRIVATE src/pgo.cpp)
  target_compile_definitions(alien PRIVATE ALIEN_PGO_GEN)
  target_link_libraries(trilogy_recovered PUBLIC gcov)
elseif(ALIEN_PGO STREQUAL "use")
  foreach(t alien trilogy_recovered)
    target_compile_options(${t} PRIVATE -fprofile-use -fprofile-partial-training -Wno-missing-profile -Wno-coverage-mismatch)
  endforeach()
endif()
set_source_files_properties(${HOST} PROPERTIES COMPILE_OPTIONS "-w;-fno-math-errno;-fno-trapping-math")
xsdk_add_shaders(alien src/world.vert src/world.frag src/world_neutral.frag)
xsdk_add_xex(alien NAME "Alien Trilogy")
