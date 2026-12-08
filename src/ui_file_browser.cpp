#include "ui_file_browser.h"
#include "platform.h"
#include "utils.h"
#include "imrad.h"
#include <imgui.h>
#include <misc/cpp/imgui_stdlib.h>
#include <IconsFontAwesome6.h>
#include <algorithm>

FileBrowser fileBrowser;

namespace {

std::string extensionOf(const std::string& name)
{
    auto i = name.find_last_of('.');
    if (i == std::string::npos)
        return "";
    std::string ext = name.substr(i);
    std::transform(ext.begin(), ext.end(), ext.begin(), ::tolower);
    return ext;
}

// Human readable filter hint shown in the dialog header.
const char* FilterLabel(FileBrowser::Kind) { return ""; }

} // namespace

void FileBrowser::Open(Kind k, Mode m, const std::string& defaultName,
                       std::function<void(const std::string&)> clb)
{
    kind = k;
    mode = m;
    callback = std::move(clb);
    nameBuffer = defaultName;
    confirmOverwrite = false;
    pendingOverwritePath.clear();
    error.clear();
    if (dir.empty() || dir.rfind("/data/", 0) == 0)
        dir = GetUserPath();
    // Opening an image from a project should start next to that project.
    if (mode == Mode::Open && !defaultName.empty())
    {
        fs::path dp = u8path(defaultName);
        if (fs::is_directory(dp))
        {
            dir = u8string(dp);
            nameBuffer.clear();
        }
        else
        {
            std::string d = u8string(dp.parent_path());
            if (!d.empty() && fs::exists(u8path(d)))
            {
                dir = d;
                nameBuffer = u8string(dp.filename());
            }
        }
    }
    Refresh();
    isOpen = true;
}

void FileBrowser::Close()
{
    isOpen = false;
    confirmOverwrite = false;
    pendingOverwritePath.clear();
    callback = nullptr;
    error.clear();
}

void FileBrowser::SetDirectory(const std::string& d)
{
    dir = d;
    Refresh();
}

bool FileBrowser::IsAllowed(const std::string& filename) const
{
    std::string ext = extensionOf(filename);
    switch (kind)
    {
    case Kind::Header:
        return ext == ".h" || ext == ".hpp";
    case Kind::Source:
        return ext == ".cpp" || ext == ".cc";
    case Kind::Image:
        return ext == ".png" || ext == ".jpg" || ext == ".jpeg" ||
               ext == ".tga" || ext == ".bmp" || ext == ".gif" ||
               ext == ".res" || ext == ".zip";
    case Kind::Any:
    default:
        return true;
    }
}

void FileBrowser::Refresh()
{
    dirs.clear();
    files.clear();
    error.clear();

    if (dir.empty() || !fs::exists(u8path(dir)))
    {
        dir = GetUserPath();
        if (dir.empty() || !fs::exists(u8path(dir)))
        {
            error = "Storage directory is not available";
            return;
        }
    }

    std::error_code ec;
    fs::directory_iterator it(u8path(dir), ec);
    if (ec)
    {
        error = ec.message();
        return;
    }
    for (; it != fs::directory_iterator(); it.increment(ec))
    {
        if (ec)
            break;
        std::string name = u8string(it->path().filename());
        if (name.empty() || name[0] == '.')
            continue;
        std::error_code derr;
        if (it->is_directory(derr))
            dirs.push_back(name);
        else if (IsAllowed(name))
            files.push_back(name);
    }
    std::sort(dirs.begin(), dirs.end());
    std::sort(files.begin(), files.end());
}

