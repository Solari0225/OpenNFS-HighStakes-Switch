#pragma once

#include "../UI/UIImage.h"
#include "../UI/UIManager.h"
#include "../UI/UIShape.h"
#include "../Scene/NFS4TrackIdentity.h"
#include "../Util/Localization.h"
#include "MenuCatalog.h"
#include <Shared/FSH/FshArchive.h>

namespace OpenNFS {
    // 原版 NFS3 / NFS4 赛道高清实景加载画面与加载进度条
    class RaceLoadingScreen {
      public:
        RaceLoadingScreen(NFSVersion version, std::string const &track) : m_ui("../resources/ui/menu/layout/raceLoading.json", {}) {
            std::string const displayTrack = Loc::TrackName(track, TrackMenuValue(version, track, "name", track));
            m_ui.SetText("loadingTrack", displayTrack);
            std::string path;
            if (version == NFSVersion::NFS_4) {
                try {
                    int const idx = NFS4::OriginalTrackIndex(track);
                    path = std::string(RESOURCE_PATH) + "NFS_4/data/feart/slides/t" + std::to_string(idx) + "_00.qfs";
                } catch (...) {}
            } else if (version == NFSVersion::NFS_3 && track.size() == 6 && track.starts_with("trk00") && track.back() >= '0' &&
                       track.back() <= '8') {
                path = std::string(RESOURCE_PATH) + "NFS_3/fedata/art/slides/t" + track.back() + "_00.qfs";
            }
            if (!path.empty()) {
                LibOpenNFS::Shared::FshArchive archive;
                if (archive.Load(path)) {
                    auto const *image = archive.GetTexture("back");
                    if (!image && !archive.Textures().empty()) image = &archive.Textures().front();
                    if (image) {
                        auto const pixels = image->ToRGBA();
                        glActiveTexture(GL_TEXTURE0);
                        glGenTextures(1, &m_texture);
                        glBindTexture(GL_TEXTURE_2D, m_texture);
                        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
                        glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
                        glPixelStorei(GL_UNPACK_SKIP_PIXELS, 0);
                        glPixelStorei(GL_UNPACK_SKIP_ROWS, 0);
                        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, image->Width(), image->Height(), 0, GL_RGBA, GL_UNSIGNED_BYTE,
                                     pixels.data());
                        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
                        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
                        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
                        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
                        glBindTexture(GL_TEXTURE_2D, 0);
                        if (auto target = std::dynamic_pointer_cast<UIImage>(m_ui.GetElementWithID("loadingArt"))) {
                            target->resource = UIResource{m_texture, image->Width(), image->Height()};
                            target->visible = true;
                        }
                    }
                }
            }
        }
        ~RaceLoadingScreen() {
            if (m_texture)
                glDeleteTextures(1, &m_texture);
        }
        RaceLoadingScreen(RaceLoadingScreen const &) = delete;
        RaceLoadingScreen &operator=(RaceLoadingScreen const &) = delete;

        void Render(unsigned completedStages) {
            m_ui.ResizeToWindow();
            constexpr char const *labels[]{"Loading track", "Loading player car", "Preparing opponents and race", "Ready"};
            auto const stage = std::min(completedStages, 3u);
            m_ui.SetText("loadingStatus", labels[stage]);
            auto fill = std::dynamic_pointer_cast<UIShape>(m_ui.GetElementWithID("loadingFill"));
            auto bar = std::dynamic_pointer_cast<UIShape>(m_ui.GetElementWithID("loadingBar"));
            if (fill && bar) {
                fill->width = bar->width * float(stage) / 3.f;
                fill->visible = stage != 0;
            }
            m_ui.Render();
        }

      private:
        UIManager m_ui;
        GLuint m_texture{};
    };
} // namespace OpenNFS
