#include "ui/ErrorsPanel.h"

#include <algorithm>

#include "core/ScriptErrors.h"
#include "zio/ui/Translate.h"

namespace fs = std::filesystem;

namespace zio_editor
{

namespace
{

constexpr std::size_t kShown = 50;

std::string shortened(std::string text)
{
    std::size_t at = 150;
    if (text.size() <= at)
        return text;
    while (at > 0 && (static_cast<unsigned char>(text[at]) & 0xC0) == 0x80)
        --at;
    return text.substr(0, at) + "...";
}

}

std::unique_ptr<zio::ui::Widget> ErrorsPanel::build()
{
    using namespace zio::ui;
    auto page = std::make_unique<VBox>();
    page->setSeparation(4.f);
    status_      = page->add<Label>(std::string());
    auto* scroll = page->add<ScrollContainer>();
    scroll->setExpand(true, true);
    auto* list = scroll->add<VBox>();
    list->setSeparation(10.f);
    list_  = list;
    dirty_ = true;
    return page;
}

fs::path ErrorsPanel::fileOf(const zio::ui::Diagnostic& diagnostic) const
{
    fs::path file(std::u8string(diagnostic.file.begin(), diagnostic.file.end()));
    if (file.is_relative() && services_.context().project().isOpen())
        file = services_.context().project().rootDir() / file;
    return file;
}

bool ErrorsPanel::add(const zio::ui::Diagnostic& diagnostic)
{
    const bool known = std::any_of(errors_.begin(), errors_.end(), [&](const zio::ui::Diagnostic& other) {
        return other.line == diagnostic.line && other.file == diagnostic.file && other.message == diagnostic.message;
    });
    if (known || !diagnostic.error)
        return false;
    errors_.push_back(diagnostic);
    dirty_ = true;
    return true;
}

void ErrorsPanel::clear()
{
    dirty_ = dirty_ || !errors_.empty();
    errors_.clear();
}

void ErrorsPanel::refresh()
{
    if (dirty_ && list_)
        rebuild();
}

void ErrorsPanel::rebuild()
{
    using namespace zio::ui;
    dirty_ = false;
    services_.ui().setFocus(nullptr);
    while (!list_->children().empty())
        list_->removeChild(list_->children().back().get());

    status_->setText(std::string(tr(errors_.empty() ? "No hay errores en los scripts." : "Errores de los scripts:")) +
                     (errors_.empty() ? "" : " " + std::to_string(errors_.size())));

    for (std::size_t i = 0; i < (std::min)(errors_.size(), kShown); ++i)
    {
        const zio::ui::Diagnostic diagnostic = errors_[i];
        const ErrorReport report             = describeError(diagnostic);
        const fs::path file                  = fileOf(diagnostic);
        std::string source;
        const bool readable = code_.textOf(file, source);

        auto* entry = list_->add<VBox>();
        entry->setSeparation(2.f);
        entry->add<Label>(report.what)->setBold(true);
        entry->add<Label>(report.origin);
        entry->add<Label>(shortened(diagnostic.message));
        auto* bar  = entry->add<HBox>();
        auto* show = bar->add<Button>(std::string("Ir al error"));
        show->setEnabled(readable);
        show->setOnClick([this, file, diagnostic]() {
            if (onShowLine_)
                onShowLine_(file, diagnostic.line, diagnostic.column ? diagnostic.column : 1);
        });
        const std::optional<QuickFix> fix = readable ? suggestFix(diagnostic, source) : std::nullopt;
        if (!fix)
        {
            bar->add<Label>(std::string(tr("Este error no tiene arreglo automático.")));
            continue;
        }
        bar->add<Button>("Arreglar: " + fix->label)->setOnClick([this, file, diagnostic, fix = *fix, source]() {
            std::string current;
            if (!code_.textOf(file, current) || current != source)
                services_.log("El archivo ha cambiado; vuelve a probar el arreglo.", true);
            else if (code_.replaceText(file, fix.text))
            {
                services_.log("Arreglado: " + fix.label);
                std::erase_if(errors_, [&](const zio::ui::Diagnostic& other) {
                    return other.file == diagnostic.file && other.line == diagnostic.line && other.message == diagnostic.message;
                });
            }
            dirty_ = true;
        });
    }
}

}
