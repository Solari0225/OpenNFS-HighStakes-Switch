#pragma once
#include "StreamingMusic.h"

namespace OpenNFS {
    enum class MenuMusicContext {
        Main = 0,
        Garage = 1,
        Showcase = 2
    };

    struct MenuSong {
        std::string id, title;
        std::filesystem::path path;
        bool eligible{true};
    };

    // Lives across menu states. Playback takes a snapshot so the decoding
    // worker never reads mutable UI settings.
    class MenuMusic {
      public:
        MenuMusic(std::filesystem::path const &resources, std::vector<std::string> &excludedSongs);
        void Update(bool inMenu, bool muted, float volume);
        void SetContext(MenuMusicContext context);
        void SetEligible(std::size_t song, bool eligible);
        std::vector<MenuSong> const &Songs() const { return m_songs; }
        std::string const &Error() const { return m_error; }
      private:
        std::vector<MenuSong> m_songs;
        std::filesystem::path m_garageSong;
        std::filesystem::path m_showcaseSong;
        std::vector<std::string> &m_excludedSongs;
        std::unique_ptr<StreamingMusic> m_player;
        MenuMusicContext m_context{MenuMusicContext::Main};
        MenuMusicContext m_playingContext{MenuMusicContext::Main};
        std::string m_error;
        bool m_failed{};
    };
}
