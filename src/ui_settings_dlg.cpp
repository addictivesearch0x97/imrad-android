// Generated with ImRAD 0.10-WIP
// visit https://github.com/tpecholt/imrad

#include "ui_settings_dlg.h"
#include "platform.h"
#include "utils.h"

SettingsDlg settingsDlg;


void SettingsDlg::OpenPopup(std::function<void(ImRad::ModalResult)> clb)
{
    callback = clb;
    modalResult = ImRad::None;
    ImRad::GetUserData().dimBgRatio = 1.f;
    IM_ASSERT(ID && "Call Draw at least once to get ID assigned");
    ImGui::OpenPopup(ID);
    Init();
}

void SettingsDlg::ClosePopup(ImRad::ModalResult mr)
{
    modalResult = mr;
    ImRad::GetUserData().dimBgRatio = 0.f;
}

void SettingsDlg::ResetLayout()
{
    // ImGui::GetCurrentWindow()->HiddenFramesCannotSkipItems = 2;
    vb1.Reset();
    hb1.Reset();
    hb2.Reset();
    hb3.Reset();
}

void SettingsDlg::Init()
{
    // TODO: Add your code here
}

void SettingsDlg::Draw()
{
    /// @dpi-info 141.357,1.25
    /// @style imrad
    /// @unit dp
    /// @begin TopWindow
    const float dp = ImRad::GetUserData().dpiScale;
    ID = ImGui::GetID("###SettingsDlg");
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, { 8*dp, 8*dp });
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, { 8*dp, 4*dp });
    ImGuiViewport* vp = ImGui::GetMainViewport();
    ImVec2 maxSz = { vp->WorkSize.x - 12*dp, vp->WorkSize.y - 12*dp };
    ImVec2 initSz = { std::min(520*dp, maxSz.x), std::min(440*dp, maxSz.y) };
    ImGui::SetNextWindowPos(vp->GetWorkCenter(), ImGuiCond_Appearing, { 0.5f, 0.5f });
    ImGui::SetNextWindowSize(initSz, ImGuiCond_Appearing);
    ImGui::SetNextWindowSizeConstraints({ std::min(280*dp, maxSz.x), std::min(240*dp, maxSz.y) }, maxSz);
    bool tmpOpen = true;
    if (ImGui::BeginPopupModal("Settings###SettingsDlg", &tmpOpen, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings))
    {
        if (ImRad::GetUserData().activeActivity != "")
            ImRad::RenderDimmedBackground(ImRad::GetUserData().WorkRect(), ImRad::GetUserData().dimBgRatio);
        if (modalResult != ImRad::None)
        {
            ImGui::CloseCurrentPopup();
            if (modalResult != ImRad::Cancel)
                callback(modalResult);
        }
        if (ImGui::Shortcut(ImGuiKey_Escape))
            ClosePopup();
        ImGui::PopStyleVar(2);
        DrawPopups();
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, { 8*dp, 8*dp });
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, { 8*dp, 4*dp });
        /// @separator

        const bool compactLayout = ImGui::GetWindowWidth() < 440 * dp;
        if (!compactLayout)
        {
            /// @begin Selectable
            vb1.BeginLayout();
            hb1.BeginLayout();
            ImGui::PushStyleVar(ImGuiStyleVar_SelectableTextAlign, { 0, 0.5f });
            ImRad::Selectable("Category", false, ImGuiSelectableFlags_NoAutoClosePopups | ImGuiSelectableFlags_Disabled, { hb1.GetSize(), 0 });
            ImGui::PopStyleVar();
            vb1.AddSize(0 * ImGui::GetStyle().ItemSpacing.y, ImRad::VBox::ItemSize);
            hb1.AddSize(0 * ImGui::GetStyle().ItemSpacing.x, ImRad::HBox::Stretch(0.3f));
            /// @end Selectable

            /// @begin Selectable
            ImGui::SameLine(0, 1 * ImGui::GetStyle().ItemSpacing.x);
            ImGui::PushStyleVar(ImGuiStyleVar_SelectableTextAlign, { 0, 0 });
            ImRad::Selectable("Environment Settings", false, ImGuiSelectableFlags_NoAutoClosePopups | ImGuiSelectableFlags_Disabled, { hb1.GetSize(), 0 });
            ImGui::PopStyleVar();
            vb1.UpdateSize(0, ImRad::VBox::ItemSize);
            hb1.AddSize(1 * ImGui::GetStyle().ItemSpacing.x, ImRad::HBox::Stretch(1.0f));
            /// @end Selectable

            /// @begin Table
            hb2.BeginLayout();
            ImRad::Spacing(1);
            if (ImGui::BeginTable("table1", 1, ImGuiTableFlags_BordersInnerH | ImGuiTableFlags_BordersInnerV | ImGuiTableFlags_BordersOuterH | ImGuiTableFlags_BordersOuterV, { hb2.GetSize(), vb1.GetSize() }))
            {
                ImGui::TableSetupColumn("A", 0, 0);
                ImGui::TableSetupScrollFreeze(0, 0);
                ImGui::TableNextRow(0, 0);
                ImGui::TableSetColumnIndex(0);
                /// @separator

                /// @begin Selectable
                ImGui::PushStyleVar(ImGuiStyleVar_SelectableTextAlign, { 0, 0.5f });
                ImRad::Selectable("\xee\x85\xa3  Environment", true, ImGuiSelectableFlags_NoAutoClosePopups, { -1, 30*dp });
                ImGui::PopStyleVar();
                /// @end Selectable

                /// @separator
                ImGui::EndTable();
            }
            vb1.AddSize(2 * ImGui::GetStyle().ItemSpacing.y, ImRad::VBox::Stretch(1.0f));
            hb2.AddSize(0 * ImGui::GetStyle().ItemSpacing.x, ImRad::HBox::Stretch(0.3f));
            /// @end Table

            ImGui::SameLine(0, 1 * ImGui::GetStyle().ItemSpacing.x);
        }
        else
        {
            vb1.BeginLayout();
            hb2.BeginLayout();
        }

        /// @begin Child
        ImGui::PushStyleColor(ImGuiCol_ChildBg, 0xffd0d0d0);
        ImVec2 childSz = compactLayout ? ImVec2{ -1, -36*dp } : ImVec2{ hb2.GetSize(), vb1.GetSize() };
        if (ImGui::BeginChild("child2", childSz, ImGuiChildFlags_AlwaysUseWindowPadding | ImGuiChildFlags_NavFlattened, ImGuiWindowFlags_NoSavedSettings))
        {
#ifdef ANDROID
            ImRad::ScrollWhenDragging(false);
#endif
            /// @separator

            /// @begin Text
            ImGui::PushFont(nullptr, ::uiFontSize*1.1f);
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted("UI font");
            ImGui::PopFont();
            /// @end Text

            /// @begin Selectable
            ImRad::Spacing(1);
            ImGui::PushStyleVar(ImGuiStyleVar_SelectableTextAlign, { 0, 0 });
            ImGui::AlignTextToFramePadding();
            ImRad::Selectable("Regular:##reg1", false, ImGuiSelectableFlags_NoAutoClosePopups | ImGuiSelectableFlags_Disabled, { 45*dp, 0 });
            ImGui::PopStyleVar();
            /// @end Selectable

            /// @begin Combo
            ImGui::SameLine(0, 1 * ImGui::GetStyle().ItemSpacing.x);
            ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 1*dp);
            ImGui::SetNextItemWidth(150*dp);
            ImRad::Combo("##uiFontName", &uiFontName, fontNames, 0);
            ImGui::PopStyleVar();
            /// @end Combo

            /// @begin Text
            ImGui::SameLine(0, 2 * ImGui::GetStyle().ItemSpacing.x);
            ImGui::TextUnformatted("Size:");
            /// @end Text

            /// @begin Combo
            ImGui::SameLine(0, 1 * ImGui::GetStyle().ItemSpacing.x);
            ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 1*dp);
            ImGui::SetNextItemWidth(80*dp);
            ImRad::Combo("##uiFontSize", &uiFontSize, fontSizes, 0);
            ImGui::PopStyleVar();
            /// @end Combo

            /// @begin Text
            ImRad::Spacing(4);
            ImGui::PushFont(nullptr, ::uiFontSize*1.1f);
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted("Property Grid fonts");
            ImGui::PopFont();
            /// @end Text

            /// @begin Selectable
            ImRad::Spacing(1);
            ImGui::PushStyleVar(ImGuiStyleVar_SelectableTextAlign, { 0, 0 });
            ImGui::AlignTextToFramePadding();
            ImRad::Selectable("Regular:##reg2", false, ImGuiSelectableFlags_NoAutoClosePopups | ImGuiSelectableFlags_Disabled, { 45*dp, 0 });
            ImGui::PopStyleVar();
            /// @end Selectable

            /// @begin Combo
            ImGui::SameLine(0, 1 * ImGui::GetStyle().ItemSpacing.x);
            ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 1*dp);
            ImGui::SetNextItemWidth(150*dp);
            ImRad::Combo("##pgFontName", &pgFontName, fontNames, 0);
            ImGui::PopStyleVar();
            /// @end Combo

            /// @begin Text
            ImGui::SameLine(0, 2 * ImGui::GetStyle().ItemSpacing.x);
            ImGui::TextUnformatted("Size:");
            /// @end Text

            /// @begin Combo
            ImGui::SameLine(0, 1 * ImGui::GetStyle().ItemSpacing.x);
            ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 1*dp);
            ImGui::SetNextItemWidth(80*dp);
            ImRad::Combo("##pgFontSize", &pgFontSize, fontSizes, 0);
            ImGui::PopStyleVar();
            /// @end Combo

            /// @begin Selectable
            ImRad::Spacing(1);
            ImGui::PushStyleVar(ImGuiStyleVar_SelectableTextAlign, { 0, 0 });
            ImGui::AlignTextToFramePadding();
            ImRad::Selectable("Bold:##bold2", false, ImGuiSelectableFlags_NoAutoClosePopups | ImGuiSelectableFlags_Disabled, { 45*dp, 0 });
            ImGui::PopStyleVar();
            /// @end Selectable

            /// @begin Combo
            ImGui::SameLine(0, 1 * ImGui::GetStyle().ItemSpacing.x);
            ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 1*dp);
            ImGui::SetNextItemWidth(150*dp);
            ImRad::Combo("##pgbFontName", &pgbFontName, fontNames, 0);
            ImGui::PopStyleVar();
            /// @end Combo

            /// @begin Text
            ImRad::Spacing(4);
            ImGui::PushFont(nullptr, ::uiFontSize*1.1f);
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted("Designer font fallback");
            ImGui::PopFont();
            /// @end Text

            /// @begin Selectable
            ImRad::Spacing(1);
            ImGui::PushStyleVar(ImGuiStyleVar_SelectableTextAlign, { 0, 0 });
            ImGui::AlignTextToFramePadding();
            ImRad::Selectable("Regular:##reg3", false, ImGuiSelectableFlags_NoAutoClosePopups | ImGuiSelectableFlags_Disabled, { 45*dp, 0 });
            ImGui::PopStyleVar();
            /// @end Selectable

            /// @begin Combo
            ImGui::SameLine(0, 1 * ImGui::GetStyle().ItemSpacing.x);
            ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 1*dp);
            ImGui::SetNextItemWidth(150*dp);
            ImRad::Combo("##designFontName", &designFontName, fontNames, 0);
            ImGui::PopStyleVar();
            /// @end Combo

            /// @begin Text
            ImGui::SameLine(0, 2 * ImGui::GetStyle().ItemSpacing.x);
            ImGui::TextUnformatted("Size:");
            /// @end Text

            /// @begin Combo
            ImGui::SameLine(0, 1 * ImGui::GetStyle().ItemSpacing.x);
            ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 1*dp);
            ImGui::SetNextItemWidth(80*dp);
            ImRad::Combo("##designFontSize", &designFontSize, fontSizes, 0);
            ImGui::PopStyleVar();
            /// @end Combo

            /// @begin Text
            ImRad::Spacing(4);
            ImGui::PushFont(nullptr, ::uiFontSize*1.1f);
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted("UI Scale & Touch");
            ImGui::PopFont();
            /// @end Text

            /// @begin Selectable
            ImGui::PushStyleVar(ImGuiStyleVar_SelectableTextAlign, { 0, 0 });
            ImGui::AlignTextToFramePadding();
            ImRad::Selectable("UI Scale:", false, ImGuiSelectableFlags_NoAutoClosePopups | ImGuiSelectableFlags_Disabled, { 65*dp, 0 });
            ImGui::PopStyleVar();
            /// @end Selectable

            ImGui::SameLine(0, 1 * ImGui::GetStyle().ItemSpacing.x);
            if (ImGui::Button("-##scaleDec", { 28*dp, 0 }))
                uiScalePercent = std::clamp(std::round((uiScalePercent - 10.f) / 5.f) * 5.f, 50.f, 200.f);
            ImGui::SameLine(0, 0.5f * ImGui::GetStyle().ItemSpacing.x);
            ImGui::SetNextItemWidth(std::max(90.f*dp, std::min(150.f*dp, ImGui::GetContentRegionAvail().x - 95.f*dp)));
            ImGui::SliderFloat("##uiScaleSlider", &uiScalePercent, 50.f, 200.f, "%.0f%%", ImGuiSliderFlags_AlwaysClamp);
            ImGui::SameLine(0, 0.5f * ImGui::GetStyle().ItemSpacing.x);
            if (ImGui::Button("+##scaleInc", { 28*dp, 0 }))
                uiScalePercent = std::clamp(std::round((uiScalePercent + 10.f) / 5.f) * 5.f, 50.f, 200.f);
            ImGui::SameLine(0, 0.5f * ImGui::GetStyle().ItemSpacing.x);
            if (ImGui::Button("100%##scaleRst"))
                uiScalePercent = 100.f;

            ImRad::Spacing(1);
            ImGui::Checkbox("Mobile Workspace Mode (compact tabs & panels)", &mobileLayout);
            ImGui::Checkbox("Enlarged Touch Zones (bigger hitboxes, handles & scrollbars)", &enlargedTouchZones);

            ImRad::Spacing(1);
            ImGui::TextDisabled("Effective DPI factor: %s", dpiScale.c_str());

