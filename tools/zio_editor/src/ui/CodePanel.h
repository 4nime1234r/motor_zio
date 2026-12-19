#pragma once

#include <cstddef>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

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
    bool saveAll();
    void discardAll();
    bool dirty() const;
    bool empty() const { return documents_.empty(); }

    void clearDiagnostics();
    void addDiagnostic(const zio::ui::Diagnostic& diagnostic);
    void applyFont(float scale);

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
