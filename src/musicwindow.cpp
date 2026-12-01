// SPDX-FileCopyrightText: 2026 LingmoOS Contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "musicwindow.h"

#include "globalmenu.h"

#include "base/event_loop.h"
#include "base/i18n.h"
#include "ui/about_dialog.h"
#include "ui/application.h"
#include "ui/color_provider.h"
#include "ui/glass_surface.h"
#include "ui/header_button.h"
#include "ui/label.h"
#include "ui/menu.h"
#include "ui/painter.h"
#include "ui/popup_glass.h"
#include "ui/round_image_button.h"
#include "ui/slider.h"
#include "ui/theme.h"
#include "ui/view.h"
#include "ui/window.h"
#include "ui/window_header.h"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <string>

using Lingmo::I18n::tr;

namespace music {

namespace {

constexpr double kHeaderHeight = 46;
constexpr double kSidebarWidth = 260;

std::string fileNameOf(const std::string& path)
{
    return std::filesystem::path(path).filename().string();
}

std::string formatTime(double seconds)
{
    if (seconds < 0)
        seconds = 0;
    const int total = int(seconds);
    const int minutes = total / 60;
    const int secs = total % 60;
    char buffer[16];
    std::snprintf(buffer, sizeof(buffer), "%d:%02d", minutes, secs);
    return buffer;
}

// The header content: the menu fallback on the right.
class HeaderContent : public Lingmo::ui::View
{
public:
    HeaderContent()
    {
        menu = addChild<Lingmo::ui::HeaderButton>("menu", 32);
        menu->setName("menu-button");
    }

    Lingmo::ui::HeaderButton* menu;

protected:
    void layout() override
    {
        const double height = geometry().height;
        const double right = geometry().width - 8;
        if (menu->isVisible())
            menu->setGeometry({right - 32, (height - 32) / 2, 32, 32});
    }
};

// One playlist row: a track name that shows a lit plate when selected.
class PlaylistRow : public Lingmo::ui::View
{
public:
    explicit PlaylistRow(std::string name, bool selected)
    {
        m_label = addChild<Lingmo::ui::Label>(std::move(name));
        m_label->setFontSize(Lingmo::ui::Theme::current().fontSize());
        m_label->setElide(Lingmo::ui::Label::Elide::Right);
        m_selected = selected;
        updateColor();
        setCursorShape(Lingmo::ui::CursorShape::Pointer);
    }

    void setSelected(bool selected)
    {
        if (m_selected == selected)
            return;
        m_selected = selected;
        updateColor();
        requestPaint();
    }

    std::function<void()> onActivated;

    Lingmo::ui::SizeF sizeHint() const override { return {0, 34}; }
    bool acceptsPointer() const override { return true; }

protected:
    void layout() override
    {
        const Lingmo::ui::RectF rect = localRect();
        m_label->setGeometry({14, 0, std::max(0.0, rect.width - 28), rect.height});
    }

    void paint(Lingmo::ui::Painter& painter) override
    {
        if (!m_selected)
            return;
        const Lingmo::ui::Theme& theme = Lingmo::ui::Theme::current();
        // A raised solid plate for the selected row; the same normal-driven
        // rim as glass, filled with the highlight.
        Lingmo::ui::paintLitPlate(painter, localRect(), theme.smallRadius, Lingmo::ui::Corners::Circular,
                                  Lingmo::ui::color(Lingmo::ui::ColorId::Highlight), 0.5);
    }

    void pointerRelease(const Lingmo::ui::PointerEvent& event) override
    {
        if (localRect().contains(event.position) && event.button == Lingmo::ui::MouseButton::Left && onActivated)
            onActivated();
    }

private:
    void updateColor()
    {
        m_label->setColor(m_selected ? Lingmo::ui::ColorId::HighlightedText : Lingmo::ui::ColorId::Text);
    }

    Lingmo::ui::Label* m_label;
    bool m_selected = false;
};

// The album-art placeholder: a flat, tinted plate carrying a musical note.
// macOS keeps artwork on the content plane — it is content, not a lifted
// glass surface — so this is a solid fill, not glass.
class ArtworkPlate : public Lingmo::ui::View
{
public:
    ArtworkPlate()
    {
        m_glyph = addChild<Lingmo::ui::Label>("♫");
        m_glyph->setFontSize(64);
        m_glyph->setWeight(600);
        m_glyph->setTextAlignment(Lingmo::ui::Label::TextAlignment::Center);
        m_glyph->setColor(Lingmo::ui::ColorId::Text);
    }