#ifdef ANDROID
            ImRad::Spacing(3);
            ImGui::PushFont(nullptr, ::uiFontSize * 1.1f);
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted("Android Storage");
            ImGui::PopFont();

            ImGui::TextDisabled("App data: %s", (GetAppExternalDataPath() + "/projects").c_str());
            bool hasAll = HasAllFilesAccess();
            ImGui::TextDisabled("Shared folder: %s (%s)",
                GetPublicImRadPath().c_str(),
                hasAll ? "Active" : "Permission required");
            if (!hasAll)
            {
                if (ImGui::Button("Grant access to /storage/emulated/0/ImRAD"))
                    RequestAllFilesAccess();
            }
#endif

            /// @separator
        }
        ImGui::EndChild();
        ImGui::PopStyleColor();
        if (compactLayout)
            vb1.AddSize(0, ImRad::VBox::Stretch(1.0f));
        else
            vb1.UpdateSize(0, ImRad::VBox::Stretch(1.0f));
        hb2.AddSize(1 * ImGui::GetStyle().ItemSpacing.x, ImRad::HBox::Stretch(1.0f));
        /// @end Child

        /// @begin Spacer
        hb3.BeginLayout();
        ImRad::Spacing(1);
        ImRad::Dummy({ hb3.GetSize(), 0 });
        vb1.AddSize(2 * ImGui::GetStyle().ItemSpacing.y, ImRad::VBox::ItemSize);
        hb3.AddSize(0 * ImGui::GetStyle().ItemSpacing.x, ImRad::HBox::Stretch(1.0f));
        /// @end Spacer

        /// @begin Button
        ImGui::SameLine(0, 1 * ImGui::GetStyle().ItemSpacing.x);
        if (ImGui::Button("OK", { 80*dp, 25*dp }))
        {
            ClosePopup(ImRad::Ok);
        }
        vb1.UpdateSize(0, 25*dp);
        hb3.AddSize(1 * ImGui::GetStyle().ItemSpacing.x, 80*dp);
        /// @end Button

        /// @separator
        ImGui::EndPopup();
    }
    ImGui::PopStyleVar(2);
    /// @end TopWindow
}

void SettingsDlg::DrawPopups()
{
    // TODO: Draw dependent popups here
}
