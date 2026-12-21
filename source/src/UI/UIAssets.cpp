#include "UIAssets.h"

#include <g3log/g3log.hpp>
#include <stdexcept>
#include <type_traits>

namespace OpenNFS {
    std::shared_ptr<UIAssets const> UIAssets::Acquire() {
        // A weak cache cannot keep GPU resources alive after engine shutdown.
        static std::weak_ptr<UIAssets const> cache;
        auto assets = cache.lock();
        if (!assets) {
            auto loaded = std::shared_ptr<UIAssets>(new UIAssets);
            loaded->Load();
            assets = std::move(loaded);
            cache = assets;
        }
        return assets;
    }

    void UIAssets::Load() {
        classicTheme = MenuTheme::Load("../resources/ui/menu/layout/classic/theme.json");
        fonts = UIFont::LoadFonts("../resources/ui/fonts/fonts.json");
        FT_Library ft{};
        if (FT_Init_FreeType(&ft)) throw std::runtime_error("Failed to initialize UI FreeType library");
        // Release FreeType on both success and partial atlas-loading failure.
        auto library = std::unique_ptr<std::remove_pointer_t<FT_Library>, decltype(&FT_Done_FreeType)>(ft, FT_Done_FreeType);
        for (auto const &[name, font] : fonts) {
            bool loaded = atlases[name].Initialise(ft, font.path, font.size);
            if (!loaded && font.path.ends_with(".ffn")) {
                // 仅安装 NFS4 资产时，尝试 NFS4 原生 FFN 字体或回退至内置 Roboto TTF
                std::string const nfs4Fallback = (name == "MenuTitle")
                    ? "../resources/NFS_4/data/text/galext18.ffn"
                    : "../resources/NFS_4/data/text/arial10b.ffn";
                loaded = atlases[name].Initialise(ft, nfs4Fallback, font.size);
                if (!loaded) {
                    loaded = atlases[name].Initialise(ft, "../resources/ui/fonts/Roboto-VariableFont_wdth,wght.ttf", font.size);
                }
            }
            if (!loaded)
                throw std::runtime_error("Failed to load UI font atlas: " + name);
        }
        images = UIResource::LoadResources("../resources/ui/menu/resources.json");
        // Texture-free controls use their text and optional solid background.
        images.emplace("none", UIResource{0, 1, 1});
        LOG(INFO) << "Loaded shared UI assets: " << atlases.size() << " font atlases, " << images.size() << " images";
    }

    UIAssets::~UIAssets() {
        for (auto const &[name, image] : images) glDeleteTextures(1, &image.textureID);
        LOG(INFO) << "Released shared UI assets";
    }

} // namespace OpenNFS
