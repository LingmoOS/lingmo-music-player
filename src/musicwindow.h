// SPDX-FileCopyrightText: 2026 LingmoOS Contributors
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The music player window: a playlist on the left and the current track on
// the right, with transport controls, a seek bar, volume and loop, all driving
// the libmpv-backed AudioPlayer and exposed through MPRIS.

#pragma once

#include "audioplayer.h"
#include "mprisserver.h"

#include "base/signal.h"
#include "ui/geometry.h"

#include <memory>
#include <string>
#include <vector>

namespace Lingmo::ui {
class Window;
class View;
class Label;
class HeaderButton;
class Menu;
class Slider;
class WindowHeader;
class AboutDialog;
class RoundImageButton;
}

namespace music {

class MusicWindow
{
public:
    explicit MusicWindow(std::vector<std::string> files = {});
    ~MusicWindow();

    MusicWindow(const MusicWindow&) = delete;
    MusicWindow& operator=(const MusicWindow&) = delete;

    void show();
    void showAbout();
    void layoutContent(const Lingmo::ui::RectF& area);

    Lingmo::ui::Window& window() const { return *m_window; }

private:
    void playTrack(int index);
    void next();
    void previous();
    void refreshPlaylist();
    void refreshNowPlaying();
    void showMenu();

    std::vector<std::string> m_files;
    int m_current = -1;

    AudioPlayer m_player;
    std::unique_ptr<MprisServer> m_mpris;

    std::unique_ptr<Lingmo::ui::Window> m_window;
    Lingmo::ui::View* m_root = nullptr;
    Lingmo::ui::View* m_playlist = nullptr;
    Lingmo::ui::Label* m_appTitle = nullptr;
    Lingmo::ui::WindowHeader* m_header = nullptr;
    Lingmo::ui::HeaderButton* m_menuButton = nullptr;

    // The now-playing glass panel and its contents.
    Lingmo::ui::View* m_nowPlaying = nullptr;
    Lingmo::ui::View* m_artwork = nullptr;       // the album-art placeholder plate
    Lingmo::ui::Label* m_artworkGlyph = nullptr; // the note glyph on the artwork
    Lingmo::ui::Label* m_title = nullptr;
    Lingmo::ui::Label* m_artist = nullptr;
    Lingmo::ui::Label* m_positionLabel = nullptr;
    Lingmo::ui::Label* m_durationLabel = nullptr;
    Lingmo::ui::Slider* m_seek = nullptr;
    Lingmo::ui::RoundImageButton* m_previousButton = nullptr;
    Lingmo::ui::RoundImageButton* m_playButton = nullptr;
    Lingmo::ui::RoundImageButton* m_nextButton = nullptr;
    Lingmo::ui::Label* m_volumeLabel = nullptr;
    Lingmo::ui::Slider* m_volume = nullptr;
    Lingmo::ui::RoundImageButton* m_loopButton = nullptr;

    std::unique_ptr<Lingmo::ui::Menu> m_localMenu;
    std::unique_ptr<Lingmo::ui::AboutDialog> m_about;
    std::unique_ptr<class GlobalMenu> m_menu;
    Lingmo::base::Subscription m_menuSubscription;
};

} // namespace music
