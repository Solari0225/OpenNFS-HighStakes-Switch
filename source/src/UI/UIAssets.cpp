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

        // 全游戏菜单中英文统一仅加载 3 套高清共享矢量字体图集（标题 / 正文按钮 / 小字），
        // 彻底消灭 FFN 点阵与 TTF 矢量字体分裂、缺字及多余显存占用
        auto loadShared = [&](std::string const &canonicalName, int defaultSize) {
            std::string fontPath = "../resources/ui/fonts/zh_cn.ttf";
            int fontSize = defaultSize;
            if (auto it = fonts.find(canonicalName); it != fonts.end()) {
                fontPath = it->second.path;
                fontSize = it->second.size;
            }
            bool loaded = atlases[canonicalName].Initialise(ft, fontPath, fontSize);
            if (!loaded) {
                loaded = atlases[canonicalName].Initialise(ft, "../resources/ui/fonts/zh_cn.ttf", fontSize);
            }
            if (!loaded) {
                loaded = atlases[canonicalName].Initialise(ft, "../resources/ui/fonts/Roboto-VariableFont_wdth,wght.ttf", fontSize);
            }
            if (!loaded) {
                throw std::runtime_error("Failed to load unified UI font atlas: " + canonicalName);
            }
        };

        loadShared("MenuTitle", 23);
        loadShared("Menu", 13);
        loadShared("ModernSmall", 11);

        images = UIResource::LoadResources("../resources/ui/menu/resources.json");
        // Texture-free controls use their text and optional solid background.
        images.emplace("none", UIResource{0, 1, 1});
        LOG(INFO) << "Loaded shared UI assets: " << atlases.size() << " unified font atlases, " << images.size() << " images";
    }

    UIAssets::~UIAssets() {
        for (auto const &[name, image] : images) glDeleteTextures(1, &image.textureID);
        LOG(INFO) << "Released shared UI assets";
    }

} // namespace OpenNFS
