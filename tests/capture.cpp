// SPDX-FileCopyrightText: 2026 LingmoOS Contributors
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Headless preview: renders the music player around a few audio files and
// writes PNGs, so the playlist and now-playing layout can be looked at without
// a session. libmpv needs no audio output to load a file's metadata headless.

#include "musicwindow.h"

#include "ui/application.h"
#include "ui/test_input.h"
#include "ui/theme.h"

#include <cstdlib>
#include <filesystem>
#include <string>
#include <vector>

int main(int argc, char** argv)
{
    if (argc < 2)
        return 1;
    const std::string outDir = argv[1];
    std::filesystem::create_directories(outDir);

    std::vector<std::string> files;
    for (int i = 2; i < argc; ++i)
        files.push_back(argv[i]);
    if (files.empty()) {
        files = {"/usr/share/code/resources/app/out/vs/platform/accessibilitySignal/browser/media/diffLineModified.mp3",
                 "/usr/share/code/resources/app/out/vs/platform/accessibilitySignal/browser/media/progress.mp3",
                 "/usr/share/code/resources/app/out/vs/platform/accessibilitySignal/browser/media/terminalBell.mp3"};
    }

    Lingmo::ui::Application app(argc, argv, Lingmo::ui::Application::Platform::Headless);
    Lingmo::ui::TestInput::setGlassAvailable(true);
    Lingmo::ui::Theme::setCurrent(Lingmo::ui::Theme::light());

    music::MusicWindow window(files);
    window.window().setScale(1.0);
    window.show();

    auto& w = window.window();
    for (int i = 0; i < 8; ++i)
        w.grab();
    if (!w.grab().savePng(outDir + "/music-player-light.png"))
        return 2;

    Lingmo::ui::Theme::setCurrent(Lingmo::ui::Theme::dark());
    music::MusicWindow dark(files);
    dark.window().setScale(1.0);
    dark.show();
    auto& dw = dark.window();
    for (int i = 0; i < 8; ++i)
        dw.grab();
    if (!dw.grab().savePng(outDir + "/music-player-dark.png"))
        return 3;

    return 0;
}