    Lingmo::ui::SizeF sizeHint() const override { return {0, 0}; }

protected:
    void layout() override
    {
        m_glyph->setGeometry(localRect());
    }

    void paint(Lingmo::ui::Painter& painter) override
    {
        const Lingmo::ui::Theme& theme = Lingmo::ui::Theme::current();
        // A flat second-background plate; artwork is content, not chrome.
        painter.fillRoundedRect(localRect(), theme.bigRadius, Lingmo::ui::color(Lingmo::ui::ColorId::SecondBackground));
    }

private:
    Lingmo::ui::Label* m_glyph;
};

// The root: header across the top, then the playlist and now-playing columns.
class MusicRoot : public Lingmo::ui::View
{
public:
    MusicRoot(MusicWindow& owner, Lingmo::ui::WindowHeader* header)
        : m_owner(owner)
        , m_header(header)
    {
        setName("music-root");
    }

protected:
    void layout() override
    {
        const Lingmo::ui::RectF rect = localRect();
        m_header->setGeometry({0, 0, rect.width, kHeaderHeight});
        if (Lingmo::ui::Window* surface = window())
            surface->setBackgroundBlur(rect, Lingmo::ui::Theme::current().windowRadius);
        m_owner.layoutContent({0, 0, rect.width, rect.height});
    }

