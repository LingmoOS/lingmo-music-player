# SPDX-FileCopyrightText: 2026 LingmoOS Contributors
# SPDX-License-Identifier: GPL-3.0-or-later

add_executable(lingmo-music-player-capture capture.cpp)
target_include_directories(lingmo-music-player-capture PRIVATE ${PROJECT_SOURCE_DIR}/src)
target_link_libraries(lingmo-music-player-capture PRIVATE music-ui Lingmo::SDK)

add_test(NAME music-player-preview
         COMMAND lingmo-music-player-capture ${CMAKE_CURRENT_BINARY_DIR}/preview)
