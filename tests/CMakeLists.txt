# SPDX-FileCopyrightText: 2026 LingmoOS Contributors
# SPDX-License-Identifier: GPL-3.0-or-later

add_executable(lingmo-music-player-capture capture.cpp)
target_include_directories(lingmo-music-player-capture PRIVATE ${PROJECT_SOURCE_DIR}/src)
target_link_libraries(lingmo-music-player-capture PRIVATE music-ui Lingmo::SDK)

add_test(NAME music-player-preview
         COMMAND lingmo-music-player-capture ${CMAKE_CURRENT_BINARY_DIR}/preview)

add_executable(lingmo-music-lyrics-tests lyrics_test.cpp)
target_include_directories(lingmo-music-lyrics-tests PRIVATE ${PROJECT_SOURCE_DIR}/src)
target_link_libraries(lingmo-music-lyrics-tests PRIVATE music-core)
add_test(NAME music-lyrics COMMAND lingmo-music-lyrics-tests)

add_executable(lingmo-music-playback-tests playback_test.cpp)
target_include_directories(lingmo-music-playback-tests PRIVATE ${PROJECT_SOURCE_DIR}/src)
target_link_libraries(lingmo-music-playback-tests PRIVATE music-core)
add_test(NAME music-playback COMMAND lingmo-music-playback-tests)

add_executable(lingmo-music-library-tests library_test.cpp)
target_include_directories(lingmo-music-library-tests PRIVATE ${PROJECT_SOURCE_DIR}/src)
target_link_libraries(lingmo-music-library-tests PRIVATE music-core)
add_test(NAME music-library COMMAND lingmo-music-library-tests)