void FileBrowser::Confirm()
{
    if (nameBuffer.empty())
    {
        error = "Enter a file name";
        return;
    }
    std::string name = nameBuffer;
    std::string ext = extensionOf(name);
    if (ext.empty())
    {
        switch (kind)
        {
        case Kind::Header: name += ".h"; break;
        case Kind::Source: name += ".cpp"; break;
        default: break;
        }
    }
    fs::path p = u8path(dir) / u8path(name);

    if (mode == Mode::Open && !fs::exists(p))
    {
        error = "File does not exist";
        return;
    }
    if (mode == Mode::Save && fs::exists(p) && !confirmOverwrite)
    {
        pendingOverwritePath = u8string(p);
        confirmOverwrite = true;
        error.clear();
        return;
    }

    std::string result = u8string(p);
    auto clb = callback;
    Close();
    if (clb)
        clb(result);
}

void FileBrowser::Draw()
{
    if (!isOpen)
        return;

    const float dp = ImRad::GetUserData().dpiScale;
    ImGuiViewport* vp = ImGui::GetMainViewport();
    ImVec2 maxSz = { vp->WorkSize.x - 16 * dp, vp->WorkSize.y - 16 * dp };
    ImVec2 initSz = { std::min(460.f * dp, maxSz.x), std::min(520.f * dp, maxSz.y) };
    ImGui::SetNextWindowPos(vp->GetWorkCenter(), ImGuiCond_Appearing, { 0.5f, 0.5f });
    ImGui::SetNextWindowSize(initSz, ImGuiCond_Appearing);
    ImGui::SetNextWindowSizeConstraints({ std::min(260.f * dp, maxSz.x), std::min(240.f * dp, maxSz.y) }, maxSz);
    bool open = true;
    std::string title = mode == Mode::Open ? "Open###FileBrowser" : "Save as###FileBrowser";
    if (!ImGui::Begin(title.c_str(), &open, ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoCollapse))
    {
        ImGui::End();
        if (!open)
            Close();
        return;
    }
    if (!open)
    {
        ImGui::End();
        Close();
        return;
    }

    // Current directory, with an "up" button and storage shortcuts on Android.
    if (ImGui::Button(ICON_FA_ARROW_UP " Up"))
    {
        std::string parent = u8string(u8path(dir).parent_path());
#ifdef ANDROID
        if (!parent.empty() && parent != "/" && parent != "/storage" && parent != "/storage/emulated")
#else
        std::string root = GetUserPath();
        if (!parent.empty() && parent.size() >= root.size())
#endif
        {
            dir = parent;
            Refresh();
        }
    }
#ifdef ANDROID
    {
        std::string appProjects = GetAppExternalDataPath() + "/projects";
        std::string pubImRad = GetPublicImRadPath();
        bool hasAllAccess = HasAllFilesAccess();

        ImGui::SameLine();
        if (ImGui::Button(ICON_FA_FOLDER " Android/data"))
        {
            std::error_code ec;
            fs::create_directories(u8path(appProjects), ec);
            dir = appProjects;
            Refresh();
        }
        ImGui::SameLine();
        if (ImGui::Button(hasAllAccess ? (ICON_FA_HARD_DRIVE " /sdcard/ImRAD") : (ICON_FA_LOCK " /sdcard/ImRAD")))
        {
            if (hasAllAccess)
            {
                std::error_code ec;
                fs::create_directories(u8path(pubImRad), ec);
                dir = pubImRad;
                Refresh();
            }
            else
            {
                RequestAllFilesAccess();
                error = "Grant 'All files access' in Android Settings, then tap /sdcard/ImRAD again";
            }
        }
    }
#endif
    ImGui::TextDisabled("%s", dir.c_str());
    ImGui::Separator();

    float footer = ImGui::GetFrameHeightWithSpacing() * (mode == Mode::Save ? 2.8f : 1.7f);
    if (ImGui::BeginChild("browser", { -1, -footer }, ImGuiChildFlags_Borders))
    {
#ifdef ANDROID
        ImRad::ScrollWhenDragging(false);
#endif
        float rowH = ImGui::GetFrameHeight();
        for (const auto& d : dirs)
        {
            std::string label = std::string(ICON_FA_FOLDER " ") + d;
            if (ImGui::Selectable(label.c_str(), false, ImGuiSelectableFlags_AllowDoubleClick, { 0, rowH }))
            {
                dir = u8string(u8path(dir) / u8path(d));
                Refresh();
                ImGui::EndChild();
                ImGui::End();
                return;
            }
        }
        for (const auto& f : files)
        {
            bool selected = f == nameBuffer;
            std::string label = std::string(ICON_FA_FILE " ") + f;
            if (ImGui::Selectable(label.c_str(), selected, ImGuiSelectableFlags_AllowDoubleClick, { 0, rowH }))
            {
                bool alreadySelected = selected;
                nameBuffer = f;
                if (ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)
#ifdef ANDROID
                    || (mode == Mode::Open && alreadySelected)
#endif
                    )
                {
                    std::string full = u8string(u8path(dir) / u8path(f));
                    auto clb = callback;
                    Close();
                    if (clb)
                        clb(full);
                    ImGui::EndChild();
                    ImGui::End();
                    return;
                }
            }
        }
        if (dirs.empty() && files.empty() && error.empty())
            ImGui::TextDisabled("(empty)");
    }
    ImGui::EndChild();

    if (mode == Mode::Save)
    {
        if (ImGui::Button(ICON_FA_FOLDER_PLUS " New folder"))
            ImGui::OpenPopup("new-folder");
        if (ImGui::BeginPopup("new-folder"))
        {
            static char buf[128] = "";
            ImGui::InputTextWithHint("##name", "folder name", buf, sizeof(buf));
            if (ImGui::IsItemActive())
                ImRad::GetUserData().imeType = ImRad::ImeText;
            if (ImGui::Button("Create") && buf[0])
            {
                std::error_code ec;
                fs::create_directories(u8path(dir) / u8path(buf), ec);
                if (ec)
                    error = ec.message();
                else
                {
                    Refresh();
                    buf[0] = 0;
                    ImGui::CloseCurrentPopup();
                }
            }
            ImGui::EndPopup();
        }
        ImGui::SameLine();
        ImGui::SetNextItemWidth(-1);
        if (ImGui::InputTextWithHint("##fname", "file name", &nameBuffer))
        {
            confirmOverwrite = false;
            pendingOverwritePath.clear();
        }
        if (ImGui::IsItemActive())
            ImRad::GetUserData().imeType = ImRad::ImeText;
    }

    if (confirmOverwrite)
    {
        ImGui::TextColored({ 0.95f, 0.70f, 0.20f, 1.f }, "File '%s' already exists. Overwrite?",
            u8string(u8path(pendingOverwritePath).filename()).c_str());
        if (ImGui::Button("Yes, Overwrite"))
        {
            std::string result = pendingOverwritePath;
            auto clb = callback;
            Close();
            if (clb)
                clb(result);
            ImGui::End();
            return;
        }
        ImGui::SameLine();
        if (ImGui::Button("No"))
        {
            confirmOverwrite = false;
            pendingOverwritePath.clear();
        }
        ImGui::End();
        return;
    }

    if (error != "")
        ImGui::TextColored({ 1, 0.4f, 0.4f, 1 }, "%s", error.c_str());

    float bw = std::min(100.f * dp, (ImGui::GetContentRegionAvail().x - ImGui::GetStyle().ItemSpacing.x) * 0.5f);
    ImGui::SetCursorPosX(std::max(ImGui::GetStyle().WindowPadding.x,
        ImGui::GetWindowWidth() - bw * 2 - ImGui::GetStyle().ItemSpacing.x - ImGui::GetStyle().WindowPadding.x));
    if (ImGui::Button("Cancel", { bw, 0 }))
        Close();
    ImGui::SameLine();
    bool enabled = (mode == Mode::Save) || !nameBuffer.empty();
    ImGui::BeginDisabled(!enabled);
    if (ImGui::Button(mode == Mode::Open ? "Open" : "Save", { bw, 0 }))
        Confirm();
    ImGui::EndDisabled();

    ImGui::End();
}
