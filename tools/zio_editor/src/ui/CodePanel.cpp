#include "ui/CodePanel.h"

#include <algorithm>
#include <fstream>
#include <iterator>
#include <system_error>

#include "zio/ui/UI.h"

namespace fs = std::filesystem;

namespace zio_editor
{

namespace
{

std::string shown(const fs::path& path)
{
    const std::u8string name = path.filename().u8string();
    return std::string(name.begin(), name.end());
}

bool sameFile(const fs::path& document, const std::string& reported)
{
    const fs::path other(reported);
    std::error_code ec;
    if (other.is_absolute())
        return fs::equivalent(document, other, ec);
    const std::string full = document.generic_string();
    const std::string tail = "/" + other.generic_string();
    return full.ends_with(tail) || document.filename() == other;
}

}

std::unique_ptr<zio::ui::Widget> CodePanel::build()
{
    using namespace zio::ui;
    auto page = std::make_unique<VBox>();
    page->setSeparation(4.f);

    auto* bar = page->add<HBox>();
    list_     = bar->add<OptionButton>();
    list_->setMinSize({260.f, 0.f});
    list_->setOnSelected([this](int index) {
        if (index >= 0)
            select(static_cast<std::size_t>(index));
    });
    save_ = bar->add<Button>("Guardar");
    save_->setOnClick([this]() { saveCurrent(); });
    close_ = bar->add<Button>("Cerrar");
    close_->setOnClick([this]() { closeCurrent(); });
    position_ = bar->add<Label>(std::string());

    hint_ = page->add<Label>(std::string("Abre un script desde el panel Sistema de archivos."));
    auto* body = page->add<VBox>();
    body->setExpand(true, true);
    body_ = body;
    rebuildList();
    return page;
}

bool CodePanel::load(Document& document)
{
    std::ifstream in(document.path, std::ios::binary);
    if (!in)
        return false;
    std::string text(std::istreambuf_iterator<char>(in), {});
    if (text.size() > 4 * 1024 * 1024 || text.find('\0') != std::string::npos)
        return false;
    document.bom = text.starts_with("\xEF\xBB\xBF");
    if (document.bom)
        text.erase(0, 3);
    document.crlf = text.find("\r\n") != std::string::npos;
    std::error_code ec;
    document.time = fs::last_write_time(document.path, ec);
    document.edit->setText(std::move(text));
    document.dirty = false;
    return true;
}

bool CodePanel::save(Document& document)
{
    std::string text = document.edit->text();
    if (document.crlf)
        for (std::size_t at = text.find('\n'); at != std::string::npos; at = text.find('\n', at + 2))
            text.insert(at, 1, '\r');
    std::ofstream out(document.path, std::ios::binary | std::ios::trunc);
    if (document.bom)
        out << "\xEF\xBB\xBF";
    out << text;
    out.close();
    if (!out)
    {
        services_.log("No se pudo guardar " + shown(document.path), true);
        return false;
    }
    std::error_code ec;
    document.time  = fs::last_write_time(document.path, ec);
    document.dirty = false;
    rebuildList();
    return true;
}

bool CodePanel::open(const fs::path& path, std::size_t line, std::size_t column)
{
    std::error_code ec;
    std::size_t index = documents_.size();
    for (std::size_t i = 0; i < documents_.size(); ++i)
        if (fs::equivalent(documents_[i]->path, path, ec))
            index = i;
    if (index == documents_.size())
    {
        auto document  = std::make_unique<Document>();
        document->path = path;
        document->edit = body_->add<zio::ui::TextEdit>();
        document->edit->setExpand(true, true);
        document->edit->setCodeMode(true);
        document->edit->setFont(font_);
        const zio::ui::CodeLanguage language = zio::ui::languageForExtension(path.extension().string());
        document->edit->setHighlighter(
            [language](const std::string& text) { return zio::ui::highlightCode(text, language); });
        if (!load(*document))
        {
            body_->removeChild(document->edit);
            services_.log("No se puede abrir " + shown(path) + " en el editor de código.", true);
            return false;
        }
        Document* raw = document.get();
        document->edit->setOnChanged([this, raw](const std::string&) {
            if (!raw->dirty)
            {
                raw->dirty = true;
                rebuildList();
            }
        });
        document->edit->setBreakpoints(breakpoints_[raw->path]);
        document->edit->setOnBreakpointsChanged([this, raw]() {
            breakpoints_[raw->path] = raw->edit->breakpoints();
            if (onBreakpoints_)
                onBreakpoints_();
        });
        documents_.push_back(std::move(document));
        applyMarkers(*documents_.back());
    }
    select(index);
    rebuildList();
    zio::ui::TextEdit* edit = documents_[index]->edit;
    if (line > 0)
        edit->goTo(line, column);
    services_.ui().setFocus(edit);
    return true;
}

void CodePanel::select(std::size_t index)
{
    if (index >= documents_.size())
        return;
    current_ = index;
    for (std::size_t i = 0; i < documents_.size(); ++i)
        documents_[i]->edit->setVisible(i == index);
}

void CodePanel::rebuildList()
{
    if (!list_)
        return;
    std::vector<std::string> names;
    for (const auto& document : documents_)
        names.push_back((document->dirty ? "* " : "") + shown(document->path));
    const bool any = !documents_.empty();
    list_->setItems(std::move(names));
    if (any)
        list_->setSelected(static_cast<int>(current_));
    list_->setVisible(any);
    save_->setVisible(any);
    close_->setVisible(any);
    position_->setVisible(any);
    hint_->setVisible(!any);
}

bool CodePanel::textOf(const fs::path& path, std::string& text) const
{
    std::error_code ec;
    for (const auto& document : documents_)
        if (document->dirty && fs::equivalent(document->path, path, ec))
        {
            text = document->edit->text();
            return true;
        }
    std::ifstream in(path, std::ios::binary);
    if (!in)
        return false;
    text.assign(std::istreambuf_iterator<char>(in), {});
    if (text.starts_with("\xEF\xBB\xBF"))
        text.erase(0, 3);
    std::erase(text, '\r');
    return text.size() <= 4 * 1024 * 1024;
}

bool CodePanel::replaceText(const fs::path& path, const std::string& text)
{
    if (!open(path))
        return false;
    Document& document = *documents_[current_];
    if (!document.dirty && !load(document))
        return false;
    document.edit->replaceAll(text);
    return save(document);
}

bool CodePanel::saveCurrent()
{
    return current_ < documents_.size() ? save(*documents_[current_]) : true;
}

bool CodePanel::saveAll()
{
    bool ok = true;
    for (auto& document : documents_)
        if (document->dirty)
            ok = save(*document) && ok;
    return ok;
}

void CodePanel::discardAll()
{
    for (auto& document : documents_)
        document->dirty = false;
    rebuildList();
}

bool CodePanel::dirty() const
{
    return std::any_of(documents_.begin(), documents_.end(), [](const auto& document) { return document->dirty; });
}

void CodePanel::remove(std::size_t index)
{
    if (index >= documents_.size())
        return;
    services_.ui().setFocus(nullptr);
    body_->removeChild(documents_[index]->edit);
    documents_.erase(documents_.begin() + static_cast<std::ptrdiff_t>(index));
    if (current_ >= documents_.size() && current_ > 0)
        --current_;
    select(current_);
    rebuildList();
}

void CodePanel::closeCurrent()
{
    using namespace zio::ui;
    if (current_ >= documents_.size())
        return;
    if (!documents_[current_]->dirty)
    {
        remove(current_);
        return;
    }
    const std::size_t index = current_;
    auto dialog             = std::make_unique<Dialog>("Cambios sin guardar");
    auto content            = std::make_unique<VBox>();
    content->add<Label>("¿Guardar " + shown(documents_[index]->path) + " antes de cerrarlo?");
    dialog->setContent(std::move(content));
    Dialog* raw = dialog.get();
    dialog->addButton("Cancelar", [raw]() { raw->cancel(); });
    dialog->addButton("Descartar", [this, raw, index]() {
        raw->close();
        remove(index);
    });
    dialog->addButton(
        "Guardar",
        [this, raw, index]() {
            raw->close();
            if (index < documents_.size() && save(*documents_[index]))
                remove(index);
        },
        true);
    services_.ui().openPopup(std::move(dialog));
}

void CodePanel::applyMarkers(Document& document)
{
    std::vector<zio::ui::LineMarker> markers;
    for (const zio::ui::Diagnostic& diagnostic : diagnostics_)
        if (sameFile(document.path, diagnostic.file))
            markers.push_back({diagnostic.line, diagnostic.message, diagnostic.error});
    document.edit->setMarkers(std::move(markers));
}

void CodePanel::clearDiagnostics()
{
    diagnostics_.clear();
    for (auto& document : documents_)
        applyMarkers(*document);
}

void CodePanel::addDiagnostic(const zio::ui::Diagnostic& diagnostic)
{
    diagnostics_.push_back(diagnostic);
    for (auto& document : documents_)
        applyMarkers(*document);
}

std::vector<Breakpoint> CodePanel::breakpoints() const
{
    std::vector<Breakpoint> out;
    for (const auto& [file, lines] : breakpoints_)
        for (const std::size_t line : lines)
            out.push_back({file, line});
    return out;
}

void CodePanel::toggleBreakpointAtCaret()
{
    if (current_ < documents_.size())
        documents_[current_]->edit->toggleBreakpoint(documents_[current_]->edit->caretLine() + 1);
}

void CodePanel::setExecutionLine(const fs::path& path, std::size_t line)
{
    std::error_code ec;
    for (auto& document : documents_)
        document->edit->setExecutionLine(line && fs::equivalent(document->path, path, ec) ? line : 0);
}

void CodePanel::applyFont(float scale)
{
    font_ = zio::ui::createScaledSystemFont("Consolas", 15.f, false, scale);
    for (auto& document : documents_)
        document->edit->setFont(font_);
}

void CodePanel::refresh(float dt)
{
    if (current_ < documents_.size())
    {
        const zio::ui::TextEdit* edit = documents_[current_]->edit;
        position_->setText("Línea " + std::to_string(edit->caretLine() + 1) + ", columna " +
                           std::to_string(edit->caretColumn()));
    }
    timer_ += dt;
    if (timer_ < 1.f)
        return;
    timer_ = 0.f;
    for (std::size_t i = documents_.size(); i-- > 0;)
    {
        Document& document = *documents_[i];
        if (document.dirty)
            continue;
        std::error_code ec;
        const auto time = fs::last_write_time(document.path, ec);
        if (ec)
            remove(i);
        else if (time != document.time)
            load(document);
    }
}

}
