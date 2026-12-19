#include "ui/StartScreen.h"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <ctime>
#include <system_error>

#include "core/Host.h"
#include "project/ProjectManager.h"
#include "zio/platform/FileDialog.h"
#include "zio/scripting/Language.h"
#include "zio/ui/Translate.h"

namespace fs = std::filesystem;

namespace zio_editor
{

namespace
{

using zio::ui::Color;
using zio::ui::Edges;

constexpr float kRowHeight  = 76.f;
constexpr float kSideWidth  = 310.f;
constexpr float kCardHeight = 92.f;

std::string lower(std::string text)
{
    std::transform(text.begin(), text.end(), text.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return text;
}

std::string utf8(const fs::path& path)
{
    const auto text = path.u8string();
    return std::string(text.begin(), text.end());
}

std::string formatTime(fs::file_time_type time, long long& stamp)
{
    const auto system = std::chrono::time_point_cast<std::chrono::system_clock::duration>(
        time - fs::file_time_type::clock::now() + std::chrono::system_clock::now());
    const std::time_t seconds = std::chrono::system_clock::to_time_t(system);
    stamp                     = static_cast<long long>(seconds);
    std::tm local{};
#if defined(_WIN32)
    localtime_s(&local, &seconds);
#else
    localtime_r(&seconds, &local);
#endif
    char text[32];
    std::strftime(text, sizeof(text), "%d/%m/%Y  %H:%M", &local);
    return text;
}

ProjectSummary summarize(const fs::path& root)
{
    ProjectSummary summary;
    summary.path = root;
    summary.name = utf8(root.filename());

    ProjectManager project;
    if (project.loadProject(root, nullptr))
    {
        summary.name        = project.name();
        summary.author      = project.gameInfo().author;
        summary.version     = project.gameInfo().version;
        summary.description = project.gameInfo().description;
    }

    std::error_code ec;
    fs::file_time_type newest = fs::last_write_time(root / "project.zio", ec);
    if (ec)
        newest = (fs::file_time_type::min)();
    for (fs::recursive_directory_iterator it(root / "assets", ec), end; it != end && !ec; it.increment(ec))
    {
        std::error_code entry;
        if (!it->is_regular_file(entry))
            continue;
        const std::string extension = lower(utf8(it->path().extension()));
        if (extension == ProjectManager::kSceneExtension)
            ++summary.scenes;
        else if (extension == ".cpp")
            ++summary.cppScripts;
        else if (extension == ".cs")
            ++summary.csharpScripts;
        else if (extension == ".lua")
            ++summary.luaScripts;
        const auto time = it->last_write_time(entry);
        if (!entry && time > newest)
            newest = time;
    }
    if (newest != (fs::file_time_type::min)())
        summary.modified = formatTime(newest, summary.stamp);
    return summary;
}

std::string languagesOf(const ProjectSummary& summary)
{
    std::string text;
    const auto append = [&text](int count, const char* name) {
        if (count > 0)
            text += (text.empty() ? "" : "  ·  ") + std::string(name);
    };
    append(summary.cppScripts, "C++");
    append(summary.csharpScripts, "C#");
    append(summary.luaScripts, "Lua");
    return text;
}

Color badgeColor(const std::string& name)
{
    static const unsigned kColors[] = {0x6366f1, 0x0ea5e9, 0x10b981, 0xf59e0b, 0xef4444, 0xa855f7};
    unsigned hash = 0;
    for (const char c : name)
        hash = hash * 31u + static_cast<unsigned char>(c);
    return zio::ui::rgb(kColors[hash % 6]);
}

std::string initialOf(const std::string& name)
{
    if (name.empty())
        return "?";
    const unsigned char first = static_cast<unsigned char>(name.front());
    const std::size_t length  = first < 0x80 ? 1 : first < 0xE0 ? 2 : first < 0xF0 ? 3 : 4;
    std::string initial       = name.substr(0, length);
    if (length == 1)
        initial[0] = static_cast<char>(std::toupper(first));
    return initial;
}

class ProjectRow final : public zio::ui::Widget
{
public:
    ProjectRow(StartScreen& screen, ProjectSummary summary) : screen_(screen), summary_(std::move(summary))
    {
        setExpand(true, false);
    }

    zio::ui::Vec2 contentMinSize() const override { return {320.f, kRowHeight}; }

    std::string accessibleText() const override { return summary_.name; }

    void draw(zio::ui::Painter& painter) override
    {
        const zio::ui::Theme& style = theme();
        const zio::ui::Rect area    = rect();
        const bool chosen           = screen_.selected() == summary_.path;
        painter.fillRoundRect(area, chosen ? style.accentDim : hovered() ? style.raisedHover : style.raised,
                              style.radius);
        painter.pushClip(area);

        const zio::ui::Rect badge{area.x + 12.f, area.y + 14.f, 48.f, 48.f};
        painter.fillRoundRect(badge, badgeColor(summary_.name), 10.f);
        const std::string initial = initialOf(summary_.name);
        painter.text(*style.fontBold,
                     {badge.x + (badge.w - style.fontBold->textWidth(initial)) * 0.5f,
                      badge.y + (badge.h - style.fontBold->lineHeight()) * 0.5f},
                     initial, style.text);

        const float left = area.x + 76.f;
        painter.text(*style.fontBold, {left, area.y + 8.f}, summary_.name, style.text);
        painter.text(*style.font, {left, area.y + 30.f}, utf8(summary_.path), style.textDim);
        painter.text(*style.font, {left, area.y + 51.f}, languagesOf(summary_), style.accentHover);

        const float width = style.font->textWidth(summary_.modified);
        painter.text(*style.font, {area.x + area.w - width - 14.f, area.y + 10.f}, summary_.modified, style.textDim);
        painter.popClip();
    }

    bool onMouseDown(const zio::ui::MouseEvent& event) override
    {
        screen_.select(summary_.path);
        if (event.clicks >= 2)
            screen_.activate(summary_.path);
        return true;
    }

private:
    StartScreen& screen_;
    ProjectSummary summary_;
};

zio::ui::Button* actionButton(zio::ui::Widget* parent, const std::string& text, std::function<void()> action)
{
    auto* button = parent->add<zio::ui::Button>(text);
    button->setOnClick(std::move(action));
    return button;
}

zio::ui::Panel* band(zio::ui::Widget* parent, const Color& color, float horizontal, float vertical)
{
    auto* panel = parent->add<zio::ui::Panel>();
    panel->setBackground(color);
    panel->setPadding(Edges::symmetric(horizontal, vertical));
    return panel;
}

zio::ui::Label* text(zio::ui::Widget* parent, const std::string& value, std::optional<Color> color = std::nullopt,
                     bool bold = false)
{
    auto* label = parent->add<zio::ui::Label>(value);
    label->setColor(color);
    label->setBold(bold);
    return label;
}

}

StartScreen::StartScreen(const zio::ui::Theme& theme, const std::string& version, StartActions actions)
    : actions_(std::move(actions))
{
    setBackground(theme.page);
    setExpand(true, true);

    auto* page = add<zio::ui::VBox>();
    page->setSeparation(0.f);

    auto* header = band(page, theme.deep, 20.f, 12.f)->add<zio::ui::HBox>();
    header->setSeparation(10.f);
    text(header, "Zio", theme.accentHover, true);
    header->add<zio::ui::Widget>()->setMinSize({24.f, 0.f});
    const char* names[] = {"Proyectos", "Plantillas", "Aprender"};
    for (int i = 0; i < 3; ++i)
    {
        tabs_[i] = actionButton(header, names[i], [this, i]() { showTab(i); });
    }
    header->add<zio::ui::Widget>()->setExpand(true, false);
    back_ = actionButton(header, "Volver al editor", [this]() { actions_.back(); });

    auto* body = page->add<zio::ui::VBox>();
    body->setExpand(true, true);
    body->setSeparation(0.f);
    for (auto& slot : pages_)
    {
        auto* holder = body->add<zio::ui::VBox>();
        holder->setExpand(true, true);
        holder->setSeparation(0.f);
        slot = holder;
    }
    buildProjects(pages_[0], theme);
    buildTemplates(pages_[1], theme);
    buildLearn(pages_[2], theme);
    buildFooter(page, theme, version);
    showTab(0);
}

void StartScreen::buildProjects(zio::ui::Widget* page, const zio::ui::Theme& theme)
{
    auto* tools = band(page, theme.panel, 20.f, 10.f)->add<zio::ui::HBox>();
    tools->setSeparation(8.f);
    actionButton(tools, "Nuevo proyecto", [this]() { actions_.newProject(ProjectTemplate::Empty); })->setPrimary(true);
    actionButton(tools, "Abrir proyecto", [this]() { actions_.openProject(); });
    actionButton(tools, "Buscar en una carpeta", [this]() { scanFolder(); });
    actionButton(tools, "Importar juego", [this]() { actions_.importGame(); });
    actionButton(tools, "Jugar un juego exportado", [this]() { actions_.playGame(); });
    auto* search = tools->add<zio::ui::LineEdit>();
    search->setPlaceholder("Filtrar proyectos");
    search->setExpand(true, false);
    search->setOnChanged([this](const std::string& value) {
        filter_ = lower(value);
        rebuild();
    });
    sort_ = actionButton(tools, "Orden: recientes", [this]() {
        sortByName_ = !sortByName_;
        sort_->setText(sortByName_ ? "Orden: nombre" : "Orden: recientes");
        rebuild();
    });

    auto* body = page->add<zio::ui::HBox>();
    body->setExpand(true, true);
    body->setSeparation(0.f);

    auto* frame = body->add<zio::ui::Panel>();
    frame->setExpand(true, true);
    frame->setPadding(Edges::symmetric(20.f, 14.f));
    auto* scroll = frame->add<zio::ui::ScrollContainer>();
    scroll->setExpand(true, true);
    list_ = scroll->add<zio::ui::VBox>();
    list_->setSeparation(6.f);

    auto* side = band(body, theme.panel, 16.f, 14.f);
    side->setMinSize({kSideWidth, 0.f});
    side->setExpand(false, true);
    details_ = side->add<zio::ui::VBox>();
    details_->setSeparation(6.f);
}

void StartScreen::buildTemplates(zio::ui::Widget* page, const zio::ui::Theme& theme)
{
    auto* frame = page->add<zio::ui::Panel>();
    frame->setExpand(true, true);
    frame->setPadding(Edges::symmetric(20.f, 16.f));
    auto* column = frame->add<zio::ui::VBox>();
    column->setSeparation(10.f);
    text(column, "Empieza un proyecto desde una plantilla", std::nullopt, true);

    const char* about[] = {"Un proyecto en blanco, sin escena ni scripts.",
                           "Una escena con suelo, cubo, cámara y luz, lista para jugar.",
                           "La escena básica con un script de C# que hace girar el cubo.",
                           "La escena básica con un script de C++ que hace girar el cubo."};
    std::size_t index = 0;
    for (const auto& [kind, title] : projectTemplates())
    {
        auto* card = band(column, theme.raised, 16.f, 12.f);
        card->setMinSize({0.f, kCardHeight});
        auto* row = card->add<zio::ui::HBox>();
        row->setSeparation(12.f);
        auto* info = row->add<zio::ui::VBox>();
        info->setExpand(true, false);
        info->setSeparation(4.f);
        text(info, title, std::nullopt, true);
        text(info, index < 4 ? about[index] : "", theme.textDim);
        ++index;
        actionButton(row, "Crear", [this, kind = kind]() { actions_.newProject(kind); })->setPrimary(true);
    }
}

void StartScreen::buildLearn(zio::ui::Widget* page, const zio::ui::Theme& theme)
{
    auto* frame = page->add<zio::ui::Panel>();
    frame->setExpand(true, true);
    frame->setPadding(Edges::symmetric(20.f, 16.f));
    auto* columns = frame->add<zio::ui::HBox>();
    columns->setSeparation(32.f);

    auto* links = columns->add<zio::ui::VBox>();
    links->setSeparation(8.f);
    links->setMinSize({320.f, 0.f});
    text(links, "Documentación", std::nullopt, true);
    const std::pair<const char*, const char*> pages[] = {
        {"Guía del motor", "https://github.com/4nime1234r/motor_zio#readme"},
        {"Referencia de la API", "https://github.com/4nime1234r/motor_zio/blob/main/docs/API.md"},
        {"Formato de los paquetes", "https://github.com/4nime1234r/motor_zio/blob/main/docs/PAQUETES.md"},
        {"Ejemplos", "https://github.com/4nime1234r/motor_zio/tree/main/projects"},
        {"Novedades y descargas", "https://github.com/4nime1234r/motor_zio/releases"},
        {"Informar de un error", "https://github.com/4nime1234r/motor_zio/issues"}};
    for (const auto& [title, address] : pages)
        actionButton(links, title, [address = address]() { openWithSystem(fs::path(address)); })->setAlignLeft(true);

    auto* keys = columns->add<zio::ui::VBox>();
    keys->setSeparation(6.f);
    keys->setExpand(true, false);
    text(keys, "Atajos del editor", std::nullopt, true);
    const std::pair<const char*, const char*> shortcuts[] = {
        {"F5", "Jugar o detener"},          {"F6", "Depurar"},
        {"F9", "Punto de interrupción"},    {"F10", "Paso a paso"},
        {"F11", "Entrar en la función"},    {"Ctrl+S", "Guardar"},
        {"Ctrl+Z", "Deshacer"},             {"Ctrl+Y", "Rehacer"},
        {"Ctrl+D", "Duplicar el nodo"},     {"Supr", "Eliminar el nodo"},
        {"1 / 2 / 3", "Mover, rotar y escalar"}, {"F", "Centrar la selección"},
        {"Ctrl+C / Ctrl+V", "Copiar y pegar"},   {"Esc", "Quitar la selección"}};
    for (const auto& [key, meaning] : shortcuts)
    {
        auto* row = keys->add<zio::ui::HBox>();
        row->setSeparation(12.f);
        text(row, key, theme.accentHover)->setMinSize({90.f, 0.f});
        text(row, meaning, theme.textDim);
    }
}

void StartScreen::buildFooter(zio::ui::Widget* page, const zio::ui::Theme& theme, const std::string& version)
{
    auto* footer = band(page, theme.deep, 20.f, 6.f)->add<zio::ui::HBox>();
    footer->setSeparation(16.f);
    tools_ = text(footer, std::string(), theme.textDim);
    message_ = text(footer, std::string(), theme.accentHover);
    footer->add<zio::ui::Widget>()->setExpand(true, false);
    text(footer, "Zio v" + version, theme.textDim);
}

void StartScreen::showTab(int tab)
{
    for (int i = 0; i < 3; ++i)
    {
        pages_[i]->setVisible(i == tab);
        tabs_[i]->setPrimary(i == tab);
    }
}

void StartScreen::open(bool canGoBack)
{
    back_->setVisible(canGoBack);
    message_->setText(std::string());
    showTab(0);
    refreshTools();
    reload();
}

void StartScreen::refreshTools()
{
    std::string status;
    for (const auto& language : zio::scripting::Languages::instance().all())
    {
        std::string problem;
        status += (status.empty() ? "" : "    ") + language->displayName() + ": " +
                  zio::ui::tr(language->toolsAvailable(&problem) ? "listo" : "falta instalar");
    }
    tools_->setText(status);
}

void StartScreen::reload()
{
    projects_.clear();
    for (const fs::path& path : actions_.projects())
        projects_.push_back(summarize(path));
    const bool known = std::any_of(projects_.begin(), projects_.end(),
                                   [this](const ProjectSummary& p) { return p.path == selected_; });
    if (!known)
        selected_ = projects_.empty() ? fs::path() : projects_.front().path;
    rebuild();
}

void StartScreen::select(const fs::path& project)
{
    if (project == selected_)
        return;
    selected_ = project;
    refreshDetails();
}

void StartScreen::activate(const fs::path& project)
{
    if (!project.empty())
        actions_.edit(project);
}

void StartScreen::rebuild()
{
    std::vector<ProjectSummary> shown;
    for (const ProjectSummary& project : projects_)
        if (filter_.empty() || lower(project.name + " " + utf8(project.path)).find(filter_) != std::string::npos)
            shown.push_back(project);
    if (sortByName_)
        std::stable_sort(shown.begin(), shown.end(), [](const ProjectSummary& a, const ProjectSummary& b) {
            return lower(a.name) < lower(b.name);
        });

    list_->clearChildren();
    for (const ProjectSummary& project : shown)
        list_->add<ProjectRow>(*this, project);
    if (shown.empty())
        list_->add<zio::ui::Label>(std::string(projects_.empty()
                                                   ? "Todavía no hay proyectos. Crea uno o abre una carpeta."
                                                   : "Ningún proyecto coincide con el filtro."));
    refreshDetails();
}

void StartScreen::refreshDetails()
{
    const zio::ui::Theme& style = theme();
    for (zio::ui::Button* button : projectButtons_)
        button->setVisible(false);

    const auto found = std::find_if(projects_.begin(), projects_.end(),
                                    [this](const ProjectSummary& p) { return p.path == selected_; });
    if (projectButtons_.empty())
    {
        auto* info = details_->add<zio::ui::VBox>();
        info->setSeparation(6.f);
        const auto button = [this](const std::string& title, std::function<void()> action) {
            auto* created = actionButton(details_, title, std::move(action));
            projectButtons_.push_back(created);
            return created;
        };
        button("Editar", [this]() { activate(selected_); })->setPrimary(true);
        button("Abrir en el editor de código", [this]() { actions_.openCode(selected_); });
        button("Abrir carpeta", [this]() { openWithSystem(selected_); });
        button("Duplicar", [this]() { duplicate(); });
        button("Quitar de la lista", [this]() {
            actions_.forget(selected_);
            reload();
        });
    }

    auto* info = details_->children().front().get();
    info->clearChildren();
    if (found == projects_.end())
        return;

    const ProjectSummary& project = *found;
    text(info, project.name, std::nullopt, true);
    const auto line = [&](const char* title, const std::string& value) {
        if (!value.empty())
            text(info, zio::ui::tr(title) + ": " + value, style.textDim);
    };
    line("Autor", project.author);
    line("Versión", project.version);
    line("Descripción", project.description);
    line("Modificado", project.modified);
    line("Escenas", std::to_string(project.scenes));
    line("Scripts de C++", std::to_string(project.cppScripts));
    line("Scripts de C#", std::to_string(project.csharpScripts));
    line("Scripts de Lua", std::to_string(project.luaScripts));
    for (zio::ui::Button* button : projectButtons_)
        button->setVisible(true);
}

void StartScreen::scanFolder()
{
    zio::platform::FileDialogOptions options;
    options.title     = zio::ui::tr("Buscar proyectos en una carpeta");
    const auto chosen = zio::platform::pickFolderDialog(options);
    if (!chosen)
        return;

    int found = 0;
    std::error_code ec;
    const fs::path root(std::u8string(chosen->begin(), chosen->end()));
    if (fs::is_regular_file(root / "project.zio", ec))
    {
        actions_.remember(root);
        ++found;
    }
    for (fs::recursive_directory_iterator it(root, fs::directory_options::skip_permission_denied, ec), end;
         it != end && !ec; it.increment(ec))
    {
        std::error_code entry;
        if (it.depth() >= 3)
            it.disable_recursion_pending();
        if (it->is_directory(entry) && fs::is_regular_file(it->path() / "project.zio", entry))
        {
            actions_.remember(it->path());
            ++found;
            it.disable_recursion_pending();
        }
    }
    reload();
    message_->setText(zio::ui::tr("Proyectos encontrados") + ": " + std::to_string(found));
}

void StartScreen::duplicate()
{
    if (selected_.empty())
        return;
    std::error_code ec;
    fs::path copy;
    for (int number = 2; number < 1000; ++number)
    {
        copy = selected_.parent_path() / selected_.filename();
        copy += " " + std::to_string(number);
        if (!fs::exists(copy, ec))
            break;
    }
    if (fs::exists(copy, ec) || !fs::create_directory(copy, ec))
    {
        message_->setText(zio::ui::tr("No se pudo duplicar el proyecto."));
        return;
    }
    for (const auto& entry : fs::directory_iterator(selected_, ec))
    {
        const std::string name = utf8(entry.path().filename());
        if (name == ".zio" || name == "export")
            continue;
        std::error_code copied;
        fs::copy(entry.path(), copy / entry.path().filename(), fs::copy_options::recursive, copied);
        if (copied)
            ec = copied;
    }
    actions_.remember(copy);
    selected_ = copy;
    reload();
    message_->setText(ec ? zio::ui::tr("No se pudo duplicar el proyecto.")
                         : zio::ui::tr("Proyecto duplicado") + ": " + utf8(copy.filename()));
}

}
