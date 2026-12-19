#pragma once

#include <cstddef>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

#include "debug/Debugger.h"
#include "ui/Panels.h"
#include "zio/ui/Syntax.h"

namespace zio_editor
{

class CodePanel
{
public:
    explicit CodePanel(EditorServices& services) : services_(services) {}

    std::unique_ptr<zio::ui::Widget> build();
    void refresh(float dt);

    bool open(const std::filesystem::path& path, std::size_t line = 0, std::size_t column = 1);
    bool saveCurrent();
    bool textOf(const std::filesystem::path& path, std::string& text) const;
    bool replaceText(const std::filesystem::path& path, const std::string& text);
    bool saveAll();
    void discardAll();
    bool dirty() const;
    bool empty() const { return documents_.empty(); }

    void clearDiagnostics();
    void addDiagnostic(const zio::ui::Diagnostic& diagnostic);
    void applyFont(float scale);

    std::vector<Breakpoint> breakpoints() const;
    void toggleBreakpointAtCaret();
    void setExecutionLine(const std::filesystem::path& path, std::size_t line);
    void setOnBreakpointsChanged(std::function<void()> callback) { onBreakpoints_ = std::move(callback); }

private:
    struct Document
    {
        std::filesystem::path path;
        std::filesystem::file_time_type time{};
        zio::ui::TextEdit* edit = nullptr;
        bool dirty              = false;
        bool crlf               = false;
        bool bom                = false;
    };

    bool load(Document& document);
    bool save(Document& document);
    void select(std::size_t index);
    void closeCurrent();
    void remove(std::size_t index);
    void rebuildList();
    void applyMarkers(Document& document);

    EditorServices& services_;
    std::vector<std::unique_ptr<Document>> documents_;
    std::vector<zio::ui::Diagnostic> diagnostics_;
    std::map<std::filesystem::path, std::set<std::size_t>> breakpoints_;
    std::function<void()> onBreakpoints_;
    std::shared_ptr<zio::ui::Font> font_;
    std::size_t current_          = 0;
    float timer_                  = 0.f;
    zio::ui::OptionButton* list_  = nullptr;
    zio::ui::Button* save_        = nullptr;
    zio::ui::Button* close_       = nullptr;
    zio::ui::Label* position_     = nullptr;
    zio::ui::Label* hint_         = nullptr;
    zio::ui::Widget* body_        = nullptr;
};

}
