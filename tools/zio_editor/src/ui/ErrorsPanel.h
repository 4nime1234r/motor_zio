#pragma once

#include <filesystem>
#include <memory>
#include <string>
#include <vector>

#include <cstddef>
#include <functional>
#include "ui/CodePanel.h"
#include "ui/Panels.h"
#include "zio/ui/Syntax.h"

namespace zio_editor
{

class ErrorsPanel
{
public:
    ErrorsPanel(EditorServices& services, CodePanel& code) : services_(services), code_(code) {}

    std::unique_ptr<zio::ui::Widget> build();
    void refresh();

    bool add(const zio::ui::Diagnostic& diagnostic);
    void clear();
    bool empty() const { return errors_.empty(); }
    void setOnShowLine(std::function<void(const std::filesystem::path&, std::size_t, std::size_t)> callback)
    {
        onShowLine_ = std::move(callback);
    }

private:
    std::filesystem::path fileOf(const zio::ui::Diagnostic& diagnostic) const;
    void rebuild();

    EditorServices& services_;
    CodePanel& code_;
    std::vector<zio::ui::Diagnostic> errors_;
    std::function<void(const std::filesystem::path&, std::size_t, std::size_t)> onShowLine_;
    zio::ui::Widget* list_  = nullptr;
    zio::ui::Label* status_ = nullptr;
    bool dirty_             = true;
};

}