    void paint(Lingmo::ui::Painter& painter) override
    {
        const Lingmo::ui::RectF rect = localRect();
        const Lingmo::ui::Theme& theme = Lingmo::ui::Theme::current();
        const double side = std::min(kSidebarWidth, rect.width);
        const bool glass = window() && window()->backgroundGlassAvailable();
        // macOS 27: the sidebar is a flat, high-transparency background-blur
        // material (not glass refraction), the content is a plain opaque pane,
        // and a single hairline separates them. Both are full-height so the
        // translucent header overlays them instead of becoming a separate band.
        painter.fillRect({side, 0, rect.width - side, rect.height}, theme.background);
        painter.fillRect({0, 0, side, rect.height},
                         theme.secondBackground.withAlpha(glass ? 0.80 : 1.0));
        painter.fillRect({side, 0, 1, rect.height}, theme.text.withAlpha(0.10));
    }

private:
    MusicWindow& m_owner;
    Lingmo::ui::WindowHeader* m_header;
};

} // namespace

MusicWindow::MusicWindow(std::vector<std::string> files)
    : m_files(std::move(files))
    , m_window(std::make_unique<Lingmo::ui::Window>())
{
    m_window->setTitle(tr("Music Player"));
    m_window->setRestoresSize("musicPlayer");
    m_window->setMinimumSize({760, 500});
    m_window->resize({940, 600});

    m_about = std::make_unique<Lingmo::ui::AboutDialog>(m_window.get());
    m_about->setName(tr("Music Player"));
    m_about->setIconSource("lingmo-music-player");
    m_about->setDescription(tr("Play local audio files."));

    m_menu = std::make_unique<GlobalMenu>(Lingmo::ui::Application::instance()->sessionBus(), [this](int32_t id) {
        if (id == 4) { // About
            showAbout();
        } else if (id == 2) { // Quit
            Lingmo::ui::Application::instance()->quit();
        }
    });

    // MPRIS for the Control Center.
    m_mpris = std::make_unique<MprisServer>(Lingmo::ui::Application::instance()->sessionBus(),
                                            "lingmo-music", MprisServer::Description{"Lingmo Music", "lingmo-music-player"});
    m_mpris->playPauseRequested.connect([this] { m_player.togglePause(); });
    m_mpris->nextRequested.connect([this] { next(); });
    m_mpris->previousRequested.connect([this] { previous(); });

    auto header = std::make_unique<Lingmo::ui::WindowHeader>(kHeaderHeight);
    header->setMinimizeVisible(true);
    header->setMaximizeVisible(true);
    header->setCloseVisible(true);
    header->setButtonMargin(4);
    header->setButtonsCentered(true);
    m_header = header.get();
    auto headerContent = std::make_unique<HeaderContent>();
    m_menuButton = headerContent->menu;
    m_menuButton->onClicked = [this] { showMenu(); };
    header->setContentView(std::move(headerContent));

    auto root = std::make_unique<MusicRoot>(*this, m_header);
    m_root = root.get();
    root->addChild(std::move(header));

    m_appTitle = root->addChild<Lingmo::ui::Label>(tr("Playlist"));
    m_appTitle->setVerticallyCentered(true);
    m_appTitle->setFontSize(Lingmo::ui::Theme::current().fontSize() + 2);
    m_appTitle->setWeight(600);
    m_appTitle->setColor(Lingmo::ui::ColorId::Text);

    m_playlist = root->addChild<Lingmo::ui::View>();
    m_playlist->setName("playlist");

    m_nowPlaying = root->addChild<Lingmo::ui::View>();
    m_nowPlaying->setName("now-playing");

    m_artwork = m_nowPlaying->addChild<ArtworkPlate>();
    m_artwork->setName("artwork");

    m_title = m_nowPlaying->addChild<Lingmo::ui::Label>();
    m_title->setFontSize(Lingmo::ui::Theme::current().fontSize() + 6);
    m_title->setWeight(600);
    m_title->setColor(Lingmo::ui::ColorId::Text);
    m_title->setTextAlignment(Lingmo::ui::Label::TextAlignment::Center);
    m_artist = m_nowPlaying->addChild<Lingmo::ui::Label>();
    m_artist->setFontSize(Lingmo::ui::Theme::current().fontSize());
    m_artist->setColor(Lingmo::ui::ColorId::DisabledText);
    m_artist->setTextAlignment(Lingmo::ui::Label::TextAlignment::Center);

    m_seek = m_nowPlaying->addChild<Lingmo::ui::Slider>();
    m_seek->setName("seek-slider");
    m_seek->setRange(0, 1);
    m_seek->onMoved = [this](double value) { m_player.seek(value * m_player.duration()); };

    m_positionLabel = m_nowPlaying->addChild<Lingmo::ui::Label>();
    m_positionLabel->setFontSize(Lingmo::ui::Theme::current().smallFontSize());
    m_positionLabel->setColor(Lingmo::ui::ColorId::DisabledText);
    m_durationLabel = m_nowPlaying->addChild<Lingmo::ui::Label>();
    m_durationLabel->setFontSize(Lingmo::ui::Theme::current().smallFontSize());
    m_durationLabel->setColor(Lingmo::ui::ColorId::DisabledText);

    // The transport controls: two round chevron buttons around a primary
    // play/pause button. The chevrons are the toolkit's own glyphs; the
    // play button is a standard Button whose label flips between Play/Pause.
    m_previousButton = m_nowPlaying->addChild<Lingmo::ui::RoundImageButton>("chevron-left", 40);
    m_previousButton->setIconMargins(8);
    m_previousButton->setToolTip(tr("Previous"));
    m_previousButton->onClicked = [this] { previous(); };
    m_playButton = m_nowPlaying->addChild<Lingmo::ui::RoundImageButton>("angle-right", 52);
    m_playButton->setIconMargins(14);
    m_playButton->setBackgroundColor(Lingmo::ui::color(Lingmo::ui::ColorId::Highlight));
    m_playButton->setIconColor(Lingmo::ui::color(Lingmo::ui::ColorId::HighlightedText));
    m_playButton->setToolTip(tr("Play"));
    m_playButton->onClicked = [this] { m_player.togglePause(); };
    m_nextButton = m_nowPlaying->addChild<Lingmo::ui::RoundImageButton>("chevron-right", 40);
    m_nextButton->setIconMargins(8);
    m_nextButton->setToolTip(tr("Next"));
    m_nextButton->onClicked = [this] { next(); };

    m_volumeLabel = m_nowPlaying->addChild<Lingmo::ui::Label>(tr("Volume"));
    m_volumeLabel->setFontSize(Lingmo::ui::Theme::current().smallFontSize());
    m_volumeLabel->setColor(Lingmo::ui::ColorId::DisabledText);
    m_volume = m_nowPlaying->addChild<Lingmo::ui::Slider>();
    m_volume->setName("volume-slider");
    m_volume->setRange(0, 100);
    m_volume->setValue(100);
    m_volume->onMoved = [this](double value) { m_player.setVolume(value); };

    m_loopButton = m_nowPlaying->addChild<Lingmo::ui::RoundImageButton>("refresh", 30);
    m_loopButton->setToolTip(tr("Repeat"));
    m_loopButton->onClicked = [this] {
        const LoopMode next = m_player.loop() == LoopMode::None ? LoopMode::Track : LoopMode::None;
        m_player.setLoop(next);
        m_loopButton->setChecked(next == LoopMode::Track);
    };

    m_window->setContentView(std::move(root));

    const Lingmo::ui::Theme& theme = Lingmo::ui::Theme::current();
    const bool glass = m_window->backgroundGlassAvailable();
    if (glass) {
        m_window->setBackgroundColor(Lingmo::ui::Color{0, 0, 0, 0});
        Lingmo::ui::GlassMaterial material;
        material.blurSigma = 20;
        if (theme.darkMode) {
            material.tintRed = 0.18;
            material.tintGreen = 0.18;
            material.tintBlue = 0.20;
        }
        m_window->setBackgroundGlass(material);
    } else {
        m_window->setBackgroundGlass(std::nullopt);
        m_window->setBackgroundColor(theme.background);
    }
    m_window->setBackgroundBlur({0, 0, 260, 600}, theme.windowRadius);

    m_window->onCloseRequested = [this] {
        Lingmo::base::EventLoop::current()->post([this] { Lingmo::ui::Application::instance()->quit(); });
    };

    m_menuSubscription = m_menu->availabilityChanged.connect([this](bool available) {
        m_menuButton->setVisible(!available);
        m_header->requestLayout();
    });
    m_menuButton->setVisible(!m_menu->available());

    m_player.onStateChanged = [this] {
        refreshNowPlaying();
    };
    m_player.onPositionChanged = [this](double position, double duration) {
        const double ratio = duration > 0 ? position / duration : 0;
        m_seek->setValue(ratio);
        m_positionLabel->setText(formatTime(position));
        m_durationLabel->setText(formatTime(duration));
        m_mpris->setPosition(int64_t(position * 1000000));
    };
    m_player.onMetadataChanged = [this](const TrackMetadata& metadata) {
        m_title->setText(metadata.title);
        m_artist->setText(metadata.artist);
        m_mpris->setMetadata(MprisServer::Metadata{"/org/lingmo/Music/Track/0", metadata.title, metadata.artist,
                                                   int64_t(metadata.duration * 1000000), metadata.path});
    };
    m_player.onEndReached = [this] { next(); };

    refreshPlaylist();
    if (!m_files.empty())
        playTrack(0);
}

MusicWindow::~MusicWindow() = default;

void MusicWindow::show()
{
    m_window->show();
}

void MusicWindow::showAbout()
{
    m_about->show();
}

void MusicWindow::playTrack(int index)
{
    if (index < 0 || index >= int(m_files.size()))
        return;
    m_current = index;
    m_player.play(m_files[size_t(index)]);
    refreshPlaylist();
    refreshNowPlaying();
}

void MusicWindow::next()
{
    if (m_files.empty())
        return;
    playTrack((m_current + 1) % int(m_files.size()));
}

void MusicWindow::previous()
{
    if (m_files.empty())
        return;
    playTrack((m_current - 1 + int(m_files.size())) % int(m_files.size()));
}

void MusicWindow::refreshPlaylist()
{
    while (!m_playlist->children().empty())
        m_playlist->takeChild(m_playlist->children().front().get());
    for (size_t i = 0; i < m_files.size(); ++i) {
        auto* row = m_playlist->addChild<PlaylistRow>(fileNameOf(m_files[i]), int(i) == m_current);
        row->onActivated = [this, i] { playTrack(int(i)); };
    }
    m_playlist->requestLayout();
}

void MusicWindow::refreshNowPlaying()
{
    if (m_current < 0)
        return;
    const TrackMetadata& metadata = m_player.metadata();
    m_title->setText(metadata.title.empty() ? fileNameOf(m_files[size_t(m_current)]) : metadata.title);
    m_artist->setText(metadata.artist);
    const bool playing = m_player.state() == PlaybackState::Playing;
    m_playButton->setToolTip(playing ? tr("Pause") : tr("Play"));
    // Reflect the selected row.
    for (size_t i = 0; i < m_playlist->children().size(); ++i) {
        if (auto* row = dynamic_cast<PlaylistRow*>(m_playlist->children()[i].get()))
            row->setSelected(int(i) == m_current);
    }
}

void MusicWindow::showMenu()
{
    m_localMenu = std::make_unique<Lingmo::ui::Menu>();
    Lingmo::ui::Menu& menu = *m_localMenu;
    menu.addItem(tr("Quit"), [] { Lingmo::ui::Application::instance()->quit(); });
    menu.addSeparator();
    Lingmo::ui::Menu* help = menu.addSubmenu(tr("Help"));
    help->addItem(tr("About Music Player"), [this] { showAbout(); });
    menu.popupFor(m_menuButton, 4);
}

void MusicWindow::layoutContent(const Lingmo::ui::RectF& area)
{
    const Lingmo::ui::Theme& theme = Lingmo::ui::Theme::current();
    const double side = std::min(kSidebarWidth, area.width);
    const double sp = theme.mediumSpacing;
    const double lg = theme.largeSpacing;

    // The app title sits at the top of the sidebar, inside the header band;
    // the playlist and the now-playing pane begin below the translucent header.
    m_appTitle->setGeometry({20, 0, side - 40, kHeaderHeight});
    m_playlist->setGeometry({0, kHeaderHeight, side, std::max(0.0, area.height - kHeaderHeight)});

    // The now-playing region is the plain content pane — no card, no glass —
    // its contents laid out directly on the page with breathing room.
    m_nowPlaying->setGeometry({side, kHeaderHeight, std::max(0.0, area.width - side),
                               std::max(0.0, area.height - kHeaderHeight)});

    // The playlist column.
    double y = sp;
    const double playlistWidth = side - 32;
    for (const auto& child : m_playlist->children()) {
        if (auto* row = dynamic_cast<PlaylistRow*>(child.get())) {
            const Lingmo::ui::SizeF hint = row->sizeHint();
            row->setGeometry({16, y, playlistWidth, hint.height});
            y += hint.height + 4;
        }
    }

    // The content column, centred within the pane, from the artwork down.
    const double panelWidth = std::max(0.0, area.width - side);
    const double innerW = std::max(0.0, panelWidth - 2 * 48);
    double ny = 40;

    // The artwork: a square plate, centred horizontally.
    const double artSize = std::min(180.0, innerW * 0.5);
    m_artwork->setGeometry({(panelWidth - artSize) / 2, ny, artSize, artSize});
    ny += artSize + lg;

    const Lingmo::ui::SizeF titleHint = m_title->sizeHint();
    m_title->setGeometry({48, ny, innerW, titleHint.height});
    ny += titleHint.height + sp;

    const Lingmo::ui::SizeF artistHint = m_artist->sizeHint();
    m_artist->setGeometry({48, ny, innerW, artistHint.height});
    ny += artistHint.height + lg;

    // The seek bar with its time labels.
    const Lingmo::ui::SizeF seekHint = m_seek->sizeHint();
    m_seek->setGeometry({48, ny, innerW, seekHint.height});
    ny += seekHint.height + sp;

    const Lingmo::ui::SizeF posHint = m_positionLabel->sizeHint();
    const Lingmo::ui::SizeF durHint = m_durationLabel->sizeHint();
    m_positionLabel->setGeometry({48, ny, posHint.width, posHint.height});
    m_durationLabel->setGeometry({48 + innerW - durHint.width, ny, durHint.width, durHint.height});
    ny += posHint.height + lg;

    // The transport buttons, centred: previous, play (larger), next.
    const Lingmo::ui::SizeF prevHint = m_previousButton->sizeHint();
    const Lingmo::ui::SizeF playHint = m_playButton->sizeHint();
    const Lingmo::ui::SizeF nextHint = m_nextButton->sizeHint();
    const double transportGap = lg;
    const double transportW = prevHint.width + playHint.width + nextHint.width + 2 * transportGap;
    double tx = (panelWidth - transportW) / 2;
    m_previousButton->setGeometry({tx, ny, prevHint.width, prevHint.height});
    tx += prevHint.width + transportGap;
    m_playButton->setGeometry({tx, ny, playHint.width, playHint.height});
    tx += playHint.width + transportGap;
    m_nextButton->setGeometry({tx, ny, nextHint.width, nextHint.height});
    ny += std::max({prevHint.height, playHint.height, nextHint.height}) + lg;

    // The volume and loop controls on one row.
    const Lingmo::ui::SizeF volLabelHint = m_volumeLabel->sizeHint();
    const Lingmo::ui::SizeF volHint = m_volume->sizeHint();
    const Lingmo::ui::SizeF loopHint = m_loopButton->sizeHint();
    const double loopLeft = 48 + innerW - loopHint.width;
    m_volumeLabel->setGeometry({48, ny, volLabelHint.width, volLabelHint.height});
    m_volume->setGeometry({48 + volLabelHint.width + sp, ny,
                           loopLeft - 48 - volLabelHint.width - sp - sp, volHint.height});
    m_loopButton->setGeometry({loopLeft, ny - 2, loopHint.width, loopHint.height});
}

} // namespace music
