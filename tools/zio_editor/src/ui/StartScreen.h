#pragma once

#include <filesystem>
#include <functional>
#include <string>
#include <vector>

#include "core/ProjectTemplates.h"
#include "zio/ui/UI.h"

namespace zio_editor
{

struct StartActions
{
    std::function<void(ProjectTemplate)> newProject;
    std::function<void()> openProject;
    std::function<void()> importGame;
    std::function<void()> playGame;
    std::function<void(const std::filesystem::path&)> edit;
    std::function<void(const std::filesystem::path&)> openCode;
    std::function<void(const std::filesystem::path&)> remember;
    std::function<void(const std::filesystem::path&)> forget;
    std::function<std::vector<std::filesystem::path>()> projects;
    std::function<void()> back;
};

struct ProjectSummary
{
    std::filesystem::path path;
    std::string name;
    std::string author;
    std::string version;
    std::string description;
    std::string modified;
    long long stamp    = 0;
    int scenes         = 0;
    int cppScripts     = 0;
    int csharpScripts  = 0;
    int luaScripts     = 0;
};

class StartScreen final : public zio::ui::Panel
{
public:
    StartScreen(const zio::ui::Theme& theme, const std::string& version, StartActions actions);

    void open(bool canGoBack);
    const std::filesystem::path& selected() const { return selected_; }
    void select(const std::filesystem::path& project);
    void activate(const std::filesystem::path& project);

private:
    void buildProjects(zio::ui::Widget* page, const zio::ui::Theme& theme);
    void buildTemplates(zio::ui::Widget* page, const zio::ui::Theme& theme);
    void buildLearn(zio::ui::Widget* page, const zio::ui::Theme& theme);
    void buildFooter(zio::ui::Widget* page, const zio::ui::Theme& theme, const std::string& version);
    void showTab(int tab);
    void reload();
    void rebuild();
    void refreshDetails();
    void refreshTools();
    void scanFolder();
    void duplicate();

    StartActions actions_;
    std::vector<ProjectSummary> projects_;
    std::filesystem::path selected_;
    std::string filter_;
    bool sortByName_ = false;

    zio::ui::Widget* pages_[3]   = {};
    zio::ui::Button* tabs_[3]    = {};
    zio::ui::VBox* list_         = nullptr;
    zio::ui::VBox* details_      = nullptr;
    zio::ui::Button* back_       = nullptr;
    zio::ui::Button* sort_       = nullptr;
    zio::ui::Label* message_     = nullptr;
    zio::ui::Label* tools_       = nullptr;
    std::vector<zio::ui::Button*> projectButtons_;
};

}
