#pragma once

#include <string>
#include <string_view>

namespace OpenNFS::Loc {
    // 当前界面是否为简体中文（由 Config::get().display.chineseLanguage 控制，默认 false=English）
    bool IsZH();

    // 直接中英双语选择
    char const *Tr(char const *en, char const *zh);

    // 赛道与车型唯一规范名称（中英文均返回统一官方全名，杜绝文件夹原名/Latin-1 乱码/拼写分裂）
    std::string TrackName(std::string const &trackId, std::string const &englishFallback);
    std::string CarName(std::string const &carId, std::string const &englishFallback);
    // 选车展厅顶部品牌与级别标题，及统一排序权重
    std::string CarBrand(std::string const &carId);
    int CarSortOrder(std::string const &carId);
    int TrackSortOrder(std::string const &trackId);

    // 统一界面文本实时翻译（用于 UIRenderer、RaceHudRenderer、ReplaySystem 与暂停菜单）
    // 英文模式下零开销原样返回；中文模式下自动查精确词典并处理动态拼接模板（数值/车名/赛道名）
    std::string TranslateUI(std::string const &text);

    // 判断 UTF-8 字符串是否包含非 ASCII 字符
    bool ContainsNonAscii(std::string_view text);

    // 导出全工程所有中文文案与符号字符集，供 ImGui 构建 0 缺字统一字体图集使用
    char const *ProjectGlyphSupplement();
} // namespace OpenNFS::Loc
