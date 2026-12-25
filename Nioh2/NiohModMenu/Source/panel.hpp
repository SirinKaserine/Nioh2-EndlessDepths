#pragma once
namespace nm {
inline const char* fixed_glyphs=u8"仁王 MOD 设置 模组管理 启用与禁用 全部 功能 角色外观 武器外观 地图 其他 即时设置 当前深层 本局击破 本房最高 我的存档账号 等待出场 返回 重新读取 配置 没有可调整的选项 此模组使用左栏的启用开关 尚未安装兼容 当前第个 输入 方向键 选择 调整 切换左右栏 确定 关闭 已开启 已关闭 更改未生效 未接入实时接口 请更新适配版 在同行中请先离开任务 退出任务后可关闭 移动 参数 已保存 未应用 — · ◆ ‹ › ↑ ↓ ← → × 0123456789";
inline void font_atlas(){
 static ImVector<ImWchar> ranges;ImFontGlyphRangesBuilder b;b.AddRanges(ImGui::GetIO().Fonts->GetGlyphRangesDefault());b.AddText(fixed_glyphs);b.AddText(
#include "ui_characters.inc"
);
 ImVector<ImWchar> next;b.BuildRanges(&next);
 if(ImGui::GetIO().Fonts->Fonts.Size&&next.Size==ranges.Size&&ranges.Size&&!memcmp(next.Data,ranges.Data,next.Size*sizeof(ImWchar)))return;
 ranges.swap(next);auto atlas=ImGui::GetIO().Fonts;ImGui_ImplDX11_InvalidateDeviceObjects();atlas->Clear();
 wchar_t dir[MAX_PATH]{};GetWindowsDirectoryW(dir,MAX_PATH);
 for(auto face:{L"msyh.ttc",L"simsun.ttc",L"simkai.ttf"}){auto path=fs::path(dir)/L"Fonts"/face;
  if(fs::exists(path)&&atlas->AddFontFromFileTTF(path.u8string().c_str(),30,nullptr,ranges.Data))break;}
}
}
